#include "petcore/CarePanel.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "petcore/Icons.h"
#include "petcore/Pill.h"
#include "petcore/Tuning.h"

namespace petcore {

namespace {
const char* const kLabels[kCareCount] = {"Feed", "Treat", "Pet", "Sleep", "Bath", "More"};
const Icon kIcons[kCareCount] = {Icon::Bowl, Icon::Biscuit, Icon::Heart, Icon::Moon, Icon::Bubbles, Icon::Bubbles};
const int kNeedOf[kCareCount] = {static_cast<int>(Need::Hunger), -1, static_cast<int>(Need::Affection),
                                 static_cast<int>(Need::Energy), static_cast<int>(Need::Hygiene), -1};
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kHighlight = rgb565(255, 205, 120);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kLow = rgb565(250, 196, 196);
constexpr int kTreat = 1;
constexpr int kIcon = 13;         // half-size of an icon (the art's full-size sprites)
constexpr float kSlideS = 0.25f;
constexpr float kPressS = 0.3f;   // a chosen slot's bounce
constexpr int kRaisePx = 6;       // room above the panel for the raised, bouncing icon
constexpr int kLabelUp = kPillH + 6;  // the chosen slot's name: a pill this far above the panel
constexpr int kIconY = 23;        // icons sit this far down the panel (the selected one 3 px higher)
// More: the art's icon when the pack has one, else three dots on a gold coin-like disc.
void drawMore(Display& d, HomeView& home, int cx, int cy, uint16_t paper) {
  if (const Image* img = home.plain("ui/more")) {
    d.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(cx), static_cast<float>(cy),
                static_cast<float>(-img->ox), static_cast<float>(-img->oy));
    return;
  }
  (void)paper;
  d.fillEllipse(cx, cy, kIcon - 1, kIcon - 2, kInk);
  d.fillEllipse(cx, cy, kIcon - 2, kIcon - 3, rgb565(242, 184, 75));
  for (int k = -1; k <= 1; ++k) d.fillEllipse(cx + k * 6, cy, 2, 2, kInk);
}
}  // namespace

const char* careLabel(int slot) { return slot >= 0 && slot < kCareCount ? kLabels[slot] : ""; }
int careNeed(int slot) { return slot >= 0 && slot < kCareCount ? kNeedOf[slot] : -1; }

// ---------------------------------------------------------------- the rules
int CareMenu::urgent(const Needs& needs) {
  int best = 0;
  for (int s = 0; s < kCareCount; ++s) {
    const int n = kNeedOf[s];
    if (n >= 0 && needs.level[n] < needs.level[kNeedOf[best]]) best = s;
  }
  return best;
}

void CareMenu::open(const Needs& needs, bool medicineDue, bool bedDue) {
  open_ = true;
  selected_ = medicineDue ? kTreatSlot : bedDue ? kSleepSlot : urgent(needs);
  idleS_ = 0.0f;
}

void CareMenu::move(int step) {
  selected_ = ((selected_ + step) % kCareCount + kCareCount) % kCareCount;
  idleS_ = 0.0f;
}

bool CareMenu::update(float dt) {
  if (!open_) return false;
  if ((idleS_ += dt) < tuning::kCareIdleS) return false;
  open_ = false;
  return true;
}

// ---------------------------------------------------------------- on screen
CarePanel::CarePanel(Display& display, HomeView& home, SoundBank& sfx)
    : display_(display), home_(home), sfx_(sfx) {}

void CarePanel::open(const Needs& needs) {
  if (!menu_.isOpen()) sfx_.play("card_down", kChChime, 1.0f, true);  // (silent until it's picked)
  menu_.open(needs, medicineDue_, bedDue_);
  pressed_ = -1;
}

void CarePanel::close() {
  if (menu_.isOpen()) sfx_.play("card_up", kChChime, 1.0f, true);
  menu_.close();
}

void CarePanel::move(int step) {
  menu_.move(step);
  sfx_.play("strip_move", kChChime, 1.0f, true);
}

int CarePanel::panelY() const {
  return kPanelY + static_cast<int>((1.0f - slide_) * static_cast<float>(kPanelH + kRaisePx) + 0.5f);
}

int CarePanel::hit(int x, int y) const {
  if (!menu_.isOpen() || slide_ < 1.0f || y < kPanelY - kRaisePx) return -1;
  const int i = x / (display_.width() / kCareCount);
  return i >= 0 && i < kCareCount ? i : -1;
}

void CarePanel::choose(int slot) {
  if (slot < 0 || slot >= kCareCount) return;
  sfx_.play("meter_tap", kChChime, 1.0f, true);
  pressed_ = slot;
  pressS_ = kPressS;
  if (slot == 2) strokeHintS_ = 3.0f;  // Pet: stroking is by touch, so say so
  menu_.close();
}

