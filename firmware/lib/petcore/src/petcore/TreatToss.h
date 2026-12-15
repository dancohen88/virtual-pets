#pragma once
// One treat, from the biscuit waiting at the bottom of the screen to the pet eating it
// (docs/design.md, "Treats"). Touch the biscuit to pick it up, flick it up the screen and let go:
// it flies under gravity. Falling through the pet's mouth -> caught with a snap. Into its head -> a bonk,
// and it drops to the floor. Too weak or too wide -> it lands on the floor. Off the floor the pet
// trots over and eats it, so every treat gets eaten; only the fun differs.
//
// Screen pixels, y down. Flight runs in fixed sub-steps, so a flick ends the same way at any
// frame rate. The caller applies the treat (Simulation::giveTreat) when it is thrown; this class
// is the gesture and the flight, and decides nothing about the pet's needs.

#include "petcore/Tuning.h"

namespace petcore {

// Where the pet is this toss, in screen pixels (from its sprite's anchor; see App).
struct TossTarget {
  float mouthX, mouthY;  // a biscuit falling within kTreatCatchRadius of here is caught
  float headX, headY;    // ...one within kTreatBonkRadius of here (and not caught) bonks
  float floorY;          // where a dropped biscuit comes to rest
  float left = 0.0f, right = 320.0f;  // the screen's edges: the biscuit bounces off them
};

class TreatToss {
 public:
  // Flying: can still be caught (on the way up or down) or bonk. Bonked: falling after a bonk,
  // no catching it now. Caught and Landed are the ends; the pet eats it either way.
  enum class Phase { Waiting, Held, Flying, Caught, Bonked, Landed };

  TreatToss(const TossTarget& target, float restX, float restY);

  // Feed it the touch state every frame (dt seconds since the last call).
  // Returns true on the frame the biscuit is thrown (the caller gives the treat then).
  bool touch(bool touching, float x, float y, float dt);
  // Advance the flight by dt seconds.
  void update(float dt);

  Phase phase() const { return phase_; }
  // Where to draw it. Once Caught it slides from the spot where the catch fired into the mouth over
  // kTreatSwallowS, so the snack visibly arrives however far off the generous catch radius let it go.
  float x() const { return x_; }
  float y() const { return y_; }
  bool inMouth() const { return phase_ == Phase::Caught && swallowT_ >= tuning::kTreatSwallowS; }  // stop drawing it
  float spin() const { return spin_; }  // radians, for drawing the biscuit tumbling
  bool thrown() const { return phase_ != Phase::Waiting && phase_ != Phase::Held; }
  bool done() const { return phase_ == Phase::Caught || phase_ == Phase::Landed; }
  // Where the pet should go to eat it, once it has Landed.
  float landedX() const { return x_; }

 private:
  void subStep(float h);
  bool pickedUp(float x, float y) const;

  TossTarget target_;
  Phase phase_ = Phase::Waiting;
  float x_, y_;          // the biscuit
  float vx_ = 0.0f, vy_ = 0.0f;
  float spin_ = 0.0f, spinRate_ = 0.0f;
  float swallowT_ = 0.0f;  // seconds since the catch
  float catchX_ = 0.0f, catchY_ = 0.0f;  // where the catch fired
  float carry_ = 0.0f;   // flight time not yet sub-stepped
  float restX_, restY_;  // where the biscuit waits
  bool wasTouching_ = false;  // only a fresh touch picks it up, not a finger slid onto it

  // Recent finger positions while held, to measure the flick's speed on release.
  static constexpr int kSamples = 8;
  float sx_[kSamples] = {}, sy_[kSamples] = {}, st_[kSamples] = {};
  int samples_ = 0;
  float heldT_ = 0.0f;
};

}  // namespace petcore
