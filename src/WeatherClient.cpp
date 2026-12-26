#include "WeatherClient.h"

#include <Arduino.h>
#include <WiFi.h>

#include "Net.h"
#include "State.h"

namespace {

constexpr char HOST[] = "api.open-meteo.com";
constexpr uint32_t PERIOD_MS = 15 * 60000;
constexpr uint32_t RETRY_MS = 60000;
constexpr uint32_t MAX_AGE_MS = 3 * 3600000;
constexpr uint32_t CONNECT_MS = 3000;
constexpr uint32_t ANSWER_MS = 10000;
constexpr size_t ANSWER_BYTES = 6000;  // it is about 2000 bytes long

portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Weather weather;
bool valid = false;
uint32_t loadedMs = 0;

// Only used by the loop task
NetworkClient client;
char* answer = nullptr;  // only while loading
size_t received = 0;
uint32_t startMs = 0;
uint32_t nextMs = 0;
float latitude = 0.0f, longitude = 0.0f;

void start() {
  char path[448];
  weatherPath(path, sizeof(path), latitude, longitude);
  if (!client.connect(HOST, 80, CONNECT_MS)) {
    Serial.println("Weather: no connection");
    return;
  }
  answer = static_cast<char*>(heap_caps_malloc(ANSWER_BYTES + 1, MALLOC_CAP_SPIRAM));
  if (!answer) {
    client.stop();
    return;
  }
  // HTTP/1.0, so the answer is not split into chunks
  client.printf("GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path, HOST);
  received = 0;
  startMs = millis();
}

void finish() {
  client.stop();
  answer[received] = 0;
  const char* status = strchr(answer, ' ');
  Weather next;
  if (status && atoi(status) == 200 && parseWeather(answer, next)) {
    portENTER_CRITICAL(&lock);
    weather = next;
    valid = true;
    loadedMs = millis();
    portEXIT_CRITICAL(&lock);
    nextMs = millis() + PERIOD_MS;
    Serial.printf("Weather: %.1f degrees, %s\n", static_cast<double>(next.temperature), describeWeather(next.code));
  } else {
    Serial.printf("Weather: bad answer, status %d, %u bytes\n", status ? atoi(status) : 0,
                  static_cast<unsigned>(received));
  }
  free(answer);
  answer = nullptr;
}

}  // namespace

void weatherLoop() {
  const uint32_t now = millis();
  if (answer) {
    while (received < ANSWER_BYTES && client.available() > 0) {
      const int n = client.read(reinterpret_cast<uint8_t*>(answer) + received, ANSWER_BYTES - received);
      if (n <= 0) break;
      received += n;
    }
    if (received == ANSWER_BYTES || !client.connected() || now - startMs > ANSWER_MS) finish();
    return;
  }

  static uint32_t seen = 0;
  if (seen != settingsVersion()) {
    seen = settingsVersion();
    const Settings s = settingsGet();
    if (s.latitude != latitude || s.longitude != longitude) {
      latitude = s.latitude;
      longitude = s.longitude;
      portENTER_CRITICAL(&lock);
      valid = false;
      portEXIT_CRITICAL(&lock);
      nextMs = now;
    }
  }
  if (net::mode != NetMode::Online || app::playing || net::updatePercent >= 0) return;
  if (static_cast<int32_t>(now - nextMs) < 0) return;
  const Settings s = settingsGet();
  if (!s.showWeather || !s.place[0]) return;
  nextMs = now + RETRY_MS;
  start();
}

bool weatherGet(Weather& out) {
  const uint32_t now = millis();
  portENTER_CRITICAL(&lock);
  const bool ok = valid && now - loadedMs < MAX_AGE_MS;
  if (ok) out = weather;
  portEXIT_CRITICAL(&lock);
  return ok;
}
