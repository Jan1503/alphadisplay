#pragma once
// Recognises our own firmware during an upload, no hardware.
#include <stddef.h>
#include <stdint.h>

class FirmwareMark {
 public:
  static constexpr char TEXT[] = "@Alphadisplay firmware@";

  void feed(const uint8_t* data, size_t length) {
    for (size_t i = 0; i < length && !found(); i++) {
      if (data[i] == TEXT[matched_]) {
        matched_++;
      } else {
        matched_ = data[i] == TEXT[0];  // the first character only repeats at the end
      }
    }
  }
  bool found() const { return matched_ == sizeof(TEXT) - 1; }

 private:
  size_t matched_ = 0;
};
