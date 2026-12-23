#pragma once
// The hatch's ending (decided 2026-12-16 from a true-size mockup, art/hatch/, #44): the shell
// bursts in a cream puff with bits of shell and stars, and the puppy drops out of it and lands
// (BabyView::dropIn). The puff covers the swap from the egg (and its nest) to the puppy's room,
// which used to be a hard cut. Presentation only: it changes nothing in the simulation.

#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/Platform.h"
#include "petcore/Sounds.h"

namespace petcore {

class HatchPoof {
 public:
  HatchPoof(Display& display, SoundBank& sfx) : display_(display), sfx_(sfx), bits_(0x5EED) {}

  // At the nest's spot (its feet at cx, floorY), the shell's colour for its bits.
  void start(float cx, float floorY, uint16_t shell);
  void update(float dt);
  bool active() const { return t_ >= 0.0f; }
  bool puffing() const { return t_ >= 0.0f && t_ < kPuffS; }  // the cloud still up
  void addDirty(DirtyRects& d);
  void render();

  static constexpr float kPuffS = 0.55f;  // the cloud: pops in, then shrinks away
  static constexpr float kAllS = 0.9f;    // the last shell bits and stars gone

 private:
  Display& display_;
  SoundBank& sfx_;
  fx::Particles bits_;
  float t_ = -1.0f;
  int cx_ = 160, floorY_ = 183;
  Rect shown_{};  // what the last frame drew, to erase
  Rect cloudRect() const;
  float cloudScale() const;
};

}  // namespace petcore
