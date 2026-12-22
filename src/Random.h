#pragma once
// Small random generator for the effects (xorshift).
#include <stdint.h>

struct Random {
  uint32_t state = 1;

  void seed(uint32_t value) { state = value ? value : 1; }
  uint32_t next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }
  int below(int limit) { return static_cast<int>((next() >> 8) % static_cast<uint32_t>(limit)); }
  float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }  // 0 <= x < 1
};
