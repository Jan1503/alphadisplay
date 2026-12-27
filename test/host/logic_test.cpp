// Tests of the hardware-independent logic, run on a PC. See README.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <initializer_list>

#include "../../src/Alarm.h"
#include "../../src/Canvas.h"
#include "../../src/Effects.h"
#include "../../src/FirmwareMark.h"
#include "../../src/Font.h"
#include "../../src/CoverArt.h"
#include "../../src/Progress.h"
#include "../../src/Savers.h"
#include "../../src/Spectrum.h"
#include "../../src/State.h"
#include "../../src/Visuals.h"
#include "../../src/Language.h"
#include "../../src/News.h"
#include "../../src/Weather.h"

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

static int litCount(const Canvas& c) {
  int lit = 0;
  for (uint16_t cell : c.cell) lit += __builtin_popcount(cell);
  return lit;
}

static void testPlot() {
  Canvas c;
  c.plot(-0.1f, 1);
  c.plot(COLS, 1);
  c.plot(1, ROWS);
  c.plot(NAN, 1);
  CHECK(litCount(c) == 0);
  c.plot(3.5f, 2.01f);
  CHECK(c.cell[2 * COLS + 3] == SEG_TOP);
  c.plot(15.99f, 4.75f);
  CHECK(c.cell[4 * COLS + 15] == SEG_RIGHT_LOW);
  c.clear();
  c.drawLevel(1, 2 * COLS + 5);
  CHECK(litCount(c) == 4 * COLS);
  c.clear();
  c.drawLevel(1, 3);
  CHECK(litCount(c) == 6 && !c.cell[COLS + 2]);
}

static void testNight() {
  CHECK(inPeriod(23 * 60, 1320, 420) && inPeriod(0, 1320, 420) && inPeriod(419, 1320, 420));
  CHECK(!inPeriod(420, 1320, 420) && !inPeriod(720, 1320, 420));
  CHECK(inPeriod(600, 600, 660) && !inPeriod(660, 600, 660) && !inPeriod(600, 600, 600));
}

static void testFlap() {
  Canvas target;
  target.drawText(0, "HALLO WELT 123.-");
  target.drawText(4, "ABCDEFGHIJKLMNOP");
  for (uint32_t t = 0; t <= FLAP_MS; t += 5) {
    Canvas c = target;
    splitFlap(c, t);
    for (int i = 0; i < ROWS * COLS; i++) if (!target.cell[i]) CHECK(c.cell[i] == 0);
    if (t == 0) CHECK(litCount(c) < 20);
    if (t >= FLAP_MS - 30) CHECK(memcmp(c.cell, target.cell, sizeof(c.cell)) == 0);
  }
  Canvas c;
  drawVolume(c, 0);
  CHECK(c.cell[2 * COLS] == 0 && c.cell[3] != 0);
  drawVolume(c, 50);
  CHECK(c.cell[2 * COLS + 7] != 0 && c.cell[2 * COLS + 8] == 0);
  drawVolume(c, 100);
  CHECK(c.cell[3 * COLS + 15] == (SEG_LEFT_UP | SEG_LEFT_LOW | SEG_VERT_UP | SEG_VERT_LOW));
}

// Runs a saver for ten minutes; it must never stay dark or stand still.
template <class T>
static void runSaver(const char* name, uint32_t maxDarkMs, uint32_t maxStillMs) {
  static T saver;
  for (uint32_t seed : {0u, 1u, 0xFFFFFFFFu}) {
    saver.start(seed);
    Canvas last;
    uint32_t dark = 0, still = 0, longestDark = 0, longestStill = 0;
    int most = 0;
    for (uint32_t t = 0; t < 600000; t += 20) {
      Canvas c;
      saver.animate(20);
      saver.draw(c);
      for (uint16_t cell : c.cell) CHECK(!(cell & 1));
      const int lit = litCount(c);
      most = std::max(most, lit);
      dark = lit ? 0 : dark + 20;
      still = memcmp(c.cell, last.cell, sizeof(c.cell)) ? 0 : still + 20;
      longestDark = std::max(longestDark, dark);
      longestStill = std::max(longestStill, still);
      last = c;
    }
    printf("%s: %d segments at most, dark %u ms, still %u ms\n", name, most, longestDark, longestStill);
    CHECK(longestDark <= maxDarkMs && longestStill <= maxStillMs);
  }
}

