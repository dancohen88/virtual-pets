#pragma once
// Juice toolkit: the small effects that make interactions feel alive. Easing curves,
// springs, squash & stretch, particles, screen shake and hit-stop.
//
// Everything is deterministic (seedable RNG, no clocks) and allocation-free (fixed pools),
// so it runs the same in tests, the simulator and on the Core2. Sizes are native pixels on
// a 2" 320x240 screen (~8 px per mm): keep marks >= 2-3 px, and fling particles outward so
// they show past a fingertip (~80 px).

#include <cmath>
#include <cstdint>

#include "petcore/Platform.h"

namespace petcore {
namespace fx {

// ------------------------------------------------------------------------------- easing
// Easing curves map linear progress t in [0,1] to shaped progress (Robert Penner's set).
// All return 0 at t=0 and 1 at t=1; "Back" and "Elastic" overshoot in between.

inline float clamp01(float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

inline float linear(float t) { return clamp01(t); }
inline float easeInQuad(float t) { t = clamp01(t); return t * t; }
inline float easeOutQuad(float t) { t = clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t); }
inline float easeInOutSine(float t) { return 0.5f - 0.5f * std::cos(3.14159265f * clamp01(t)); }
// Pulls back before moving: anticipation, one of the principles of animation.
inline float easeInBack(float t) {
  t = clamp01(t);
  constexpr float c = 1.70158f;
  return (c + 1.0f) * t * t * t - c * t * t;
}
// Overshoots the end, then settles: a "pop".
inline float easeOutBack(float t) {
  t = clamp01(t) - 1.0f;
  constexpr float c = 1.70158f;
  return 1.0f + (c + 1.0f) * t * t * t + c * t * t;
}
// Overshoots and rings like a struck spring.
inline float easeOutElastic(float t) {
  t = clamp01(t);
  if (t == 0.0f || t == 1.0f) return t;
  return std::pow(2.0f, -10.0f * t) * std::sin((t * 10.0f - 0.75f) * 2.0943951f) + 1.0f;
}
// Lands and bounces a few times, losing height each time.
inline float easeOutBounce(float t) {
  t = clamp01(t);
  constexpr float n = 7.5625f, d = 2.75f;
  if (t < 1.0f / d) return n * t * t;
  if (t < 2.0f / d) { t -= 1.5f / d; return n * t * t + 0.75f; }
  if (t < 2.5f / d) { t -= 2.25f / d; return n * t * t + 0.9375f; }
  t -= 2.625f / d;
  return n * t * t + 0.984375f;
}

// ------------------------------------------------------------------------------- spring
// Damped harmonic spring: pulled toward `target`, slowed by damping. Tuned by how fast it
// oscillates (frequency, Hz) and how quickly that dies away (damping ratio: < 1 wobbles,
// 1 = critically damped, settles fastest without overshoot). Steps internally at up to
// 120 Hz (semi-implicit Euler), so it stays stable at 30 fps even when stiff.
class Spring {
 public:
  explicit Spring(float value = 0.0f, float frequencyHz = 4.0f, float dampingRatio = 0.4f)
      : value_(value), target_(value), freq_(frequencyHz), zeta_(dampingRatio) {}

  void step(float dt);
  void impulse(float velocity) { velocity_ += velocity; }  // a kick: squash on a tap, etc.
  void setTarget(float target) { target_ = target; }
  void snap(float value) { value_ = target_ = value; velocity_ = 0.0f; }
  void tune(float frequencyHz, float dampingRatio) { freq_ = frequencyHz; zeta_ = dampingRatio; }

  float value() const { return value_; }
  float velocity() const { return velocity_; }
  float target() const { return target_; }
  bool settled(float eps = 0.001f) const {
    return std::fabs(value_ - target_) < eps && std::fabs(velocity_) < eps;
  }

 private:
  float value_, velocity_ = 0.0f, target_;
  float freq_, zeta_;
};

// --------------------------------------------------------------------- squash & stretch
// Volume-preserving squash: flatten by `s` (0.2 = 20% shorter) and widen to keep the area
// (sx * sy = 1). Negative s stretches tall and thin. Feed it a Spring's value for jelly.
struct Scale {
  float sx = 1.0f, sy = 1.0f;
};
Scale squash(float s);

// ------------------------------------------------------------------------ rolling contact
// How far an ellipse's centre moves sideways when it rocks on its base by angleDeg (clockwise
// = top goes right), rolling without slipping on a flat floor: the floor contact travels the
// arc length the shell rolled through, and the centre sits off that contact point. rx, ry are
// the semi-axes (width, height). A circle gives r * angle; an egg rocks on its curved bottom
// rather than spinning about its middle.
float rollOffset(float rx, float ry, float angleDeg);

// ---------------------------------------------------------------------------------- rng
// xorshift32: a tiny, fast pseudo-random generator. Same seed, same sequence.
class Rng {
 public:
  explicit Rng(uint32_t seed = 0x9E3779B9u) { reseed(seed); }
  void reseed(uint32_t seed) { state_ = seed ? seed : 0x9E3779B9u; }  // 0 would stick at 0
  uint32_t next() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
  }
  float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }  // [0,1)
  float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

