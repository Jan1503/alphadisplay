#include "Savers.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <initializer_list>

#include "Font.h"
#include "Language.h"

namespace {

uint32_t hash(uint32_t x) {
  x = (x ^ (x >> 16)) * 0x45d9f3b;
  x = (x ^ (x >> 16)) * 0x45d9f3b;
  return x ^ (x >> 16);
}

// Lights a quarter digit with 1..3 segments
void drawPixel(Canvas& canvas, int x, int y, int level) {
  static constexpr uint16_t SEGMENTS[2][2][3] = {
      {{SEG_DIAG_LEFT_UP, SEG_LEFT_UP, SEG_MID_LEFT}, {SEG_DIAG_RIGHT_UP, SEG_RIGHT_UP, SEG_MID_RIGHT}},
      {{SEG_DIAG_LEFT_LOW, SEG_LEFT_LOW, SEG_BOTTOM}, {SEG_DIAG_RIGHT_LOW, SEG_RIGHT_LOW, SEG_BOTTOM}}};
  uint16_t& cell = canvas.cell[y / 2 * COLS + x / 2];
  for (int i = 0; i < level; i++) cell |= SEGMENTS[y % 2][x % 2][i];
}

}  // namespace

// ---- Matrix rain ------------------------------------------------------------

void MatrixRain::restart(Drop& drop) {
  drop.head = -random_.unit() * 6.0f;
  drop.speed = 3.0f + random_.unit() * 6.0f;
  drop.length = 3 + random_.below(4);
}

void MatrixRain::start(uint32_t seed) {
  random_.seed(seed);
  ms_ = 0;
  for (Drop& d : drops_) restart(d);
}

void MatrixRain::animate(uint32_t dtMs) {
  ms_ += dtMs;
  for (Drop& d : drops_) {
    d.head += d.speed * dtMs * 0.001f;
    if (d.head - d.length > ROWS) restart(d);
  }
}

void MatrixRain::draw(Canvas& canvas) const {
  static const char GLYPHS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789$%&*+<>";
  for (int i = 0; i < ROWS * COLS; i++) {
    const Drop& d = drops_[i % COLS];
    const int age = static_cast<int>(floorf(d.head)) - i / COLS;
    if (age < 0 || age >= d.length) continue;
    // The head changes quickly, the trail rarely
    const uint32_t id = hash(i + 1 + (age ? ms_ / 700 : ms_ / 80) * 1000);
    uint16_t glyph = FONT[static_cast<uint8_t>(GLYPHS[id % (sizeof(GLYPHS) - 1)])];
    for (int bit = 2; age && bit < 16; bit++) {
      if (static_cast<int>(hash(i * 16 + bit) % d.length) < age) glyph &= ~(1u << bit);
    }
    canvas.cell[i] = glyph;
  }
}

// ---- Starfield --------------------------------------------------------------

void Starfield::restart(Star& star) {
  star.x = random_.unit() * 2.0f - 1.0f;
  star.y = random_.unit() * 2.0f - 1.0f;
  star.z = 1.0f;
}

void Starfield::start(uint32_t seed) {
  random_.seed(seed);
  for (Star& s : stars_) {
    restart(s);
    s.z = 0.15f + random_.unit() * 0.85f;
  }
}

void Starfield::animate(uint32_t dtMs) {
  for (Star& s : stars_) {
    s.z -= dtMs * 0.00035f;
    if (s.z < 0.05f || fabsf(s.x) * 3.0f > 8.0f * s.z || fabsf(s.y) > 2.5f * s.z) restart(s);
  }
}

void Starfield::draw(Canvas& canvas) const {
  for (const Star& s : stars_) {
    // Close stars leave a streak
    const int points = s.z < 0.35f ? 3 : s.z < 0.6f ? 2 : 1;
    for (int i = 0; i < points; i++) {
      const float z = s.z + i * 0.035f;
      canvas.plot(COLS * 0.5f + s.x * 3.0f / z, ROWS * 0.5f + s.y / z);
    }
  }
}

// ---- Snake ------------------------------------------------------------------

bool Snake::occupied(int node) const { return memchr(body_, node, length_) != nullptr; }

int Snake::neighbour(int node, int direction) const {
  const int x = node % WIDTH, y = node / WIDTH;
  switch (direction & 3) {
    case 0: return x + 1 < WIDTH ? node + 1 : -1;
    case 1: return y + 1 < HEIGHT ? node + WIDTH : -1;
    case 2: return x > 0 ? node - 1 : -1;
    default: return y > 0 ? node - WIDTH : -1;
  }
}