static void testSavers() {
  runSaver<MatrixRain>("Matrix", 2000, 2000);
  runSaver<Starfield>("Stars", 100, 1000);
  runSaver<Snake>("Snake", 200, 500);
  runSaver<Fire>("Fire", 60, 200);
  runSaver<Life>("Life", 400, 3000);

  runSaver<AsciiArt>("ASCII art", 1200, 2500);

  static Snake snake;
  snake.start(5);
  int longest = 0;
  for (int i = 0; i < 30000; i++) {
    snake.animate(20);
    longest = std::max(longest, snake.length());
    CHECK(snake.length() <= 60);
  }
  printf("Snake: grew to %d\n", longest);
  CHECK(longest >= 30);

  static Life life;  // a blinker turns, also across the border
  for (int y = 0; y < PIXELS_Y; y++) for (int x = 0; x < PIXELS_X; x++) life.set(x, y, false);
  life.set(PIXELS_X - 1, 0, true);
  life.set(0, 0, true);
  life.set(1, 0, true);
  life.step();
  CHECK(life.get(0, 0) && life.get(0, 1) && life.get(0, PIXELS_Y - 1) && !life.get(1, 0));
  life.step();
  CHECK(life.get(PIXELS_X - 1, 0) && life.get(1, 0) && !life.get(0, 1));

  Canvas clock;
  drawBigClock(clock, 20, 48, true);
  int blocks = 0;
  for (uint16_t cell : clock.cell) blocks += cell == SEG_ALL;
  CHECK(blocks == 11 + 12 + 9 + 13);
  CHECK(clock.cell[COLS + 7] && clock.cell[3 * COLS + 8] && !clock.cell[2 * COLS + 7]);
}

static void testVisuals() {
  // 120 beats per minute over a steady bass
  BeatDetector beats;
  int found = 0;
  for (int t = 0; t < 10000; t += 20) {
    const float power = 0.01f + (t % 500 < 100 ? 0.1f * (1 - t % 500 / 100.0f) : 0);
    if (beats.update(power, 20) && t >= 1000) found++;
  }
  CHECK(found >= 17 && found <= 18);
  beats.reset();
  found = 0;
  for (int t = 0; t < 10000; t += 20) found += beats.update(0.05f, 20);
  CHECK(found <= 1);
  for (int t = 0; t < 1000; t += 20) CHECK(!beats.update(t % 100 ? 0 : 1e-6f, 20));

  BassRings rings;
  Canvas c;
  rings.beat();
  bool corner = false;
  for (int t = 0; t < 1500; t += 20) {
    rings.animate(20, 0);
    c.clear();
    rings.draw(c);
    corner |= c.cell[0] != 0;
  }
  CHECK(corner && litCount(c) <= 16);  // ran out, only the core may be left

  VuMeter vu;
  Canvas scale;
  scale.drawText(2, "-30  -20  -10  0");
  vu.animate(20, 0, 0);
  vu.draw(c = Canvas());
  CHECK(memcmp(c.cell, scale.cell, sizeof(c.cell)) == 0);
  vu.animate(20, 1.0f, 0.0251f);  // 0 and -16 dB, shown as 0 (limited) and -10
  c.clear();
  vu.draw(c);
  CHECK(c.cell[COLS + 15] && c.cell[3 * COLS + 10] && !c.cell[3 * COLS + 11]);
  for (int i = 0; i < 300; i++) vu.animate(20, 0, 0);
  c.clear();
  vu.draw(c);
  CHECK(memcmp(c.cell, scale.cell, sizeof(c.cell)) == 0);

  Waterfall fall;
  int heights[COLS] = {};
  heights[3] = BAR_STEPS;
  heights[4] = 99;
  heights[5] = -1;
  fall.animate(20, heights);
  heights[3] = heights[4] = 0;
  for (int i = 0; i < 26; i++) fall.animate(20, heights);  // four rows further down
  c.clear();
  fall.draw(c);
  CHECK(c.cell[4 * COLS + 3] == SEG_ALL && c.cell[4 * COLS + 4] == SEG_ALL && litCount(c) == 28);

  Fireworks fireworks;
  for (int i = 0; i < 20; i++) fireworks.launch(i);  // more than fit
  int most = 0;
  for (int t = 0; t < 1500; t += 20) {
    fireworks.animate(20);
    c.clear();
    fireworks.draw(c);
    most = std::max(most, litCount(c));
  }
  CHECK(most > 50 && litCount(c) == 0);
}

