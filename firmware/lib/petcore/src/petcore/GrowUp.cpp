#include "petcore/GrowUp.h"

#include <cmath>
#include <cstring>

#include "petcore/Icons.h"
#include "petcore/NeedsView.h"

namespace petcore {

namespace {
constexpr float kPi = 3.14159265f;
const uint16_t kInk = rgb565(42, 37, 48);
const uint16_t kCream = rgb565(255, 248, 230);
const uint16_t kYellow = rgb565(255, 216, 74);
const uint16_t kPale = rgb565(255, 246, 200);
const uint16_t kWhite = rgb565(255, 255, 255);
const char* const kBannerText = "I feel weird!";

// The signs' lengths and beats (seconds).
constexpr float kPaceOutS = 1.0f, kPaceBackS = 1.6f, kPaceEndS = 2.6f;  // out, pause, back
constexpr float kRumbleJoltS = 0.4f, kRumbleThinkS = 0.3f, kRumbleEndS = 3.2f;
constexpr float kStretchUpS = 0.2f, kStretchHoldS = 0.7f, kStretchDownS = 1.2f, kStretchEndS = 1.9f;

float seg(float t, float a, float b) { return t <= a ? 0.0f : t >= b ? 1.0f : (t - a) / (b - a); }
float ease(float p) { return p * p * (3.0f - 2.0f * p); }

void star(Display& d, int x, int y, int r, uint16_t c) {  // a four-pointed sparkle
  d.fillTriangle(x - r, y, x + r, y, x, y - r * 2, c);
  d.fillTriangle(x - r, y, x + r, y, x, y + r * 2, c);
  d.fillTriangle(x, y - r, x, y + r, x - r * 2, y, c);
  d.fillTriangle(x, y - r, x, y + r, x + r * 2, y, c);
}
}  // namespace

GrowUp::GrowUp(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const tuning::GrowStyle& style)
    : display_(display), home_(home), baby_(baby), sfx_(sfx), style_(style) {}

bool GrowUp::update(float dt, bool signs, bool ready, bool free, bool watched) {
  free_ = free;
  t_ += dt;
  switch (phase_) {
    case Phase::Moment:
      return playMoment(dt);
    case Phase::Sign:
      if (!free || ready) endSign();  // something else came up (or it's time): it stops
      else playSign();
      return false;
    case Phase::Prompt:
      if (!ready) {
        phase_ = Phase::Idle;
      } else if (free && watched && (promptT_ += dt) >= tuning::kGrowAutoStartS) {
        begin();  // held but nobody tapped: it starts by itself
      }
      return false;
    case Phase::Idle:
      if (ready && free) {
        phase_ = Phase::Prompt;
        promptT_ = t_ = 0.0f;
        sfx_.play("grow_ready", kChChime, 1.0f, true, 1320, 120);
      } else if (signs && free && (signIn_ -= dt) <= 0.0f) {
        startSign();
      }
      return false;
  }
  return false;
}

// ---------------------------------------------------------------- the signs
void GrowUp::startSign() {
  sign_ = lastSign_ == GrowSign::Pace ? GrowSign::Rumble : lastSign_ == GrowSign::Rumble ? GrowSign::Stretch : GrowSign::Pace;
  lastSign_ = sign_;
  phase_ = Phase::Sign;
  t_ = 0.0f;
  cue_ = 0;
  signIn_ = tuning::kGrowSignEveryS;
  playSign();
}

void GrowUp::playSign() {
  switch (sign_) {
    case GrowSign::Pace: {  // trots off to the left, stops, trots back (its run loop, when it has one)
      const bool run = baby_.hasArt(BabyPose::Run);
      if (cue_ == 0 || (cue_ == 1 && t_ >= kPaceBackS)) {
        sfx_.play(style_.paceSound, kChEffect, 1.0f, true);
        ++cue_;
      }
      float dx = 0.0f;
      int facing = -1;
      bool moving = true;
      if (t_ < kPaceOutS) {
        dx = -style_.pacePx * ease(seg(t_, 0.0f, kPaceOutS));
      } else if (t_ < kPaceBackS) {
        dx = -style_.pacePx;
        moving = false;
      } else {
        dx = -style_.pacePx * (1.0f - ease(seg(t_, kPaceBackS, kPaceEndS)));
        facing = 1;
      }
      baby_.setTravel(dx, facing);
      baby_.setPose(run && moving ? BabyPose::Run : BabyPose::Idle);
      if (t_ >= kPaceEndS) endSign();
      break;
    }
    case GrowSign::Rumble: {  // a jolt as its tummy rumbles, then a thought of its bowl
      if (cue_ == 0) {
        sfx_.play("tummy_rumble", kChEffect, 1.0f, true, 180, 300);
        ++cue_;
      }
      const float jolt = t_ < kRumbleJoltS ? (static_cast<int>(t_ * 40.0f) % 2 ? 1.5f : -1.5f) : 0.0f;
      baby_.setTravel(jolt, 1);
      if (t_ >= kRumbleEndS) endSign();
      break;
    }
    case GrowSign::Stretch: {  // up tall and thin, a wobble on the way down
      if (cue_ == 0 && t_ >= kStretchUpS) {
        sfx_.play(style_.stretchSound, kChVoice, 1.0f, true);
        ++cue_;
      }
      const float k = t_ < kStretchHoldS ? ease(seg(t_, kStretchUpS, kStretchHoldS))
                                         : 1.0f - ease(seg(t_, kStretchDownS, kStretchEndS));
      float sy = 1.0f + 0.14f * k;
      if (t_ > kStretchDownS) sy += 0.03f * std::sin((t_ - kStretchDownS) * 30.0f) * (1.0f - seg(t_, kStretchDownS, kStretchEndS));
      baby_.setScale(1.0f - 0.05f * k, sy);
      if (t_ >= kStretchEndS) endSign();
      break;
    }
    case GrowSign::None: endSign(); break;
  }
}

void GrowUp::endSign() {
  if (sign_ == GrowSign::Pace || sign_ == GrowSign::Rumble) {
    baby_.setTravel(0.0f, 1);
    baby_.setPose(BabyPose::Idle);
  }
  baby_.setScale(1.0f, 1.0f);
  phase_ = Phase::Idle;
  sign_ = GrowSign::None;
}

// ---------------------------------------------------------------- the moment
void GrowUp::begin() {
  if (phase_ == Phase::Sign) endSign();
  phase_ = Phase::Moment;
  t_ = 0.0f;
  pulse_ = 0.0f;
  cue_ = 0;
  sfx_.play("grow_tap", kChChime, 1.0f, true, 990, 80);
}

bool GrowUp::playMoment(float dt) {
  bool grew = false;
  // The sounds, in order: the build, the pop (and the flash), the fanfare, the sparkle.
  if (cue_ == 0 && t_ >= kDimS) {
    sfx_.play("grow_build", kChAmbient, 1.0f, true, 440, 200);
    ++cue_;
  }
  if (cue_ == 1 && t_ >= kFlashS) {
    sfx_.play("grow_pop", kChEffect, 1.0f, true, 880, 150);
    grew = true;
    ++cue_;
  }
  if (cue_ == 2 && t_ >= kBannerS) {
    sfx_.play("fanfare", kChAmbient, 1.0f, true, 660, 200);
    ++cue_;
  }
  if (cue_ == 3 && t_ >= kBannerS + 0.2f) {
    sfx_.play("sparkle", kChChime, 1.0f, true);
    ++cue_;
  }
  // The puppy glows brighter and pulses faster and faster; the teen comes out of the flash white
  // and fades back to itself.
  if (t_ < kFlashS) {
    const float hz = 1.0f + 4.0f * seg(t_, kDimS, kFlashS);
    if (t_ > kDimS) pulse_ += dt * hz * 2.0f * kPi;
    const float s = 1.0f + 0.06f * std::sin(pulse_) * seg(t_, kDimS, kDimS + 0.6f);
    baby_.setScale(s, s);
    baby_.setGlow(0.85f * seg(t_, kDimS, kFlashS - 0.1f));
  } else {
    baby_.setScale(1.0f, 1.0f);
    baby_.setGlow(1.0f - seg(t_, kFlashS, kFlashS + 1.0f));
  }
  if (t_ >= kEndS) {
    phase_ = Phase::Idle;
    baby_.setGlow(0.0f);
    home_.dropGlows();
    baby_.excite();  // its happy wiggle
    clearNext_ = true;
  }
  return grew;
}

// ---------------------------------------------------------------- drawing
Rect GrowUp::head() const {
  if (baby_.available() && !baby_.headBox().empty()) return baby_.headBox();
  return {140, 70, 40, 30};  // the placeholder blob's top
}

Rect GrowUp::overlay() const {
  if (phase_ == Phase::Prompt && free_) {
    const Rect h = head();
    return {h.x + h.w / 2 - 16, h.y - 56, 32, 36};
  }
  if (sign() == GrowSign::Rumble && t_ >= kRumbleThinkS) return thoughtBubbleRect(head());
  return {};
}

void GrowUp::addDirty(DirtyRects& d) {
  if (active() || clearNext_) d.addFull();
  clearNext_ = false;
  const Rect now = active() ? Rect{} : overlay();
  if (!shown_.empty()) d.add(shown_);
  if (!now.empty()) d.add(now);
  shown_ = now;
}

void GrowUp::render() {
  if (active()) {
    drawMoment();
  } else if (phase_ == Phase::Prompt && free_) {
    drawPrompt();
  } else if (sign() == GrowSign::Rumble && t_ >= kRumbleThinkS) {
    drawThoughtBubble(display_, home_, head(), Icon::Bowl, seg(t_, kRumbleThinkS, kRumbleThinkS + 0.15f), 0);
  }
}

void GrowUp::drawPrompt() {  // a yellow "!" badge, bouncing over its head
  const Rect h = head();
  const int x = h.x + h.w / 2;
  const int y = h.y - 36 - static_cast<int>(4.0f * std::fabs(std::sin(t_ * 5.0f)));
  display_.fillEllipse(x, y, 13, 13, kInk);
  display_.fillEllipse(x, y, 11, 11, kYellow);
  display_.drawText(x - 5, y - 7, "!", kInk, 2);
}

void GrowUp::drawMoment() {
  Display& d = display_;
  const int w = d.width(), h = d.height();
  // The room dims (and comes back at the end); the pet is drawn again on top, bright.
  const float dim = t_ < kBannerOffS ? seg(t_, 0.0f, kDimS) : 1.0f - seg(t_, kBannerOffS + 0.1f, kEndS);
  if (dim > 0.0f) {
    d.shadeEllipse(w / 2, h / 2, 240, 200, 1.0f - 0.55f * dim);
    baby_.drawPet();
  }
  // Sparkles twinkling round the teen.
  if (t_ >= kFlashS + 0.2f && t_ < kFlashS + 2.6f && baby_.available()) {
    const Rect box = baby_.placed();
    const float life = seg(t_, kFlashS + 0.2f, kFlashS + 2.6f);
    uint32_t seed = 5u;
    auto rnd = [&seed] {
      seed = seed * 1664525u + 1013904223u;
      return static_cast<float>(seed >> 8) / 16777216.0f;
    };
    for (int i = 0; i < 14; ++i) {
      const int x = box.x - 10 + static_cast<int>(rnd() * (box.w + 20));
      const int y = box.y - 12 + static_cast<int>(rnd() * (box.h + 8));
      const float k = std::sin(kPi * seg(life * 1.4f - rnd() * 0.4f, 0.0f, 1.0f));
      if (k > 0.05f) star(d, x, y, 1 + static_cast<int>(3.0f * k), i % 3 ? kPale : kYellow);
    }
  }
  // The flash: a few frames of white.
  if (t_ >= kFlashS && t_ < kFlashS + 0.15f) d.fillRect(0, 0, w, h, kWhite);
  // The banner slides down from the top, and back up.
  if (t_ >= kBannerS && t_ < kBannerOffS + 0.4f) {
    const float k = t_ < kBannerOffS ? seg(t_, kBannerS, kBannerS + 0.4f) : 1.0f - seg(t_, kBannerOffS, kBannerOffS + 0.4f);
    const int len = static_cast<int>(std::strlen(kBannerText));
    const int bw = len * 12 + 36, bh = 34;
    const int bx = (w - bw) / 2, by = -40 + static_cast<int>(52.0f * ease(k));
    d.fillRect(bx, by, bw, bh, kInk);
    d.fillRect(bx + 3, by + 3, bw - 6, bh - 6, kCream);
    d.drawText(w / 2 - len * 6, by + 10, kBannerText, kInk, 2);
  }
}

}  // namespace petcore
