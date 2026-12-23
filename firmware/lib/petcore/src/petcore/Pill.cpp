#include "petcore/Pill.h"

#include <cstdio>
#include <cstring>

namespace petcore {

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kCream = rgb565(255, 248, 230);
const uint16_t kKey = rgb565(255, 255, 255);
constexpr int kText = 2;
constexpr int kBtnX[3] = {55, 160, 265};  // the centres of A, B and C under the screen

// A capsule: a rect with half-circle ends, inked round by 2 px.
// A circle of radius r covers 2r + 1 rows, so the middle is that tall too (an even h would leave
// a 1 px step under each end).
void capsule(Display& d, int x, int y, int w, int h, uint16_t fill) {
  const int r = h / 2, rows = 2 * r + 1;
  d.fillEllipse(x + r, y + r, r, r, kInk);
  d.fillEllipse(x + w - 1 - r, y + r, r, r, kInk);
  d.fillRect(x + r, y, w - 2 * r, rows, kInk);
  d.fillEllipse(x + r, y + r, r - 2, r - 2, fill);
  d.fillEllipse(x + w - 1 - r, y + r, r - 2, r - 2, fill);
  d.fillRect(x + r, y + 2, w - 2 * r, rows - 4, fill);
}
}  // namespace

int pillTextW(const char* text) { return static_cast<int>(std::strlen(text)) * 6 * kText; }
int pillW(const char* text, int pad) { return pillTextW(text) + 2 * pad; }

void drawPill(Display& d, int x, int y, const char* text, int pad, int h, uint16_t fill, uint16_t words) {
  capsule(d, x, y, pillW(text, pad), h, fill);
  d.drawText(x + pad, y + (h - 8 * kText) / 2 + 1, text, words, kText);
}

void drawCountBadge(Display& d, int cx, int cy, int n) {
  char s[8];
  std::snprintf(s, sizeof s, "%d", n);
  constexpr int kPad = 6, kH = 24;  // one digit makes a circle; more stretch it into a pill
  const int w = pillW(s, kPad);
  drawPill(d, cx - w / 2, cy - kH / 2, s, kPad, kH, n > 0 ? rgb565(214, 72, 60) : rgb565(170, 160, 150), kKey);
}

void drawKeyChip(Display& d, int x, int y, char key) {
  d.fillRect(x + 2, y, kChipSize - 4, kChipSize, kInk);  // corners knocked off, like the bubbles
  d.fillRect(x, y + 2, kChipSize, kChipSize - 4, kInk);
  d.fillRect(x + 2, y + 2, kChipSize - 4, kChipSize - 4, kKey);
  d.fillRect(x + 2, y + kChipSize - 5, kChipSize - 4, 3, rgb565(214, 204, 186));  // the key's lip
  const char s[2] = {key, 0};
  d.drawText(x + (kChipSize - 6 * kText) / 2 + 1, y + 3, s, kInk, kText);
}

int drawClockPill(Display& d, int minuteOfDay) {
  constexpr int kPad = 9, kH = 24;  // the digits clear of the rim and the round ends; above the window
  char line[8];
  std::snprintf(line, sizeof line, "%d:%02d", minuteOfDay / 60 % 24, minuteOfDay % 60);
  drawPill(d, 2, 2, line, kPad, kH);
  return pillW(line, kPad);
}

Rect hintPillRect(const Hint& h, int screenW) {
  if (!h.text) return {};
  const int w = pillW(h.text);
  return {(screenW - w) / 2, 4, w, kPillH};
}

Rect hintBarRect(const Hint& h, int screenW) {
  if (!h.key) return {};
  return {0, kHintBarY - 2, screenW, 240 - kHintBarY + 2};
}

void drawHint(Display& d, const Hint& h) {
  if (h.text) {
    const Rect r = hintPillRect(h, d.width());
    drawPill(d, r.x, r.y, h.text);
  }
  if (h.key) {
    d.fillRect(0, kHintBarY - 2, d.width(), 2, kInk);
    d.fillRect(0, kHintBarY, d.width(), d.height() - kHintBarY, kCream);
    const int i = h.key == 'A' ? 0 : h.key == 'B' ? 1 : 2;
    const int wordW = h.keyWord ? pillTextW(h.keyWord) + 6 : 0;
    int x = kBtnX[i] - (kChipSize + wordW) / 2;  // chip and word centred over the button
    if (x < 4) x = 4;
    drawKeyChip(d, x, kHintBarY + 4, h.key);
    if (h.keyWord) d.drawText(x + kChipSize + 6, kHintBarY + 7, h.keyWord, kInk, kText);
  }
}

}  // namespace petcore