static void testProgress() {
  Progress p;
  CHECK(!p.known());
  p.run(true, 1000);
  p.report(UINT32_MAX, 1000);
  CHECK(!p.known());
  p.report(60000, 5000);
  CHECK(p.known() && p.at(7000) == 62000);
  p.durationMs = 61000;
  CHECK(p.at(7000) == 61000);  // never beyond the end
  p.durationMs = 200000;
  CHECK(p.running());
  p.run(false, 8000);
  CHECK(!p.running());
  CHECK(p.at(90000) == 63000);
  p.run(true, 90000);
  p.run(true, 91000);  // both phone events may report the same
  CHECK(p.at(92000) == 65000);
  p.newTrack(100000);
  CHECK(p.at(101000) == 1000 && p.durationMs == 0);
  p.report(500, 110000);  // position first, title afterwards
  p.newTrack(110200);
  CHECK(p.at(111000) == 1500);
  p.report(1000, UINT32_MAX - 499);  // millis() wraps
  CHECK(p.at(500) == 2000);

  Canvas c, text;
  drawProgress(c, 83000, 245000);
  text.drawText(3, "1.23          4.05");
  CHECK(memcmp(&c.cell[48], &text.cell[48], 32) == 0);
  CHECK(c.cell[64 + 4] == (SEG_LEFT_UP | SEG_LEFT_LOW | SEG_VERT_UP | SEG_VERT_LOW));
  CHECK(c.cell[64 + 5] == (SEG_MID_LEFT | SEG_MID_RIGHT) && c.cell[79] == c.cell[64 + 5]);
  drawProgress(c, 245000, 245000);
  CHECK(c.cell[79] == (SEG_LEFT_UP | SEG_LEFT_LOW | SEG_VERT_UP | SEG_VERT_LOW));
  drawProgress(c, 4000000000u, 4294967295u);
  c.clear();
  drawProgress(c, 3725000, 0);
  text.drawText(3, "1.02.05");
  CHECK(memcmp(&c.cell[48], &text.cell[48], 32) == 0 && c.cell[64] == 0);
  for (int percent = 0; percent <= 100; percent++) drawUpdate(c, percent);
  CHECK(c.cell[2 * COLS + 15] != 0);
}

static void testAlarm() {
  AlarmTimer timer;
  int rings = 0;
  for (int minute = 0; minute < 7 * 1440; minute++) {
    for (int i = 0; i < 5; i++) rings += timer.due(minute / 1440, minute % 1440, true, 420, 0x1F);
  }
  CHECK(rings == 5);
  CHECK(!timer.due(5, 420, true, 420, 0x1F) && !timer.due(0, 420, false, 420, 0x7F));
  CHECK(timer.due(6, 420, true, 420, 0x40) && !timer.due(6, 420, true, 420, 0x40));

  // Gets louder, never clips or jumps, block borders do not matter
  constexpr int RATE = 44100;
  static int16_t whole[2 * RATE * 4], part[2 * 256];
  renderChime(whole, RATE * 4, RATE * 20, RATE, 1.0f);
  int peak = 0, jump = 0;
  for (int i = 0; i < RATE * 4; i++) {
    CHECK(whole[2 * i] == whole[2 * i + 1]);
    peak = std::max(peak, abs(whole[2 * i]));
    if (i) jump = std::max(jump, abs(whole[2 * i] - whole[2 * i - 2]));
  }
  printf("Chime: peak %d, largest step %d\n", peak, jump);
  CHECK(peak > 12000 && peak < 21000 && jump < 5000);
  renderChime(part, 256, RATE * 20 + 512, RATE, 1.0f);
  CHECK(memcmp(part, &whole[1024], sizeof(part)) == 0);
  renderChime(part, 256, 1000, RATE, 0.01f);
  for (int16_t v : part) CHECK(abs(v) < 60);

  for (uint32_t t = 0; t < 10000; t += 20) {
    Canvas c;
    drawAlarm(c, t, 7, 0);
  }
}

