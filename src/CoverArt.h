#pragma once
// Cover of the current track, sent by the phone as a small JPEG. Decides what to
// ask the phone for and collects the answers; contains no Bluetooth calls.
#include <stddef.h>
#include <stdint.h>

#include <mutex>

class CoverArt {
 public:
  static constexpr size_t HANDLE = 7;  // characters, fixed by the Bluetooth profile
  enum class Action { None, Connect, AskHandle, Load };

  // Two buffers: one is received while the other one is shown. A random firstId
  // keeps browsers from mixing up covers after a restart.
  void begin(uint8_t* first, uint8_t* second, size_t size, uint32_t firstId);

  // Events from the phone
  void reset();                      // phone gone
  void supported();                  // phone can send covers
  void link(bool up, uint32_t now);  // connection for covers
  void newTrack(uint32_t now);
  void handle(const char* text);  // name of the current cover, empty = none
  void data(bool ok, bool final, const uint8_t* bytes, size_t length);

  // What to do now. handle is set for Load.
  Action next(uint32_t now, char (&handle)[HANDLE + 1]);

  // Changes with every new cover, 0 = none
  uint32_t id();
  // Returns the size, 0 = none or out is too small
  size_t copy(uint8_t* out, size_t size);

 private:
  bool visible() const { return length_ && wanted_[0] && equal(wanted_, shown_); }
  static bool equal(const char* a, const char* b);
  void askFrom(uint32_t now);

  std::mutex lock_;
  uint8_t* receiving_ = nullptr;
  uint8_t* front_ = nullptr;
  size_t capacity_ = 0;
  size_t received_ = 0;
  size_t length_ = 0;
  uint32_t id_ = 0;
  char wanted_[HANDLE + 1] = "";
  char loading_[HANDLE + 1] = "";  // empty = nothing under way
  char shown_[HANDLE + 1] = "";
  bool supported_ = false;
  bool linked_ = false;
  bool overflow_ = false;
  uint8_t connects_ = 0;
  uint8_t loads_ = 0;
  uint8_t asks_ = 0;
  uint32_t connectMs_ = 0;
  uint32_t trackMs_ = 0;
  uint32_t loadMs_ = 0;
};
