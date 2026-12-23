#include "Alarm.h"

#include <math.h>

namespace {

constexpr int BLOCK = 32;  // the envelope is exact every BLOCK frames, linear in between

// Sine from a table: sinf() for every sample would use up most of a core.
// phase: a full circle is 2^32
float sine(uint32_t phase) {
  static float table[257];
  static const bool ready = [] {
    for (int i = 0; i <= 256; i++) table[i] = sinf(i * (6.2831853f / 256));
    return true;
  }();
  (void)ready;
  const uint32_t index = phase >> 24;
  const float part = (phase & 0xFFFFFF) * (1.0f / 16777216.0f);
  return table[index] + (table[index + 1] - table[index]) * part;
}

}  // namespace

void renderChime(int16_t* out, int frames, uint32_t start, uint32_t sampleRate, float volume) {
  static constexpr float NOTES[] = {659.26f, 830.61f, 987.77f, 1318.51f};
  constexpr uint32_t COUNT = sizeof(NOTES) / sizeof(NOTES[0]);
  constexpr float FULL = 20000.0f;
  const uint32_t noteFrames = sampleRate / 5 / BLOCK * BLOCK;
  const uint32_t cycle = sampleRate * 2 / BLOCK * BLOCK;  // notes, then a rest
  const float perFrame = 1.0f / sampleRate;

  uint32_t block = UINT32_MAX;
  uint32_t note = 0, step = 0;
  float level = 0.0f, slope = 0.0f;
  for (int i = 0; i < frames; i++) {
    const uint32_t frame = start + i;
    const uint32_t inCycle = frame % cycle;
    if (frame / BLOCK != block) {
      block = frame / BLOCK;
      note = inCycle / noteFrames < COUNT ? inCycle / noteFrames : COUNT - 1;
      step = static_cast<uint32_t>(NOTES[note] * perFrame * 4294967296.0f);
      // The last note rings out until the cycle ends
      const auto envelope = [&](uint32_t inNote) {
        const float t = inNote * perFrame;
        const float left = (cycle - note * noteFrames - inNote) * perFrame;
        return expf(-t * (note == COUNT - 1 ? 4.0f : 9.0f)) * fminf(t * 200.0f, 1.0f) * fminf(left * 50.0f, 1.0f);
      };
      const float gain = fminf(0.15f + frame * perFrame * 0.05f, 1.0f) * volume * FULL;
      const uint32_t first = inCycle / BLOCK * BLOCK - note * noteFrames;
      level = envelope(first) * gain;
      slope = (envelope(first + BLOCK) * gain - level) / BLOCK;
    }
    const uint32_t phase = (inCycle - note * noteFrames) * step;
    const float tone = 0.8f * sine(phase) + 0.2f * sine(2 * phase);
    out[2 * i] = out[2 * i + 1] = static_cast<int16_t>(tone * (level + slope * (inCycle % BLOCK)));
  }
}
