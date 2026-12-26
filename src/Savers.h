#pragma once
// Screensavers for the time without music, no hardware.
#include <stdint.h>

#include "Canvas.h"
#include "Random.h"

// Characters rain down and decay into single segments.
class MatrixRain {
 public:
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;

 private:
  struct Drop {
    float head, speed;
    int length;
  };
  void restart(Drop& drop);
  Random random_;
  Drop drops_[COLS] = {};
  uint32_t ms_ = 0;
};

// Flight through a field of stars.
class Starfield {
 public:
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;

 private:
  static constexpr int COUNT = 22;
  struct Star {
    float x, y, z;
  };
  void restart(Star& star);
  Random random_;
  Star stars_[COUNT] = {};
};

// Crawls along single segments and eats decimal points.
class Snake {
 public:
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;
  int length() const { return length_; }

 private:
  // Grid of the segment ends: a digit is one step wide and two steps high
  static constexpr int WIDTH = COLS + 1;
  static constexpr int HEIGHT = 2 * ROWS + 1;
  static constexpr int NODES = WIDTH * HEIGHT;
  static constexpr int MAX_LENGTH = 60;
  void hatch();
  void placeFood();
  void step();
  bool occupied(int node) const;
  int neighbour(int node, int direction) const;  // -1 at the border
  int findStep();

  Random random_;
  uint8_t body_[MAX_LENGTH] = {};  // nodes, head first
  int length_ = 0;
  int grow_ = 0;
  int food_ = 0;
  uint32_t stepMs_ = 0;
  uint32_t deadMs_ = 0;  // > 0: blinks until it hatches again
  uint32_t ms_ = 0;
  uint8_t from_[NODES] = {};
  uint8_t queue_[NODES] = {};
};

// Both use quarter digits as pixels.
constexpr int PIXELS_X = 2 * COLS;
constexpr int PIXELS_Y = 2 * ROWS;

class Fire {
 public:
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;

 private:
  Random random_;
  uint8_t heat_[PIXELS_Y][PIXELS_X] = {};
  uint32_t stepMs_ = 0;
};

// Conway's Game of Life on a wrapped field. Starts anew when it gets boring.
class Life {
 public:
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const;
  void set(int x, int y, bool alive) { alive_[y][x] = alive; }
  bool get(int x, int y) const { return alive_[y][x]; }
  void step();

 private:
  static constexpr int MEMORY = 12;
  void populate();
  Random random_;
  bool alive_[PIXELS_Y][PIXELS_X] = {};
  uint32_t seen_[MEMORY] = {};  // fingerprints of the last generations
  int generation_ = 0;
  int boring_ = 0;
  uint32_t stepMs_ = 0;
};

// Small animated pictures made of characters and pixels.
class AsciiArt {
 public:
  static constexpr int PICTURES = 8;
  static constexpr uint32_t PICTURE_MS = 7500;
  void start(uint32_t seed);
  void animate(uint32_t dtMs);
  void draw(Canvas& canvas) const { drawPicture(canvas, picture_, ms_); }
  static void drawPicture(Canvas& canvas, int picture, uint32_t ms);

 private:
  int picture_ = 0;
  uint32_t ms_ = 0;
};

// Shaking bell, takes turns with the big clock
void drawAlarm(Canvas& canvas, uint32_t ms, int hour, int minute);

// Digit across all five rows, three columns wide
void drawBigDigit(Canvas& canvas, int left, int digit);

// Hours and minutes across all five rows
void drawBigClock(Canvas& canvas, int hour, int minute, bool colon);
