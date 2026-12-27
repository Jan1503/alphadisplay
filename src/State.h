#pragma once
// Shared between Bluetooth, UI task (display) and network (loop task).
#include <atomic>
#include <stddef.h>
#include <stdint.h>

constexpr size_t TICKER_TEXT = 128;
constexpr size_t PLACE_TEXT = 48;
constexpr int VISUAL_COUNT = 8;  // same order as enum Visual in main.cpp
constexpr int SAVER_COUNT = 7;   // same order as enum Saver in main.cpp

enum class Night : uint8_t { Off, Dim, Dark };  // Dark: only without music


struct Settings {
  uint8_t brightness;
  uint8_t visuals;  // bit mask of the visuals in the rotation
  uint16_t changeSeconds;
  bool showTitle;
  bool showClock;
  bool showVolume;
  bool flap;       // split-flap transition for titles
  uint8_t savers;  // bit mask of the screensavers
  Night night;
  uint8_t nightBrightness;
  uint16_t nightFrom, nightTo;  // minutes since midnight
  bool alarm;
  uint16_t alarmTime;   // minutes since midnight
  uint8_t alarmDays;    // bit mask, bit 0 = Monday
  uint8_t alarmVolume;  // percent
  char ticker[TICKER_TEXT];  // UTF-8
  uint8_t led;               // LED on the board, percent
  bool showWeather;
  char place[PLACE_TEXT];  // UTF-8, empty = no weather
  float latitude, longitude;
  bool showNews;
  uint16_t newsRowMs;  // scroll speed, time per row
  bool german;  // texts on the display and the web page
};

// Is a time of day inside a period that may span midnight?
constexpr bool inPeriod(int minute, int from, int to) {
  return from <= to ? minute >= from && minute < to : minute >= from || minute < to;
}

// Loads the stored values (or defaults). Call before any task starts.
void settingsBegin();
Settings settingsGet();
// Takes effect at once but is written to flash a little later.
void settingsSet(const Settings& settings);
uint32_t settingsVersion();
void settingsLoop();

namespace app {

enum class Media : uint8_t { Play, Pause, Next, Previous };
enum class AlarmCommand : uint8_t { None, Test, Stop, Snooze };
enum class AlarmState : uint8_t { Off, Ringing, Snoozing };

extern std::atomic<bool> connected;  // Bluetooth connected
extern std::atomic<bool> playing;
extern std::atomic<bool> nextVisual;     // request: next visual
extern std::atomic<bool> nextSaver;      // request: start the next screensaver
extern std::atomic<bool> weatherRequest;  // request: show the weather now
extern std::atomic<bool> newsRequest;     // request: show the news now
extern std::atomic<bool> tickerRequest;  // request: show the ticker now

extern std::atomic<AlarmCommand> alarmCommand;
extern std::atomic<AlarmState> alarmState;

// Sends a key press to the phone. Call from the loop task only.
void media(Media key);
// Gives the shared antenna to WiFi; phones cannot connect meanwhile.
void preferWifi(bool wifi);
// Like playing, but false as soon as the phone reports a pause. It keeps the
// audio stream open for some seconds after that.
bool trackRunning();
// Position and length of the track; false if unknown
bool getProgress(uint32_t& positionMs, uint32_t& durationMs);
// Runs a UTF-8 text across the display once.
void showMessage(const char* text);

// Cover of the track, 0 = none; changes with every cover
uint32_t coverId();
// JPEG, returns its size or 0
size_t copyCover(uint8_t* out, size_t size);
constexpr size_t COVER_BYTES = 128 * 1024;

constexpr size_t TRACK_TEXT = 128;
// Title and artist as shown on the display
void getTrack(char (&title)[TRACK_TEXT], char (&artist)[TRACK_TEXT]);

}  // namespace app
