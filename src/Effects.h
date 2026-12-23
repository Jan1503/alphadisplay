#pragma once
// Transitions, boot animation and waveform, no hardware.
#include <stdint.h>

#include "Canvas.h"

// Shows occupied cells as changing random glyphs that gradually turn into the
// real content. After durationMs the frame is left unchanged.
void decrypt(Canvas& canvas, uint32_t elapsedMs, uint32_t durationMs, uint32_t seed = 0);

// Split-flap board: every occupied cell flips through the alphabet until it
// reaches its character. After FLAP_MS the frame is left unchanged.
constexpr uint32_t FLAP_MS = 1800;
void splitFlap(Canvas& canvas, uint32_t elapsedMs);

// Volume overlay with a bar, percent: 0..100
void drawVolume(Canvas& canvas, int percent);

// Times and bar in the two lowest rows; durationMs 0 = unknown
void drawProgress(Canvas& canvas, uint32_t positionMs, uint32_t durationMs);

void drawUpdate(Canvas& canvas, int percent);

// Boot animation: a comet spirals inwards, bursts into a wave and reveals the
// lettering from the middle. Few segments are lit at any time, which is easy on
// weak power supplies.
constexpr uint32_t BOOT_MS = 5200;
void drawBoot(Canvas& canvas, uint32_t elapsedMs);

class Waveform {
 public:
  void analyze(const int16_t* samples, int count);
  void silence();
  void draw(Canvas& canvas) const;

 private:
  float gain_ = 0.0f;  // peak value that gives full scale
  int8_t low_[COLS] = {};
  int8_t high_[COLS] = {};
};
