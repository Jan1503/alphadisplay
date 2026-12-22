#pragma once
// Multiplex driver for 10 modules of 8 digits. Each module consists of an
// A6276SA (16 segments), a 74HC595 (digit select) and a UDN2981A.
// All shift registers form one chain: 10 x 24 = 240 bits per digit.
#include <driver/gptimer.h>
#include <stdint.h>

#include "Canvas.h"

class AlphaDisplay {
 public:
  // Starts SPI and timer. The interrupt runs on the calling core.
  bool begin();
  // Takes over the frame at the next cycle start. Call from one task only.
  void show(const Canvas& canvas);
  void setBrightness(uint8_t value);

 private:
  static constexpr int DIGITS = 8;
  static constexpr int MODULES = 10;
  static constexpr int WORDS = 8;  // 30 bytes, rounded up to whole registers

  enum class Phase : uint8_t { Dark, Shift, Latch, Light };

  static bool onAlarm(gptimer_handle_t timer, const gptimer_alarm_event_data_t* event, void* self);
  uint32_t step();
  void startShift();

  // SPI data in final bit order, double buffered
  uint32_t shift_[2][DIGITS][WORDS] = {};
  volatile uint8_t front_ = 0;
  volatile bool swapPending_ = false;
  volatile uint32_t litUs_ = 0;
  uint32_t litNowUs_ = 0;
  uint8_t digit_ = 0;
  Phase phase_ = Phase::Dark;
  gptimer_handle_t timer_ = nullptr;
};
