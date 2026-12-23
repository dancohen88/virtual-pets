#include "petcore/EggView.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "petcore/Tuning.h"

namespace petcore {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;
constexpr float kSinkPx = 3.0f;    // the egg sits slightly down into its nest, not on top
// Leaving or re-entering the nest, the egg hops clear of the rim, and swaps from behind the
// rim to in front of it at the top of the hop, where nothing overlaps (so the swap can't pop).
constexpr float kHopPx = 24.0f;    // just clears the rim (~18-21 px above the bowl's floor)
constexpr float kHopRise = 0.1f;   // fraction of the topple spent rising
constexpr float kFirstLanding = 1.0f / 2.75f;  // where easeOutBounce first touches down
constexpr float kHomeLand = 0.6f;  // fraction of the righting roll at which it lands in the bowl
constexpr int kWobbleFrames = 75;  // dizzy swing after a shake, ~2.5 s at 30 fps
constexpr long kHatchTotal = 165;  // frames (~5.5 s): tremble, squash, pop, peek, shell hat, hold

const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kGold = rgb565(255, 176, 36);  // deep enough to read on a light background
const uint16_t kRose = rgb565(255, 128, 150);
const uint16_t kIce = rgb565(214, 236, 255);
const uint16_t kWarmRed = rgb565(226, 74, 64);
const uint16_t kColdBlue = rgb565(84, 140, 226);

uint16_t darken(uint16_t c, float f) {
  const int r = static_cast<int>(static_cast<float>((c >> 11) & 31) * f);
  const int g = static_cast<int>(static_cast<float>((c >> 5) & 63) * f);
  const int b = static_cast<int>(static_cast<float>(c & 31) * f);
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

uint16_t pixelAt(const Image* img, int x, int y, uint16_t fallback) {
  if (!img || x < 0 || y < 0 || x >= img->w || y >= img->h) return fallback;
  const uint16_t c = img->pixels[static_cast<size_t>(y) * img->w + x];
  return c == kTransparent ? fallback : c;
}

// 0..1 above the incubation threshold, and 0..1 below it.
float warmAmount(const EggState& s) {
  return fx::clamp01((s.warmth - tuning::kEggWarmThreshold) /
                     (tuning::kLevelMax - tuning::kEggWarmThreshold));
}
float coldAmount(const EggState& s) {
  return fx::clamp01((tuning::kEggWarmThreshold - s.warmth) / tuning::kEggWarmThreshold);
}

}  // namespace

EggView::EggView(Display& display, SoundBank& sfx, ImageCache& images, HomeView& home)
    : display_(display), sfx_(sfx), images_(images), home_(home) {
  // The home's anchor is where the egg sits; the egg's own sprite gives its size and centre.
  homeX_ = home_.homeX();
  floorY_ = home_.floorY();
  floor_ = home_.floorColor();
  x_ = homeX_;
  if (const Image* egg = images_.get("egg/stage0")) {
    rx_ = static_cast<float>(egg->w) * 0.5f * 0.92f;  // a little in from the bbox (tail bump)
    ry_ = static_cast<float>(egg->h) * 0.5f;
    pivotX_ = static_cast<float>(-egg->ox);
    pivotY_ = static_cast<float>(-egg->oy) - ry_;
    shell_ = pixelAt(egg, static_cast<int>(pivotX_), static_cast<int>(pivotY_ + ry_ * 0.5f), shell_);
  }
}

float EggView::centreY(float angleDeg, float sx, float sy) const {
  // The lowest point of a rotated ellipse sits this far below its centre: keeps the egg
  // resting on the floor whether it's upright, leaning, squashed or lying on its side.
  const float c = std::cos(angleDeg * kDeg), s = std::sin(angleDeg * kDeg);
  const float half = std::sqrt((ry_ * sy * c) * (ry_ * sy * c) + (rx_ * sx * s) * (rx_ * sx * s));
  return static_cast<float>(floorY_) + kSinkPx - half;  // nestled a few px into the nest
}

// ------------------------------------------------------------------------------- update
void EggView::update(const EggState& s, float dt) {
  ++frame_;
  const float side = s.toppleSide >= 0 ? 1.0f : -1.0f;
  const float leftRest = ry_ + 6.0f, rightRest = 284.0f - ry_;  // lying down: clear of the thermometer
  if (!seen_) {
    seen_ = true;
    wasToppled_ = s.toppled;
    shownCracks_ = s.cracks;
    seenWobbleUntil_ = s.wobbleUntilMs;
    mercury_.snap(s.warmth / tuning::kLevelMax);
    if (s.toppled) {
      x_ = side > 0 ? rightRest : leftRest;
      angle_.snap(90.0f * side);
    }
  }

  // --- events: changes in the egg's state start effects
  if (s.cracks > shownCracks_) {
    shownCracks_ = s.cracks;
    crackBurst(1.0f);
  }
  if (s.toppled && !wasToppled_) {
    // Topple: tumble over once while rolling to the edge, bouncing as it lands.
    // Start from where the lean had rolled it, so the hand-off doesn't jump.
    // It tips over onto its side (a quarter turn, not a full flip: on hardware the flip read as
    // too boisterous for an egg).
    roll_ = Tween{x_ + fx::rollOffset(rx_, ry_, angle_.value()), side > 0 ? rightRest : leftRest,
                  angle_.value(), side * 90.0f, 0.0f, 0.9f, true};
    hitStop_.freeze(2);
    shake_.add(0.15f);
    fx::Emit dust;
    dust.kind = fx::ParticleKind::Dot;
    dust.color = darken(floor_, 0.9f);
    dust.size = 4.0f;
    dust.life = 0.45f;
    dust.drag = 3.0f;
    dust.gravity = -40.0f;
    particles_.burst(lastCx_, static_cast<float>(floorY_) - 2.0f, 8, 160.0f, dust, 100.0f, -90.0f);
    sfx_.play("topple", kChEffect, 1.0f, true, 140, 90);
    lastRollT_ = 0.0f;
  } else if (!s.toppled && wasToppled_) {
    // Righted: roll back home and pop upright with an overshoot.
    // Silent until it stands: the tock plays as it first comes upright (see the roll below).
    roll_ = Tween{x_, homeX_, angle_.value(), 0.0f, 0.0f, 0.8f, false};
    lastRollT_ = 0.0f;
  }
  wasToppled_ = s.toppled;
  if (s.wobbleUntilMs != seenWobbleUntil_) {
    seenWobbleUntil_ = s.wobbleUntilMs;
    wobbleFrames_ = kWobbleFrames;
    dizzyFrames_ = 80;
    squash_.impulse(-2.4f);  // jolted tall
    sfx_.play("dizzy", kChEffect, 1.0f, true);
  }

  // Hit-stop: on an impact everything holds still for a few frames, so it lands.
  if (hitStop_.consume()) return;

  // --- motion
  if (roll_.running()) {
    roll_.t = fx::clamp01(roll_.t + dt / roll_.duration);
    // Toppling slides out and slows (the bounces are vertical, see pose()); righting overshoots.
    const float e = roll_.bounce ? fx::easeOutQuad(roll_.t) : fx::easeOutBack(roll_.t);
    x_ = fx::lerp(roll_.x0, roll_.x1, e);
    angle_.snap(fx::lerp(roll_.a0, roll_.a1, roll_.bounce ? fx::easeOutQuad(roll_.t) : e));
    if (roll_.bounce) {
      // easeOutBounce touches down at these points: a bump for each, higher as they shrink.
      const float contacts[3] = {1.0f / 2.75f, 2.0f / 2.75f, 2.5f / 2.75f};
      for (int i = 0; i < 3; ++i) {
        if (lastRollT_ < contacts[i] && roll_.t >= contacts[i]) {
          sfx_.play("bump", kChEffect, 1.0f + 0.15f * static_cast<float>(i));
        }
      }
    } else {
      // Righting: easeOutBack first reaches upright at t = 1 - c/(c+1), then overshoots and
      // settles. The tock lands there, in sync with the egg standing up.
      constexpr float kUprightT = 1.0f - 1.70158f / 2.70158f;
      if (lastRollT_ < kUprightT && roll_.t >= kUprightT) {
        sfx_.play("pop", kChEffect, 1.0f, true, 520, 80);
      }
    }
    lastRollT_ = roll_.t;
    if (!roll_.running()) {  // landed
      if (roll_.bounce) {
        angle_.snap(90.0f * side);
        shake_.add(0.05f);
      }
      squash_.impulse(roll_.bounce ? 1.1f : 2.0f);
      fx::Emit spark;
      spark.kind = fx::ParticleKind::Sparkle;
      spark.color = kGold;
      spark.size = 4.0f;
      spark.life = 0.4f;
      spark.drag = 3.0f;
      if (!roll_.bounce) particles_.burst(x_, centreY(0, 1, 1) - ry_, 6, 200.0f, spark, 140.0f);
    }
  } else {
    float target = 90.0f * side;
    if (!s.toppled) {
      // A dead zone, then a fraction of the tilt: the egg settles into a lean rather than
      // mirroring every movement of the hand.
      const float mag = std::fabs(s.leanDeg) - tuning::kEggLeanDeadZoneDeg;
      target = mag > 0.0f ? std::copysign(mag * tuning::kEggLeanGain, s.leanDeg) : 0.0f;
    }
    angle_.setTarget(target);
    angle_.step(dt);
  }
  squash_.step(dt);
  mercury_.setTarget(s.warmth / tuning::kLevelMax);
  mercury_.step(dt);

  // --- living details
  const float warm = warmAmount(s), cold = coldAmount(s);
  if (s.warmth >= tuning::kEggWarmThreshold && !s.toppled) {
    // Heartbeat: a soft double pulse (lub-dub) every 1.2 s.
    const unsigned beat = frame_ % 36;
    if (beat == 0) {
      squash_.impulse(1.1f);
      sfx_.play("heartbeat", kChAmbient);
    }
    if (beat == 7) squash_.impulse(0.65f);
  }
  const float topY = centreY(0, 1, 1) - ry_;
  if (warm > 0.5f && frame_ % 20 == 0) {  // warmth rising off the shell
    fx::Emit e;
    e.kind = fx::ParticleKind::Heart;
    e.color = kRose;
    e.size = 5.0f;
    e.life = 1.1f;
    e.drag = 0.6f;
    e.x = lastCx_ + particles_.rng().range(-rx_, rx_);
    e.y = topY + ry_ * 0.4f;
    e.vx = particles_.rng().range(-12.0f, 12.0f);
    e.vy = -55.0f;
    particles_.emit(e);
  }
  if (cold > 0.5f && !s.toppled && frame_ % 40 == 0) sfx_.play("shiver", kChAmbient);
  if (cold > 0.4f && !s.toppled && frame_ % 14 == 0) {
    // Frost glints winking on the shell. (Not snowflakes: indoors, falling snow read as a
    // bug once the window showed real weather.)
    fx::Rng& rng = particles_.rng();
    const float a = rng.range(0.0f, 2.0f * kPi);
    const float r = rng.range(0.35f, 0.85f);
    fx::Emit e;
    e.kind = fx::ParticleKind::Sparkle;
    e.color = kIce;
    e.size = rng.unit() < 0.3f ? 4.0f : 3.0f;
    e.life = 0.5f;
    e.x = lastCx_ + std::cos(a) * rx_ * r;
    e.y = lastCy_ + std::sin(a) * ry_ * r;
    particles_.emit(e);
  }
  particles_.update(dt);
  shake_.step(dt);
  if (wobbleFrames_ > 0) --wobbleFrames_;
  if (dizzyFrames_ > 0) --dizzyFrames_;
}

void EggView::stroked(int x, int y, const EggState& s) {
  ++strokeCount_;
  squash_.impulse(1.3f);
  // Queue, don't restart: strokes come ~5 a second, and restarting the purr each time would
  // stutter its first fifth of a second. Queued, it hums on while rubbing and stops soon after.
  sfx_.play("stroke", kChStroke, particles_.rng().range(0.85f, 1.15f));
  // Fling warmth up and out from the side away from the finger, so it shows past the fingertip
  // (and never down into the floor).
  (void)y;
  const float cy = centreY(0, 1, 1);
  const float side = static_cast<float>(x) < x_ ? 1.0f : -1.0f;
  const float away = (-90.0f + side * particles_.rng().range(35.0f, 75.0f)) * kDeg;
  fx::Emit e;
  const bool warm = s.warmth >= tuning::kEggWarmThreshold;
  e.kind = warm ? fx::ParticleKind::Heart : fx::ParticleKind::Sparkle;
  e.color = warm ? kRose : kGold;
  e.size = warm ? 6.5f : 5.0f;  // big enough to read past a fingertip on the real screen
  e.life = 0.7f;
  e.drag = 1.6f;
  e.gravity = -30.0f;
  e.x = lastCx_ + std::cos(away) * rx_;
  e.y = cy + std::sin(away) * ry_;
  e.vx = std::cos(away) * 150.0f;
  e.vy = std::sin(away) * 150.0f;
  particles_.emit(e);
}

void EggView::crackBurst(float strength) {
  hitStop_.freeze(4);
  shake_.add(0.24f * strength);
  squash_.impulse(2.8f * strength);
  const float cy = centreY(angle_.value(), 1, 1) - ry_ * 0.3f;
  fx::Emit shard;
  shard.kind = fx::ParticleKind::Shard;
  shard.color = shell_;
  shard.size = 4.0f;
  shard.life = 0.8f;
  shard.gravity = 650.0f;
  shard.drag = 0.4f;
  shard.spin = 9.0f;
  particles_.burst(lastCx_, cy, static_cast<int>(10 * strength), 280.0f, shard, 150.0f, -90.0f);
  fx::Emit spark;
  spark.kind = fx::ParticleKind::Sparkle;
  spark.color = kGold;
  spark.size = 5.0f;
  spark.life = 0.5f;
  spark.drag = 2.5f;
  particles_.burst(lastCx_, cy, static_cast<int>(8 * strength), 240.0f, spark);
  sfx_.play(shownCracks_ % 2 ? "crack1" : "crack2", kChEffect, 1.0f, true, 1400, 70);
  sfx_.play("sparkle", kChChime);
}

// ------------------------------------------------------------------------------- render
EggView::Pose EggView::pose(const EggState& s) const {
  Pose p{x_, angle_.value(), 1.0f, 1.0f, shake_.offsetX(), shake_.offsetY()};
  if (!s.toppled && !roll_.running()) {
    // Trembling as it nears the tipping point: the "wobble before toppling".
    const float limit = tuning::kEggToppleDeg;
    const float danger = fx::clamp01((std::fabs(s.leanDeg) - 0.7f * limit) / (0.3f * limit));
    p.angle += std::sin(static_cast<float>(frame_) * 1.9f) * 3.0f * danger;
    // Shivering when cold.
    const float cold = coldAmount(s);
    if (cold > 0.5f) p.x += ((frame_ / 2) % 2 ? 1.0f : -1.0f) * (cold > 0.8f ? 2.0f : 1.0f);
  }
  if (wobbleFrames_ > 0) {
    // Dizzy after a shake: a slow, decaying swing. (On hardware a fast 14° looked like a twitch
    // and 26° like too much; slower reads as woozy at a smaller size.)
    p.angle += std::sin(static_cast<float>(frame_) * 0.38f) * 15.0f *
               static_cast<float>(wobbleFrames_) / static_cast<float>(kWobbleFrames);
  }
  if (roll_.running()) {
    if (roll_.bounce) {
      // Toppling: up over the rim, then down and bouncing on the same curve that times the
      // bump sounds, so each thud lands on a touchdown.
      p.lift = kHopPx * (1.0f - fx::easeOutBounce(roll_.t)) * fx::clamp01(roll_.t / kHopRise);
      if (roll_.t > kFirstLanding) p.lift *= 0.6f;  // the after-bounces small: it settles
      p.inFront = roll_.t >= kHopRise;
    } else {
      // Righted: one hop back into the bowl.
      const float u = fx::clamp01(roll_.t / kHomeLand);
      p.lift = kHopPx * std::sin(kPi * u);
      p.inFront = u < 0.5f;
    }
  } else {
    p.inFront = s.toppled;
  }
  if (!s.toppled && !roll_.running()) {
    // Lean, tremble and dizzy swing all rock the egg on its curved base (rolling, so the base
    // travels with the lean) instead of spinning it about its middle.
    p.x += fx::rollOffset(rx_, ry_, p.angle);
  }
  const fx::Scale sc = fx::squash(squash_.value());
  p.sx = sc.sx;
  p.sy = sc.sy;
  return p;
}

namespace {
constexpr float kShadowSpread = 1.05f;  // the soft shadow, against the egg's own half-width
}

float EggView::footHalfWidth(const Pose& p) const {
  const float c = std::cos(p.angle * kDeg), s = std::sin(p.angle * kDeg);
  return std::sqrt((rx_ * p.sx * c) * (rx_ * p.sx * c) + (ry_ * p.sy * s) * (ry_ * p.sy * s));
}

void EggView::drawShadow(const Pose& p, int ox, int oy) {
  const float lift = p.lift;
  const float halfW = footHalfWidth(p);
  const float k = fx::clamp01(1.0f - lift / 120.0f);
  const int cx = static_cast<int>(p.x) + ox, cy = floorY_ + oy;
  // Two layers: a soft wide shadow, and a dark contact patch right under the base. The
  // contact shadow is what makes an object read as resting on something, not hovering.
  display_.shadeEllipse(cx, cy, static_cast<int>(halfW * kShadowSpread * k), static_cast<int>(9.0f * k), 0.80f);
  display_.shadeEllipse(cx, cy - 1, static_cast<int>(halfW * 0.55f * k), static_cast<int>(4.0f * k), 0.62f);
}

void EggView::drawEgg(const char* frame, const Pose& p, int ox, int oy) {
  const float cy = centreY(p.angle, p.sx, p.sy) - p.lift;
  lastCx_ = p.x;
  lastCy_ = cy;
  lastLying_ = std::fabs(p.angle) > 45.0f;
  const Image* img = home_.lit(frame);  // darker and bluer at night
  if (!img) {
    if (std::strncmp(frame, "egg/stage", 9) != 0 && std::strncmp(frame, "egg/hatch", 9) != 0) return;
    // No asset pack (e.g. a device without its art yet): a plain inked egg.
    const int rx = static_cast<int>(rx_ * p.sx), ry = static_cast<int>(ry_ * p.sy);
    const bool lying = lastLying_;
    display_.fillEllipse(static_cast<int>(p.x) + ox, static_cast<int>(cy) + oy, (lying ? ry : rx) + 2,
                         (lying ? rx : ry) + 2, kInk);
    display_.fillEllipse(static_cast<int>(p.x) + ox, static_cast<int>(cy) + oy, lying ? ry : rx,
                         lying ? rx : ry, shell_);
    return;
  }
  // Every frame shares the egg's anchor, so the same centre point lines them all up.
  const float px = static_cast<float>(-img->ox);
  const float py = static_cast<float>(-img->oy) - ry_;
  display_.drawImage(img->pixels.data(), img->w, img->h, p.x + static_cast<float>(ox),
                     cy + static_cast<float>(oy), px, py, p.angle, p.sx, p.sy);
}

namespace {
constexpr int kTubeH = 100;  // the thermometer's glass
}

int EggView::mercuryPx() const {
  return static_cast<int>(static_cast<float>(kTubeH) * fx::clamp01(mercury_.value()));
}

void EggView::drawThermometer(const EggState& s, int ox, int oy) {
  // A little glass thermometer standing in the scene (diegetic UI: part of the world, not a HUD).
  const int x = 300 + ox, top = 70 + oy, w = 10, h = kTubeH, cx = x + w / 2, bulbY = top + h + 8;
  display_.fillRect(x - 2, top, w + 4, h, kInk);
  display_.fillEllipse(cx, top, w / 2 + 2, w / 2 + 2, kInk);
  display_.fillEllipse(cx, bulbY, 11, 11, kInk);
  display_.fillRect(x, top, w, h, kWhite);
  display_.fillEllipse(cx, top, w / 2, w / 2, kWhite);
  const uint16_t mercury = s.warmth >= tuning::kEggWarmThreshold ? kWarmRed : kColdBlue;
  const int fill = mercuryPx();
  display_.fillRect(x + 2, top + h - fill, w - 4, fill + 2, mercury);
  display_.fillEllipse(cx, bulbY, 8, 8, mercury);
  display_.fillEllipse(cx - 3, bulbY - 3, 2, 2, kWhite);  // a glint on the glass
  const int tick = top + h - static_cast<int>(static_cast<float>(h) * tuning::kEggWarmThreshold /
                                              tuning::kLevelMax);
  display_.fillRect(x - 6, tick - 1, 5, 2, kInk);
}

void EggView::drawDizzyStars(const Pose& p, int ox, int oy) {
  if (dizzyFrames_ <= 0) return;
  const float topY = centreY(p.angle, p.sx, p.sy) - p.lift - ry_ - 10.0f;
  for (int i = 0; i < 3; ++i) {
    const float a = static_cast<float>(frame_) * 0.22f + static_cast<float>(i) * 2.094f;
    const int sx = static_cast<int>(p.x + std::cos(a) * rx_ * 0.9f) + ox;
    const int sy = static_cast<int>(topY + std::sin(a) * 7.0f) + oy;
    const int r = 4;
    for (int t = 0; t < 2; ++t) {  // 2 px lines so they read at 200 ppi
      display_.drawLine(sx - r, sy + t, sx + r, sy + t, kGold);
      display_.drawLine(sx + t, sy - r, sx + t, sy + r, kGold);
    }
  }
}

void EggView::render(const EggState& s) {
  const Pose p = pose(s);
  const int ox = p.shakeX, oy = p.shakeY;
  home_.render(ox, oy);
  if (p.inFront) home_.renderFront(ox, oy);  // out of the bowl: the rim is behind it
  drawShadow(p, ox, oy);
  char frame[16];
  std::snprintf(frame, sizeof frame, "egg/stage%d", s.cracks > 3 ? 3 : s.cracks);
  drawEgg(frame, p, ox, oy);
  // Temperature lives on the egg: frost creeping in as it cools, a rosy blush when warm.
  const float cold = coldAmount(s), warm = warmAmount(s);
  if (cold > 0.75f) {
    drawEgg("egg/frost3", p, ox, oy);
  } else if (cold > 0.45f) {
    drawEgg("egg/frost2", p, ox, oy);
  } else if (cold > 0.15f) {
    drawEgg("egg/frost1", p, ox, oy);
  } else if (warm > 0.3f && !s.toppled && frame_ % 36 < 8) {
    // The blush flushes with each heartbeat ("lub"), so warmth reads as life, not a UI state.
    drawEgg("egg/warm", p, ox, oy);
  }
  if (!p.inFront) home_.renderFront(ox, oy);  // the rim in front of the egg's base: it sits *in* the nest
  particles_.render(display_, ox, oy);
  drawDizzyStars(p, ox, oy);
  drawThermometer(s, ox, oy);
}

bool EggView::hit(int x, int y) const {
  const float rx = (lastLying_ ? ry_ : rx_) + 16.0f, ry = (lastLying_ ? rx_ : ry_) + 16.0f;
  const float dx = (static_cast<float>(x) - lastCx_) / rx, dy = (static_cast<float>(y) - lastCy_) / ry;
  return dx * dx + dy * dy <= 1.0f;
}

// -------------------------------------------------------------------------------- hatch
void EggView::updateHatch(float dt) {
  if (hatchFrame_ < 0) {
    hatchFrame_ = 0;
    roll_.t = 1.0f;
    angle_.snap(0.0f);
  }
  if (hitStop_.consume()) return;
  ++hatchFrame_;
  ++frame_;
  const long f = hatchFrame_;
  const float topY = centreY(0, 1, 1) - ry_;
  fx::Emit spark;
  spark.kind = fx::ParticleKind::Sparkle;
  spark.color = kGold;
  spark.size = 5.0f;
  spark.life = 0.6f;
  spark.drag = 2.2f;
  if (f < 40 && f % 9 == 0) {  // tiny chips fly as it strains
    fx::Emit chip;
    chip.kind = fx::ParticleKind::Shard;
    chip.color = shell_;
    chip.size = 3.0f;
    chip.life = 0.5f;
    chip.gravity = 500.0f;
    chip.spin = 8.0f;
    particles_.burst(x_, topY + ry_ * 0.6f, 2, 160.0f, chip, 120.0f);
  }
  if (f == 2 || f == 22) sfx_.play("strain", kChEffect, f == 2 ? 1.0f : 1.12f, true, 900, 25);
  if (f == 40) {  // anticipation: a deep squash before the pop
    squash_.impulse(3.5f);
    sfx_.play("strain", kChEffect, 0.8f, true, 300, 80);
  }
  if (f == 52) {  // POP
    home_.setAwake(true);  // the nest goes (no bed while the baby is up), hidden in the shake and shards
    hitStop_.freeze(5);
    shake_.add(0.85f);
    fx::Emit shard;
    shard.kind = fx::ParticleKind::Shard;
    shard.color = shell_;
    shard.size = 5.0f;
    shard.life = 0.9f;
    shard.gravity = 650.0f;
    shard.spin = 10.0f;
    particles_.burst(x_, topY + ry_ * 0.6f, 14, 330.0f, shard, 200.0f);
    particles_.burst(x_, topY + ry_ * 0.6f, 12, 280.0f, spark);
    squash_.impulse(-5.0f);
    sfx_.play("hatch_pop", kChEffect, 1.0f, true, 1320, 120);
    sfx_.play("sparkle", kChChime);
  }
  if (f == 78) {  // peek
    particles_.burst(x_, topY + ry_ * 0.5f, 8, 200.0f, spark);
    sfx_.play("peek", kChVoice, 1.2f, true, 880, 60);  // a baby: pitched up
  }
  if (f == 104) {  // shell hat: the big moment
    squash_.impulse(-4.5f);
    shake_.add(0.3f);
    fx::Emit heart;
    heart.kind = fx::ParticleKind::Heart;
    heart.color = kRose;
    heart.size = 5.0f;
    heart.life = 1.2f;
    heart.drag = 1.2f;
    heart.gravity = -40.0f;
    particles_.burst(x_, topY, 10, 230.0f, heart, 220.0f);
    particles_.burst(x_, topY, 16, 300.0f, spark);
    sfx_.play("fanfare", kChEffect, 1.0f, true, 1760, 220);
    sfx_.play("sparkle", kChChime, 1.2f);
  }
  if (f > 112 && f % 8 == 0) {  // confetti drizzle while it soaks up the applause
    fx::Emit c = spark;
    c.kind = (f / 8) % 2 ? fx::ParticleKind::Sparkle : fx::ParticleKind::Heart;
    c.color = (f / 8) % 2 ? kGold : kRose;
    c.x = x_ + particles_.rng().range(-90.0f, 90.0f);
    c.y = topY - 30.0f;
    c.vy = 30.0f;
    c.drag = 0.0f;
    c.life = 1.2f;
    particles_.emit(c);
  }
  squash_.step(dt);
  particles_.update(dt);
  shake_.step(dt);
}

EggView::Pose EggView::hatchPose(const char** frameOut) const {
  const long f = hatchFrame_ < 0 ? 0 : hatchFrame_;
  Pose p{x_, 0.0f, 1.0f, 1.0f, shake_.offsetX(), shake_.offsetY()};
  const fx::Scale sc = fx::squash(squash_.value());
  p.sx = sc.sx;
  p.sy = sc.sy;
  const char* frame = "egg/hatch4";
  if (f < 40) {
    frame = "egg/stage3";
    // Straining: a tremble that builds.
    const float k = static_cast<float>(f) / 40.0f;
    p.angle = std::sin(static_cast<float>(f) * 2.3f) * (1.5f + 8.0f * k * k);
  } else if (f < 52) {
    frame = "egg/hatch1";
    p.angle = std::sin(static_cast<float>(f) * 3.1f) * 3.0f;
  } else if (f < 78) {
    frame = "egg/hatch2";
  } else if (f < 104) {
    frame = "egg/hatch3";
  } else {
    // A gentle bob under the shell hat.
    p.angle = std::sin(static_cast<float>(f) * 0.15f) * 3.0f;
  }
  *frameOut = frame;
  return p;
}

void EggView::renderHatch() {
  const char* frame;
  const Pose p = hatchPose(&frame);
  home_.render(p.shakeX, p.shakeY);
  drawShadow(p, p.shakeX, p.shakeY);
  drawEgg(frame, p, p.shakeX, p.shakeY);
  home_.renderFront(p.shakeX, p.shakeY);
  particles_.render(display_, p.shakeX, p.shakeY);
}

Rect EggView::eggBounds(const char* frame, const Pose& p) const {
  const float cy = centreY(p.angle, p.sx, p.sy) - p.lift;
  const Image* img = images_.get(frame);  // the lit (night) copy has the same geometry
  if (!img) {
    const float r = (rx_ > ry_ ? rx_ : ry_) * 1.2f + 4.0f;
    return {static_cast<int>(p.x - r), static_cast<int>(cy - r), static_cast<int>(2 * r), static_cast<int>(2 * r)};
  }
  return transformedBounds(p.x, cy, static_cast<float>(img->w), static_cast<float>(img->h),
                           static_cast<float>(-img->ox), static_cast<float>(-img->oy) - ry_, p.angle, p.sx,
                           p.sy, 3);
}

void EggView::addDirty(const EggState* s, DirtyRects& d) {
  Rect now[6];
  int n = 0;
  const char* frame = "egg/stage0";
  char stage[16];
  Pose p;
  if (s) {
    p = pose(*s);
    std::snprintf(stage, sizeof stage, "egg/stage%d", s->cracks > 3 ? 3 : s->cracks);
    frame = stage;
  } else {
    p = hatchPose(&frame);
  }
  // Screen shake moves everything: redraw it all while shaking (and once after, to settle).
  const bool shaking = p.shakeX != 0 || p.shakeY != 0;
  if (shaking || prevShake_) d.addFull();
  prevShake_ = shaking;

  now[n++] = eggBounds(frame, p);
  // The shadow as wide as it is drawn (at most: lifting shrinks it). A box wider than the egg
  // would widen the egg's too, since the two merge.
  const int half = static_cast<int>(footHalfWidth(p) * kShadowSpread) + 2;
  now[n++] = {static_cast<int>(p.x) - half, floorY_ - 12, 2 * half + 1, 22};
  if (dizzyFrames_ > 0) {
    const int top = static_cast<int>(centreY(p.angle, p.sx, p.sy) - ry_) - 22;
    now[n++] = {static_cast<int>(p.x - rx_) - 8, top, static_cast<int>(2 * rx_) + 16, 26};
  }
  int x0, y0, x1, y1;
  if (particles_.bounds(x0, y0, x1, y1)) now[n++] = {x0, y0, x1 - x0, y1 - y0};
  if (s) {
    // The thermometer only when its mercury moves a pixel or changes colour: marked every frame,
    // its box joined the egg's and redrew over half the screen for a still picture.
    const int mercury = mercuryPx();
    const bool warm = s->warmth >= tuning::kEggWarmThreshold;
    if (mercury != dirtyMercury_ || warm != dirtyWarm_) now[n++] = {286, 56, 34, 140};
    dirtyMercury_ = mercury;
    dirtyWarm_ = warm;
  } else if (dirtyMercury_ >= 0) {
    now[n++] = {286, 56, 34, 140};  // the hatch has no thermometer: clear it away
    dirtyMercury_ = -1;
  }

  for (int i = 0; i < prevN_; ++i) d.add(prev_[i]);
  for (int i = 0; i < n; ++i) d.add(now[i]);
  for (int i = 0; i < n; ++i) prev_[i] = now[i];
  prevN_ = n;
}

bool EggView::hatchDone() const { return hatchFrame_ >= kHatchTotal; }
void EggView::skipHatch() { hatchFrame_ = kHatchTotal; }

}  // namespace petcore
