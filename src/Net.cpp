#include "Net.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

#include "Canvas.h"
#include "FirmwareMark.h"
#include "Language.h"
#include "NewsClient.h"
#include "State.h"
#include "WeatherClient.h"
#include "WebPage.h"
#include "config.h"

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif

// Replaces the default of the Arduino core, which accepts every new firmware at
// once. Here it stays on trial until confirmUpdate().
extern "C" bool verifyRollbackLater() { return true; }

namespace net {

std::atomic<int> updatePercent{-1};
std::atomic<NetMode> mode{NetMode::Offline};
std::atomic<Join> join{Join::None};
std::atomic<uint32_t> ip{0};

namespace {

// While music plays, Bluetooth occupies the radio so much that joining a network
// fails. So we only connect during pauses; an existing connection survives music.
enum class State { Idle, Connecting, Online, Setup };

constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t RETRY_MS = 5000;
constexpr uint32_t RETRY_LATER_MS = 30000;
constexpr uint32_t SETUP_RETRY_MS = 120000;
constexpr uint32_t JOIN_RESULT_MS = 20000;
constexpr int MAX_FAILS = 4;
constexpr int MAX_NETWORKS = 20;

struct Network {
  char ssid[33];
  int8_t rssi;
  bool open;
};

WebServer server(80);
State state = State::Idle;
uint32_t stateMs = 0;
uint32_t nextTryMs = 0;
int fails = 0;
bool wasOnline = false;
bool applyWifi = false;
uint32_t applyMs = 0;
bool newData = false;  // WiFi data was just entered, so report the result
uint32_t joinEndMs = 0;
Join lastError = Join::None;
std::atomic<uint8_t> dropReason{0};  // wifi_err_reason_t, set by the WiFi event task
Network networks[MAX_NETWORKS];
int networkCount = 0;
bool scanning = false;
char ssid[33] = "";
char pass[65] = "";
char key[9] = "";

void enter(State next) {
  state = next;
  stateMs = millis();
  mode = next == State::Setup    ? NetMode::Setup
         : next == State::Online ? NetMode::Online
                                 : NetMode::Offline;
}

void retryIn(uint32_t ms) {
  enter(State::Idle);
  nextTryMs = millis() + ms;
}

void startServer() {
  static bool started = false;
  if (!started) server.begin();
  started = true;
}

// Takes over the scan result: strongest first, every name once.
void storeScan(int found) {
  networkCount = 0;
  bool known = false;
  bool similar = false;
  for (int i = 0; i < found; i++) {
    const String name = WiFi.SSID(i);
    if (name.isEmpty()) continue;
    if (name == ssid && !known) {
      known = true;
      Serial.printf("WiFi: saved network in range, %d dBm, channel %d, security %d\n",
                    static_cast<int>(WiFi.RSSI(i)), static_cast<int>(WiFi.channel(i)),
                    static_cast<int>(WiFi.encryptionType(i)));
    }
    similar |= name.equalsIgnoreCase(ssid);
    bool listed = false;
    for (int k = 0; k < networkCount; k++) listed |= name == networks[k].ssid;
    if (listed || networkCount == MAX_NETWORKS) continue;
    Network& n = networks[networkCount++];
    strlcpy(n.ssid, name.c_str(), sizeof(n.ssid));
    n.rssi = WiFi.RSSI(i);
    n.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  Serial.printf("WiFi: %d networks found%s\n", networkCount,
                !ssid[0] || known ? ""
                : similar         ? ", saved name exists with different upper/lower case"
                                  : ", saved network not among them");
}

Join errorFrom(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND: return Join::NotFound;
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT: return Join::Password;
    default: return Join::Failed;
  }
}

void startSetup() {
  // Search before the setup network starts: searching later disturbs the phone
  if (!app::playing) {
    WiFi.mode(WIFI_STA);
    storeScan(WiFi.scanNetworks());
  }
  WiFi.mode(WIFI_AP);
  if (WiFi.softAP(SETUP_SSID, key)) {
    Serial.println("WiFi: setup network active");
  } else {
    Serial.println("WiFi: setup network failed to start");
  }
  startServer();
  enter(State::Setup);
}

void startConnect() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  // Several access points may share the name: take the strongest, not the first
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  dropReason = 0;
  if (newData) join = Join::Trying;
  WiFi.begin(ssid, pass[0] ? pass : nullptr);
  startServer();
  enter(State::Connecting);
}

void online() {
  fails = 0;
  newData = false;
  lastError = Join::None;
  join = Join::None;
  ip = static_cast<uint32_t>(WiFi.localIP());
  Serial.printf("WiFi: connected, http://%s, %d dBm, channel %d\n", WiFi.localIP().toString().c_str(),
                static_cast<int>(WiFi.RSSI()), static_cast<int>(WiFi.channel()));
  if (!wasOnline) {
    wasOnline = true;
    if (MDNS.begin(HOST_NAME)) MDNS.addService("http", "tcp", 80);
    configTzTime(TIME_ZONE, "pool.ntp.org", "time.cloudflare.com");
  }
  enter(State::Online);
}

// After new data two attempts are enough, then the user has to know.
void connectFailed() {
  WiFi.disconnect();
  const uint8_t reason = dropReason;
  Serial.printf("WiFi: could not connect, reason %u (%s)\n", reason,
                reason ? WiFi.disconnectReasonName(static_cast<wifi_err_reason_t>(reason)) : "timeout");
  lastError = errorFrom(reason);
  fails++;
  if (newData && fails >= 2) {
    newData = false;
    join = lastError;
    joinEndMs = millis() + JOIN_RESULT_MS;
    fails = MAX_FAILS;
  }
  if (fails >= MAX_FAILS && !wasOnline) {
    startSetup();
  } else {
    retryIn(wasOnline ? RETRY_LATER_MS : RETRY_MS);
  }
}

// ---- Firmware update --------------------------------------------------------

std::atomic<bool> onTrial{false};  // new firmware, not confirmed yet
bool rolledBack = false;           // read once: flash access stops the display for some ms
uint8_t* image = nullptr;  // received firmware
size_t imageSize = 0;
uint32_t restartMs = 0;
String updateError;
FirmwareMark mark;  // also puts the mark into this firmware

// Runs in the timer task, so it also works if loop() hangs.
void checkTrial(void*) {
  static uint32_t seconds = 0;
  if (!onTrial || app::playing) return;
  if (++seconds >= UPDATE_TRIAL_MS / 1000) esp_ota_mark_app_invalid_rollback_and_reboot();
}

void beginTrial() {
  rolledBack = esp_ota_get_last_invalid_partition();
  esp_ota_img_states_t status;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &status) != ESP_OK ||
      status != ESP_OTA_IMG_PENDING_VERIFY) {
    return;
  }
  Serial.println("Update: new firmware on trial");
  onTrial = true;
  esp_timer_create_args_t args = {};
  args.callback = checkTrial;
  args.name = "trial";
  esp_timer_handle_t timer;
  if (esp_timer_create(&args, &timer) == ESP_OK) esp_timer_start_periodic(timer, 1000000);
}

