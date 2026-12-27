#include "Weather.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <initializer_list>

#include "Effects.h"
#include "Font.h"
#include "Language.h"
#include "Savers.h"
#include "config.h"

// ---- Answer of open-meteo.com -----------------------------------------------

void weatherPath(char* out, size_t size, float latitude, float longitude) {
  snprintf(out, size,
           "/v1/forecast?latitude=%.2f&longitude=%.2f"
           "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day"
           "&hourly=temperature_2m,precipitation_probability&forecast_hours=%d"
           "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&forecast_days=%d&timezone=auto",
           static_cast<double>(latitude), static_cast<double>(longitude), Weather::HOURS, Weather::DAYS);
}

namespace {

// The answer has a fixed, flat form, so a search for the keys replaces a JSON
// library: objects in the first level hold only values and arrays.
class Section {
 public:
  Section(const char* json, const char* name) {
    begin_ = find(json, name, nullptr);
    if (begin_ && *begin_ != '{') begin_ = nullptr;
    end_ = begin_ ? strchr(begin_, '}') : nullptr;
  }

  bool number(const char* key, float& out) const { return convert(value(key), out); }

  // Number of an array. Missing forecasts are null and count as 0.
  bool item(const char* key, int index, float& out) const {
    const char* p = element(key, index);
    if (p && strncmp(p, "null", 4) == 0) {
      out = 0.0f;
      return true;
    }
    return convert(p, out);
  }

  // Text of an array, without the opening quote
  const char* text(const char* key, int index) const {
    const char* p = element(key, index);
    return p && *p == '"' ? p + 1 : nullptr;
  }

 private:
  // Position after "key":
  static const char* find(const char* from, const char* key, const char* end) {
    char pattern[48];
    const int length = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    const char* p = from ? strstr(from, pattern) : nullptr;
    return p && (!end || p < end) ? p + length : nullptr;
  }

  const char* value(const char* key) const { return end_ ? find(begin_, key, end_) : nullptr; }

  const char* element(const char* key, int index) const {
    const char* p = value(key);
    if (!p || *p++ != '[') return nullptr;
    const char* close = strchr(p, ']');
    while (index-- > 0) {
      p = strchr(p, ',');
      if (!p || !close || p > close) return nullptr;
      p++;
    }
    return p;
  }

  static bool convert(const char* p, float& out) {
    if (!p) return false;
    char* end;
    out = strtof(p, &end);
    return end != p && isfinite(out);
  }

