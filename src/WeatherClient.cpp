#include "WeatherClient.h"

#include <Arduino.h>

#include "HttpGet.h"
#include "Net.h"
#include "State.h"

namespace {

constexpr char HOST[] = "api.open-meteo.com";
constexpr uint32_t PERIOD_MS = 15 * 60000;
constexpr uint32_t RETRY_MS = 60000;
constexpr uint32_t MAX_AGE_MS = 3 * 3600000;
constexpr size_t ANSWER_BYTES = 6000;  // it is about 2000 bytes long

portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Weather weather;
bool valid = false;
uint32_t loadedMs = 0;

// Only used by the loop task
HttpGet request;
uint32_t nextMs = 0;
float latitude = 0.0f, longitude = 0.0f;

void start() {
  char path[448];
  weatherPath(path, sizeof(path), latitude, longitude);
  if (!request.start(HOST, path, ANSWER_BYTES)) Serial.println("Weather: no connection");
}

void finish() {
  Weather next;
  if (request.status() == 200 && parseWeather(request.answer(), next)) {
    portENTER_CRITICAL(&lock);
    weather = next;
    valid = true;
    loadedMs = millis();
    portEXIT_CRITICAL(&lock);
    nextMs = millis() + PERIOD_MS;
    Serial.printf("Weather: %.1f degrees, %s\n", static_cast<double>(next.temperature), describeWeather(next.code));
  } else {
    Serial.printf("Weather: bad answer, status %d, %u bytes\n", request.status(),
                  static_cast<unsigned>(request.size()));
  }
  request.end();
}

}  // namespace

void weatherLoop() {
  if (request.running()) {
    if (request.poll()) finish();
    return;
  }

  const uint32_t now = millis();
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
  if (static_cast<int32_t>(now - nextMs) < 0 || HttpGet::busy()) return;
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
