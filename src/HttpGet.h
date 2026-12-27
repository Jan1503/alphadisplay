#pragma once
// Loads a small text over plain HTTP without blocking. Use from the loop task only.
// One request at a time, internal memory is scarce.
#include <NetworkClient.h>

class HttpGet {
 public:
  // maxBytes: a longer answer is cut off
  bool start(const char* host, const char* path, size_t maxBytes);
  bool running() const { return answer_; }
  // Collects data; true once the answer is complete.
  bool poll();
  // Headers and body, null-terminated
  const char* answer() const { return answer_; }
  size_t size() const { return received_; }
  int status() const;
  void end();
  static bool busy() { return busy_; }

 private:
  static bool busy_;
  NetworkClient client_;
  char* answer_ = nullptr;  // only while loading, in PSRAM
  size_t max_ = 0;
  size_t received_ = 0;
  uint32_t startMs_ = 0;
};
