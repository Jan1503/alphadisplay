#include "HttpGet.h"

#include <Arduino.h>

namespace {
constexpr uint32_t CONNECT_MS = 3000;
constexpr uint32_t ANSWER_MS = 10000;
}  // namespace

bool HttpGet::busy_ = false;

bool HttpGet::start(const char* host, const char* path, size_t maxBytes) {
  if (busy_ || !client_.connect(host, 80, CONNECT_MS)) return false;
  answer_ = static_cast<char*>(heap_caps_malloc(maxBytes + 1, MALLOC_CAP_SPIRAM));
  if (!answer_) {
    client_.stop();
    return false;
  }
  busy_ = true;
  max_ = maxBytes;
  received_ = 0;
  startMs_ = millis();
  // HTTP/1.0, so the answer is not split into chunks
  client_.printf("GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path, host);
  return true;
}

bool HttpGet::poll() {
  if (!answer_) return false;
  while (received_ < max_ && client_.available() > 0) {
    const int n = client_.read(reinterpret_cast<uint8_t*>(answer_) + received_, max_ - received_);
    if (n <= 0) break;
    received_ += n;
  }
  answer_[received_] = 0;
  return received_ == max_ || !client_.connected() || millis() - startMs_ > ANSWER_MS;
}

int HttpGet::status() const {
  const char* space = answer_ ? strchr(answer_, ' ') : nullptr;
  return space ? atoi(space) : 0;
}

void HttpGet::end() {
  client_.stop();
  if (!answer_) return;
  free(answer_);
  answer_ = nullptr;
  busy_ = false;
}
