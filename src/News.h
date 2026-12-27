#pragma once
// Headlines of an RSS feed and their pages on the display, no hardware.
#include <stddef.h>
#include <stdint.h>

#include "Canvas.h"

struct News {
  static constexpr int MAX = 12;
  static constexpr int TEXT = 192;
  int count;
  char title[MAX][TEXT];  // as shown on the display
};

// Reads the headlines of the feed, without videos; false if there are none, then out is
// unchanged. A feed that is cut off gives the headlines before the cut.
bool parseNews(const char* rss, News& out);

constexpr int NEWS_ROUND = 5;  // headlines per turn
constexpr uint32_t NEWS_INTRO_MS = 3000;
constexpr uint32_t NEWS_HOLD_MS = 3500;  // at the start and at the end
// rowMs: after the hold, everything moves up one row in this time.
// Duration of a turn that starts with the headline first
uint32_t newsMs(const News& news, int first, uint32_t rowMs);
void drawNews(Canvas& canvas, const News& news, int first, uint32_t elapsedMs, uint32_t rowMs);
// Elapsed time that shows the same rows at another speed
uint32_t newsAtSpeed(uint32_t elapsedMs, uint32_t oldRowMs, uint32_t rowMs);
