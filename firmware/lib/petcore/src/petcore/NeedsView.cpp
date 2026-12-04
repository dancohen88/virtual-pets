#include "petcore/NeedsView.h"

#include <cmath>

namespace petcore {

namespace {
const uint16_t kInk = rgb565(48, 52, 74);
const uint16_t kCard = rgb565(252, 246, 236);
const uint16_t kLow = rgb565(250, 196, 196);
const uint16_t kBubble = rgb565(255, 255, 255);
constexpr float kSlideS = 0.25f;
constexpr int kCardW = 216, kCardH = 36, kCardTop = 4;
constexpr int kIcon = 13;  // half-size of a meter icon
constexpr float kPopS = 0.15f;
constexpr float kPressS = 0.3f;  // a tapped meter's bounce
const Icon kMeters[kNeedCount] = {Icon::Bone, Icon::Heart, Icon::Moon, Icon::Bubbles};
}  // namespace

NeedsView::NeedsView(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx)
    : display_(display), home_(home), baby_(baby), sfx_(sfx) {}

void NeedsView::peek() { holdS_ = tuning::kPeekS; }

bool NeedsView::overCard(int x, int y) const {
  if (slide_ <= 0.0f) return false;
  const Rect c = cardRect();
  return x >= c.x && x < c.right() && y >= c.y - 6 && y < c.bottom() + 6;
}

Need NeedsView::tap(int x, int y) {
  if (slide_ < 1.0f || !overCard(x, y)) return Need::Count;
  const Rect c = cardRect();
  const int i = (x - c.x) * kNeedCount / c.w;
  if (i < 0 || i >= kNeedCount) return Need::Count;
  pressed_ = i;
  pressS_ = kPressS;
  holdS_ = kPressS;  // tuck away once the bounce is done
  if (static_cast<Need>(i) == Need::Affection) strokeHintS_ = 3.0f;
  sfx_.play("meter_tap", kChChime, 1.0f, true);
  return static_cast<Need>(i);
}

Rect NeedsView::cardRect() const {
  const int x = (display_.width() - kCardW) / 2;
  const int y = kCardTop - static_cast<int>((1.0f - slide_) * static_cast<float>(kCardH + kCardTop + 2));
  return {x, y, kCardW, kCardH};
}

Rect NeedsView::bubbleRect() const {
  const Rect& head = baby_.headBox();
  return {head.right() - 8, head.y - 54, 52, 57};
}

void NeedsView::update(float dt, const Simulation& sim, bool canHint) {
  t_ += dt;
  if (pressS_ > 0.0f && (pressS_ -= dt) <= 0.0f) pressed_ = -1;
  if (strokeHintS_ > 0.0f) strokeHintS_ -= dt;
  // Interface sounds (silent until the pack has them): the card setting off down or back up.
  if (holdS_ > 0.0f && slide_ <= 0.0f) sfx_.play("card_down", kChChime, 1.0f, true);
  if (holdS_ - dt <= 0.0f && holdS_ > 0.0f && pressed_ < 0 && slide_ >= 1.0f) sfx_.play("card_up", kChChime, 1.0f, true);
  if (holdS_ > 0.0f) {
    holdS_ -= dt;
    slide_ = slide_ + dt / kSlideS > 1.0f ? 1.0f : slide_ + dt / kSlideS;
  } else {
    slide_ = slide_ - dt / kSlideS < 0.0f ? 0.0f : slide_ - dt / kSlideS;
  }
  bool anyLow = false;
  for (float level : sim.state().needs.level) anyLow = anyLow || level < tuning::kMeterLowLevel;
  flashOn_ = anyLow && static_cast<int>(t_ * 2.0f) % 2 == 0;

  // A thought bubble for the lowest need under the hint level (hygiene has the smelly cloud).
  if (hintS_ > 0.0f) {
    hintS_ -= dt;
    if (!canHint) hintS_ = 0.0f;
  } else if (canHint && (hintIn_ -= dt) <= 0.0f) {
    int lowest = -1;
    for (int i = 0; i < kNeedCount; ++i) {
      if (static_cast<Need>(i) == Need::Hygiene) continue;
      const float level = sim.state().needs.level[i];
      if (level < tuning::kHintLevel && (lowest < 0 || level < sim.state().needs.level[lowest])) lowest = i;
    }
    if (lowest >= 0) {
      hint_ = kMeters[lowest];
      hintS_ = tuning::kHintShowS;
      sfx_.play("bubble", kChChime);
    }
    hintIn_ = tuning::kHintEveryS;
  }
}

void NeedsView::addDirty(DirtyRects& d) {
  const bool moving = (slide_ > 0.0f && slide_ < 1.0f) || pressed_ >= 0;
  const bool flashing = slide_ > 0.0f && flashOn_ != shownFlash_;
  const bool bubble = hintS_ > 0.0f;
  Rect now{};
  if (slide_ > 0.0f) {  // the card plus its ink outline, which sits 1 px outside it
    const Rect c = cardRect();
    now = {c.x - 2, c.y - 2, c.w + 4, c.h + 4};
  }
  if (bubble) now = now.empty() ? bubbleRect() : unite(now, bubbleRect());
  const bool active = slide_ > 0.0f || bubble;
  const bool moved = now.x != shown_.x || now.y != shown_.y || now.w != shown_.w || now.h != shown_.h;
  if (moving || moved || flashing || bubble || active != wasActive_) {  // (moved: the slide's last step too)
    if (!shown_.empty()) d.add(shown_);
    if (!now.empty()) d.add(now);
  }
  shown_ = now;
  shownFlash_ = flashOn_;
  wasActive_ = active;
}

void NeedsView::render(const Simulation& sim) {
  if (slide_ > 0.0f) {
    const Rect c = cardRect();
    // The card: rounded, inked.
    display_.fillRect(c.x + 4, c.y - 1, c.w - 8, c.h + 2, kInk);
    display_.fillRect(c.x - 1, c.y + 4, c.w + 2, c.h - 8, kInk);
    for (int cx : {c.x + 4, c.right() - 5}) {
      for (int cy : {c.y + 4, c.bottom() - 5}) display_.fillEllipse(cx, cy, 5, 5, kInk);
    }
    display_.fillRect(c.x + 4, c.y, c.w - 8, c.h, kCard);
    display_.fillRect(c.x, c.y + 4, c.w, c.h - 8, kCard);
    for (int cx : {c.x + 4, c.right() - 5}) {
      for (int cy : {c.y + 4, c.bottom() - 5}) display_.fillEllipse(cx, cy, 4, 4, kCard);
    }
    const int step = c.w / kNeedCount;
    for (int i = 0; i < kNeedCount; ++i) {
      const float level = sim.state().needs.level[i] / tuning::kLevelMax;
      const int bounce = i == pressed_ ? static_cast<int>(4.0f * std::sin(3.14159f * pressS_ / kPressS)) : 0;
      const int x = c.x + step / 2 + i * step, y = c.y + c.h / 2 - bounce;
      const bool low = sim.state().needs.level[i] < tuning::kMeterLowLevel;
      if (low && flashOn_) display_.fillEllipse(x, y, kIcon + 5, kIcon + 4, kLow);  // flashing: needs you
      drawMeter(display_, home_, kMeters[i], x, y, kIcon, level, low && flashOn_ ? kLow : kCard);
    }
  }
  if (hintS_ > 0.0f) {
    // Pops up, bobs gently, and goes: two little puffs leading up to the bubble with the icon.
    const float age = tuning::kHintShowS - hintS_;
    const float pop = age < kPopS ? age / kPopS : 1.0f;
    const Rect b = bubbleRect();
    const int bob = static_cast<int>(2.0f * std::sin(t_ * 3.0f));
    const int r = static_cast<int>(17.0f * pop);
    const int bx = b.x + 32, by = b.y + 20 + bob;
    const Rect& head = baby_.headBox();
    display_.fillEllipse(head.right() - 2, head.y - 4, 3, 3, kInk);
    display_.fillEllipse(head.right() - 2, head.y - 4, 2, 2, kBubble);
    display_.fillEllipse(head.right() + 5, head.y - 13, 5, 4, kInk);
    display_.fillEllipse(head.right() + 5, head.y - 13, 4, 3, kBubble);
    if (r > 2) {
      display_.fillEllipse(bx, by, r + 1, r, kInk);
      display_.fillEllipse(bx, by, r, r - 1, kBubble);
      if (pop >= 1.0f) drawIcon(display_, home_, hint_, bx, by, 10, false, kBubble);
    }
  }
}

}  // namespace petcore
