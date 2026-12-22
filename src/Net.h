#pragma once
// WiFi management and web UI. Runs entirely in the loop task.
#include <atomic>
#include <stdint.h>

enum class NetMode : uint8_t { Offline, Setup, Online };

namespace net {

extern std::atomic<NetMode> mode;
extern std::atomic<uint32_t> ip;  // in the home network, as returned by IPAddress

void begin();
void loop();
// Key of the setup network, 8 digits
const char* setupKey();

}  // namespace net
