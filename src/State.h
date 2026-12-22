#pragma once
// Shared between Bluetooth, UI task (display) and network (loop task).
#include <atomic>
#include <stddef.h>
#include <stdint.h>

constexpr size_t TICKER_TEXT = 128;
constexpr int VISUAL_COUNT = 4;  // same order as enum Visual in main.cpp

struct Settings {
  uint8_t brightness;
  uint8_t visuals;  // bit mask of the visuals in the rotation
  uint16_t changeSeconds;
  bool showTitle;
  bool showClock;
  char ticker[TICKER_TEXT];  // UTF-8
};

// Loads the stored values (or defaults). Call before any task starts.
void settingsBegin();
Settings settingsGet();
// Takes effect at once but is written to flash a little later.
void settingsSet(const Settings& settings);
uint32_t settingsVersion();
void settingsLoop();

namespace app {

extern std::atomic<bool> connected;  // Bluetooth connected
extern std::atomic<bool> playing;
extern std::atomic<bool> nextVisual;     // request: next visual
extern std::atomic<bool> tickerRequest;  // request: show the ticker now

constexpr size_t TRACK_TEXT = 128;
// Title and artist as shown on the display
void getTrack(char (&title)[TRACK_TEXT], char (&artist)[TRACK_TEXT]);

}  // namespace app