  const char* begin_;
  const char* end_;
};

int rounded(float value) { return static_cast<int>(lroundf(value)); }

int weekday(int year, int month, int day) {  // Sakamoto
  static constexpr int OFFSET[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (month < 3) year--;
  return (year + year / 4 - year / 100 + year / 400 + OFFSET[month - 1] + day) % 7;
}

}  // namespace

bool parseWeather(const char* json, Weather& out) {
  const Section current(json, "current"), hourly(json, "hourly"), daily(json, "daily");
  Weather w = {};
  float humidity, wind, code, day;
  if (!current.number("temperature_2m", w.temperature) || !current.number("relative_humidity_2m", humidity) ||
      !current.number("wind_speed_10m", wind) || !current.number("weather_code", code) ||
      !current.number("is_day", day)) {
    return false;
  }
  w.humidity = rounded(humidity);
  w.wind = rounded(wind);
  w.code = rounded(code);
  w.day = day != 0.0f;

  int year, month, date;
  const char* first = hourly.text("time", 0);
  if (!first || sscanf(first, "%d-%d-%dT%d", &year, &month, &date, &w.firstHour) != 4) return false;
  for (int i = 0; i < Weather::HOURS; i++) {
    float temperature, rain;
    if (!hourly.item("temperature_2m", i, temperature) || !hourly.item("precipitation_probability", i, rain)) {
      return false;
    }
    w.hourTemperature[i] = rounded(temperature);
    w.hourRain[i] = rounded(rain);
  }
  for (int i = 0; i < Weather::DAYS; i++) {
    float low, high, rain;
    const char* text = daily.text("time", i);
    if (!text || sscanf(text, "%d-%d-%d", &year, &month, &date) != 3 || month < 1 || month > 12 ||
        !daily.item("temperature_2m_min", i, low) || !daily.item("temperature_2m_max", i, high) ||
        !daily.item("precipitation_probability_max", i, rain)) {
      return false;
    }
    w.days[i] = {rounded(low), rounded(high), rounded(rain), weekday(year, month, date)};
  }
  out = w;
  return true;
}

namespace {

enum class Sky { Clear, Fair, Cloudy, Overcast, Fog, Drizzle, Rain, Snow, Showers, Storm };

Sky skyOf(int code) {
  if (code <= 0) return Sky::Clear;
  if (code <= 1) return Sky::Fair;
  if (code <= 2) return Sky::Cloudy;
  if (code <= 3) return Sky::Overcast;
  if (code <= 48) return Sky::Fog;
  if (code <= 57) return Sky::Drizzle;
  if (code <= 67) return Sky::Rain;
  if (code <= 77) return Sky::Snow;
  if (code <= 82) return Sky::Showers;
  if (code <= 86) return Sky::Snow;
  return Sky::Storm;
}

}  // namespace

const char* describeWeather(int code) {
  static const char* const NAMES[][2] = {{"CLEAR", "KLAR"},     {"FAIR", "HEITER"}, {"CLOUDY", "WOLKIG"},
                                         {"OVERCAST", "BEDECKT"}, {"FOG", "NEBEL"},   {"DRIZZLE", "NIESEL"},
                                         {"RAIN", "REGEN"},     {"SNOW", "SCHNEE"}, {"SHOWERS", "SCHAUER"},
                                         {"STORM", "GEWITTER"}};
  return NAMES[static_cast<int>(skyOf(code))][german];
}

// ---- Drawing ----------------------------------------------------------------

namespace {

constexpr uint16_t MIDDLE = SEG_MID_LEFT | SEG_MID_RIGHT;
constexpr uint16_t DEGREE = SEG_TOP | SEG_LEFT_UP | SEG_RIGHT_UP | MIDDLE;
constexpr uint16_t SLASH = SEG_DIAG_RIGHT_UP | SEG_DIAG_LEFT_LOW;
constexpr uint16_t STAR = SEG_DIAG_LEFT_UP | SEG_DIAG_LEFT_LOW | SEG_DIAG_RIGHT_UP | SEG_DIAG_RIGHT_LOW | MIDDLE;

// Centered text, ^ stands for the degree sign
void line(Canvas& canvas, int row, const char* text) {
  canvas.drawCentered(row, text);
  for (int c = 0; c < COLS; c++) {
    uint16_t& cell = canvas.cell[row * COLS + c];
    if (cell == FONT[static_cast<uint8_t>('^')]) cell = DEGREE;
  }
}

// The picture takes the first six digits of all rows.
constexpr int PICTURE_COLS = 6;

void put(Canvas& canvas, int row, int col, uint16_t segments) {
  if (row >= 0 && row < ROWS && col >= 0 && col < PICTURE_COLS) canvas.cell[row * COLS + col] |= segments;
}

// Solid shapes: triangles with the right angle at the named corner, and halves
constexpr uint16_t LEFT = SEG_LEFT_UP | SEG_LEFT_LOW, RIGHT = SEG_RIGHT_UP | SEG_RIGHT_LOW;
constexpr uint16_t BACKSLASH = SEG_DIAG_LEFT_UP | SEG_DIAG_RIGHT_LOW;
constexpr uint16_t UPPER_LEFT = SLASH | SEG_TOP | LEFT | SEG_VERT_UP | SEG_MID_LEFT | SEG_DIAG_LEFT_UP;
constexpr uint16_t LOWER_RIGHT = SLASH | SEG_BOTTOM | RIGHT | SEG_VERT_LOW | SEG_MID_RIGHT | SEG_DIAG_RIGHT_LOW;
constexpr uint16_t UPPER_RIGHT = BACKSLASH | SEG_TOP | RIGHT | SEG_VERT_UP | SEG_MID_RIGHT | SEG_DIAG_RIGHT_UP;
constexpr uint16_t LOWER_LEFT = BACKSLASH | SEG_BOTTOM | LEFT | SEG_VERT_LOW | SEG_MID_LEFT | SEG_DIAG_LEFT_LOW;
constexpr uint16_t LEFT_HALF = LEFT | SEG_DIAG_LEFT_UP | SEG_DIAG_LEFT_LOW | SEG_MID_LEFT;
constexpr uint16_t RIGHT_HALF = RIGHT | SEG_DIAG_RIGHT_UP | SEG_DIAG_RIGHT_LOW | SEG_MID_RIGHT;
constexpr uint16_t LOWER_HALF = MIDDLE | SEG_BOTTOM | SEG_LEFT_LOW | SEG_RIGHT_LOW | SEG_VERT_LOW |
                                SEG_DIAG_LEFT_LOW | SEG_DIAG_RIGHT_LOW;
constexpr uint16_t UPPER_HALF = MIDDLE | SEG_TOP | SEG_LEFT_UP | SEG_RIGHT_UP | SEG_VERT_UP |
                                SEG_DIAG_LEFT_UP | SEG_DIAG_RIGHT_UP;

void drawSun(Canvas& canvas, uint32_t ms) {
  for (int c : {2, 3}) {
    put(canvas, 1, c, LOWER_HALF);
    put(canvas, 2, c, SEG_ALL);
    put(canvas, 3, c, UPPER_HALF);
  }
  put(canvas, 2, 1, RIGHT_HALF);
  put(canvas, 2, 4, LEFT_HALF);
  if (ms / 700 % 2) {  // two sets of rays take turns
    put(canvas, 0, 2, RIGHT);
    put(canvas, 0, 3, LEFT);
    put(canvas, 4, 2, RIGHT);
    put(canvas, 4, 3, LEFT);
    put(canvas, 2, 0, MIDDLE);
    put(canvas, 2, 5, MIDDLE);
  } else {
    put(canvas, 0, 1, BACKSLASH);
    put(canvas, 0, 4, SLASH);
    put(canvas, 4, 1, SLASH);
    put(canvas, 4, 4, BACKSLASH);
  }
}

// Looks out from behind the cloud
void drawHalfSun(Canvas& canvas, uint32_t ms) {
  put(canvas, 1, 3, LOWER_RIGHT);
  put(canvas, 1, 4, LOWER_LEFT);
  put(canvas, 2, 4, SEG_ALL);
  put(canvas, 2, 5, LEFT_HALF);
  if (ms / 700 % 2) {
    put(canvas, 0, 3, RIGHT);
    put(canvas, 0, 4, LEFT);
    put(canvas, 1, 5, SLASH);
  } else {
    put(canvas, 0, 2, BACKSLASH);
    put(canvas, 0, 5, SLASH);
  }
}

void drawMoon(Canvas& canvas, uint32_t ms) {
  static constexpr uint16_t MOON[ROWS][3] = {{0, LOWER_RIGHT, UPPER_LEFT},
                                             {LOWER_RIGHT, SEG_ALL, 0},
                                             {SEG_ALL, LEFT_HALF, 0},
                                             {UPPER_RIGHT, SEG_ALL, 0},
                                             {0, UPPER_RIGHT, LOWER_LEFT}};
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < 3; c++) put(canvas, r, c, MOON[r][c]);
  }
  static constexpr int STARS[3][2] = {{0, 5}, {2, 3}, {4, 5}};
  for (int i = 0; i < 3; i++) {
    put(canvas, STARS[i][0], STARS[i][1], (ms / 500 + i) % 3 == 0 ? MIDDLE : STAR);
  }
}