void CarePanel::update(float dt, const Needs& needs) {
  t_ += dt;
  needs_ = needs;
  if (menu_.update(dt)) sfx_.play("card_up", kChChime, 1.0f, true);  // left alone: away it goes
  if (pressS_ > 0.0f && (pressS_ -= dt) <= 0.0f) pressed_ = -1;
  if (strokeHintS_ > 0.0f) strokeHintS_ -= dt;
  const float target = menu_.isOpen() ? 1.0f : 0.0f;
  if (slide_ < target) slide_ = slide_ + dt / kSlideS > 1.0f ? 1.0f : slide_ + dt / kSlideS;
  if (slide_ > target) slide_ = slide_ - dt / kSlideS < 0.0f ? 0.0f : slide_ - dt / kSlideS;
  bool anyLow = medicineDue_ || bedDue_;
  for (float level : needs.level) anyLow = anyLow || level < tuning::kMeterLowLevel;
  flashOn_ = anyLow && static_cast<int>(t_ * 2.0f) % 2 == 0;
}

void CarePanel::addDirty(DirtyRects& d) {
  // The panel's whole band (with room above for the raised icon) whenever anything on it
  // changed: where it is, the selection, the flash, a bounce, a meter's level or the stash.
  const int y = panelY();
  bool changed = y != shownY_ || menu_.selected() != shownSelected_ || pressed_ >= 0 || sick_ != shownSick_;
  shownSick_ = sick_;
  if (slide_ > 0.0f) {
    changed = changed || flashOn_ != shownFlash_ || treats_ != shownTreats_;
    for (int i = 0; i < kNeedCount; ++i) {
      changed = changed || static_cast<int>(needs_.level[i]) != static_cast<int>(shownLevels_[i]);
    }
  }
  // The band reaches up over the chosen slot's name pill.
  if (changed) d.add({0, kPanelY - kLabelUp, display_.width(), display_.height() - kPanelY + kLabelUp});
  shownY_ = y;
  shownSelected_ = menu_.selected();
  shownFlash_ = flashOn_;
  shownTreats_ = treats_;
  for (int i = 0; i < kNeedCount; ++i) shownLevels_[i] = needs_.level[i];
}

void CarePanel::render(const Needs& needs, int treats) {
  treats_ = treats;
  if (slide_ <= 0.0f) return;
  const int y = panelY(), w = display_.width(), sw = w / kCareCount;
  display_.fillRect(0, y, w, display_.height() - y, kInk);
  display_.fillRect(0, y + 2, w, display_.height() - y - 2, kWhite);
  for (int i = 0; i < kCareCount; ++i) {
    const bool sel = menu_.isOpen() && i == menu_.selected();
    const int cx = i * sw + sw / 2;
    const int bounce = i == pressed_ ? static_cast<int>(4.0f * std::sin(3.14159f * pressS_ / kPressS)) : 0;
    const int cy = y + (sel ? kIconY - 3 : kIconY) - bounce;
    const int need = kNeedOf[i];
    const bool medicine = i == kTreatSlot && sick_;
    const bool low = (need >= 0 && needs.level[need] < tuning::kMeterLowLevel) || (medicine && medicineDue_) ||
                     (i == kSleepSlot && bedDue_);
    uint16_t paper = kWhite;
    if (sel) {
      display_.fillEllipse(cx, y + kIconY - 2, sw / 2 - 3, 15, kInk);
      display_.fillEllipse(cx, y + kIconY - 2, sw / 2 - 4, 14, kHighlight);
      paper = kHighlight;
    } else if (low && flashOn_) {  // flashing: needs you
      display_.fillEllipse(cx, cy, kIcon + 4, kIcon + 3, kLow);
      paper = kLow;
    }
    if (i == kMoreSlot) {
      drawMore(display_, home_, cx, cy, paper);
    } else if (medicine) {
      drawIcon(display_, home_, Icon::Medicine, cx, cy, kIcon - 1, false, paper);
    } else if (need >= 0) {
      drawMeter(display_, home_, kIcons[i], cx, cy, kIcon, needs.level[need] / tuning::kLevelMax, paper);
    } else {
      drawIcon(display_, home_, kIcons[i], cx, cy, kIcon - 1, false, paper);
    }
    if (i == kTreat && !medicine) drawCount(cx + 15, y + 11, treats);  // today's stash
    if (sel) {  // its name in a pill above the panel, kept on screen
      const char* label = medicine ? "Medicine" : kLabels[i];
      int lx = cx - pillW(label) / 2;
      if (lx < 2) lx = 2;
      if (lx > w - 2 - pillW(label)) lx = w - 2 - pillW(label);
      drawPill(display_, lx, y - kLabelUp, label);
    }
  }
}

// A round badge with the number in it, like an app's: today's treats left.
void CarePanel::drawCount(int cx, int cy, int n) {
  char s[8];
  std::snprintf(s, sizeof s, "%d", n);
  const int size = n < 10 ? 2 : 1;
  display_.fillEllipse(cx, cy, 10, 10, kInk);
  display_.fillEllipse(cx, cy, 8, 8, n > 0 ? rgb565(214, 72, 60) : rgb565(170, 160, 150));
  display_.drawText(cx - static_cast<int>(std::strlen(s)) * 3 * size + 1, cy - 4 * size + 1, s, kWhite, size);
}

}  // namespace petcore
