#include <Arduino.h>
#include <Preferences.h>

#include "Canvas.h"
#include "Language.h"
#include "State.h"
#include "config.h"

namespace {

constexpr uint32_t SAVE_DELAY_MS = 2000;  // saves flash wear while sliders move
constexpr uint8_t ALL_VISUALS = (1u << VISUAL_COUNT) - 1;
constexpr uint8_t ALL_SAVERS = (1u << SAVER_COUNT) - 1;
constexpr uint16_t DAY_MINUTES = 24 * 60;

Settings current;
Settings saved;
std::atomic<uint32_t> version{1};
uint32_t changedMs = 0;
bool dirty = false;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

void clampValues(Settings& s) {
  if (s.brightness < 5) s.brightness = 5;
  s.visuals &= ALL_VISUALS;
  if (!s.visuals) s.visuals = 1;
  s.savers &= ALL_SAVERS;
  if (s.nightBrightness < 5) s.nightBrightness = 5;
  if (s.night > Night::Dark) s.night = Night::Off;
  s.alarmTime %= DAY_MINUTES;
  s.alarmDays &= 0x7F;
  if (s.led > 100) s.led = 100;
  s.alarmVolume = constrain(s.alarmVolume, 1, 100);
  s.nightFrom %= DAY_MINUTES;
  s.nightTo %= DAY_MINUTES;
  s.newsRowMs = constrain(s.newsRowMs, 400, 3000);
  s.changeSeconds = constrain(s.changeSeconds, 10, 3600);
}

}  // namespace

void settingsBegin() {
  Preferences prefs;
  prefs.begin("alpha", false);
  current.brightness = prefs.getUChar("bright", DISP_BRIGHTNESS);
  // The key "visuals" is from the time with four visuals: new ones start enabled
  current.visuals = prefs.getUChar("visuals8", prefs.getUChar("visuals", 0x0F) | 0xF0);
  current.savers = prefs.getUChar("savers", ALL_SAVERS);
  current.showVolume = prefs.getBool("volume", true);
  current.flap = prefs.getBool("flap", true);
  current.night = static_cast<Night>(prefs.getUChar("night", 0));
  current.nightBrightness = prefs.getUChar("nbright", NIGHT_BRIGHTNESS);
  current.nightFrom = prefs.getUShort("nfrom", 22 * 60);
  current.nightTo = prefs.getUShort("nto", 7 * 60);
  current.changeSeconds = prefs.getUShort("change", VISUAL_CHANGE_S);
  current.showTitle = prefs.getBool("title", true);
  current.showClock = prefs.getBool("clock", true);
  current.alarm = prefs.getBool("alarm", false);
  current.alarmTime = prefs.getUShort("atime", 7 * 60);
  current.alarmDays = prefs.getUChar("adays", 0x1F);
  current.alarmVolume = prefs.getUChar("avol", 40);
  current.ticker[0] = 0;
  if (prefs.isKey("ticker")) prefs.getString("ticker", current.ticker, sizeof(current.ticker));
  current.led = prefs.getUChar("led", LED_BRIGHTNESS);
  current.showWeather = prefs.getBool("weather", true);
  current.place[0] = 0;
  if (prefs.isKey("place")) prefs.getString("place", current.place, sizeof(current.place));
  current.latitude = prefs.getFloat("lat", 0.0f);
  current.longitude = prefs.getFloat("lon", 0.0f);
  current.showNews = prefs.getBool("news", false);
  current.newsRowMs = prefs.getUShort("newsrow", NEWS_ROW_MS);
  current.german = prefs.getBool("german", false);
  prefs.end();
  clampValues(current);
  german = current.german;
  saved = current;
}

Settings settingsGet() {
  portENTER_CRITICAL(&lock);
  const Settings copy = current;
  portEXIT_CRITICAL(&lock);
  return copy;
}

void settingsSet(const Settings& settings) {
  Settings next = settings;
  clampValues(next);
  portENTER_CRITICAL(&lock);
  current = next;
  portEXIT_CRITICAL(&lock);
  german = next.german;
  version++;
  changedMs = millis();
  dirty = true;
}

uint32_t settingsVersion() { return version; }

void settingsLoop() {
  if (!dirty || millis() - changedMs < SAVE_DELAY_MS) return;
  dirty = false;
  Preferences prefs;
  if (!prefs.begin("alpha", false)) return;
  if (current.brightness != saved.brightness) prefs.putUChar("bright", current.brightness);
  if (current.visuals != saved.visuals) prefs.putUChar("visuals8", current.visuals);
  if (current.savers != saved.savers) prefs.putUChar("savers", current.savers);
  if (current.showVolume != saved.showVolume) prefs.putBool("volume", current.showVolume);
  if (current.flap != saved.flap) prefs.putBool("flap", current.flap);
  if (current.night != saved.night) prefs.putUChar("night", static_cast<uint8_t>(current.night));
  if (current.nightBrightness != saved.nightBrightness) prefs.putUChar("nbright", current.nightBrightness);
  if (current.nightFrom != saved.nightFrom) prefs.putUShort("nfrom", current.nightFrom);
  if (current.nightTo != saved.nightTo) prefs.putUShort("nto", current.nightTo);
  if (current.changeSeconds != saved.changeSeconds) prefs.putUShort("change", current.changeSeconds);
  if (current.showTitle != saved.showTitle) prefs.putBool("title", current.showTitle);
  if (current.showClock != saved.showClock) prefs.putBool("clock", current.showClock);
  if (current.alarm != saved.alarm) prefs.putBool("alarm", current.alarm);
  if (current.alarmTime != saved.alarmTime) prefs.putUShort("atime", current.alarmTime);
  if (current.alarmDays != saved.alarmDays) prefs.putUChar("adays", current.alarmDays);
  if (current.alarmVolume != saved.alarmVolume) prefs.putUChar("avol", current.alarmVolume);
  if (strcmp(current.ticker, saved.ticker) != 0) prefs.putString("ticker", current.ticker);
  if (current.led != saved.led) prefs.putUChar("led", current.led);
  if (current.showWeather != saved.showWeather) prefs.putBool("weather", current.showWeather);
  if (strcmp(current.place, saved.place) != 0) prefs.putString("place", current.place);
  if (current.latitude != saved.latitude) prefs.putFloat("lat", current.latitude);
  if (current.longitude != saved.longitude) prefs.putFloat("lon", current.longitude);
  if (current.showNews != saved.showNews) prefs.putBool("news", current.showNews);
  if (current.newsRowMs != saved.newsRowMs) prefs.putUShort("newsrow", current.newsRowMs);
  if (current.german != saved.german) prefs.putBool("german", current.german);
  prefs.end();
  saved = current;
}