 private:
  uint32_t state_;
};

// ---------------------------------------------------------------------------- particles
// Particle system with a fixed pool: when it's full, the oldest particle is recycled, so a
// new burst always shows. No alpha on an RGB565 screen, so particles "fade" by shrinking
// and, in the last part of their life, flickering.
enum class ParticleKind : uint8_t {
  Dot,      // filled circle
  Sparkle,  // four-point star of lines (crack sparkles, warmth)
  Shard,    // small spinning triangle (shell fragments)
  Heart,    // two circles and a triangle (affection)
  Streak,   // a short line trailing behind its motion (rain)
};

struct Emit {
  float x = 0.0f, y = 0.0f;    // start, screen px
  float vx = 0.0f, vy = 0.0f;  // px per second
  float life = 0.6f;           // seconds
  float gravity = 0.0f;        // px/s^2, positive pulls down the screen
  float drag = 0.0f;           // fraction of velocity lost per second (0..~5)
  float size = 3.0f;           // radius-ish in px; keep >= 2 to read on the device
  float spin = 0.0f;           // radians per second (shards)
  uint16_t color = 0xFFFF;
  ParticleKind kind = ParticleKind::Dot;
};

struct Particle {
  Emit e;
  float age = 0.0f;
  float angle = 0.0f;
  bool alive = false;
};

constexpr int kMaxParticles = 64;
constexpr float kFlickerFrom = 0.7f;  // fraction of life after which particles flicker out

class Particles {
 public:
  explicit Particles(uint32_t seed = 1) : rng_(seed) {}

  void emit(const Emit& e);
  // Spray `count` copies of `tmpl` from (x, y): directions within `spreadDeg` around
  // `dirDeg` (0 = right, -90 = up the screen), speeds in [0.5, 1] x `speed`, life +-20%.
  void burst(float x, float y, int count, float speed, const Emit& tmpl, float spreadDeg = 360.0f,
             float dirDeg = -90.0f);
  void update(float dt);
  void render(Display& d, int offsetX = 0, int offsetY = 0) const;
  void clear();

  int alive() const;
  // Bounding box of the live particles, padded for their drawn size; false if there are none.
  bool bounds(int& x0, int& y0, int& x1, int& y1) const;
  const Particle& at(int i) const { return pool_[i]; }
  Rng& rng() { return rng_; }

 private:
  Particle pool_[kMaxParticles];
  Rng rng_;
};

// ------------------------------------------------------------------------- screen shake
// Trauma-based screen shake (Squirrel Eiserloh, GDC 2016): hits add trauma (0..1), which
// decays linearly; the offset grows with trauma squared, so small bumps barely nudge and big
// ones really rattle. Smooth pseudo-noise from mixed sines keeps it from looking like static.
class ScreenShake {
 public:
  explicit ScreenShake(float maxOffsetPx = 6.0f, float decayPerSecond = 1.5f)
      : maxPx_(maxOffsetPx), decay_(decayPerSecond) {}

  void add(float trauma);
  void step(float dt);
  float trauma() const { return trauma_; }
  int offsetX() const { return offX_; }
  int offsetY() const { return offY_; }

 private:
  float maxPx_, decay_;
  float trauma_ = 0.0f, time_ = 0.0f;
  int offX_ = 0, offY_ = 0;
};

// ----------------------------------------------------------------------------- hit-stop
// Hit-stop: freeze the action for a few frames on an impact so it lands (a staple of
// fighting games). Each frame, `if (hitStop.consume()) skip animation updates`.
class HitStop {
 public:
  void freeze(int frames) { if (frames > frames_) frames_ = frames; }
  bool consume() {
    if (frames_ <= 0) return false;
    --frames_;
    return true;
  }
  bool frozen() const { return frames_ > 0; }

 private:
  int frames_ = 0;
};

}  // namespace fx
}  // namespace petcore