// The web page can be reached, so another update is possible.
void confirmUpdate() {
  if (!onTrial || millis() < UPDATE_CONFIRM_MS) return;
  if (state != State::Online && state != State::Setup) return;
  onTrial = false;
  esp_ota_mark_app_valid_cancel_rollback();
  Serial.println("Update: new firmware confirmed");
}

void endUpdate() {
  free(image);
  image = nullptr;
  updatePercent = -1;
  app::preferWifi(false);
}

// Called for every part of the upload. Everything is collected in PSRAM first:
// writing the flash meanwhile would cost most of the WiFi packets.
void receiveUpdate() {
  HTTPRaw& raw = server.raw();
  switch (raw.status) {
    case RAW_START:
      updateError = "";
      mark = FirmwareMark();
      imageSize = server.clientContentLength();
      if (server.header("X-Alphadisplay") != "1") {
        updateError = "forbidden";
      } else if (app::playing) {
        updateError = tr("Stop the music first", "Bitte erst die Musik stoppen");
      } else if (onTrial) {
        updateError = tr("The last update is still being checked, try again in a minute",
                         "Das letzte Update wird noch geprüft, bitte in einer Minute nochmal versuchen");
      } else if (imageSize < 100000 || imageSize > esp_ota_get_next_update_partition(nullptr)->size) {
        updateError = tr("This is not a firmware file", "Das ist keine Firmware-Datei");
      } else if (!(image = static_cast<uint8_t*>(heap_caps_malloc(imageSize, MALLOC_CAP_SPIRAM)))) {
        updateError = tr("Not enough memory, please restart the device",
                         "Zu wenig Speicher, bitte das Gerät neu starten");
      } else {
        updatePercent = 0;
        server.client().setTimeout(UPDATE_TIMEOUT_MS);
        app::preferWifi(true);
        Serial.println("Update: receiving");
      }
      break;
    case RAW_WRITE:
      if (!image) break;
      memcpy(image + raw.totalSize - raw.currentSize, raw.buf, raw.currentSize);
      mark.feed(raw.buf, raw.currentSize);
      updatePercent = static_cast<uint64_t>(raw.totalSize) * 50 / imageSize;
      break;
    case RAW_END: break;
    case RAW_ABORTED:
      Serial.printf("Update: connection lost after %u bytes\n", static_cast<unsigned>(raw.totalSize));
      if (image) endUpdate();
      break;
  }
}

