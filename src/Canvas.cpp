#include "Canvas.h"

#include <string.h>

#include "Font.h"

void Canvas::clear() { memset(cell, 0, sizeof(cell)); }

void Canvas::clearRow(int row) {
  if (row < 0 || row >= ROWS) return;
  memset(&cell[row * COLS], 0, COLS * sizeof(cell[0]));
}

void Canvas::drawCells(int row, const uint16_t* cells, int count, int offset) {
  if (row < 0 || row >= ROWS) return;
  for (int col = 0; col < COLS; col++) {
    const int i = col + offset;
    cell[row * COLS + col] = (i >= 0 && i < count) ? cells[i] : 0;
  }
}

void Canvas::drawText(int row, const char* text) {
  uint16_t cells[COLS];
  drawCells(row, cells, layoutText(text, cells, COLS));
}

void Canvas::drawCentered(int row, const char* text) {
  uint16_t cells[COLS];
  const int count = layoutText(text, cells, COLS);
  drawCells(row, cells, count, -((COLS - count) / 2));
}

void Canvas::setStep(int col, int step) {
  // Steps per row from the bottom: bottom, middle and top bars
  static constexpr uint16_t STEP[3] = {1u << 12, (1u << 7) | (1u << 3), 1u << 15};
  if (col < 0 || col >= COLS || step < 0 || step >= BAR_STEPS) return;
  cell[(ROWS - 1 - step / 3) * COLS + col] |= STEP[step % 3];
}

void Canvas::drawBar(int col, int height, int peak) {
  for (int s = 0; s < height; s++) setStep(col, s);
  if (peak > 0) setStep(col, peak - 1);
}

void Canvas::drawLevel(int row, int halves) {
  if (row < 0 || row >= ROWS) return;
  for (int c = 0; c < COLS; c++) {
    if (halves > 2 * c) cell[row * COLS + c] |= SEG_LEFT_UP | SEG_LEFT_LOW;
    if (halves > 2 * c + 1) cell[row * COLS + c] |= SEG_VERT_UP | SEG_VERT_LOW;
  }
}

void Canvas::plot(float x, float y) {
  struct Spot {
    float x, y;
    uint16_t segment;
  };
  static constexpr Spot SPOTS[] = {
      {0.50f, 0.00f, SEG_TOP},          {0.50f, 1.00f, SEG_BOTTOM},
      {0.00f, 0.25f, SEG_LEFT_UP},      {0.00f, 0.75f, SEG_LEFT_LOW},
      {1.00f, 0.25f, SEG_RIGHT_UP},     {1.00f, 0.75f, SEG_RIGHT_LOW},
      {0.25f, 0.50f, SEG_MID_LEFT},     {0.75f, 0.50f, SEG_MID_RIGHT},
      {0.50f, 0.25f, SEG_VERT_UP},      {0.50f, 0.75f, SEG_VERT_LOW},
      {0.25f, 0.25f, SEG_DIAG_LEFT_UP}, {0.25f, 0.75f, SEG_DIAG_LEFT_LOW},
      {0.75f, 0.25f, SEG_DIAG_RIGHT_UP}, {0.75f, 0.75f, SEG_DIAG_RIGHT_LOW}};
  if (!(x >= 0.0f && x < COLS && y >= 0.0f && y < ROWS)) return;
  const int col = static_cast<int>(x);
  const int row = static_cast<int>(y);
  uint16_t best = 0;
  float bestDistance = 1e9f;
  for (const Spot& s : SPOTS) {
    const float dx = x - col - s.x;
    const float dy = (y - row - s.y) * 1.6f;  // digits are taller than wide
    const float distance = dx * dx + dy * dy;
    if (distance < bestDistance) {
      bestDistance = distance;
      best = s.segment;
    }
  }
  cell[row * COLS + col] |= best;
}

int layoutText(const char* text, uint16_t* cells, int maxCells) {
  int n = 0;
  for (; *text; text++) {
    const uint8_t c = static_cast<uint8_t>(*text);
    if (c == '.' && n > 0 && !(cells[n - 1] & SEG_DOT)) {
      cells[n - 1] |= SEG_DOT;
      continue;
    }
    if (n == maxCells) break;
    if (c == '.') {
      cells[n++] = SEG_DOT;
    } else {
      cells[n++] = (c >= 32 && c < 128) ? FONT[c] : 0;
    }
  }
  return n;
}

