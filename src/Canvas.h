#pragma once
// Bildinhalt (5 Zeilen x 16 Stellen) und reine Zeichenlogik, ohne Hardware.
#include <stddef.h>
#include <stdint.h>

constexpr int ROWS = 5;
constexpr int COLS = 16;
constexpr int BAR_STEPS = 15;  // 3 Stufen je Zeile

struct Canvas {
  uint16_t cell[ROWS * COLS] = {};

  void clear();
  void clearRow(int row);
  // Schreibt bereits gesetzte Zellen; offset > 0 schiebt den Text nach links.
  void drawCells(int row, const uint16_t* cells, int count, int offset = 0);
  void drawText(int row, const char* text);
  // Einzelne Stufe einschalten, 0 = ganz unten
  void setStep(int col, int step);
  // height: 0..BAR_STEPS, peak: Stufe der Spitzenanzeige (1..BAR_STEPS, 0 = aus)
  void drawBar(int col, int height, int peak = 0);
};

// Setzt ASCII-Text in Zellen um. Ein Punkt belegt keine eigene Zelle, sondern
// den Dezimalpunkt des vorigen Zeichens. Liefert die Anzahl der Zellen.
int layoutText(const char* text, uint16_t* cells, int maxCells);

// UTF-8 -> darstellbares ASCII in Grossbuchstaben (AE/OE/UE/SS, Akzente weg).
// dst ist immer nullterminiert.
void toDisplayText(const char* utf8, char* dst, size_t dstSize);

// Verschiebung der Laufschrift nach elapsedMs; 0, wenn der Text passt.
int scrollOffset(int cellCount, uint32_t elapsedMs, uint32_t holdMs, uint32_t stepMs);