// Writes the received image, the running firmware stays untouched.
bool installUpdate() {
  if (!mark.found()) {
    updateError = tr("This is not an Alphadisplay firmware", "Das ist keine Alphadisplay-Firmware");
    return false;
  }
  constexpr size_t CHUNK = 16384;
  bool ok = Update.begin(imageSize);
  for (size_t at = 0; ok && at < imageSize; at += CHUNK) {
    const size_t size = min(CHUNK, imageSize - at);
    ok = Update.write(image + at, size) == size;
    updatePercent = 50 + static_cast<uint64_t>(at) * 50 / imageSize;
    delay(5);  // the display and the network need some time, too
  }
  if (ok && Update.end()) return true;  // also checks the checksum
  updateError = Update.errorString();
  Update.abort();
  return false;
}

void finishUpdate() {
  if (image) {
    Serial.println("Update: received, writing");
    if (installUpdate()) {
      Serial.println("Update: complete, restarting");
      updatePercent = 100;
      server.send(200, "text/plain", "ok");
      restartMs = millis() | 1;
      return;
    }
    endUpdate();
  }
  Serial.printf("Update: rejected, %s\n", updateError.c_str());
  server.send(updateError == "forbidden" ? 403 : 400, "text/plain; charset=utf-8", updateError);
}

// ---- HTTP -------------------------------------------------------------------

void appendJson(String& out, const char* text) {
  out += '"';
  for (; *text; text++) {
    const uint8_t c = *text;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += *text;
    } else if (c < 0x20) {
      out += ' ';
    } else {
      out += *text;
    }
  }
  out += '"';
}

void sendCover() {
  // A copy, because the next cover may arrive while a slow client still reads
  auto* copy = static_cast<uint8_t*>(heap_caps_malloc(app::COVER_BYTES, MALLOC_CAP_SPIRAM));
  const size_t size = copy ? app::copyCover(copy, app::COVER_BYTES) : 0;
  server.sendHeader("Cache-Control", "no-store");
  if (size) {
    server.send_P(200, "image/jpeg", reinterpret_cast<const char*>(copy), size);
  } else {
    server.send(404, "text/plain", "No cover");
  }
  free(copy);
}