// Two rows high; covers what lies behind it.
void drawCloud(Canvas& canvas, int top, int left = 0) {
  static constexpr uint16_t CLOUD[2][PICTURE_COLS] = {
      {0, LOWER_RIGHT, SEG_ALL, SEG_ALL, LOWER_LEFT, 0},
      {LOWER_RIGHT, SEG_ALL, SEG_ALL, SEG_ALL, SEG_ALL, LOWER_LEFT}};
  for (int r = 0; r < 2; r++) {
    for (int c = 0; c < PICTURE_COLS; c++) {
      const int col = left + c;
      if (!CLOUD[r][c] || col < 0 || col >= PICTURE_COLS) continue;
      canvas.cell[(top + r) * COLS + col] = CLOUD[r][c];
    }
  }
}

// Drops fall through the three rows below the cloud, half a digit per step.
void drawRain(Canvas& canvas, uint32_t ms, uint32_t stepMs, bool heavy) {
  for (int c = 0; c < PICTURE_COLS; c += heavy ? 1 : 2) {
    for (int drop = 0; drop < (heavy ? 2 : 1); drop++) {
      const int half = (ms / stepMs + c * 5 + drop * 3) % 6;
      put(canvas, 2 + half / 2, c, half % 2 ? SEG_DIAG_LEFT_LOW : SEG_DIAG_RIGHT_UP);
    }
  }
}

