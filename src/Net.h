#pragma once
// WiFi management and web UI. Runs entirely in the loop task.
#include <atomic>
#include <stdint.h>

enum class NetMode : uint8_t { Offline, Setup, Online };
// Progress after new WiFi data was entered, shown on the display
enum class Join : uint8_t { None, Trying, NotFound, Password, Failed };

namespace net {

extern std::atomic<NetMode> mode;
extern std::atomic<Join> join;
extern std::atomic<uint32_t> ip;  // in the home network, as returned by IPAddress

// Progress of a firmware upload in percent, -1 = none
extern std::atomic<int> updatePercent;

void begin();
void loop();
// Key of the setup network, 8 digits
const char* setupKey();

}  // namespace net
