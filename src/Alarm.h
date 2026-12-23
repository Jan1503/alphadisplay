#pragma once
// Alarm clock logic and sound, no hardware.
#include <stdint.h>

class AlarmTimer {
 public:
  // True once when the alarm time is reached. day: 0 = Monday, days: bit mask
  bool due(int day, int minute, bool enabled, int alarmMinute, uint8_t days) {
    if (!enabled || minute != alarmMinute || !(days >> day & 1)) {
      fired_ = false;
      return false;
    }
    const bool first = !fired_;
    fired_ = true;
    return first;
  }

 private:
  bool fired_ = false;
};

// Renders a chime that gets louder within the first 20 seconds.
// out: stereo frames, start: frames since the alarm began, volume: 0..1
void renderChime(int16_t* out, int frames, uint32_t start, uint32_t sampleRate, float volume);
