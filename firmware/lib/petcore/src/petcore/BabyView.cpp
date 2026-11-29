#include "petcore/BabyView.h"

#include <cstdio>

namespace petcore {

namespace {
// The idle loop's frame rate, from the art (the frames JSON's "fps"): limited animation, 8-12 fps.
constexpr float kIdleFps = 8.0f;
constexpr float kSleepSpeed = 0.5f;  // asleep: breathing slows to half
// Awake, the bed isn't in the room at all (the home's awake background), and the baby stands on
// the bare floor a little below the egg's spot (22 px, then 13, sat too low on the device).
// Asleep, the bed is back and the baby is in it, sunk a few px like the egg, the rim in front.
constexpr float kAwakePx = 7.0f;
constexpr float kInBedPx = 3.0f;
constexpr float kBlinkS = 0.15f;     // a blink is over in a few frames
constexpr float kBlinkGapMin = 2.0f, kBlinkGapMax = 5.0f;  // seconds between blinks
constexpr int kMaxFrames = 16;
}  // namespace

BabyView::BabyView(Display& display, ImageCache& images, HomeView& home)
    : display_(display), images_(images), home_(home) {
  x_ = home_.homeX();
  yAwake_ = static_cast<float>(home_.floorY()) + kAwakePx;
  yInBed_ = static_cast<float>(home_.floorY()) + kInBedPx;
  char name[24];
  while (frames_ < kMaxFrames && frameName(name, sizeof name, frames_, false)) {
    Sprite s;
    if (!images_.info(name, s)) break;
    ++frames_;
  }
  // One box covering every frame and blink layer, in bed and out: the loop's pictures differ
  // only a little, so redrawing the whole box on each change is simpler than tracking each
  // frame's own box.
  for (float y : {yAwake_, yInBed_}) {
    for (int i = 0; i < frames_; ++i) {
      for (bool blink : {false, true}) {
        Sprite s;
        if (!frameName(name, sizeof name, i, blink) || !images_.info(name, s)) continue;
        const Rect r{static_cast<int>(x_) + s.ox, static_cast<int>(y) + s.oy, s.w, s.h};
        bounds_ = bounds_.empty() ? r : unite(bounds_, r);
        if (i == 0 && !blink) shadowHalfW_ = static_cast<float>(s.w) * 0.42f;
      }
    }
    if (!bounds_.empty()) {  // room for the shadow under the feet
      const int halfW = static_cast<int>(shadowHalfW_ * 1.05f) + 2;
      bounds_ = unite(bounds_, {static_cast<int>(x_) - halfW, static_cast<int>(y) - 12, 2 * halfW, 20});
    }
  }
}

bool BabyView::frameName(char* out, size_t n, int frame, bool blink) const {
  const int len = std::snprintf(out, n, blink ? "baby/idle%d_blink" : "baby/idle%d", frame);
  return len > 0 && static_cast<size_t>(len) < n;
}

void BabyView::update(float dt, bool asleep) {
  if (!available()) return;
  asleep_ = asleep;
  home_.setAwake(!asleep);  // the bed is only in the room at bedtime
  t_ += dt * kIdleFps * (asleep ? kSleepSpeed : 1.0f);
  if (t_ >= static_cast<float>(frames_)) t_ -= static_cast<float>(frames_);
  frame_ = static_cast<int>(t_) % frames_;
  if (blinkLeft_ > 0.0f) {
    blinkLeft_ -= dt;
  } else if ((blinkIn_ -= dt) <= 0.0f) {
    blinkLeft_ = kBlinkS;
    blinkIn_ = rng_.range(kBlinkGapMin, kBlinkGapMax);
  }
  blink_ = asleep_ || blinkLeft_ > 0.0f;
}

void BabyView::render() {
  home_.render(0, 0);
  if (!available()) return;
  const float y = asleep_ ? yInBed_ : yAwake_;
  // Two-layer shadow, as under the egg: a soft wide one and a dark contact patch.
  const int cx = static_cast<int>(x_), cy = static_cast<int>(y) - 2;  // under its feet
  display_.shadeEllipse(cx, cy, static_cast<int>(shadowHalfW_ * 1.05f), 9, 0.80f);
  display_.shadeEllipse(cx, cy - 1, static_cast<int>(shadowHalfW_ * 0.55f), 4, 0.62f);
  char name[24];
  for (bool layer : {false, true}) {
    if (layer && !blink_) break;
    if (!frameName(name, sizeof name, frame_, layer)) continue;
    const Image* img = home_.lit(name);  // darker and bluer at night
    if (!img) continue;
    display_.drawImage(img->pixels.data(), img->w, img->h, x_, y, static_cast<float>(-img->ox),
                       static_cast<float>(-img->oy));
  }
  if (asleep_) home_.renderFront(0, 0);  // tucked into its bed: the rim in front
}

void BabyView::addDirty(DirtyRects& d) {
  if (!available()) return;
  if (frame_ != shownFrame_ || blink_ != shownBlink_) d.add(bounds_);
  shownFrame_ = frame_;
  shownBlink_ = blink_;
}

bool BabyView::hit(int x, int y) const {
  constexpr int kSlop = 12;
  return x >= bounds_.x - kSlop && x < bounds_.right() + kSlop && y >= bounds_.y - kSlop &&
         y < bounds_.bottom() + kSlop;
}

}  // namespace petcore
