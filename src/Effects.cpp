#include "Effects.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Font.h"
#include "Language.h"

namespace {

constexpr uint32_t GLYPH_MS = 60;  // how long a random glyph stays
constexpr int CENTER = BAR_STEPS / 2;
constexpr int SAMPLES_PER_COL = 32;
constexpr float MIN_GAIN = 300.0f;  // no further amplification below this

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

void splitFlap(Canvas& canvas, uint32_t elapsedMs) {
  static const char ORDER[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  constexpr int COUNT = sizeof(ORDER) - 1;
  constexpr uint32_t FLIP_MS = 50;
  constexpr uint32_t COL_MS = 30, ROW_MS = 80;
  constexpr uint16_t UPPER = SEG_TOP | SEG_LEFT_UP | SEG_RIGHT_UP | SEG_VERT_UP |
                             SEG_DIAG_LEFT_UP | SEG_DIAG_RIGHT_UP | SEG_MID_LEFT | SEG_MID_RIGHT;
  if (elapsedMs >= FLAP_MS) return;
  for (int i = 0; i < ROWS * COLS; i++) {
    const uint16_t target = canvas.cell[i];
    if (!target) continue;
    const uint32_t start = (i % COLS) * COL_MS + (i / COLS) * ROW_MS;
    const int flips = 8 + mix(i + 1) % 12;  // ends at 450 + 320 + 19 * 50 ms at the latest
    const int done = elapsedMs < start ? 0 : (elapsedMs - start) / FLIP_MS;
    if (done >= flips) continue;
    int last = mix(target) % COUNT;  // other characters flip through some letters, too
    for (int k = 0; k < COUNT; k++) {
      if (FONT[static_cast<uint8_t>(ORDER[k])] == (target & ~SEG_DOT)) last = k;
    }
    const auto card = [&](int left) {
      return left <= 0 ? target : FONT[static_cast<uint8_t>(ORDER[(last - left + 2 * COUNT) % COUNT])];
    };
    const uint16_t now = elapsedMs < start ? 0 : card(flips - done);
    const uint16_t next = card(flips - done - 1);
    // Second half of a flip: the upper half already shows the next card
    const bool falling = elapsedMs >= start && (elapsedMs - start) % FLIP_MS >= FLIP_MS / 2;
    canvas.cell[i] = falling ? (next & UPPER) | (now & ~UPPER) : now;
  }
}

void drawVolume(Canvas& canvas, int percent) {
  char text[24];
  snprintf(text, sizeof(text), tr("VOLUME %d%%", "LAUTSTAERKE %d%%"), percent);
  canvas.clear();
  canvas.drawCentered(0, text);
  for (int row = 2; row < 4; row++) canvas.drawLevel(row, (percent * 2 * COLS + 50) / 100);
}

namespace {

// Dots, because a colon looks like a 1 from a distance
void formatTime(char* out, size_t size, uint32_t ms) {
  const unsigned s = ms / 1000;
  if (s < 3600) {
    snprintf(out, size, "%u.%02u", s / 60, s % 60);
  } else {
    snprintf(out, size, "%u.%02u.%02u", s / 3600, s / 60 % 60, s % 60);
  }
}

}  // namespace

void drawProgress(Canvas& canvas, uint32_t positionMs, uint32_t durationMs) {
  char left[16], right[16] = "";
  formatTime(left, sizeof(left), positionMs);
  if (durationMs) formatTime(right, sizeof(right), durationMs);
  canvas.drawText(3, left);
  uint16_t cells[COLS];
  const int count = layoutText(right, cells, COLS);
  for (int i = 0; i < count; i++) canvas.cell[4 * COLS - count + i] = cells[i];
  canvas.clearRow(4);
  if (!durationMs) return;
  const int halves = static_cast<uint64_t>(positionMs) * 2 * COLS / durationMs;
  canvas.drawLevel(4, halves);
  for (int c = (halves + 1) / 2; c < COLS; c++) canvas.cell[4 * COLS + c] = SEG_MID_LEFT | SEG_MID_RIGHT;
}

void drawUpdate(Canvas& canvas, int percent) {
  char text[16];
  canvas.clear();
  canvas.drawCentered(0, "UPDATE");
  snprintf(text, sizeof(text), percent < 100 ? "%d%%" : tr("RESTARTING", "NEUSTART"), percent);
  canvas.drawCentered(1, text);
  canvas.drawLevel(2, percent * 2 * COLS / 100);
  canvas.drawCentered(4, tr("KEEP POWER ON", "STROM ANLASSEN"));
}

void drawBoot(Canvas& canvas, uint32_t elapsedMs) {
  constexpr uint32_t COMET_END = 1600;
  constexpr uint32_t WAVE_END = 2400;
  constexpr uint32_t CLOSE_START = 4600;
  constexpr int CELLS = ROWS * COLS;
  const auto glyph = [](char c) { return FONT[static_cast<uint8_t>(c)]; };
  const int t = static_cast<int>(elapsedMs);
  canvas.clear();

  if (elapsedMs < COMET_END) {
    static const char TAIL[] = "*##++++--__";
    constexpr int LENGTH = sizeof(TAIL) - 1;
    // The way in: top, right, bottom, left, then one layer deeper
    uint8_t path[CELLS];
    int n = 0;
    for (int top = 0, bottom = ROWS - 1, left = 0, right = COLS - 1; n < CELLS;
         top++, bottom--, left++, right--) {
      for (int c = left; c <= right; c++) path[n++] = top * COLS + c;
      for (int r = top + 1; r <= bottom; r++) path[n++] = r * COLS + right;
      if (top < bottom) {
        for (int c = right - 1; c >= left; c--) path[n++] = bottom * COLS + c;
        for (int r = bottom - 1; r > top; r--) path[n++] = r * COLS + left;
      }
    }
    const int head = t * (CELLS + LENGTH) / static_cast<int>(COMET_END);
    for (int i = 0; i < LENGTH; i++) {
      const int at = head - i;
      if (at >= 0 && at < CELLS) canvas.cell[path[at]] = glyph(TAIL[i]);
    }
    return;
  }

  // Lettering, starting in the middle. It closes again at the end.
  constexpr int CENTER_X2 = COLS - 1;  // middle in half cells
  int open = (t - static_cast<int>(COMET_END)) * (COLS + 4) / static_cast<int>(WAVE_END - COMET_END);
  if (elapsedMs >= CLOSE_START) {
    open = (static_cast<int>(BOOT_MS) - t) * (COLS + 2) / static_cast<int>(BOOT_MS - CLOSE_START);
  }
  canvas.drawCentered(1, "ALPHADISPLAY");
  canvas.drawCentered(2, "------------");
  canvas.drawCentered(3, "BLUETOOTH AUDIO");
  canvas.drawCentered(4, "(C) J.R.W. 2023");
  for (int i = 0; i < CELLS; i++) {
    const int dx = abs(i % COLS * 2 - CENTER_X2);
    if (dx > open - 2) canvas.cell[i] = 0;
    if (elapsedMs < WAVE_END) {
      // Wave front, bent towards the edges
      const int d = open - dx - abs(i / COLS - ROWS / 2) * 2;
      if (d >= 0 && d < 2) canvas.cell[i] = glyph('*');
      if (d >= 2 && d < 4 && !canvas.cell[i]) canvas.cell[i] = glyph('+');
    }
  }

  // A glint runs across the lettering once
  if (elapsedMs >= 3000 && elapsedMs < 3800) {
    const int col = (t - 3000) * COLS / 800;
    if (canvas.cell[COLS + col]) canvas.cell[COLS + col] = glyph('*');
    canvas.cell[2 * COLS + col] = glyph('=');
    if (canvas.cell[3 * COLS + COLS - 1 - col]) canvas.cell[3 * COLS + COLS - 1 - col] = glyph('*');
  }
}

void Waveform::analyze(const int16_t* samples, int count) {
  constexpr int WINDOW = COLS * SAMPLES_PER_COL;
  if (count < WINDOW) return;

  // Start at a rising zero crossing, otherwise the picture jitters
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
