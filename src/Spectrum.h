#pragma once
// 16-band spectrum with dB scale, smooth decay and peak markers.
#include <arduinoFFT.h>
#include <stdint.h>

#include "Canvas.h"
#include "config.h"

constexpr int FFT_SIZE = 1024;

enum class SpectrumStyle {
  Bars,    // bars from the bottom with peak markers
  Mirror,  // from the middle up and down
  Dots,    // only bar tip and peak
};

class Spectrum {
 public:
  // samples: FFT_SIZE mono values. Only updates the target heights.
  void analyze(const int16_t* samples);
  // Sets the target heights to zero, the bars then fall smoothly.
  void silence();
  // Moves bars and peaks on by dtMs.
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas, SpectrumStyle style = SpectrumStyle::Bars) const;
  void reset();

  float bandDb(int band) const { return db_[band]; }
  int height(int band) const;
  int loudest() const;  // height of the highest bar

 private:
  float re_[FFT_SIZE];
  float im_[FFT_SIZE];
  // true: the window is computed once and reused
  ArduinoFFT<float> fft_{re_, im_, FFT_SIZE, 44100.0f, true};
  float refDb_ = SPEC_AGC_START_DB;  // level that gives full scale
  float db_[COLS] = {};
  float target_[COLS] = {};
  float bar_[COLS] = {};
  float peak_[COLS] = {};
  uint32_t hold_[COLS] = {};
};