static void testMark() {
  const char* text = "xx@Alph@Alphadisplay firmware@yy";
  FirmwareMark mark;
  for (const char* p = text; *p; p++) {  // split everywhere
    mark.feed(reinterpret_cast<const uint8_t*>(p), 1);
    CHECK(mark.found() == (p - text >= 29));
  }
  FirmwareMark other;
  other.feed(reinterpret_cast<const uint8_t*>("@Alphadisplay firmwar"), 21);
  CHECK(!other.found());
}

static void testCover() {
  using Action = CoverArt::Action;
  static uint8_t a[100], b[100], out[100];
  const uint8_t jpeg[] = {0xFF, 0xD8, 1, 2, 3, 4};
  char h[CoverArt::HANDLE + 1];
  CoverArt c;
  CHECK(c.next(0, h) == Action::None);
  c.begin(a, b, sizeof(a), UINT32_MAX - 1);
  CHECK(c.next(0, h) == Action::None);  // the phone cannot do it
  c.supported();
  CHECK(c.next(0, h) == Action::Connect && c.next(10, h) == Action::None);
  c.link(false, 100);
  CHECK(c.next(200, h) == Action::None && c.next(5100, h) == Action::Connect);
  c.link(true, 6000);
  CHECK(c.next(6100, h) == Action::None && c.next(6300, h) == Action::AskHandle && c.next(6301, h) == Action::None);
  c.handle("");
  CHECK(c.next(6400, h) == Action::None);
  c.handle("1000001");
  CHECK(c.next(6500, h) == Action::Load && strcmp(h, "1000001") == 0 && c.next(6501, h) == Action::None);
  c.data(true, false, jpeg, 3);
  CHECK(c.id() == 0);
  c.data(true, true, jpeg + 3, 3);
  CHECK(c.id() == UINT32_MAX && c.copy(out, sizeof(out)) == 6 && memcmp(out, jpeg, 6) == 0 && c.copy(out, 5) == 0);
  CHECK(c.next(8000, h) == Action::AskHandle && c.next(12000, h) == Action::AskHandle && c.next(99000, h) == Action::None);

  // Same album: the cover stays and is not loaded again
  c.newTrack(100000);
  CHECK(c.id() == 0 && c.copy(out, sizeof(out)) == 0);
  c.handle("1000001");
  CHECK(c.id() == UINT32_MAX && c.next(100100, h) == Action::None);

  // The next track starts while a cover is still being sent
  c.newTrack(200000);
  c.handle("1000002");
  CHECK(c.next(200100, h) == Action::Load);
  c.newTrack(200200);
  c.handle("1000003");
  CHECK(c.next(200300, h) == Action::None);
  c.data(true, true, jpeg, 6);
  CHECK(c.id() == 0);
  CHECK(c.next(200310, h) == Action::Load && strcmp(h, "1000003") == 0);
  c.data(true, true, jpeg, 6);
  CHECK(c.id() == 2);  // never 0

  // Failed, too large and foreign data: three tries, then quiet
  c.newTrack(300000);
  c.handle("1000004");
  CHECK(c.next(300001, h) == Action::Load);
  c.data(false, true, nullptr, 0);
  CHECK(c.next(300002, h) == Action::Load);
  for (int i = 0; i < 50; i++) c.data(true, i == 49, jpeg, 6);
  CHECK(c.next(300003, h) == Action::Load);
  c.data(true, true, jpeg + 1, 5);
  CHECK(c.next(300004, h) == Action::None && c.id() == 0);

  // No answer
  c.newTrack(400000);
  c.handle("1000005");
  CHECK(c.next(400001, h) == Action::Load && c.next(400002, h) == Action::None);
  while (c.next(410000, h) == Action::AskHandle) {}
  CHECK(c.next(420001, h) == Action::Load);
  c.reset();
  c.data(true, true, jpeg, 6);
  CHECK(c.id() == 0 && c.next(500000, h) == Action::None);
}

