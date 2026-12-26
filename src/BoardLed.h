#pragma once
// The RGB LED (APA102) on the TinyPICO. Without any data it lights up as it likes.
#include <Arduino.h>

#include "config.h"

// Blue, 0..100 percent
inline void setBoardLed(uint8_t percent) {
  pinMode(PIN_LED_POWER, OUTPUT);
  pinMode(PIN_LED_DATA, OUTPUT);
  pinMode(PIN_LED_CLK, OUTPUT);
  digitalWrite(PIN_LED_CLK, LOW);
  digitalWrite(PIN_LED_POWER, percent ? LOW : HIGH);  // active low
  if (!percent) {  // otherwise it is still supplied through the data lines
    digitalWrite(PIN_LED_DATA, LOW);
    return;
  }
  delay(1);
  const uint8_t blue = percent * 255 / 100;
  const uint8_t frame[] = {0, 0, 0, 0, 0xFF, blue, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF};  // start, B G R, end
  for (uint8_t b : frame) shiftOut(PIN_LED_DATA, PIN_LED_CLK, MSBFIRST, b);
}