namespace {

// Reads one character and advances p. Broken sequences yield 0xFFFD.
uint32_t nextCodepoint(const uint8_t*& p) {
  const uint8_t c = *p++;
  if (c < 0x80) return c;
  int extra;
  uint32_t cp;
  if ((c & 0xE0) == 0xC0) {
    extra = 1;
    cp = c & 0x1F;
  } else if ((c & 0xF0) == 0xE0) {
    extra = 2;
    cp = c & 0x0F;
  } else if ((c & 0xF8) == 0xF0) {
    extra = 3;
    cp = c & 0x07;
  } else {
    return 0xFFFD;
  }
  while (extra--) {
    if ((*p & 0xC0) != 0x80) return 0xFFFD;  // also covers truncated text
    cp = (cp << 6) | (*p++ & 0x3F);
  }
  return cp;
}

const char* transliterate(uint32_t cp, char* one) {
  one[1] = 0;
  if (cp < 0x20) return "";
  if (cp < 0x80) {
    one[0] = (cp >= 'a' && cp <= 'z') ? cp - 32 : cp;
    return one;
  }
  switch (cp) {
    case 0xC4: case 0xE4: case 0xC6: case 0xE6: return "AE";
    case 0xD6: case 0xF6: case 0x152: case 0x153: return "OE";
    case 0xDC: case 0xFC: return "UE";
    case 0xDF: case 0x1E9E: return "SS";
    case 0xDE: case 0xFE: return "TH";
    case 0xA0: return " ";
    case 0xAB: case 0xBB: case 0x201C: case 0x201D: case 0x201E: return "\"";
    case 0xB4: case 0x2018: case 0x2019: case 0x201A: return "'";
    case 0xD7: return "X";
    case 0xF7: return "/";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: return "-";
    case 0x2026: return "...";
    case 0x200B: case 0x200D: case 0xFE0F: case 0xFEFF: return "";
  }
  // Base letters for U+00C0..U+00FF and U+0100..U+017F
  static const char LATIN1[] =
      "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
  static const char LATIN_A[] =
      "AAAAAACCCCCCCCDDDDEEEEEEEEEEGGGGGGGGHHHHIIIIIIIIIIJJJJKKKLLLLLLL"
      "LLLNNNNNNNNNOOOOOOOORRRRRRSSSSSSSSTTTTTTUUUUUUUUUUUUWWYYYZZZZZZS";
  static_assert(sizeof(LATIN1) == 64 + 1, "LATIN1");
  static_assert(sizeof(LATIN_A) == 128 + 1, "LATIN_A");
  if (cp >= 0xC0 && cp <= 0xFF) {
    one[0] = LATIN1[cp - 0xC0];
  } else if (cp >= 0x100 && cp <= 0x17F) {
    one[0] = LATIN_A[cp - 0x100];
  } else {
    one[0] = '?';
  }
  return one;
}

}  // namespace

void toDisplayText(const char* utf8, char* dst, size_t dstSize) {
  if (dstSize == 0) return;
  size_t n = 0;
  const uint8_t* p = reinterpret_cast<const uint8_t*>(utf8);
  while (*p) {
    char one[2];
    const char* s = transliterate(nextCodepoint(p), one);
    const size_t len = strlen(s);
    if (n + len >= dstSize) break;
    memcpy(dst + n, s, len);
    n += len;
  }
  dst[n] = 0;
}

void copyUtf8(char* dst, const char* src, size_t dstSize) {
  if (dstSize == 0) return;
  size_t n = 0;
  while (*src) {
    size_t len = 1;
    while ((static_cast<uint8_t>(src[len]) & 0xC0) == 0x80) len++;
    if (n + len >= dstSize) break;
    if (static_cast<uint8_t>(*src) >= 0x20) {
      memcpy(dst + n, src, len);
      n += len;
    }
    src += len;
  }
  dst[n] = 0;
}

int scrollOffset(int cellCount, uint32_t elapsedMs, uint32_t holdMs, uint32_t stepMs) {
  if (cellCount <= COLS) return 0;
  const uint32_t t = elapsedMs % (holdMs + (cellCount + 1) * stepMs);
  return t < holdMs ? 0 : static_cast<int>((t - holdMs) / stepMs);
}
