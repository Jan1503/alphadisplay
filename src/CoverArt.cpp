#include "CoverArt.h"

#include <string.h>

namespace {
constexpr int MAX_TRIES = 3;
constexpr uint32_t CONNECT_RETRY_MS = 5000;
constexpr uint32_t LOAD_TIMEOUT_MS = 20000;
// Phones often know the title before the cover, so ask more than once
constexpr uint32_t ASK_MS[] = {300, 2000, 6000};
constexpr int ASKS = sizeof(ASK_MS) / sizeof(ASK_MS[0]);
}  // namespace

using Guard = std::lock_guard<std::mutex>;

bool CoverArt::equal(const char* a, const char* b) { return strcmp(a, b) == 0; }

void CoverArt::begin(uint8_t* first, uint8_t* second, size_t size, uint32_t firstId) {
  Guard guard(lock_);
  id_ = firstId;
  receiving_ = first;
  front_ = second;
  capacity_ = first && second ? size : 0;
}

void CoverArt::reset() {
  Guard guard(lock_);
  supported_ = linked_ = false;
  connects_ = 0;
  asks_ = ASKS;
  length_ = 0;
  // Names are only valid for one connection
  wanted_[0] = loading_[0] = shown_[0] = '\0';
}

void CoverArt::supported() {
  Guard guard(lock_);
  supported_ = true;
  connects_ = 0;
}

void CoverArt::askFrom(uint32_t now) {
  trackMs_ = now;
  asks_ = 0;
}

void CoverArt::link(bool up, uint32_t now) {
  Guard guard(lock_);
  linked_ = up;
  loading_[0] = '\0';
  if (up) {
    connects_ = 0;
    askFrom(now);
  } else {
    connectMs_ = now;
  }
}

void CoverArt::newTrack(uint32_t now) {
  Guard guard(lock_);
  wanted_[0] = '\0';
  askFrom(now);
}

void CoverArt::handle(const char* text) {
  Guard guard(lock_);
  if (strlen(text) != HANDLE) return;  // no cover (yet)
  if (equal(text, wanted_)) return;
  memcpy(wanted_, text, HANDLE + 1);
  loads_ = 0;
}

void CoverArt::data(bool ok, bool final, const uint8_t* bytes, size_t length) {
  Guard guard(lock_);
  if (!loading_[0]) return;
  if (ok && bytes) {
    if (length > capacity_ - received_) {
      overflow_ = true;
    } else {
      memcpy(receiving_ + received_, bytes, length);
      received_ += length;
    }
  }
  if (ok && !final) return;
  const bool jpeg = received_ > 3 && receiving_[0] == 0xFF && receiving_[1] == 0xD8;
  if (ok && jpeg && !overflow_) {
    uint8_t* old = front_;
    front_ = receiving_;
    receiving_ = old;
    length_ = received_;
    memcpy(shown_, loading_, sizeof(shown_));
    if (++id_ == 0) id_ = 1;
  }
  loading_[0] = '\0';
}

CoverArt::Action CoverArt::next(uint32_t now, char (&handle)[HANDLE + 1]) {
  Guard guard(lock_);
  if (!supported_ || !capacity_) return Action::None;
  if (!linked_) {
    if (connects_ >= MAX_TRIES || (connects_ && now - connectMs_ < CONNECT_RETRY_MS)) return Action::None;
    connects_++;
    connectMs_ = now;
    return Action::Connect;
  }
  if (asks_ < ASKS && now - trackMs_ >= ASK_MS[asks_]) {
    asks_++;
    return Action::AskHandle;
  }
  if (loading_[0] && now - loadMs_ < LOAD_TIMEOUT_MS) return Action::None;
  if (!wanted_[0] || visible() || loads_ >= MAX_TRIES) return Action::None;
  loads_++;
  loadMs_ = now;
  received_ = 0;
  overflow_ = false;
  memcpy(loading_, wanted_, sizeof(loading_));
  memcpy(handle, wanted_, sizeof(wanted_));
  return Action::Load;
}

uint32_t CoverArt::id() {
  Guard guard(lock_);
  return visible() ? id_ : 0;
}

size_t CoverArt::copy(uint8_t* out, size_t size) {
  Guard guard(lock_);
  if (!visible() || length_ > size) return 0;
  memcpy(out, front_, length_);
  return length_;
}
