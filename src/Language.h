#pragma once
// English or German texts, on the display and from the web server.
#include <atomic>

inline std::atomic<bool> german{false};

inline const char* tr(const char* english, const char* germanText) { return german ? germanText : english; }
