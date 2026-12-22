#include "Effects.h"

#include <math.h>
#include <string.h>

#include "Font.h"

namespace {

constexpr uint32_t GLYPH_MS = 60;  // so lange bleibt ein Zufallszeichen stehen
constexpr int CENTER = BAR_STEPS / 2;
constexpr int SAMPLES_PER_COL = 32;
constexpr float MIN_GAIN = 300.0f;  // darunter wird nicht weiter verstaerkt

uint32_t mix(uint32_t x) {
  x ^= x >> 16;
  x *= 0x45d9f3b;
  x ^= x >> 16;
  x *= 0x45d9f3b;
  return x ^ (x >> 16);
}

}  // namespace

void decrypt(Canvas& canvas, uint32_t elapsedMs, uint32_t durationMs, uint32_t seed) {
  static const char GLYPHS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*+/<>";
  if (elapsedMs >= durationMs) return;
  for (int i = 0; i < ROWS * COLS; i++) {
    if (!canvas.cell[i]) continue;
    const uint32_t id = mix(seed * 131 + i + 1);
    if (elapsedMs >= id % durationMs) continue;
    const uint32_t pick = mix(id + elapsedMs / GLYPH_MS);
    canvas.cell[i] = FONT[static_cast<uint8_t>(GLYPHS[pick % (sizeof(GLYPHS) - 1)])];
  }
}

void Waveform::analyze(const int16_t* samples, int count) {
  constexpr int WINDOW = COLS * SAMPLES_PER_COL;
  if (count < WINDOW) return;

  // Am steigenden Nulldurchgang beginnen, sonst zappelt das Bild
  int start = 0;
  for (int i = 1; i <= count - WINDOW; i++) {
    if (samples[i - 1] < 0 && samples[i] >= 0) {
      start = i;
      break;
    }
  }
  samples += start;

  float peak = 0.0f;
  for (int i = 0; i < WINDOW; i++) peak = fmaxf(peak, fabsf(static_cast<float>(samples[i])));
  gain_ = fmaxf(fmaxf(peak, gain_ * 0.99f), MIN_GAIN);

  for (int c = 0; c < COLS; c++) {
    int lo = samples[c * SAMPLES_PER_COL];
    int hi = lo;
    for (int i = 1; i < SAMPLES_PER_COL; i++) {
      const int v = samples[c * SAMPLES_PER_COL + i];
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
    low_[c] = lrintf(lo / gain_ * CENTER);
    high_[c] = lrintf(hi / gain_ * CENTER);
  }
}

void Waveform::silence() {
  memset(low_, 0, sizeof(low_));
  memset(high_, 0, sizeof(high_));
}

void Waveform::draw(Canvas& canvas) const {
  for (int c = 0; c < COLS; c++) {
    for (int s = low_[c]; s <= high_[c]; s++) canvas.setStep(c, CENTER + s);
  }
}
