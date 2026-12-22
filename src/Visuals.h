#pragma once
// Visuals that react to beats and levels, no hardware.
#include <stdint.h>

#include "Canvas.h"
#include "Random.h"

// Reports sudden rises of the bass.
class BeatDetector {
 public:
  // power: linear bass power of the latest audio block
  bool update(float power, uint32_t dtMs);
  void reset() { *this = BeatDetector(); }

 private:
  float average_ = 0.0f;
  float last_ = 0.0f;
  uint32_t sinceMs_ = 1000;
};

// Every beat sends a ring outwards.
class BassRings {
 public:
  void beat();
  void animate(uint32_t dtMs, float bass);  // bass: 0..1
  void draw(Canvas& canvas) const;

 private:
  static constexpr int COUNT = 5;
  float radius_[COUNT] = {100, 100, 100, 100, 100};  // far outside: unused
  float core_ = 0.0f;
  int next_ = 0;
};

// Two level meters with peak hold and dB scale.
class VuMeter {
 public:
  void animate(uint32_t dtMs, float left, float right);  // mean square, 1 = full scale
  void draw(Canvas& canvas) const;

 private:
  float level_[2] = {};  // half digits
  float peak_[2] = {};
  uint32_t hold_[2] = {};
};

// The spectrum of the last moments runs down the display.
class Waterfall {
 public:
  void animate(uint32_t dtMs, const int (&heights)[COLS]);  // 0..BAR_STEPS
  void draw(Canvas& canvas) const;

 private:
  uint8_t history_[ROWS][COLS] = {};
  uint32_t stepMs_ = 0;
};

// Beats launch rockets.
class Fireworks {
 public:
  void launch(uint32_t entropy);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;
  uint32_t idleMs() const { return idleMs_; }  // since the last launch

 private:
  static constexpr int COUNT = 6;
  struct Rocket {
    float x, top, turn;
    uint32_t ms;
    bool active;
  };
  Random random_;
  Rocket rockets_[COUNT] = {};
  uint32_t idleMs_ = 0;
};
