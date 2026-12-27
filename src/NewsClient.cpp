#include "NewsClient.h"

#include <Arduino.h>

#include "HttpGet.h"
#include "Net.h"
#include "State.h"

namespace {

constexpr char HOST[] = "newsfeed.zeit.de";  // one of the few feeds without TLS
constexpr char PATH[] = "/index";
constexpr uint32_t PERIOD_MS = 15 * 60000;
constexpr uint32_t RETRY_MS = 2 * 60000;
constexpr uint32_t MAX_AGE_MS = 3 * 3600000;
constexpr size_t ANSWER_BYTES = 40000;  // it is about 20000 bytes long

portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
News* news = nullptr;  // in PSRAM
uint32_t loadedMs = 0;

// Only used by the loop task
HttpGet request;
News* next = nullptr;
uint32_t nextMs = 0;

News* allocNews() { return static_cast<News*>(heap_caps_calloc(1, sizeof(News), MALLOC_CAP_SPIRAM)); }

void finish() {
  if (!next) next = allocNews();
  if (next && request.status() == 200 && parseNews(request.answer(), *next)) {
    portENTER_CRITICAL(&lock);
    News* old = news;
    news = next;
    loadedMs = millis();
    portEXIT_CRITICAL(&lock);
    next = old;
    nextMs = millis() + PERIOD_MS;
    Serial.printf("News: %d headlines\n", newsCount());
  } else {
    Serial.printf("News: bad answer, status %d, %u bytes\n", request.status(), static_cast<unsigned>(request.size()));
  }
  request.end();
}

}  // namespace

void newsLoop() {
  if (request.running()) {
    if (request.poll()) finish();
    return;
  }
  const uint32_t now = millis();
  if (net::mode != NetMode::Online || app::playing || net::updatePercent >= 0) return;
  if (static_cast<int32_t>(now - nextMs) < 0 || HttpGet::busy() || !settingsGet().showNews) return;
  nextMs = now + RETRY_MS;
  if (!request.start(HOST, PATH, ANSWER_BYTES)) Serial.println("News: no connection");
}

int newsCount() {
  const uint32_t now = millis();
  portENTER_CRITICAL(&lock);
  const int count = news && now - loadedMs < MAX_AGE_MS ? news->count : 0;
  portEXIT_CRITICAL(&lock);
  return count;
}

bool newsGet(News& out) {
  if (!newsCount()) return false;
  portENTER_CRITICAL(&lock);
  memcpy(&out, news, sizeof(out));
  portEXIT_CRITICAL(&lock);
  return true;
}
