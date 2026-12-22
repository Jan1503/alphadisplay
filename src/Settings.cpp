#include <Arduino.h>
#include <Preferences.h>

#include "Canvas.h"
#include "State.h"
#include "config.h"

namespace {

constexpr uint32_t SAVE_DELAY_MS = 2000;  // saves flash wear while sliders move
constexpr uint8_t ALL_VISUALS = (1u << VISUAL_COUNT) - 1;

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
  s.changeSeconds = constrain(s.changeSeconds, 10, 3600);
}

}  // namespace

void settingsBegin() {
  Preferences prefs;
  prefs.begin("alpha", false);
  current.brightness = prefs.getUChar("bright", DISP_BRIGHTNESS);
  current.visuals = prefs.getUChar("visuals", ALL_VISUALS);
  current.changeSeconds = prefs.getUShort("change", VISUAL_CHANGE_S);
  current.showTitle = prefs.getBool("title", true);
  current.showClock = prefs.getBool("clock", true);
  current.ticker[0] = 0;
  if (prefs.isKey("ticker")) prefs.getString("ticker", current.ticker, sizeof(current.ticker));
  prefs.end();
  clampValues(current);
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
  if (current.visuals != saved.visuals) prefs.putUChar("visuals", current.visuals);
  if (current.changeSeconds != saved.changeSeconds) prefs.putUShort("change", current.changeSeconds);
  if (current.showTitle != saved.showTitle) prefs.putBool("title", current.showTitle);
  if (current.showClock != saved.showClock) prefs.putBool("clock", current.showClock);
  if (strcmp(current.ticker, saved.ticker) != 0) prefs.putString("ticker", current.ticker);
  prefs.end();
  saved = current;
}
