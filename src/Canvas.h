#pragma once
// Frame content (5 rows x 16 digits) and pure drawing logic, no hardware.
#include <stddef.h>
#include <stdint.h>

constexpr int ROWS = 5;
constexpr int COLS = 16;
constexpr int BAR_STEPS = 15;  // 3 steps per row

struct Canvas {
  uint16_t cell[ROWS * COLS] = {};

  void clear();
  void clearRow(int row);
  // Draws prepared cells; offset > 0 moves the text to the left.
  void drawCells(int row, const uint16_t* cells, int count, int offset = 0);
  void drawText(int row, const char* text);
  void drawCentered(int row, const char* text);
  // Turns on a single step, 0 = bottom
  void setStep(int col, int step);
  // height: 0..BAR_STEPS, peak: step of the peak marker (1..BAR_STEPS, 0 = off)
  void drawBar(int col, int height, int peak = 0);
  // Horizontal bar, 0..2 * COLS half digits long
  void drawLevel(int row, int halves);
  // Turns on the segment closest to a point; x: 0..COLS, y: 0..ROWS (downwards)
  void plot(float x, float y);
};

// Converts ASCII text to cells. A dot takes no cell of its own but sets the
// decimal point of the previous character. Returns the number of cells.
int layoutText(const char* text, uint16_t* cells, int maxCells);

// UTF-8 -> displayable upper-case ASCII (AE/OE/UE/SS, accents removed).
// dst is always null-terminated.
void toDisplayText(const char* utf8, char* dst, size_t dstSize);

// Copies UTF-8 without control characters, truncating at character boundaries only.
void copyUtf8(char* dst, const char* src, size_t dstSize);

// Scroll offset after elapsedMs; 0 if the text fits.
int scrollOffset(int cellCount, uint32_t elapsedMs, uint32_t holdMs, uint32_t stepMs);