void sendState() {
  const Settings s = settingsGet();
  char title[app::TRACK_TEXT], artist[app::TRACK_TEXT];
  app::getTrack(title, artist);
  String json;
  json.reserve(1700);
  json += "{\"brightness\":";
  json += s.brightness;
  json += ",\"visuals\":";
  json += s.visuals;
  json += ",\"change\":";
  json += s.changeSeconds;
  json += ",\"title\":";
  json += s.showTitle ? "true" : "false";
  json += ",\"clock\":";
  json += s.showClock ? "true" : "false";
  json += ",\"volume\":";
  json += s.showVolume ? "true" : "false";
  json += ",\"flap\":";
  json += s.flap ? "true" : "false";
  json += ",\"savers\":";
  json += s.savers;
  json += ",\"night\":";
  json += static_cast<int>(s.night);
  json += ",\"nightBrightness\":";
  json += s.nightBrightness;
  json += ",\"nightFrom\":";
  json += s.nightFrom;
  json += ",\"nightTo\":";
  json += s.nightTo;
  json += ",\"ticker\":";
  appendJson(json, s.ticker);
  json += ",\"playing\":";
  json += app::trackRunning() ? "true" : "false";
  json += ",\"bt\":";
  json += app::connected ? "true" : "false";
  json += ",\"track\":";
  appendJson(json, title);
  json += ",\"artist\":";
  appendJson(json, artist);
  json += ",\"cover\":";
  json += app::coverId();
  uint32_t position = 0, duration = 0;
  if (app::getProgress(position, duration)) {
    json += ",\"position\":";
    json += position / 1000;
    json += ",\"duration\":";
    json += duration / 1000;
  }
  json += ",\"led\":";
  json += s.led;
  json += ",\"weather\":";
  json += s.showWeather ? "true" : "false";
  json += ",\"place\":";
  appendJson(json, s.place);
  Weather weather;
  if (s.place[0] && weatherGet(weather)) {
    json += ",\"temperature\":";
    json += String(weather.temperature, 1);
    json += ",\"sky\":";
    appendJson(json, describeWeather(weather.code));
  }
  json += ",\"news\":";
  json += s.showNews ? "true" : "false";
  json += ",\"newsRow\":";
  json += s.newsRowMs;
  json += ",\"headlines\":";
  json += newsCount();
  json += ",\"german\":";
  json += s.german ? "true" : "false";
  json += ",\"alarm\":";
  json += s.alarm ? "true" : "false";
  json += ",\"alarmTime\":";
  json += s.alarmTime;
  json += ",\"alarmDays\":";
  json += s.alarmDays;
  json += ",\"alarmVolume\":";
  json += s.alarmVolume;
  json += ",\"alarmState\":";
  json += static_cast<int>(app::alarmState.load());
  json += ",\"version\":\"" FIRMWARE_VERSION "\",\"trial\":";
  json += onTrial ? "true" : "false";
  json += ",\"rolledBack\":";
  json += rolledBack ? "true" : "false";
  json += ",\"setup\":";
  json += state == State::Setup ? "true" : "false";
  json += ",\"ssid\":";
  appendJson(json, ssid);
  if (state == State::Online) {
    json += ",\"signal\":";
    json += WiFi.RSSI();
  }
  json += ",\"wifiError\":";
  json += static_cast<int>(lastError);
  json += ",\"heap\":";
  json += heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  json += '}';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// Other web sites cannot send this header without permission.
bool allowed() {
  if (server.header("X-Alphadisplay") == "1") return true;
  server.send(403, "text/plain", "forbidden");
  return false;
}

void handleSet() {
  if (!allowed()) return;
  Settings s = settingsGet();
  if (server.hasArg("brightness")) s.brightness = constrain(server.arg("brightness").toInt(), 5, 255);
  if (server.hasArg("visuals")) s.visuals = server.arg("visuals").toInt() & 0xFF;
  if (server.hasArg("change")) s.changeSeconds = constrain(server.arg("change").toInt(), 10, 3600);
  if (server.hasArg("title")) s.showTitle = server.arg("title") == "1";
  if (server.hasArg("clock")) s.showClock = server.arg("clock") == "1";
  if (server.hasArg("volume")) s.showVolume = server.arg("volume") == "1";
  if (server.hasArg("flap")) s.flap = server.arg("flap") == "1";
  if (server.hasArg("savers")) s.savers = server.arg("savers").toInt() & 0xFF;
  if (server.hasArg("night")) s.night = static_cast<Night>(constrain(server.arg("night").toInt(), 0, 2));
  if (server.hasArg("nightBrightness")) {
    s.nightBrightness = constrain(server.arg("nightBrightness").toInt(), 5, 255);
  }
  if (server.hasArg("nightFrom")) s.nightFrom = constrain(server.arg("nightFrom").toInt(), 0, 1439);
  if (server.hasArg("alarm")) s.alarm = server.arg("alarm") == "1";
  if (server.hasArg("alarmTime")) s.alarmTime = constrain(server.arg("alarmTime").toInt(), 0, 1439);
  if (server.hasArg("alarmDays")) s.alarmDays = server.arg("alarmDays").toInt() & 0x7F;
  if (server.hasArg("alarmVolume")) s.alarmVolume = constrain(server.arg("alarmVolume").toInt(), 1, 100);
  if (server.hasArg("nightTo")) s.nightTo = constrain(server.arg("nightTo").toInt(), 0, 1439);
  if (server.hasArg("ticker")) copyUtf8(s.ticker, server.arg("ticker").c_str(), sizeof(s.ticker));
  if (server.hasArg("led")) s.led = constrain(server.arg("led").toInt(), 0, 100);
  if (server.hasArg("weather")) s.showWeather = server.arg("weather") == "1";
  if (server.hasArg("news")) s.showNews = server.arg("news") == "1";
  if (server.hasArg("newsRow")) s.newsRowMs = constrain(server.arg("newsRow").toInt(), 400, 3000);
  if (server.hasArg("german")) s.german = server.arg("german") == "1";
  if (server.hasArg("place") && server.hasArg("lat") && server.hasArg("lon")) {
    copyUtf8(s.place, server.arg("place").c_str(), sizeof(s.place));
    s.latitude = constrain(server.arg("lat").toFloat(), -90.0f, 90.0f);
    s.longitude = constrain(server.arg("lon").toFloat(), -180.0f, 180.0f);
  }
  settingsSet(s);
  sendState();
}

void handleAction() {
  if (!allowed()) return;
  const String action = server.arg("do");
  if (action == "next") app::nextVisual = true;
  if (action == "saver") app::nextSaver = true;
  if (action == "weather") app::weatherRequest = true;
  if (action == "news") app::newsRequest = true;
  if (action == "ticker") app::tickerRequest = true;
  if (action == "alarmtest") app::alarmCommand = app::AlarmCommand::Test;
  if (action == "alarmstop") app::alarmCommand = app::AlarmCommand::Stop;
  if (action == "alarmsnooze") app::alarmCommand = app::AlarmCommand::Snooze;
  server.send(204);
  if (action == "play") app::media(app::Media::Play);
  if (action == "pause") app::media(app::Media::Pause);
  if (action == "nexttrack") app::media(app::Media::Next);
  if (action == "previoustrack") app::media(app::Media::Previous);
}

void handleMessage() {
  if (!allowed()) return;
  const String text = server.arg("text");
  if (text.isEmpty()) {
    server.send(400, "text/plain; charset=utf-8", tr("The text is missing", "Der Text fehlt"));
    return;
  }
  app::showMessage(text.c_str());
  server.send(204);
}

void sendNetworks() {
  String json;
  json.reserve(1200);
  json += "{\"scanning\":";
  json += scanning ? "true" : "false";
  json += ",\"networks\":[";
  for (int i = 0; i < networkCount; i++) {
    if (i) json += ',';
    json += "{\"ssid\":";
    appendJson(json, networks[i].ssid);
    json += ",\"rssi\":";
    json += networks[i].rssi;
    json += ",\"open\":";
    json += networks[i].open ? "true}" : "false}";
  }
  json += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleScan() {
  if (!allowed()) return;
  if (app::playing) {
    server.send(409, "text/plain; charset=utf-8", tr("Stop the music first", "Bitte erst die Musik stoppen"));
    return;
  }
  if (!scanning) scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
  sendNetworks();
}

void handleWifi() {
  if (!allowed()) return;
  const String newSsid = server.arg("ssid");
  const String newPass = server.arg("pass");
  const size_t passLen = newPass.length();
  if (newSsid.isEmpty() || newSsid.length() >= sizeof(ssid) ||
      (passLen != 0 && (passLen < 8 || passLen >= sizeof(pass)))) {
    server.send(400, "text/plain; charset=utf-8", tr("Invalid name or password", "Name oder Passwort ungültig"));
    return;
  }
  Preferences prefs;
  prefs.begin("alphawifi", false);
  prefs.putString("ssid", newSsid);
  prefs.putString("pass", newPass);
  prefs.end();
  strlcpy(ssid, newSsid.c_str(), sizeof(ssid));
  strlcpy(pass, newPass.c_str(), sizeof(pass));
  server.send(204);
  applyWifi = true;  // switch only after the response is out
  applyMs = millis();
}

}  // namespace

const char* setupKey() { return key; }

void begin() {
  Preferences prefs;
  prefs.begin("alphawifi", false);
  if (prefs.isKey("ssid")) prefs.getString("ssid", ssid, sizeof(ssid));
  if (prefs.isKey("pass")) prefs.getString("pass", pass, sizeof(pass));
  if (prefs.isKey("key")) prefs.getString("key", key, sizeof(key));
  if (strlen(key) != 8) {
    snprintf(key, sizeof(key), "%08lu", static_cast<unsigned long>(esp_random() % 100000000UL));
    prefs.putString("key", key);
  }
  prefs.end();

  WiFi.persistent(false);
  WiFi.setHostname(HOST_NAME);
  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t info) {
        const uint8_t reason = info.wifi_sta_disconnected.reason;
        if (reason != WIFI_REASON_ASSOC_LEAVE) dropReason = reason;  // not our own disconnect
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  static const char* headers[] = {"X-Alphadisplay"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", WEB_PAGE); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/cover", HTTP_GET, sendCover);
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/action", HTTP_POST, handleAction);
  server.on("/api/message", HTTP_POST, handleMessage);
  server.on("/api/update", HTTP_POST, finishUpdate, receiveUpdate);
  server.on("/api/networks", HTTP_GET, sendNetworks);
  server.on("/api/scan", HTTP_POST, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.onNotFound([] {
    server.sendHeader("Location", "/");
    server.send(302);
  });
  retryIn(0);
  beginTrial();
}

void loop() {
  const uint32_t now = millis();
  confirmUpdate();
  if (restartMs && now - restartMs > 1500) ESP.restart();
  if (state != State::Idle || wasOnline) server.handleClient();

  if (scanning) {
    const int found = WiFi.scanComplete();
    if (found != WIFI_SCAN_RUNNING) {
      scanning = false;
      if (found >= 0) storeScan(found);
      if (state == State::Setup) WiFi.mode(WIFI_AP);
    }
  }
  if (join > Join::Trying && static_cast<int32_t>(now - joinEndMs) >= 0) join = Join::None;

  if (applyWifi && !scanning && now - applyMs > 1000) {
    applyWifi = false;
    wasOnline = false;
    fails = 0;
    newData = true;
    join = Join::Trying;
    WiFi.softAPdisconnect(true);
    WiFi.disconnect();
    retryIn(500);
    return;
  }

  switch (state) {
    case State::Idle:
      if (!ssid[0]) {
        startSetup();
      } else if (!app::playing && static_cast<int32_t>(now - nextTryMs) >= 0) {
        startConnect();
      }
      break;

    case State::Connecting:
      if (WiFi.status() == WL_CONNECTED) {
        online();
      } else if (app::playing) {
        WiFi.disconnect();
        retryIn(RETRY_MS);
      } else if (now - stateMs > CONNECT_TIMEOUT_MS) {
        connectFailed();
      }
      break;

    case State::Online:
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi: connection lost");
        retryIn(RETRY_MS);
      }
      break;

    case State::Setup:
      // Retry the known network now and then unless someone is using the setup
      if (ssid[0] && !scanning && !app::playing && now - stateMs > SETUP_RETRY_MS) {
        if (WiFi.softAPgetStationNum() > 0) {
          stateMs = now;
        } else {
          WiFi.softAPdisconnect(true);
          fails = MAX_FAILS - 1;
          retryIn(0);
        }
      }
      break;
  }
}

}  // namespace net