void Snake::placeFood() {
  // Decimal points sit at the lower right end of a digit
  do {
    food_ = (2 * random_.below(ROWS) + 2) * WIDTH + random_.below(COLS) + 1;
  } while (occupied(food_));
}

void Snake::hatch() {
  length_ = 1;
  body_[0] = random_.below(NODES);
  grow_ = 4;
  deadMs_ = 0;
  placeFood();
}

void Snake::start(uint32_t seed) {
  random_.seed(seed);
  stepMs_ = ms_ = 0;
  hatch();
}

// Next node on the shortest way to the food, otherwise any free one, or -1
int Snake::findStep() {
  constexpr uint8_t NONE = 255;
  static_assert(NODES < NONE, "node numbers are bytes");
  memset(from_, NONE, sizeof(from_));
  const int head = body_[0];
  const int turn = random_.below(4);  // varies the way
  int read = 0, write = 0;
  queue_[write++] = head;
  from_[head] = head;
  while (read < write && from_[food_] == NONE) {
    const int node = queue_[read++];
    for (int d = 0; d < 4; d++) {
      const int next = neighbour(node, d + turn);
      if (next < 0 || from_[next] != NONE || occupied(next)) continue;
      from_[next] = node;
      queue_[write++] = next;
    }
  }
  if (from_[food_] == NONE) return write > 1 ? queue_[1] : -1;
  int node = food_;
  while (from_[node] != head) node = from_[node];
  return node;
}

void Snake::step() {
  const int next = findStep();
  if (next < 0 || length_ + 1 >= MAX_LENGTH) {
    deadMs_ = 1500;
    return;
  }
  if (grow_ > 0) {
    grow_--;
    length_++;
  }
  memmove(body_ + 1, body_, length_ - 1);
  body_[0] = next;
  if (next == food_) {
    grow_ += 3;
    placeFood();
  }
}

void Snake::animate(uint32_t dtMs) {
  constexpr uint32_t STEP_MS = 110;
  ms_ += dtMs;
  if (deadMs_ > 0) {
    if (deadMs_ > dtMs) {
      deadMs_ -= dtMs;
    } else {
      hatch();
    }
    return;
  }
  for (stepMs_ += dtMs; stepMs_ >= STEP_MS && !deadMs_; stepMs_ -= STEP_MS) step();
}

void Snake::draw(Canvas& canvas) const {
  if (deadMs_ == 0 && ms_ / 200 % 3) {
    canvas.cell[(food_ / WIDTH / 2 - 1) * COLS + food_ % WIDTH - 1] |= SEG_DOT;
  }
  if (deadMs_ / 150 % 2) return;
  for (int i = 1; i < length_; i++) {
    const int a = body_[i] < body_[i - 1] ? body_[i] : body_[i - 1];
    const int b = body_[i] < body_[i - 1] ? body_[i - 1] : body_[i];
    const int x = a % WIDTH, y = a / WIDTH;
    if (b == a + 1) {
      const bool last = y == HEIGHT - 1;
      canvas.cell[(last ? ROWS - 1 : y / 2) * COLS + x] |=
          last ? SEG_BOTTOM : y % 2 ? SEG_MID_LEFT | SEG_MID_RIGHT : SEG_TOP;
    } else if (x < COLS) {
      canvas.cell[y / 2 * COLS + x] |= y % 2 ? SEG_LEFT_LOW : SEG_LEFT_UP;
    } else {
      canvas.cell[y / 2 * COLS + COLS - 1] |= y % 2 ? SEG_RIGHT_LOW : SEG_RIGHT_UP;
    }
  }
}

// ---- Fire -------------------------------------------------------------------

void Fire::start(uint32_t seed) {
  random_.seed(seed);
  memset(heat_, 0, sizeof(heat_));
  stepMs_ = 0;
}

void Fire::animate(uint32_t dtMs) {
  constexpr uint32_t STEP_MS = 60;
  for (stepMs_ += dtMs; stepMs_ >= STEP_MS; stepMs_ -= STEP_MS) {
    // Heat rises, drifts sideways and cools down
    for (int y = 0; y < PIXELS_Y - 1; y++) {
      for (int x = 0; x < PIXELS_X; x++) {
        const int source = x + random_.below(3) - 1;
        const int heat = source < 0 || source >= PIXELS_X ? 0 : heat_[y + 1][source];
        const int cooled = heat - random_.below(62);
        heat_[y][x] = cooled > 0 ? cooled : 0;
      }
    }
    for (int x = 0; x < PIXELS_X; x++) {
      heat_[PIXELS_Y - 1][x] = 170 + random_.below(86);
    }
  }
}

