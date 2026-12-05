#pragma once
// The credits screen (GitHub issue #7): opened by a hidden knock (C, C, C, A within 3 s), closed
// by a tap or B; A / C turn the pages. Plain light text on a dark ground, size 2 and up (the
// screen is 2" across, so size 1 is about 1 mm tall). BigSoundBank's licence asks for the exact
// line "Additional sounds: Joseph SARDIN - BigSoundBank.com" on the device. Presentation only:
// it draws through Display and never touches the simulation.

#include <string>
#include <vector>

#include "petcore/Platform.h"

namespace petcore {

// The exact attribution BigSoundBank requires (also in CREDITS.md).
constexpr const char* kBigSoundBankLine = "Additional sounds: Joseph SARDIN - BigSoundBank.com";

namespace credits {

constexpr int kTextSize = 2;           // body text; size 1 is too small to read on a 2" screen
constexpr int kMarginPx = 8;
constexpr int kGlyphW = 6 * kTextSize;  // the built-in font's advance at kTextSize
constexpr int kLineH = 18;

struct Line {
  std::string text;
  int size = kTextSize;
  int paragraph = -1;  // which paragraph of the page it belongs to (-1: the footer)
};

int pageCount();
// The paragraphs of a page as written, before wrapping. Page 0 starts with the game's name.
std::vector<std::string> paragraphs(int page);
// A page laid out for a screen `screenW` px wide: paragraphs word-wrapped, footer last.
std::vector<Line> layout(int page, int screenW);

}  // namespace credits

class CreditsScreen {
 public:
  void open();
  void close() { open_ = false; }
  bool isOpen() const { return open_; }
  int page() const { return page_; }

  // One frame's buttons and taps. A / C turn pages (wrapping); B or a tap closes. Returns true
  // when it just closed.
  bool input(const InputFrame& in);

  // True once after something changed that needs the whole screen drawn again (opening, a page).
  bool takeRedraw() {
    const bool r = redraw_;
    redraw_ = false;
    return r;
  }
  void render(Display& display) const;

 private:
  bool open_ = false;
  int page_ = 0;
  bool redraw_ = false;
};

}  // namespace petcore
