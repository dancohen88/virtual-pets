#include "petcore/Credits.h"

#include <cstdio>

namespace petcore {
namespace credits {

namespace {
const uint16_t kBg = rgb565(24, 22, 34);
const uint16_t kText = rgb565(236, 230, 220);
const uint16_t kTitle = rgb565(255, 205, 120);
const uint16_t kDim = rgb565(170, 164, 158);

struct Para {
  const char* text;  // "" is a gap
  int size;
};

// Keep these in step with CREDITS.md: that file lists every clip; the screen names the sources.
const Para kPage0[] = {
    {"Virtual Pets", 3},
    {"", 1},
    {"Code: MIT", kTextSize},
    {"Art: CC BY-NC 4.0", kTextSize},
    {"", 1},
    {kBigSoundBankLine, kTextSize},
};
const Para kPage1[] = {
    {"Sounds from Freesound.org and Wikimedia Commons contributors", kTextSize},
    {"", 1},
    {"Every clip and its licence: CREDITS.md in the project repo", kTextSize},
};

struct PageDef {
  const Para* paras;
  int count;
};
const PageDef kPages[] = {
    {kPage0, static_cast<int>(sizeof kPage0 / sizeof kPage0[0])},
    {kPage1, static_cast<int>(sizeof kPage1 / sizeof kPage1[0])},
};
constexpr int kPageCount = static_cast<int>(sizeof kPages / sizeof kPages[0]);

// Greedy word wrap to `cols` characters; a word longer than a line is cut.
void wrap(const std::string& text, int cols, int size, int paragraph, std::vector<Line>& out) {
  std::string line;
  auto flush = [&] {
    if (line.empty()) return;
    out.push_back(Line{line, size, paragraph});
    line.clear();
  };
  size_t i = 0;
  while (i < text.size()) {
    size_t j = text.find(' ', i);
    if (j == std::string::npos) j = text.size();
    std::string word = text.substr(i, j - i);
    i = j + 1;
    while (static_cast<int>(word.size()) > cols) {  // a word wider than the screen
      flush();
      out.push_back(Line{word.substr(0, static_cast<size_t>(cols)), size, paragraph});
      word = word.substr(static_cast<size_t>(cols));
    }
    if (!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > cols) flush();
    if (!line.empty()) line += ' ';
    line += word;
  }
  flush();
}
}  // namespace

int pageCount() { return kPageCount; }

std::vector<std::string> paragraphs(int page) {
  std::vector<std::string> out;
  if (page < 0 || page >= kPageCount) return out;
  for (int i = 0; i < kPages[page].count; ++i) out.push_back(kPages[page].paras[i].text);
  return out;
}

std::vector<Line> layout(int page, int screenW) {
  std::vector<Line> out;
  if (page < 0 || page >= kPageCount) return out;
  for (int i = 0; i < kPages[page].count; ++i) {
    const Para& p = kPages[page].paras[i];
    if (p.text[0] == '\0') {
      out.push_back(Line{"", p.size, i});
      continue;
    }
    wrap(p.text, (screenW - 2 * kMarginPx) / (6 * p.size), p.size, i, out);
  }
  char footer[32];
  std::snprintf(footer, sizeof footer, "Page %d of %d  (A/C)", page + 1, kPageCount);
  out.push_back(Line{footer, kTextSize, -1});
  out.push_back(Line{"Tap or B to close", kTextSize, -1});
  return out;
}

}  // namespace credits

void CreditsScreen::open() {
  open_ = true;
  page_ = 0;
  redraw_ = true;
}

bool CreditsScreen::input(const InputFrame& in) {
  if (!open_) return false;
  if (in.b || in.tapped) {
    open_ = false;
    return true;
  }
  const int pages = credits::pageCount();
  if (in.a) page_ = (page_ + pages - 1) % pages;
  if (in.c) page_ = (page_ + 1) % pages;
  if (in.a || in.c) redraw_ = true;
  return false;
}

void CreditsScreen::render(Display& display) const {
  using namespace credits;
  display.fillRect(0, 0, display.width(), display.height(), kBg);
  const std::vector<Line> lines = layout(page_, display.width());
  int y = 10;
  for (const Line& l : lines) {
    if (l.paragraph < 0) continue;  // the footer sits at the bottom
    if (!l.text.empty()) display.drawText(kMarginPx, y, l.text.c_str(), l.size == 3 ? kTitle : kText, l.size);
    y += l.size * 9;  // size 2: 18 px a line; size 3: 27; a size-1 gap: 9
  }
  int footerY = display.height() - 6 - 2 * kLineH;
  for (const Line& l : lines) {
    if (l.paragraph >= 0) continue;
    display.drawText(kMarginPx, footerY, l.text.c_str(), kDim, l.size);
    footerY += kLineH;
  }
}

}  // namespace petcore
