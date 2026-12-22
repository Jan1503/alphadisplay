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
std::atomic<uint32_t> ip{0};

namespace {

// While music plays, Bluetooth occupies the radio so much that joining a network
// fails. So we only connect during pauses; an existing connection survives music.
enum class State { Idle, Connecting, Online, Setup };

constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t RETRY_MS = 5000;
constexpr uint32_t RETRY_LATER_MS = 30000;
constexpr uint32_t SETUP_RETRY_MS = 120000;
constexpr int MAX_FAILS = 4;

WebServer server(80);
State state = State::Idle;
uint32_t stateMs = 0;
uint32_t nextTryMs = 0;
int fails = 0;
bool wasOnline = false;
bool applyWifi = false;
uint32_t applyMs = 0;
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

void startSetup() {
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
  WiFi.begin(ssid, pass[0] ? pass : nullptr);
  startServer();
  enter(State::Connecting);
}

void online() {
  fails = 0;
  ip = static_cast<uint32_t>(WiFi.localIP());
  Serial.printf("WiFi: connected, http://%s\n", WiFi.localIP().toString().c_str());
  if (!wasOnline) {
    wasOnline = true;
    if (MDNS.begin(HOST_NAME)) MDNS.addService("http", "tcp", 80);
    configTzTime(TIME_ZONE, "pool.ntp.org", "time.cloudflare.com");
  }
  enter(State::Online);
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
  json.reserve(900);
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
  if (server.hasArg("ticker")) copyUtf8(s.ticker, server.arg("ticker").c_str(), sizeof(s.ticker));
  settingsSet(s);
  sendState();
}

void handleAction() {
  if (!allowed()) return;
  const String action = server.arg("do");
  if (action == "next") app::nextVisual = true;
  if (action == "ticker") app::tickerRequest = true;
  server.send(204);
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

  static const char* headers[] = {"X-Alphadisplay"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", WEB_PAGE); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/action", HTTP_POST, handleAction);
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

  if (applyWifi && now - applyMs > 1000) {
    applyWifi = false;
    wasOnline = false;
    fails = 0;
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
        WiFi.disconnect();
        Serial.println("WiFi: could not connect");
        if (++fails >= MAX_FAILS && !wasOnline) {
          startSetup();
        } else {
          retryIn(wasOnline ? RETRY_LATER_MS : RETRY_MS);
        }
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
      if (ssid[0] && !app::playing && now - stateMs > SETUP_RETRY_MS) {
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