void Fire::draw(Canvas& canvas) const {
  for (int y = 0; y < PIXELS_Y; y++) {
    for (int x = 0; x < PIXELS_X; x++) {
      const int heat = heat_[y][x];
      drawPixel(canvas, x, y, heat > 185 ? 3 : heat > 110 ? 2 : heat > 35 ? 1 : 0);
    }
  }
}

// ---- Game of Life -----------------------------------------------------------

void Life::populate() {
  for (auto& row : alive_) {
    for (bool& cell : row) cell = random_.below(100) < 32;
  }
  memset(seen_, 0, sizeof(seen_));
  generation_ = boring_ = 0;
}

void Life::start(uint32_t seed) {
  random_.seed(seed);
  stepMs_ = 0;
  populate();
}

void Life::step() {
  bool next[PIXELS_Y][PIXELS_X];
  uint32_t print = 1;
  bool any = false;
  for (int y = 0; y < PIXELS_Y; y++) {
    for (int x = 0; x < PIXELS_X; x++) {
      int around = 0;
      for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
          if (dx || dy) {
            around += alive_[(y + dy + PIXELS_Y) % PIXELS_Y][(x + dx + PIXELS_X) % PIXELS_X];
          }
        }
      }
      next[y][x] = around == 3 || (around == 2 && alive_[y][x]);
      if (!next[y][x]) continue;
      any = true;
      print ^= hash(y * PIXELS_X + x + 1);
    }
  }
  memcpy(alive_, next, sizeof(alive_));
  for (uint32_t s : seen_) {
    if (s == print) {
      boring_++;
      break;
    }
  }
  if (!any) boring_ = 100;  // died out
  seen_[generation_++ % MEMORY] = print;
}

void Life::animate(uint32_t dtMs) {
  constexpr uint32_t STEP_MS = 180;
  for (stepMs_ += dtMs; stepMs_ >= STEP_MS; stepMs_ -= STEP_MS) {
    if (boring_ > 10 || generation_ > 300) {
      populate();
    } else {
      step();
    }
  }
}

void Life::draw(Canvas& canvas) const {
  for (int y = 0; y < PIXELS_Y; y++) {
    for (int x = 0; x < PIXELS_X; x++) {
      if (alive_[y][x]) drawPixel(canvas, x, y, 2);
    }
  }
}

// ---- ASCII art --------------------------------------------------------------

