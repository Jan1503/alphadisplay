#include "Visuals.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Font.h"

namespace {
constexpr uint16_t glyph(char c) { return FONT[static_cast<uint8_t>(c)]; }
}  // namespace

// ---- Beat detection ---------------------------------------------------------

bool BeatDetector::update(float power, uint32_t dtMs) {
  constexpr float FLOOR = 1e-5f;  // -50 dB: ignore noise
  constexpr uint32_t MIN_GAP_MS = 200;
  sinceMs_ += dtMs;
  const bool beat = power > FLOOR && power > 1.5f * average_ && power > last_ && sinceMs_ >= MIN_GAP_MS;
  average_ += (power - average_) * fminf(dtMs / 500.0f, 1.0f);
  last_ = power;
  if (beat) sinceMs_ = 0;
  return beat;
}

// ---- Rings ------------------------------------------------------------------

void BassRings::beat() {
  radius_[next_] = 0.0f;
  next_ = (next_ + 1) % COUNT;
}

void BassRings::animate(uint32_t dtMs, float bass) {
  for (float& r : radius_) {
    if (r < 100.0f) r += dtMs * 0.026f;
  }
  core_ = fmaxf(bass, core_ - dtMs * 0.003f);
}

void BassRings::draw(Canvas& canvas) const {
  for (int i = 0; i < ROWS * COLS; i++) {
    // Distance from the centre in half digits
    const int d = abs(i % COLS * 2 - (COLS - 1)) + abs(i / COLS - ROWS / 2) * 2;
    uint16_t cell = d <= core_ * 5.0f ? glyph('*') : 0;
    for (float r : radius_) {
      const float behind = r - d;
      if (behind < 0.0f || behind >= 6.0f) continue;
      cell |= glyph(behind < 2.0f ? '*' : behind < 4.0f ? '+' : '-');
    }
    canvas.cell[i] = cell;
  }
}

// ---- Level meter ------------------------------------------------------------

void VuMeter::animate(uint32_t dtMs, float left, float right) {
  constexpr float FALL_PER_MS = 0.03f;
  constexpr float BOOST_DB = 6.0f;  // average levels of music are far below full scale
  const float in[2] = {left, right};
  for (int i = 0; i < 2; i++) {
    // 1 dB per half digit, 0 dB at the right end
    const float db = 10.0f * log10f(in[i] + 1e-9f) + BOOST_DB;
    const float target = fminf(fmaxf(2 * COLS + db, 0.0f), 2.0f * COLS);
    level_[i] = fmaxf(target, level_[i] - FALL_PER_MS * dtMs);
    if (level_[i] >= peak_[i]) {
      peak_[i] = level_[i];
      hold_[i] = 700;
    } else if (hold_[i] > dtMs) {
      hold_[i] -= dtMs;
    } else {
      hold_[i] = 0;
      peak_[i] = fmaxf(level_[i], peak_[i] - 0.5f * FALL_PER_MS * dtMs);
    }
  }
}

void VuMeter::draw(Canvas& canvas) const {
  for (int i = 0; i < 2; i++) {
    for (int row = 3 * i; row < 3 * i + 2; row++) {
      canvas.drawLevel(row, static_cast<int>(level_[i] + 0.5f));
      const int peak = static_cast<int>(peak_[i] + 0.5f) - 1;
      if (peak >= 0) canvas.cell[row * COLS + peak / 2] |= SEG_RIGHT_UP | SEG_RIGHT_LOW;
    }
  }
  canvas.drawText(2, "-30  -20  -10  0");
}

// ---- Waterfall --------------------------------------------------------------

void Waterfall::animate(uint32_t dtMs, const int (&heights)[COLS]) {
  constexpr uint32_t STEP_MS = 130;
  for (stepMs_ += dtMs; stepMs_ >= STEP_MS; stepMs_ -= STEP_MS) {
    memmove(history_[1], history_[0], sizeof(history_) - sizeof(history_[0]));
    memset(history_[0], 0, sizeof(history_[0]));
  }
  for (int c = 0; c < COLS; c++) {
    const int h = heights[c] < 0 ? 0 : heights[c] > BAR_STEPS ? BAR_STEPS : heights[c];
    if (h > history_[0][c]) history_[0][c] = h;  // loudest moment of the step
  }
}

void Waterfall::draw(Canvas& canvas) const {
  // More and more segments
  static constexpr uint16_t SHADES[] = {0,          SEG_DOT,    glyph('-'),
                                        glyph('+'), glyph('*'), SEG_ALL};
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) canvas.cell[r * COLS + c] = SHADES[(history_[r][c] + 1) / 3];
  }
}

// ---- Fireworks --------------------------------------------------------------

namespace {
constexpr uint32_t RISE_MS = 420;
constexpr uint32_t BURST_MS = 1000;
}  // namespace

void Fireworks::launch(uint32_t entropy) {
  random_.state = (random_.state ^ entropy) | 1;
  idleMs_ = 0;
  for (Rocket& r : rockets_) {
    if (r.active) continue;
    r = {1.5f + random_.unit() * (COLS - 3), 0.8f + random_.unit() * 1.6f, random_.unit(), 0, true};
    return;
  }
}

void Fireworks::animate(uint32_t dtMs) {
  idleMs_ += dtMs;
  for (Rocket& r : rockets_) {
    r.ms += dtMs;
    if (r.ms >= RISE_MS + BURST_MS) r.active = false;
  }
}

void Fireworks::draw(Canvas& canvas) const {
  constexpr int SPARKS = 14;
  for (const Rocket& r : rockets_) {
    if (!r.active) continue;
    if (r.ms < RISE_MS) {
      const float part = 1.0f - static_cast<float>(r.ms) / RISE_MS;
      const float y = r.top + (ROWS - r.top) * part * part;  // slows down at the top
      canvas.plot(r.x, y);
      canvas.plot(r.x, y + 0.5f);
      continue;
    }
    const float t = static_cast<float>(r.ms - RISE_MS) / BURST_MS;
    if (t < 0.08f) canvas.cell[static_cast<int>(r.top) * COLS + static_cast<int>(r.x)] = SEG_ALL;
    const float reach = 1.0f - expf(-3.5f * t);
    for (int i = 0; i < SPARKS; i++) {
      if (t > 0.6f && i % 2) continue;  // burns out
      if (t > 0.8f && i % 4) continue;
      const float angle = (i + r.turn) * (6.2831853f / SPARKS);
      const float size = i % 2 ? 0.65f : 1.0f;
      const float gravity = 1.3f * t * t;
      canvas.plot(r.x + cosf(angle) * 3.4f * size * reach,
                  r.top + sinf(angle) * 1.9f * size * reach + gravity);
      if (t < 0.4f && i % 2 == 0) {  // glowing tail
        canvas.plot(r.x + cosf(angle) * 2.4f * reach, r.top + sinf(angle) * 1.3f * reach + gravity);
      }
    }
  }
}