void drawSnow(Canvas& canvas, uint32_t ms) {
  for (int c = 0; c < PICTURE_COLS; c++) put(canvas, 2 + (ms / 500 + c * 2 + c / 3) % 3, c, c % 2 ? STAR : MIDDLE);
}

void drawPicture(Canvas& canvas, const Weather& w, uint32_t ms) {
  const Sky sky = skyOf(w.code);
  switch (sky) {
    case Sky::Clear:
    case Sky::Fair:
      if (w.day) {
        drawSun(canvas, ms);
      } else {
        drawMoon(canvas, ms);
      }
      return;
    case Sky::Cloudy:
      if (w.day) {
        drawHalfSun(canvas, ms);
      } else {
        put(canvas, 0, 1, ms / 500 % 3 ? STAR : MIDDLE);
        put(canvas, 1, 4, ms / 500 % 3 == 1 ? MIDDLE : STAR);
      }
      drawCloud(canvas, 3);
      return;
    case Sky::Overcast: {
      const int sway = ms / 1500 % 2;
      drawCloud(canvas, 0, sway - 2);
      drawCloud(canvas, 3, 1 - sway);
      return;
    }
    case Sky::Fog:
      for (int r = 0; r < ROWS; r++) {
        const int shift = (r % 2 ? ms / 500 : 1000 - ms / 500 % 1000) + r * 2;
        for (int c = 0; c < PICTURE_COLS; c++) {
          if ((c + shift) % 5 != 0) put(canvas, r, c, MIDDLE);
        }
      }
      return;
    default: break;
  }
  drawCloud(canvas, 0);
  if (sky == Sky::Snow) {
    drawSnow(canvas, ms);
  } else if (sky == Sky::Drizzle) {
    drawRain(canvas, ms, 200, false);
  } else {
    drawRain(canvas, ms, 110, true);
  }
  const uint32_t flash = ms % 2200;
  if (sky == Sky::Storm && (flash < 180 || (flash > 280 && flash < 700))) {
    for (int r = 2; r < ROWS; r++) {
      for (int c = 1; c < 5; c++) canvas.cell[r * COLS + c] = 0;
    }
    put(canvas, 2, 3, SLASH);
    put(canvas, 3, 2, SLASH | SEG_BOTTOM);
    put(canvas, 3, 3, SEG_BOTTOM);
    put(canvas, 4, 3, SLASH);
  }
}

void drawNow(Canvas& canvas, const Weather& w, uint32_t ms) {
  drawPicture(canvas, w, ms);
  const int value = rounded(w.temperature);
  const int size = abs(value) > 99 ? 99 : abs(value);
  // From the right: degree sign, ones, tens, minus
  canvas.cell[COLS - 1] = DEGREE;
  drawBigDigit(canvas, 12, size % 10);
  int left = 12;
  if (size >= 10) drawBigDigit(canvas, left = 8, size / 10);
  if (value < 0) canvas.cell[2 * COLS + left - 1] = MIDDLE;
}

void drawDetails(Canvas& canvas, const Weather& w, const char* place, uint32_t ms) {
  char text[2 * COLS];
  char name[128];
  uint16_t cells[128];
  toDisplayText(place, name, sizeof(name));
  const int count = layoutText(name, cells, 128);
  if (count > COLS) {
    canvas.drawCells(0, cells, count, scrollOffset(count, ms, SCROLL_HOLD_MS, SCROLL_STEP_MS));
  } else {
    canvas.drawCentered(0, name);
  }
  snprintf(text, sizeof(text), "%.1f^ %s", static_cast<double>(w.temperature), describeWeather(w.code));
  line(canvas, 2, text);
  snprintf(text, sizeof(text), "WIND %d KM/H", w.wind);
  line(canvas, 3, text);
  snprintf(text, sizeof(text), tr("HUMIDITY %d%%", "FEUCHTE %d%%"), w.humidity);
  line(canvas, 4, text);
}

