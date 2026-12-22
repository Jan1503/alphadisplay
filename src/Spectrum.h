#pragma once
// 16-Band-Spektrum mit dB-Skala, weichem Abfall und Spitzenanzeige.
#include <arduinoFFT.h>
#include <stdint.h>

#include "Canvas.h"
#include "config.h"

constexpr int FFT_SIZE = 1024;

enum class SpectrumStyle {
  Bars,    // Balken von unten mit Spitzenanzeige
  Mirror,  // von der Mitte nach oben und unten
  Dots,    // nur Balkenkopf und Spitze
};

class Spectrum {
 public:
  // samples: FFT_SIZE Mono-Werte. Aktualisiert nur die Zielhoehen.
  void analyze(const int16_t* samples);
  // Setzt die Zielhoehen auf null, die Balken fallen dann weich ab.
  void silence();
  // Fuehrt Balken und Spitzen um dtMs nach.
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas, SpectrumStyle style = SpectrumStyle::Bars) const;
  void reset();

  float bandDb(int band) const { return db_[band]; }
  int height(int band) const;

 private:
  float re_[FFT_SIZE];
  float im_[FFT_SIZE];
  // true: Fenster wird einmal berechnet und wiederverwendet
  ArduinoFFT<float> fft_{re_, im_, FFT_SIZE, 44100.0f, true};
  float refDb_ = SPEC_AGC_START_DB;  // Pegel fuer Vollausschlag
  float db_[COLS] = {};
  float target_[COLS] = {};
  float bar_[COLS] = {};
  float peak_[COLS] = {};
  uint32_t hold_[COLS] = {};
};
