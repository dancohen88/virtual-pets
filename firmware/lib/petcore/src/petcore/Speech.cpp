#include "petcore/Speech.h"

#include <cstring>

namespace petcore {

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kWhite = rgb565(255, 255, 255);
constexpr int kText = 2;  // 12 x 16 px a letter
constexpr int kTail = 11;

// A box with its corners knocked off, inked round: the look of the fetch speech bubble.
void box(Display& d, int x, int y, int w, int h, int border, uint16_t fill) {
  d.fillRect(x + 2, y, w - 4, h, kInk);
  d.fillRect(x, y + 2, w, h - 4, kInk);
  d.fillRect(x + border, y + border, w - 2 * border, h - 2 * border, fill);
}
}  // namespace

Rect speechRect(const char* text, int x, int topY, int right) {
  const int w = static_cast<int>(std::strlen(text)) * 6 * kText + 16, h = 8 * kText + 10;
  int bx = x - w / 2 + 20;
  if (bx > right - w) bx = right - w;
  if (bx < 8) bx = 8;
  int by = topY - h - 14;
  if (by < 30) by = 30;  // under the clock
  return {bx, by, w, h + kTail};
}

void drawSpeech(Display& d, const Rect& r, int tailX, const char* text) {
  const int h = r.h - kTail;
  const int tx = tailX < r.x + 12 ? r.x + 12 : tailX > r.right() - 12 ? r.right() - 12 : tailX;
  d.fillTriangle(tx - 7, r.y + h - 2, tx + 7, r.y + h - 2, tx, r.y + h + 10, kInk);
  d.fillTriangle(tx - 4, r.y + h - 3, tx + 4, r.y + h - 3, tx, r.y + h + 6, kWhite);
  box(d, r.x, r.y, r.w, h, 2, kWhite);
  d.fillRect(tx - 4, r.y + h - 2, 9, 2, kWhite);  // join the tail
  d.drawText(r.x + 8, r.y + 5, text, kInk, kText);
}

}  // namespace petcore