static void testNews() {
  static const char FEED[] =
      "HTTP/1.1 200 OK\r\n\r\n<rss><channel><title>Name of the feed</title>"
      "<item>\n <title>B\u00f6rse &amp; Politik: &quot;Ja&quot; &#8211; sagt&#x21; </title><category>News</category></item>"
      "<item><title><![CDATA[A &amp; B <b>]]></title></item>"
      "<item><title>Film</title><category>Video</category></item>"
      "<item><title>  </title></item><item><link>x</link></item>"
      "<item><title>&unknown; &#; &#xZZ; 5 & 6</title></item>"
      "<item><title>Donaudampfschifffahrtsgesellschaft: Ende. Aus.</title></item>"
      "<item><title>Cut off</title><desc";
  News news = {};
  CHECK(parseNews(FEED, news));
  CHECK(news.count == 4);
  CHECK(strcmp(news.title[0], "BOERSE & POLITIK. \"JA\" - SAGT!") == 0);
  CHECK(strcmp(news.title[1], "A &AMP; B <B>") == 0);
  CHECK(strcmp(news.title[2], "&UNKNOWN; &#; &#XZZ; 5 & 6") == 0);

  // Nothing is lost by the word wrap, long words get a hyphen
  Canvas c;
  news.count = 1;
  memcpy(news.title[0], news.title[3], sizeof(news.title[0]));
  drawNews(c, news, 0, newsMs(news, 0, 1300) - 1, 1300);
  CHECK(c.cell[15 + COLS * 0] == FONT['-'] || c.cell[15 + COLS * 1] == FONT['-']);
  uint16_t cells[News::TEXT];
  const int count = layoutText(news.title[3], cells, News::TEXT);
  int want = 0, got = 0;
  for (int i = 0; i < count; i++) want += cells[i] != 0;
  for (uint16_t v : c.cell) got += v != 0;
  CHECK(got - want >= 1 && got - want <= 3);

  char part[sizeof(FEED)];
  for (size_t n = 0; n < sizeof(FEED); n++) {
    memcpy(part, FEED, n);
    part[n] = 0;
    News cut = {};
    CHECK(parseNews(part, cut) == (cut.count > 0));
  }

  // The longest possible headlines, with and without spaces
  static char feed[News::MAX * 700 + 1000];
  for (int spaces = 0; spaces < 3; spaces++) {
    char* p = feed;
    for (int i = 0; i < News::MAX + 3; i++) {
      p += sprintf(p, "<item><title>");
      for (int k = 0; k < 400; k++) *p++ = spaces == 0 ? 'X' : k % (spaces == 1 ? 2 : 10) ? 'M' : ' ';
      p += sprintf(p, "</title></item>");
    }
    News big = {};
    CHECK(parseNews(feed, big) && big.count == News::MAX);
    const uint32_t total = newsMs(big, 10, 1300);
    CHECK(total > NEWS_INTRO_MS + NEWS_ROUND * 11 * 1300);
    // Another speed in between shows the same rows
    for (uint32_t ms = 0; ms < total; ms += 1300) {
      Canvas before, after;
      drawNews(before, big, 10, ms, 1300);
      drawNews(after, big, 10, newsAtSpeed(ms, 1300, 400), 400);
      CHECK(memcmp(&before, &after, sizeof(before)) == 0);
    }
    // It ends with the last row at the bottom
    drawNews(c, big, 10, total - 1, 1300);
    bool bottom = false;
    for (int i = 0; i < COLS; i++) bottom |= c.cell[4 * COLS + i] != 0;
    CHECK(bottom);
    for (uint32_t ms = 0; ms < total + 20000; ms += 170) drawNews(c, big, 10, ms, 1300);
  }
  const News none = {};
  drawNews(c, none, 0, 50000, 1300);
  CHECK(newsMs(none, 0, 1300) == NEWS_INTRO_MS + 2 * NEWS_HOLD_MS);
}

static void testGerman() {
  german = true;
  for (int code = 0; code < 100; code++) CHECK(strlen(describeWeather(code)) <= 8);
  CHECK(strcmp(describeWeather(0), "KLAR") == 0);
  Canvas c;
  drawVolume(c, 100);
  CHECK(c.cell[0] == FONT['L'] && c.cell[15] == FONT['%']);
  german = false;
}

