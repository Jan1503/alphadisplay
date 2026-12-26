#pragma once
// Weather data and its pages on the display, no hardware.
#include <stddef.h>
#include <stdint.h>

#include "Canvas.h"

struct Weather {
  static constexpr int HOURS = COLS;  // one digit per hour
  static constexpr int DAYS = 3;
  struct Day {
    int low, high;
    int rain;     // chance in percent
    int weekday;  // 0 = Sunday
  };
  float temperature;  // degrees Celsius
  int humidity;       // percent
  int wind;           // km/h
  int code;           // WMO weather code
  bool day;           // the sun is up
  int firstHour;
  int hourTemperature[HOURS];
  int hourRain[HOURS];  // chance in percent
  Day days[DAYS];
};

// Path of the request to api.open-meteo.com. The position is rounded to about 1 km.
void weatherPath(char* out, size_t size, float latitude, float longitude);
// Reads the answer; false if something is missing, then out is unchanged.
bool parseWeather(const char* json, Weather& out);
// Short text for a WMO code, at most 8 characters
const char* describeWeather(int code);

constexpr uint32_t WEATHER_PAGE_MS = 8000;
int weatherPages(const Weather& weather);
// place: UTF-8
void drawWeather(Canvas& canvas, const Weather& weather, const char* place, uint32_t elapsedMs);
