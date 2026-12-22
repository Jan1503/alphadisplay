#include "Net.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "Canvas.h"
#include "State.h"
#include "WebPage.h"
#include "config.h"

namespace net {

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
  Serial.printf("WiFi: connected, http://%s\n", WiFi.localIP().toString().c_str());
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

void sendState() {
  const Settings s = settingsGet();
  char title[app::TRACK_TEXT], artist[app::TRACK_TEXT];
  app::getTrack(title, artist);
  String json;
  json.reserve(1100);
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
  json += app::playing ? "true" : "false";
  json += ",\"bt\":";
  json += app::connected ? "true" : "false";
  json += ",\"track\":";
  appendJson(json, title);
  json += ",\"artist\":";
  appendJson(json, artist);
  json += ",\"setup\":";
  json += state == State::Setup ? "true" : "false";
  json += ",\"ssid\":";
  appendJson(json, ssid);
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
  if (server.hasArg("nightTo")) s.nightTo = constrain(server.arg("nightTo").toInt(), 0, 1439);
  if (server.hasArg("ticker")) copyUtf8(s.ticker, server.arg("ticker").c_str(), sizeof(s.ticker));
  settingsSet(s);
  sendState();
}

void handleAction() {
  if (!allowed()) return;
  const String action = server.arg("do");
  if (action == "next") app::nextVisual = true;
  if (action == "saver") app::nextSaver = true;
  if (action == "ticker") app::tickerRequest = true;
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
    server.send(409, "text/plain", "Stop the music first");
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
    server.send(400, "text/plain", "Invalid name or password");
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
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/action", HTTP_POST, handleAction);
  server.on("/api/networks", HTTP_GET, sendNetworks);
  server.on("/api/scan", HTTP_POST, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.onNotFound([] {
    server.sendHeader("Location", "/");
    server.send(302);
  });
  retryIn(0);
}

void loop() {
  const uint32_t now = millis();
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
