#pragma once
// Uebergaenge und Wellenform, ohne Hardware.
#include <stdint.h>

#include "Canvas.h"

// Zeigt belegte Zellen als wechselnde Zufallszeichen, die nach und nach zum
// echten Inhalt werden. Nach durationMs bleibt das Bild unveraendert.
void decrypt(Canvas& canvas, uint32_t elapsedMs, uint32_t durationMs, uint32_t seed = 0);

class Waveform {
 public:
  void analyze(const int16_t* samples, int count);
  void silence();
  void draw(Canvas& canvas) const;

 private:
  float gain_ = 0.0f;  // Spitzenwert, der den Vollausschlag ergibt
  int8_t low_[COLS] = {};
  int8_t high_[COLS] = {};
};