void drawDays(Canvas& canvas, const Weather& w) {
  static const char* const DAYS[][2] = {{"SUN", "SO"}, {"MON", "MO"}, {"TUE", "DI"}, {"WED", "MI"},
                                        {"THU", "DO"}, {"FRI", "FR"}, {"SAT", "SA"}};
  line(canvas, 0, tr("DAY   ^C    RAIN", "TAG   ^C   REGEN"));
  for (int i = 0; i < Weather::DAYS; i++) {
    const Weather::Day& day = w.days[i];
    char text[4 * COLS];
    snprintf(text, sizeof(text), "%-4s%3d/%-3d%4d%%", DAYS[day.weekday][german], day.low, day.high, day.rain);
    canvas.drawText(2 + i, text);
  }
}

// ---- The next 16 hours, one digit each ----

constexpr int GRAPH_STEPS = 9;  // three rows
constexpr uint32_t REVEAL_MS = 60;

void graphStep(Canvas& canvas, int col, int step) {
  static constexpr uint16_t STEP[3] = {SEG_BOTTOM, MIDDLE, SEG_TOP};
  canvas.cell[(3 - step / 3) * COLS + col] |= STEP[step % 3];
}

void drawHourMarks(Canvas& canvas, const Weather& w) {
  for (int c = 0; c < COLS; c += 4) {
    const int hour = (w.firstHour + c) % 24;
    canvas.cell[4 * COLS + c] = FONT['0' + hour / 10];
    canvas.cell[4 * COLS + c + 1] = FONT['0' + hour % 10];
  }
}

void drawTemperatures(Canvas& canvas, const Weather& w, uint32_t ms) {
  int low = w.hourTemperature[0], high = low;
  for (int t : w.hourTemperature) {
    if (t < low) low = t;
    if (t > high) high = t;
  }
  char text[2 * COLS];
  snprintf(text, sizeof(text), tr("%d TO %d^C", "%d BIS %d^C"), low, high);
  line(canvas, 0, text);
  drawHourMarks(canvas, w);
  const int span = high - low < 4 ? 4 : high - low;  // small changes stay small
  int last = -1;
  for (int c = 0; c < COLS && c * REVEAL_MS <= ms; c++) {
    const int step = (w.hourTemperature[c] - low) * (GRAPH_STEPS - 1) / span;
    graphStep(canvas, c, step);
    // Uprights join the steps to one line
    for (int s = last < step ? last : step; last >= 0 && s < (last < step ? step : last); s++) {
      if (s % 3 < 2) canvas.cell[(3 - s / 3) * COLS + c] |= s % 3 ? SEG_LEFT_UP : SEG_LEFT_LOW;
    }
    last = step;
  }
}

int highestRain(const Weather& w) {
  int high = 0;
  for (int r : w.hourRain) high = r > high ? r : high;
  return high;
}

void drawRainChance(Canvas& canvas, const Weather& w, uint32_t ms) {
  char text[2 * COLS];
  snprintf(text, sizeof(text), tr("RAIN MAX %d%%", "REGEN MAX %d%%"), highestRain(w));
  line(canvas, 0, text);
  drawHourMarks(canvas, w);
  for (int c = 0; c < COLS && c * REVEAL_MS <= ms; c++) {
    const int height = (w.hourRain[c] * GRAPH_STEPS + 50) / 100;
    for (int s = 0; s < height && s < GRAPH_STEPS; s++) graphStep(canvas, c, s);
  }
}

}  // namespace

int weatherPages(const Weather& weather) { return highestRain(weather) >= 10 ? 5 : 4; }

void drawWeather(Canvas& canvas, const Weather& weather, const char* place, uint32_t elapsedMs) {
  const uint32_t page = elapsedMs / WEATHER_PAGE_MS % weatherPages(weather);
  const uint32_t ms = elapsedMs % WEATHER_PAGE_MS;
  canvas.clear();
  switch (page) {
    case 0: drawNow(canvas, weather, ms); break;
    case 1: drawDetails(canvas, weather, place, ms); break;
    case 2: drawTemperatures(canvas, weather, ms); return;  // builds up by itself
    case 3: drawDays(canvas, weather); break;
    default: drawRainChance(canvas, weather, ms); return;
  }
  decrypt(canvas, ms, DECRYPT_MS, elapsedMs / WEATHER_PAGE_MS + 1);
}
