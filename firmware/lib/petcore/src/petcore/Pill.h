#pragma once
// The game's text chrome, one look for every line the players read outside a speech bubble:
// cream pills with an ink rim and round ends, words in the device font at size 2 (12 x 16 px a
// letter), and keycap chips for the buttons under the screen. Speech bubbles (Speech.h) are the
// pet talking; pills are the game telling the players what to do.

#include "petcore/Dirty.h"
#include "petcore/Platform.h"

namespace petcore {

constexpr int kPillH = 26;    // size-2 words with 5 px above and below
constexpr int kChipSize = 22; // a button's keycap

int pillTextW(const char* text);                 // the words' width at size 2
int pillW(const char* text, int pad = 10);       // the pill's width: words plus `pad` each side
// A pill of height h with `text` in it, its left edge at x (cream with ink words unless told).
void drawPill(Display& d, int x, int y, const char* text, int pad = 10, int h = kPillH, uint16_t fill = rgb565(255, 248, 230),
              uint16_t words = rgb565(60, 35, 20));
// A count in a small red pill centred on (cx, cy), like an app's badge: today's treats.
void drawCountBadge(Display& d, int cx, int cy, int n);
// A keycap with the button's letter, top left at (x, y).
void drawKeyChip(Display& d, int x, int y, char key);

// What a scene asks the players to do: words for the top pill and, if a button does something
// now, its letter and word for the bottom bar (over the button itself). Either may be empty.
struct Hint {
  const char* text = nullptr;
  char key = 0;                // 'A', 'B' or 'C', or 0 for none
  const char* keyWord = nullptr;
  bool any() const { return text || key; }
  bool operator==(const Hint& o) const { return text == o.text && key == o.key && keyWord == o.keyWord; }
  bool operator!=(const Hint& o) const { return !(*this == o); }
};

// The clock: the time in a small pill, top left (a little smaller than a hint's, so it doesn't
// cover the room's window). Returns its width.
int drawClockPill(Display& d, int minuteOfDay);

constexpr int kHintBarY = 210;  // the bottom bar's top edge (the screen is 240 tall)
Rect hintPillRect(const Hint& h, int screenW);  // empty if there are no words
Rect hintBarRect(const Hint& h, int screenW);   // empty if no button does anything
void drawHint(Display& d, const Hint& h);

}  // namespace petcore