static void testWeather() {
  char path[448];
  weatherPath(path, sizeof(path), -33.8688f, 151.2093f);
  CHECK(strstr(path, "latitude=-33.87&longitude=151.21&"));
  CHECK(strlen(path) < sizeof(path) - 1);

  static const char ANSWER[] =
      "HTTP/1.1 200 OK\r\n\r\n{\"timezone\":\"Europe/Berlin\",\"current_units\":{\"temperature_2m\":\"\u00b0C\"},"
      "\"current\":{\"time\":\"2026-12-26T18:45\",\"temperature_2m\":-9.6,\"relative_humidity_2m\":86,"
      "\"weather_code\":3,\"wind_speed_10m\":10.5,\"is_day\":0},"
      "\"hourly_units\":{\"temperature_2m\":\"\u00b0C\"},"
      "\"hourly\":{\"time\":[\"2026-12-26T18:00\",\"2026-12-26T19:00\"],"
      "\"temperature_2m\":[-9.6,9.1,8.9,8.8,8.5,8.0,7.7,7.6,7.6,7.4,7.6,8.1,8.7,8.5,7.7,7.0],"
      "\"precipitation_probability\":[0,0,0,0,0,0,0,0,0,0,3,null,3,18,23,24]},"
      "\"daily_units\":{\"time\":\"iso8601\"},\"daily\":{\"time\":[\"2026-12-26\",\"2026-12-27\",\"2024-02-29\"],"
      "\"temperature_2m_max\":[10.5,8.7,9.2],\"temperature_2m_min\":[-6.4,4.1,4.0],"
      "\"precipitation_probability_max\":[0,23,98]}}";
  Weather w = {};
  CHECK(parseWeather(ANSWER, w));
  CHECK(fabsf(w.temperature + 9.6f) < 0.01f && w.humidity == 86 && w.wind == 11 && w.code == 3 && !w.day);
  CHECK(w.firstHour == 18 && w.hourTemperature[0] == -10 && w.hourTemperature[15] == 7);
  CHECK(w.hourRain[11] == 0 && w.hourRain[15] == 24);
  CHECK(w.days[0].low == -6 && w.days[0].high == 11 && w.days[2].rain == 98);
  CHECK(w.days[0].weekday == 6 && w.days[1].weekday == 0 && w.days[2].weekday == 4);
  CHECK(weatherPages(w) == 5);

  // Truncated or foreign answers change nothing
  char part[sizeof(ANSWER)];
  for (size_t n = 0; n < sizeof(ANSWER) - 3; n++) {
    memcpy(part, ANSWER, n);
    part[n] = 0;
    Weather untouched = {};
    untouched.humidity = 77;
    CHECK(!parseWeather(part, untouched) && untouched.humidity == 77);
  }

  CHECK(strcmp(describeWeather(0), "CLEAR") == 0 && strcmp(describeWeather(95), "STORM") == 0);
  // Every page of every sky, also with extreme values
  for (int code = 0; code < 100; code++) {
    CHECK(strlen(describeWeather(code)) <= 8);
    for (int extreme = 0; extreme < 3; extreme++) {
      w.code = code;
      w.day = code % 2;
      w.temperature = extreme == 0 ? 7.0f : extreme == 1 ? -41.3f : 120.0f;
      for (int& t : w.hourTemperature) t = extreme == 1 ? -41 : t;
      for (int& r : w.hourRain) r = extreme == 2 ? 100 : r;
      for (uint32_t ms = 0; ms < 5 * WEATHER_PAGE_MS; ms += 170) {
        Canvas canvas;
        drawWeather(canvas, w, "Garmisch-Partenkirchen \xC3\x96", ms);
        int lit = 0;
        for (uint16_t cell : canvas.cell) lit += cell != 0;
        CHECK(lit > 5);
      }
    }
  }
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
  testPlot();
  testNight();
  testFlap();
  testSavers();
  testVisuals();
  testProgress();
  testAlarm();
  testMark();
  testCover();
  testWeather();
  testNews();
  testGerman();
  printf(failures ? "%d failures\n" : "All tests passed\n", failures);
  return failures != 0;
}
