#pragma once
// Playback position between the rare reports of the phone, no hardware.
#include <stdint.h>

class Progress {
 public:
  uint32_t durationMs = 0;  // 0 = unknown

  bool known() const { return known_; }
  bool running() const { return running_; }
  uint32_t at(uint32_t now) const {
    const uint32_t ms = position_ + (running_ ? now - since_ : 0);
    return durationMs && ms > durationMs ? durationMs : ms;
  }
  void report(uint32_t positionMs, uint32_t now) {
    if (positionMs == UINT32_MAX) return;  // "no track selected"
    position_ = positionMs;
    since_ = reported_ = now;
    known_ = true;
  }
  void run(bool running, uint32_t now) {
    position_ = at(now);
    since_ = now;
    running_ = running;
  }
  // A new track starts at zero, unless its position was reported just before.
  void newTrack(uint32_t now) {
    durationMs = 0;
    if (known_ && now - reported_ < 1500) return;
    position_ = 0;
    since_ = now;
    known_ = true;
  }

 private:
  bool known_ = false;
  bool running_ = false;
  uint32_t position_ = 0;
  uint32_t since_ = 0;     // time of position_
  uint32_t reported_ = 0;  // time of the last report
};
