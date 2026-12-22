// Tests of the hardware-independent logic, run on a PC. See README.
#include <math.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>

#include "../../src/Effects.h"
#include "../../src/Font.h"
#include "../../src/Canvas.h"
#include "../../src/Spectrum.h"

static int failures = 0;
#define CHECK(cond) \
  do { if (!(cond)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #cond); } } while (0)

static bool converts(const char* in, const char* expected) {
  char out[128];
  toDisplayText(in, out, sizeof(out));
  if (strcmp(out, expected) != 0) printf("  '%s' instead of '%s'\n", out, expected);
  return strcmp(out, expected) == 0;
}

static void testText() {
  CHECK(converts("Für Elise", "FUER ELISE"));
  CHECK(converts("Größe ÄÖÜ ß", "GROESSE AEOEUE SS"));
  CHECK(converts("Beyoncé – Déjà Vu", "BEYONCE - DEJA VU"));
  CHECK(converts("Sigur Rós ÿ Þ", "SIGUR ROS Y TH"));
  CHECK(converts("Dvořák Łódź Šž ĳ ſ", "DVORAK LODZ SZ J S"));
  CHECK(converts("Don’t „Stop“ …", "DON'T \"STOP\" ..."));
  CHECK(converts("日本", "??"));
  CHECK(converts("a\xC3", "A?"));          // truncated UTF-8
  CHECK(converts("\xFF\x80z", "??Z"));     // invalid bytes
  CHECK(converts("", ""));

  // Very long titles must not leave the buffer
  char longText[1001];
  memset(longText, 'x', 1000);
  longText[1000] = 0;
  char buffer[24];
  memset(buffer, 0x55, sizeof(buffer));
  toDisplayText(longText, buffer, 16);
  CHECK(strlen(buffer) == 15);
  CHECK(buffer[16] == 0x55);
  // Multi-character replacement right at the limit
  toDisplayText("aaaä", buffer, 5);
  CHECK(strcmp(buffer, "AAA") == 0);
}

static bool copies(const char* in, size_t size, const char* expected) {
  char out[64];
  copyUtf8(out, in, size);
  return strcmp(out, expected) == 0;
}

static void testCopy() {
  CHECK(copies("Hallo", 64, "Hallo"));
  CHECK(copies("a\nb\tc", 64, "abc"));
  CHECK(copies("aä", 3, "a"));  // ä no longer fits completely
  CHECK(copies("aä", 4, "aä"));
  CHECK(copies("€€", 5, "€"));
  CHECK(copies("", 1, ""));
}

static void testLayout() {
  uint16_t cells[8];
  CHECK(layoutText("A.B", cells, 8) == 2);
  CHECK(cells[0] == (FONT['A'] | SEG_DOT) && cells[1] == FONT['B']);
  CHECK(layoutText("A...", cells, 8) == 3);
  CHECK(cells[1] == SEG_DOT && cells[2] == SEG_DOT);
  CHECK(layoutText(".A", cells, 8) == 2);
  CHECK(layoutText("ABCDEFGHIJ", cells, 8) == 8);
  CHECK(layoutText("ABCDEFGH.", cells, 8) == 8 && (cells[7] & SEG_DOT));

  // All fixed screen texts must take exactly 16 cells and keep a gap next to the frame
  const char* lines[] = {
      "* ALPHADISPLAY *", "* ------------ *", "* (c) J.R.W. 2023 *", "* BT-STACK 3.00 *",
      "* FIRMWARE 4.00 *", "* CONNECT YOUR *", "* DEVICE USING *", "* BLUETOOTH.... *",
      "* WAITING...... *", "*  CONNECTION  *", "*  SUCCESSFUL  *", "*   READY TO   *",
      "*     PLAY     *", "*     LOST     *", "*    TRY TO    *", "*  RECONNECT... *"};
  uint16_t wide[64];
  for (const char* line : lines) {
    const int n = layoutText(line, wide, 64);
    if (n != COLS) printf("  %d cells: %s\n", n, line);
    CHECK(n == COLS);
    CHECK(wide[1] == 0 && wide[COLS - 2] == 0);
  }
}

static void testFrame() {
  Canvas f;
  uint16_t cells[20];
  for (int i = 0; i < 20; i++) cells[i] = i + 1;
  f.drawCells(1, cells, 20, 6);
  CHECK(f.cell[16] == 7 && f.cell[16 + 13] == 20 && f.cell[16 + 14] == 0);
  CHECK(f.cell[15] == 0 && f.cell[32] == 0);
  f.drawCells(7, cells, 20);  // out of range: no effect
  f.clear();

  // Bars match the old drawBand() step by step
  for (int h = 0; h <= BAR_STEPS; h++) {
    f.clear();
    f.drawBar(3, h);
    int bits = 0;
    for (uint16_t c : f.cell) bits += __builtin_popcount(c);
    CHECK(bits == h / 3 * 4 + (h % 3 == 1 ? 1 : h % 3 == 2 ? 3 : 0));
  }
  CHECK(f.cell[3] == 0b1001000010001000 && f.cell[64 + 3] == 0b1001000010001000);
  f.clear();
  f.drawBar(0, 1, 15);
  CHECK(f.cell[64] == 1u << 12 && f.cell[0] == 1u << 15 && f.cell[16] == 0);
}

static void testCentered() {
  Canvas c;
  c.drawCentered(1, "20:15:42");
  CHECK(c.cell[16 + 3] == 0 && c.cell[16 + 4] == FONT['2'] && c.cell[16 + 11] == FONT['2']);
  CHECK(c.cell[16 + 12] == 0);
  c.drawCentered(3, "192.168.178.123");  // the longest address fits
  int used = 0;
  for (int i = 0; i < COLS; i++) used += c.cell[48 + i] != 0;
  CHECK(used == 12);
  uint16_t cells[3] = {1, 2, 3};  // the ticker enters from the right
  c.drawCells(0, cells, 3, -COLS);
  CHECK(c.cell[15] == 0);
  c.drawCells(0, cells, 3, 1 - COLS);
  CHECK(c.cell[15] == 1 && c.cell[14] == 0);
}

static void testScroll() {
  CHECK(scrollOffset(16, 99999, 2000, 300) == 0);
  CHECK(scrollOffset(20, 1999, 2000, 300) == 0);
  CHECK(scrollOffset(20, 2300, 2000, 300) == 1);
  CHECK(scrollOffset(20, 2000 + 20 * 300, 2000, 300) == 20);  // scrolled out completely
  CHECK(scrollOffset(20, 2000 + 21 * 300, 2000, 300) == 0);   // from the start
}

static Spectrum spectrum;

static void sine(int16_t* out, float hz, float amplitude) {
  for (int i = 0; i < FFT_SIZE; i++) {
    out[i] = lrintf(amplitude * 32767.0f * sinf(6.2831853f * hz * i / 44100.0f));
  }
}

static void testSpectrum() {
  int16_t samples[FFT_SIZE];
  const float hz[] = {86, 129, 194, 280, 366, 480, 690, 950, 1300, 1850, 2500, 3500, 5000, 7000, 9700, 14000};
  for (int band = 0; band < COLS; band++) {
    sine(samples, hz[band], 1.0f);
    spectrum.analyze(samples);
    int loudest = 0;
    for (int b = 1; b < COLS; b++) if (spectrum.bandDb(b) > spectrum.bandDb(loudest)) loudest = b;
    if (loudest != band) printf("  %.0f Hz -> band %d instead of %d\n", hz[band], loudest, band);
    CHECK(loudest == band);
    CHECK(fabsf(spectrum.bandDb(band)) < 4.0f);  // full scale is about 0 dB
  }

  // Louder never means lower (the value used to overflow)
  int last = 0;
  for (float a = 0.0005f; a <= 1.0f; a *= 1.3f) {
    sine(samples, 1300, a);
    spectrum.reset();
    spectrum.analyze(samples);
    spectrum.animate(20);
    CHECK(spectrum.height(8) >= last && spectrum.height(8) <= BAR_STEPS);
    last = spectrum.height(8);
  }
  CHECK(last == BAR_STEPS);

  // At the end the bar falls smoothly, the peak holds longer
  spectrum.silence();
  spectrum.animate(20);
  CHECK(spectrum.height(8) >= BAR_STEPS - 1);
  for (int i = 0; i < 28; i++) spectrum.animate(20);
  CHECK(spectrum.height(8) == 0);
  Canvas f;
  spectrum.draw(f);
  CHECK(f.cell[64 + 8] & (1u << 12));  // baseline
  CHECK((f.cell[8] | f.cell[16 + 8]) != 0);  // peak still up
  for (int i = 0; i < 200; i++) spectrum.animate(20);
  f.clear();
  spectrum.draw(f);
  CHECK(f.cell[8] == 0 && f.cell[16 + 8] == 0 && f.cell[64 + 8] == 1u << 12);

  // Quiet music (about -34 dB) is boosted over time, noise is not
  spectrum.reset();
  sine(samples, 1300, 0.016f);
  spectrum.analyze(samples);
  spectrum.animate(20);
  const int before = spectrum.height(8);
  for (int i = 0; i < 1500; i++) {
    spectrum.analyze(samples);
    spectrum.animate(20);
  }
  CHECK(before <= 12 && spectrum.height(8) >= 14);
  sine(samples, 1300, 0.0001f);  // -80 dB
  for (int i = 0; i < 1500; i++) {
    spectrum.analyze(samples);
    spectrum.animate(20);
  }
  CHECK(spectrum.height(8) <= 3);

  memset(samples, 0, sizeof(samples));
  spectrum.reset();
  spectrum.analyze(samples);
  spectrum.animate(20);
  for (int b = 0; b < COLS; b++) CHECK(spectrum.height(b) == 0);
}

static int litSteps(const Canvas& c, int col) {
  int n = 0;
  for (int r = 0; r < ROWS; r++) {
    const uint16_t v = c.cell[r * COLS + col];
    n += !!(v & (1u << 12)) + !!(v & (1u << 7)) + !!(v & (1u << 15));
  }
  return n;
}

static void testEffects() {
  // Decrypt: blanks stay blank, the real text is there at the end
  Canvas target;
  target.drawText(0, "HALLO WELT");
  int lastWrong = COLS;
  for (uint32_t t = 0; t <= 900; t += 20) {
    Canvas c = target;
    decrypt(c, t, 900, 7);
    int wrong = 0;
    for (int i = 0; i < ROWS * COLS; i++) {
      if (!target.cell[i]) CHECK(c.cell[i] == 0);
      wrong += c.cell[i] != target.cell[i];
    }
    if (t == 0) CHECK(wrong >= 7);
    if (t == 900) CHECK(wrong == 0);
    CHECK(wrong <= lastWrong + 1);  // random hits may briefly look right
    lastWrong = wrong;
  }

  // Waveform: silence is the centre line, full scale uses the whole height
  int16_t samples[FFT_SIZE] = {};
  static Waveform wave;
  Canvas c;
  wave.analyze(samples, FFT_SIZE);
  wave.draw(c);
  for (int b = 0; b < COLS; b++) CHECK(litSteps(c, b) == 1 && (c.cell[2 * COLS + b] & (1u << 7)));
  for (float amplitude : {1.0f, 0.05f}) {  // quiet music is boosted
    sine(samples, 172, amplitude);
    for (int i = 0; i < 400; i++) wave.analyze(samples, FFT_SIZE);
    c.clear();
    wave.draw(c);
    bool top = false, bottom = false;
    for (int b = 0; b < COLS; b++) {
      CHECK(litSteps(c, b) >= 1);
      top |= !!(c.cell[b] & (1u << 15));
      bottom |= !!(c.cell[64 + b] & (1u << 12));
    }
    CHECK(top && bottom);
  }
  for (int16_t& s : samples) s = -32768;  // extreme value without zero crossing
  wave.analyze(samples, FFT_SIZE);
  wave.draw(c);

  // Spectrum styles at full scale and silence
  sine(samples, 1300, 1.0f);
  spectrum.reset();
  spectrum.analyze(samples);
  spectrum.animate(20);
  c.clear();
  spectrum.draw(c, SpectrumStyle::Mirror);
  CHECK(litSteps(c, 8) == BAR_STEPS && litSteps(c, 0) == 1);
  c.clear();
  spectrum.draw(c, SpectrumStyle::Dots);
  CHECK(litSteps(c, 8) == 1 && (c.cell[8] & (1u << 15)) && litSteps(c, 0) == 1);
}

static void testBoot() {
  int most = 0;
  for (uint32_t t = 0; t <= BOOT_MS + 40; t += 5) {
    Canvas c;
    drawBoot(c, t);
    int lit = 0;
    for (uint16_t cell : c.cell) lit += __builtin_popcount(cell);
    if (lit > most) most = lit;
    if (t == 2500 || t == 4500) {
      Canvas text;
      text.drawCentered(1, "ALPHADISPLAY");
      text.drawCentered(2, "------------");
      text.drawCentered(3, "BLUETOOTH AUDIO");
      text.drawCentered(4, "(C) J.R.W. 2023");
      CHECK(memcmp(c.cell, text.cell, sizeof(c.cell)) == 0);
    }
    if (t >= BOOT_MS) CHECK(lit == 0);  // ends completely dark
  }
  printf("Boot animation: %d segments at most\n", most);
  CHECK(most < 300);  // power supply
}

int main() {
  testText();
  testCopy();
  testLayout();
  testFrame();
  testCentered();
  testScroll();
  testSpectrum();
  testEffects();
  testBoot();
  printf(failures ? "%d failures\n" : "All tests passed\n", failures);
  return failures != 0;
}