namespace {

// Line drawing characters. Some differ from the text font so that they connect.
uint16_t artGlyph(char c) {
  constexpr uint16_t LEFT = SEG_LEFT_UP | SEG_LEFT_LOW, RIGHT = SEG_RIGHT_UP | SEG_RIGHT_LOW;
  switch (c) {
    case '.': return SEG_DOT;
    case '|': return LEFT;
    case '!': return RIGHT;
    case 'i': return SEG_VERT_UP | SEG_VERT_LOW;
    case '~': return SEG_TOP;
    case '[': return SEG_TOP | SEG_BOTTOM | LEFT;
    case ']': return SEG_TOP | SEG_BOTTOM | RIGHT;
    case 'n': return SEG_TOP | LEFT | RIGHT;
    case 'q': return SEG_TOP | RIGHT;
    case 'j': return SEG_BOTTOM | RIGHT;
    case 'O': return SEG_TOP | SEG_BOTTOM | LEFT | RIGHT;
    case '<': case '(': return SEG_DIAG_RIGHT_UP | SEG_DIAG_RIGHT_LOW;
    case '>': case ')': return SEG_DIAG_LEFT_UP | SEG_DIAG_LEFT_LOW;
    case '^': return SEG_DIAG_LEFT_LOW | SEG_DIAG_RIGHT_LOW;
    case 'v': return SEG_DIAG_LEFT_UP | SEG_DIAG_RIGHT_UP;
    default: return FONT[static_cast<uint8_t>(c) & 127];
  }
}

// Blanks are transparent
void drawArt(Canvas& canvas, int row, int col, const char* text) {
  if (row < 0 || row >= ROWS) return;
  for (; *text; text++, col++) {
    if (*text != ' ' && col >= 0 && col < COLS) canvas.cell[row * COLS + col] = artGlyph(*text);
  }
}

void drawBitmap(Canvas& canvas, int left, int top, const char* const* lines, int count) {
  for (int r = 0; r < count; r++) {
    for (int c = 0; lines[r][c]; c++) {
      const int x = left + c, y = top + r;
      if (lines[r][c] == 'X' && x >= 0 && x < PIXELS_X && y >= 0 && y < PIXELS_Y) {
        drawPixel(canvas, x, y, 3);
      }
    }
  }
}

void drawInvaders(Canvas& canvas, uint32_t ms) {
  static const char* const POSES[2][8] = {
      {"  X     X  ", "   X   X   ", "  XXXXXXX  ", " XX XXX XX ", "XXXXXXXXXXX", "X XXXXXXX X",
       "X X     X X", "   XX XX   "},
      {"  X     X  ", "X  X   X  X", "X XXXXXXX X", "XXX XXX XXX", "XXXXXXXXXXX", " XXXXXXXXX ",
       "  X     X  ", " X       X "}};
  const int step = ms / 450;
  const int x = abs(step % 10 - 5);  // to and fro
  for (int left : {x, x + 16}) drawBitmap(canvas, left, 1, POSES[step % 2], 8);
}

void drawHeart(Canvas& canvas, uint32_t ms) {
  const uint32_t t = ms % 1000;  // two quick beats, then a pause
  const float pulse = t < 150 ? 1.0f : t < 300 ? 0.82f : t < 450 ? 1.0f : 0.76f;
  for (int py = 0; py < PIXELS_Y; py++) {
    for (int px = 0; px < PIXELS_X; px++) {
      const float x = (px + 0.5f - PIXELS_X * 0.5f) / (7.2f * pulse);
      const float y = (4.7f - (py + 0.5f)) / (4.2f * pulse) + 0.1f;
      if (y > 0.7f && fabsf(x) < 0.2f) continue;  // notch
      const float a = x * x + y * y - 1.0f;
      if (a * a * a - x * x * y * y * y <= 0.0f) drawPixel(canvas, px, py, 3);
    }
  }
}

void drawChase(Canvas& canvas, uint32_t ms) {
  static const char* const GHOST[8] = {
      "   XXXXXXX   ", " XXXXXXXXXXX ", "XX   XXX   XX", "XX X XXX X XX", "XX   XXX   XX",
      "XXXXXXXXXXXXX", "XXXXXXXXXXXXX", "XXXXXXXXXXXXX"};
  constexpr float RX = 7.0f, RY = 4.6f;
  const int middle = -8 + static_cast<int>(ms * 78 / AsciiArt::PICTURE_MS);
  for (int x = 3; x < PIXELS_X; x += 6) {
    if (x > middle) canvas.cell[2 * COLS + x / 2] = SEG_MID_LEFT | SEG_MID_RIGHT;
  }
  const uint32_t phase = ms % 400;
  const float mouth = (phase < 200 ? phase : 400 - phase) / 200.0f * 0.9f;
  for (int py = 0; py < PIXELS_Y; py++) {
    for (int px = 0; px < PIXELS_X; px++) {
      const float x = (px - middle) / RX;
      const float y = (py + 0.5f - PIXELS_Y * 0.5f) / RY;
      if (x * x + y * y <= 1.0f && !(x > 0.0f && fabsf(y) < x * mouth)) drawPixel(canvas, px, py, 3);
    }
  }
  const int left = middle - 28;
  drawBitmap(canvas, left, 0, GHOST, 8);
  static const char* const FEET[2] = {"XXX XXXXX XXX", " X   XXX   X "};
  drawBitmap(canvas, left, 8, &FEET[ms / 200 % 2], 1);
}

void drawTrain(Canvas& canvas, uint32_t ms) {
  static const char* const TRAIN[4] = {
      " n    ____    ________    ________ ",
      " !____|[]!    |[][][]!    |[][][]! ",
      "<_________!---|______!----|______! ",
      "  O O  O O     O O  O O    O O  O O"};
  static const char* const SMOKE[3] = {"  o  O    o  ", "   o  O   o  ", "  o  o   O  o"};
  const int col = COLS - static_cast<int>(ms * (COLS + 36) / AsciiArt::PICTURE_MS);
  drawArt(canvas, 0, col, SMOKE[ms / 250 % 3]);
  for (int r = 0; r < 4; r++) drawArt(canvas, r + 1, col, TRAIN[r]);
}

void drawFish(Canvas& canvas, uint32_t ms) {
  const int t = static_cast<int>(ms);
  drawArt(canvas, 1, t / 250 - 9, "><)))o>");
  drawArt(canvas, 3, COLS - (t - 1200) / 230, "<o(((><");
  for (int i = 0; i < 3; i++) {  // bubbles
    drawArt(canvas, ROWS - 1 - (t / 350 + i * 2) % 6, 3 + i * 5, "o");
  }
  for (int c : {1, 7, 13, 14}) drawArt(canvas, 4, c, (t / 600 + c) % 2 ? ")" : "(");  // weed
}

void drawCat(Canvas& canvas, uint32_t ms) {
  const bool talks = ms > 2500 && ms < 5500;
  const int col = 1;
  drawArt(canvas, 1, col, " /\\_/\\ ");
  drawArt(canvas, 2, col, ms % 2200 < 180 ? "( - - )" : "( o o )");
  drawArt(canvas, 3, col, talks && ms / 300 % 2 ? " > O < " : " > ^ < ");
  if (talks) drawArt(canvas, 1, 10, tr("MEOW", "MIAU"));
}

void drawDancers(Canvas& canvas, uint32_t ms) {
  static const char* const POSES[4][3] = {
      {"\\o/", " i ", "/ \\"}, {" o ", "/i\\", "/ \\"}, {"\\o ", " i\\", "/ >"}, {" o/", "/i ", "< \\"}};
  const int beat = ms / 380;
  for (int d = 0; d < 3; d++) {
    const int pose = (beat + (d == 1 ? 1 : 0)) % 4;
    const int hop = pose == 0 ? 0 : 1;
    for (int r = 0; r < 3; r++) drawArt(canvas, r + hop, 1 + d * 5 + (d == 2 ? 1 : 0), POSES[pose][r]);
  }
  for (int c = 0; c < COLS; c++) canvas.cell[4 * COLS + c] = (c + beat) % 2 ? SEG_TOP : SEG_BOTTOM;
}

void drawCoffee(Canvas& canvas, uint32_t ms) {
  const bool sway = ms / 450 % 2;
  drawArt(canvas, 0, 4, sway ? " (  (  (" : " )  )  )");
  drawArt(canvas, 1, 4, sway ? " )  )  )" : " (  (  (");
  drawArt(canvas, 2, 4, "|_____!~q");
  drawArt(canvas, 3, 4, "|     !_j");
  drawArt(canvas, 4, 3, "~~\\___/~~");
}

}  // namespace

