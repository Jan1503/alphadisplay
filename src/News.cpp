#include "News.h"

#include <stdlib.h>
#include <string.h>

#include "Effects.h"
#include "Font.h"
#include "Language.h"
#include "config.h"

namespace {

// ---- RSS --------------------------------------------------------------------

size_t putUtf8(char* out, uint32_t cp) {
  if (cp < 0x80) {
    out[0] = cp;
    return 1;
  }
  if (cp < 0x800) {
    out[0] = 0xC0 | cp >> 6;
    out[1] = 0x80 | (cp & 0x3F);
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = 0xE0 | cp >> 12;
    out[1] = 0x80 | (cp >> 6 & 0x3F);
    out[2] = 0x80 | (cp & 0x3F);
    return 3;
  }
  out[0] = 0xF0 | cp >> 18;
  out[1] = 0x80 | (cp >> 12 & 0x3F);
  out[2] = 0x80 | (cp >> 6 & 0x3F);
  out[3] = 0x80 | (cp & 0x3F);
  return 4;
}

// Decodes an entity such as &amp; or &#8211; and moves p behind it. 0 = not an entity
uint32_t entity(const char*& p, const char* end) {
  const char* stop = static_cast<const char*>(memchr(p, ';', end - p < 10 ? end - p : 10));
  if (!stop) return 0;
  uint32_t cp = 0;
  if (p[1] == '#') {
    const bool hex = p[2] == 'x' || p[2] == 'X';
    char* last;
    cp = strtoul(p + (hex ? 3 : 2), &last, hex ? 16 : 10);
    if (last != stop || cp > 0x10FFFF) return 0;
  } else {
    static constexpr struct {
      const char* name;
      char c;
    } NAMES[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
    for (const auto& n : NAMES) {
      if (strncmp(p, n.name, stop + 1 - p) == 0) cp = n.c;
    }
  }
  if (cp) p = stop + 1;
  return cp;
}

// Text between p and end as shown on the display, without repeated spaces
void readText(const char* p, const char* end, char* out, size_t size) {
  static constexpr char OPEN[] = "<![CDATA[";
  const bool raw = strncmp(p, OPEN, sizeof(OPEN) - 1) == 0;
  if (raw) {
    p += sizeof(OPEN) - 1;
    while (end > p && end[-1] != ']') end--;
    end = end - p >= 2 ? end - 2 : p;
  }
  char utf8[News::TEXT * 2];
  size_t n = 0;
  while (p < end && n + 5 < sizeof(utf8)) {
    const uint32_t cp = *p == '&' && !raw ? entity(p, end) : 0;
    if (cp) {
      n += putUtf8(utf8 + n, cp < 0x20 ? ' ' : cp);
      continue;
    }
    const char c = *p++;
    const bool space = c == ' ' || c == '\t' || c == '\r' || c == '\n';
    if (space && (n == 0 || utf8[n - 1] == ' ')) continue;
    utf8[n++] = space ? ' ' : c;
  }
  while (n && utf8[n - 1] == ' ') n--;
  utf8[n] = 0;
  toDisplayText(utf8, out, size);
  // A colon looks like a 1 from a distance
  for (char* c = out; *c; c++) {
    if (*c == ':') *c = '.';
  }
}

// ---- Word wrap --------------------------------------------------------------

struct Row {
  int16_t from, to;  // cells
  bool hyphen;
};

// Finds the row that starts at the cell at. False at the end of the text
bool nextRow(const uint16_t* cells, int count, int at, Row& row) {
  constexpr uint16_t HYPHEN = FONT[static_cast<uint8_t>('-')];
  while (at < count && !cells[at]) at++;
  if (at == count) return false;
  row = {static_cast<int16_t>(at), static_cast<int16_t>(count), false};
  if (count - at <= COLS) return true;
  for (int i = at + COLS; i > at; i--) {
    if (!cells[i] || (cells[i - 1] == HYPHEN && i - 1 > at)) {
      row.to = i;
      while (!cells[row.to - 1]) row.to--;
      // The next word has to be split anyway? Then start it in this row.
      int word = i;
      while (!cells[word]) word++;
      int end = word;
      while (end < count && cells[end] && cells[end] != HYPHEN) end++;
      if (end - word <= COLS || at + COLS - 1 - word < 4) return true;
      break;
    }
  }
  row.to = at + COLS - 1;  // inside a long word
  row.hyphen = true;
  return true;
}

struct Text {
  uint16_t cells[News::TEXT];
  Row rows[News::TEXT / 6];
  int rowCount = 0;

  explicit Text(const char* title) {
    const int count = layoutText(title, cells, News::TEXT);
    constexpr int MAX_ROWS = sizeof(rows) / sizeof(rows[0]);
    int at = 0;
    while (rowCount < MAX_ROWS && nextRow(cells, count, at, rows[rowCount])) at = rows[rowCount++].to;
  }
  int rowsOn(int page) const { return rowCount - page * ROWS < ROWS ? rowCount - page * ROWS : ROWS; }
  uint32_t pageMs(int page) const { return NEWS_PAGE_MS + rowsOn(page) * NEWS_ROW_MS; }
  int pages() const { return (rowCount + ROWS - 1) / ROWS; }
  uint32_t ms() const { return pages() * NEWS_PAGE_MS + rowCount * NEWS_ROW_MS; }
  void draw(Canvas& canvas, int page) const {
    const int first = page * ROWS;
    const int shown = rowsOn(page);
    for (int r = 0; r < shown; r++) {
      const Row& row = rows[first + r];
      const int y = (ROWS - shown) / 2 + r;
      canvas.drawCells(y, cells + row.from, row.to - row.from);
      if (row.hyphen) canvas.cell[y * COLS + COLS - 1] = FONT[static_cast<uint8_t>('-')];
    }
  }
};

int roundSize(const News& news) { return news.count < NEWS_ROUND ? news.count : NEWS_ROUND; }

}  // namespace

bool parseNews(const char* rss, News& out) {
  int count = 0;
  const char* item = rss;
  while (count < News::MAX && (item = strstr(item, "<item>"))) {
    const char* end = strstr(item, "</item>");
    if (!end) break;
    const char* title = strstr(item, "<title>");
    const char* close = title ? strstr(title, "</title>") : nullptr;
    const char* video = strstr(item, "<category>Video<");
    if (close && close < end && !(video && video < end)) {
      char text[News::TEXT];
      readText(title + 7, close, text, sizeof(text));
      if (text[0]) memcpy(out.title[count++], text, sizeof(text));
    }
    item = end;
  }
  if (count) out.count = count;
  return count > 0;
}

uint32_t newsMs(const News& news, int first) {
  uint32_t ms = NEWS_INTRO_MS;
  for (int i = 0; i < roundSize(news); i++) ms += Text(news.title[(first + i) % news.count]).ms();
  return ms;
}

void drawNews(Canvas& canvas, const News& news, int first, uint32_t elapsedMs) {
  canvas.clear();
  if (elapsedMs < NEWS_INTRO_MS || !news.count) {
    canvas.drawCentered(1, tr("NEWS FROM", "NACHRICHTEN"));
    canvas.drawCentered(3, "ZEIT ONLINE");
    decrypt(canvas, elapsedMs, DECRYPT_MS, 1);
    return;
  }
  uint32_t ms = elapsedMs - NEWS_INTRO_MS;
  for (int i = 0; i < roundSize(news); i++) {
    const Text text(news.title[(first + i) % news.count]);
    for (int page = 0; page < text.pages(); page++) {
      const uint32_t duration = text.pageMs(page);
      if (ms < duration || (i + 1 >= roundSize(news) && page + 1 == text.pages())) {
        text.draw(canvas, page);
        splitFlap(canvas, ms);
        return;
      }
      ms -= duration;
    }
  }
}
