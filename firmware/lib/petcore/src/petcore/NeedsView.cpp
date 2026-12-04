#include "petcore/NeedsView.h"

#include <cmath>

namespace petcore {

namespace {
const uint16_t kInk = rgb565(48, 52, 74);
const uint16_t kBubble = rgb565(255, 255, 255);
constexpr float kPopS = 0.15f;
const Icon kMeters[kNeedCount] = {Icon::Bone, Icon::Heart, Icon::Moon, Icon::Bubbles};
}  // namespace

NeedsView::NeedsView(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx)
    : display_(display), home_(home), baby_(baby), sfx_(sfx) {}

Rect NeedsView::bubbleRect() const {
  const Rect& head = baby_.headBox();
  return {head.right() - 8, head.y - 54, 52, 57};
}

void NeedsView::update(float dt, const Simulation& sim, bool canHint) {
  t_ += dt;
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
  const Rect now = hintS_ > 0.0f ? bubbleRect() : Rect{};
  if (!shown_.empty()) d.add(shown_);
  if (!now.empty()) d.add(now);
  shown_ = now;
}

void NeedsView::render() {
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
