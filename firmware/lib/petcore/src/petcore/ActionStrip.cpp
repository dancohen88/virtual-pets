#include "petcore/ActionStrip.h"

#include <cstdio>
#include <cstring>

#include "petcore/Icons.h"

namespace petcore {

namespace {
const char* const kLabels[kActionCount] = {"Feed", "Treat", "Pet", "Sleep", "Bath"};
const Icon kIcons[kActionCount] = {Icon::Bowl, Icon::Biscuit, Icon::Hand, Icon::Moon, Icon::Tub};
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kHighlight = rgb565(255, 205, 120);
const uint16_t kWhite = rgb565(255, 255, 255);
constexpr int kTreat = 1;
}  // namespace

const char* actionLabel(int action) {
  return action >= 0 && action < kActionCount ? kLabels[action] : "";
}

void drawActionStrip(Display& d, HomeView& home, int selected, int treats) {
  const int w = d.width(), sw = w / kActionCount;
  d.fillRect(0, kStripY, w, kStripH, kInk);
  d.fillRect(0, kStripY + 2, w, kStripH - 2, kWhite);
  for (int i = 0; i < kActionCount; ++i) {
    const bool sel = i == selected;
    const int cx = i * sw + sw / 2;
    if (sel) {
      d.fillEllipse(cx, kStripY + 15, sw / 2 - 3, 14, kInk);
      d.fillEllipse(cx, kStripY + 15, sw / 2 - 4, 13, kHighlight);
    }
    drawIcon(d, home, kIcons[i], cx, kStripY + (sel ? 15 : 17), sel ? 12 : 9, false, sel ? kHighlight : kWhite);
    char label[16];
    std::snprintf(label, sizeof label, i == kTreat ? "%s x%d" : "%s", kLabels[i], treats);  // today's stash
    if (sel) {
      const int len = static_cast<int>(std::strlen(label));
      d.drawText(cx - len * 3, kStripY + 30, label, kInk);
    } else if (i == kTreat) {
      d.drawText(cx + 9, kStripY + 4, label + std::strlen(kLabels[i]) + 1, kInk);  // just "x3"
    }
  }
}

int actionStripHit(const Display& d, int x, int y) {
  if (y < kStripY || y >= kStripY + kStripH) return -1;
  const int i = x / (d.width() / kActionCount);
  return (i >= 0 && i < kActionCount) ? i : -1;
}

}  // namespace petcore