void AsciiArt::start(uint32_t seed) {
  picture_ = seed % PICTURES;
  ms_ = 0;
}

void AsciiArt::animate(uint32_t dtMs) {
  ms_ += dtMs;
  if (ms_ < PICTURE_MS) return;
  ms_ = 0;
  picture_ = (picture_ + 1) % PICTURES;
}

void AsciiArt::drawPicture(Canvas& canvas, int picture, uint32_t ms) {
  switch (picture) {
    case 0: drawInvaders(canvas, ms); break;
    case 1: drawCat(canvas, ms); break;
    case 2: drawTrain(canvas, ms); break;
    case 3: drawHeart(canvas, ms); break;
    case 4: drawFish(canvas, ms); break;
    case 5: drawDancers(canvas, ms); break;
    case 6: drawChase(canvas, ms); break;
    default: drawCoffee(canvas, ms); break;
  }
}

// ---- Big clock --------------------------------------------------------------

void drawBigDigit(Canvas& canvas, int left, int digit) {
  static constexpr uint8_t DIGITS[10][ROWS] = {
      {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
      {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < 3; c++) {
      if (DIGITS[digit][r] >> (2 - c) & 1) canvas.cell[r * COLS + left + c] = SEG_ALL;
    }
  }
}

void drawBigClock(Canvas& canvas, int hour, int minute, bool colon) {
  static constexpr int LEFT[4] = {0, 4, 9, 13};
  const int values[4] = {hour / 10 % 10, hour % 10, minute / 10 % 10, minute % 10};
  for (int d = 0; d < 4; d++) drawBigDigit(canvas, LEFT[d], values[d]);
  if (!colon) return;
  for (int r : {1, 3}) {  // a diamond on the border of the two middle digits
    canvas.cell[r * COLS + 7] = SEG_MID_RIGHT | SEG_RIGHT_UP | SEG_RIGHT_LOW;
    canvas.cell[r * COLS + 8] = SEG_MID_LEFT | SEG_LEFT_UP | SEG_LEFT_LOW;
  }
}

// ---- Alarm ------------------------------------------------------------------

void drawAlarm(Canvas& canvas, uint32_t ms, int hour, int minute) {
  if (ms % 5000 >= 2500) {
    if (ms % 500 < 350) drawBigClock(canvas, hour, minute, true);
    return;
  }
  static const char* const BELL[ROWS] = {"   __   ", "  /  \\  ", " |    ! ", " /____\\ ", "   \\/   "};
  const bool right = ms / 120 % 2;
  for (int r = 0; r < ROWS; r++) drawArt(canvas, r, right ? 5 : 3, BELL[r]);
  for (int r = 1; r < 4; r++) {
    drawArt(canvas, r, 0, right ? "(" : "((");
    drawArt(canvas, r, 14, right ? "))" : " )");
  }
}
