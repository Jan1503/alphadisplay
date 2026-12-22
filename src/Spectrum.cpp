#include "Spectrum.h"

#include <math.h>
#include <string.h>

namespace {
// Last FFT bin of each band (43 Hz per bin at 44.1 kHz)
constexpr uint16_t BAND_END[COLS] = {2,  3,  5,  7,  9,   13,  18,  25,
                                     36, 50, 69, 97, 135, 189, 264, 511};
constexpr int FIRST_BIN = 2;
}  // namespace

void Spectrum::analyze(const int16_t* samples) {
  int32_t sum = 0;
  for (int i = 0; i < FFT_SIZE; i++) sum += samples[i];
  const float mean = static_cast<float>(sum) / FFT_SIZE;
  // With a Hann window a full-scale sine has a magnitude of about 1 (0 dB).
  constexpr float SCALE = 1.0f / (32768.0f * FFT_SIZE * 0.25f);
  for (int i = 0; i < FFT_SIZE; i++) {
    re_[i] = (samples[i] - mean) * SCALE;
    im_[i] = 0.0f;
  }
  fft_.windowing(FFTWindow::Hann, FFTDirection::Forward);
  fft_.compute(FFTDirection::Forward);

  int bin = FIRST_BIN;
  for (int b = 0; b < COLS; b++) {
    float power = 0.0f;
    for (; bin <= BAND_END[b]; bin++) power += re_[bin] * re_[bin] + im_[bin] * im_[bin];
    db_[b] = 10.0f * log10f(power + 1e-12f);
    refDb_ = fmaxf(refDb_, db_[b] + b * SPEC_TILT_DB);
  }
  for (int b = 0; b < COLS; b++) {
    const float level = 1.0f + (db_[b] + b * SPEC_TILT_DB - refDb_) / SPEC_RANGE_DB;
    target_[b] = fminf(fmaxf(level, 0.0f), 1.0f) * BAR_STEPS;
  }
}

void Spectrum::silence() { memset(target_, 0, sizeof(target_)); }

void Spectrum::animate(uint32_t dtMs) {
  const float dt = dtMs * 0.001f;
  refDb_ = fmaxf(refDb_ - SPEC_AGC_FALL_DB * dt, SPEC_AGC_MIN_DB);
  for (int b = 0; b < COLS; b++) {
    bar_[b] = fmaxf(target_[b], bar_[b] - BAR_FALL_PER_S * dt);
    if (bar_[b] >= peak_[b]) {
      peak_[b] = bar_[b];
      hold_[b] = PEAK_HOLD_MS;
    } else if (hold_[b] > dtMs) {
      hold_[b] -= dtMs;
    } else {
      hold_[b] = 0;
      peak_[b] = fmaxf(bar_[b], peak_[b] - PEAK_FALL_PER_S * dt);
    }
  }
}

int Spectrum::height(int band) const { return static_cast<int>(bar_[band] + 0.5f); }

int Spectrum::loudest() const {
  int most = 0;
  for (int b = 0; b < COLS; b++) most = height(b) > most ? height(b) : most;
  return most;
}

void Spectrum::draw(Canvas& canvas, SpectrumStyle style) const {
  constexpr int CENTER = BAR_STEPS / 2;
  for (int b = 0; b < COLS; b++) {
    // The lowest step always stays on as a baseline.
    const int h = height(b) < 1 ? 1 : height(b);
    const int peak = static_cast<int>(peak_[b] + 0.5f);
    switch (style) {
      case SpectrumStyle::Bars:
        canvas.drawBar(b, h, peak);
        break;
      case SpectrumStyle::Mirror:
        for (int s = 0; s <= h / 2; s++) {
          canvas.setStep(b, CENTER + s);
          canvas.setStep(b, CENTER - s);
        }
        break;
      case SpectrumStyle::Dots:
        canvas.setStep(b, h - 1);
        canvas.setStep(b, peak - 1);
        break;
    }
  }
}

void Spectrum::reset() {
  refDb_ = SPEC_AGC_START_DB;
  memset(target_, 0, sizeof(target_));
  memset(bar_, 0, sizeof(bar_));
  memset(peak_, 0, sizeof(peak_));
  memset(hold_, 0, sizeof(hold_));
}
