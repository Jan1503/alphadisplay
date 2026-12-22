#pragma once
// Multiplex-Treiber fuer 10 Module a 8 Stellen. Jedes Modul besteht aus einem
// A6276SA (16 Segmente), einem 74HC595 (Stellenauswahl) und einem UDN2981A.
// Alle Schieberegister haengen in einer Kette: 10 x 24 = 240 Bit je Stelle.
#include <driver/gptimer.h>
#include <stdint.h>

#include "Canvas.h"

class AlphaDisplay {
 public:
  // Startet SPI und Timer. Der Interrupt laeuft auf dem aufrufenden Kern.
  bool begin();
  // Uebernimmt das Bild am naechsten Durchlaufbeginn. Nur aus einem Task rufen.
  void show(const Canvas& canvas);
  void setBrightness(uint8_t value);

 private:
  static constexpr int DIGITS = 8;
  static constexpr int MODULES = 10;
  static constexpr int WORDS = 8;  // 30 Byte, auf ganze Register aufgerundet

  enum class Phase : uint8_t { Dark, Shift, Latch, Light };

  static bool onAlarm(gptimer_handle_t timer, const gptimer_alarm_event_data_t* event, void* self);
  uint32_t step();
  void startShift();

  // Fertig sortierte SPI-Daten, doppelt gepuffert
  uint32_t shift_[2][DIGITS][WORDS] = {};
  volatile uint8_t front_ = 0;
  volatile bool swapPending_ = false;
  volatile uint32_t litUs_ = 0;
  uint32_t litNowUs_ = 0;
  uint8_t digit_ = 0;
  Phase phase_ = Phase::Dark;
  gptimer_handle_t timer_ = nullptr;
};
