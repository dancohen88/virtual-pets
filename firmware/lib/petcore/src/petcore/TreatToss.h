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
  // Where to draw it. A toss whose arc will be caught is steered into the jaws as it falls: the
  // drawn spot leaves the arc by a growing offset from release, so it arrives in the mouth on the very step the
  // arc meets the catch radius. Only the drawing bends; the flight, and so what's caught, doesn't.
  float x() const { return x_ + steerX_ * steerAmount(); }
  float y() const { return y_ + steerY_ * steerAmount(); }
  bool inMouth() const { return phase_ == Phase::Caught; }  // in the jaws: stop drawing it
  float arcX() const { return x_; }  // the flight itself, unsteered (for tests)
  float arcY() const { return y_; }
  float caughtArcX() const { return caughtAtX_; }  // where the flight met the catch radius (tests)
  float caughtArcY() const { return caughtAtY_; }
  float spin() const { return spin_; }  // radians, for drawing the biscuit tumbling
  bool thrown() const { return phase_ != Phase::Waiting && phase_ != Phase::Held; }
  bool done() const { return phase_ == Phase::Caught || phase_ == Phase::Landed; }
  // Where the pet should go to eat it, once it has Landed.
  float landedX() const { return x_; }

 private:
  void subStep(float h);
  void planSteer();
  float steerAmount() const;
  bool pickedUp(float x, float y) const;

  TossTarget target_;
  Phase phase_ = Phase::Waiting;
  float x_, y_;          // the biscuit
  float vx_ = 0.0f, vy_ = 0.0f;
  float spin_ = 0.0f, spinRate_ = 0.0f;
  // The steer into the jaws, planned once at the top of the arc: the gap between where the arc
  // will be caught and the mouth, and how far through the fall to the catch it is.
  bool planned_ = false;
  float steerX_ = 0.0f, steerY_ = 0.0f;
  float steerT_ = 0.0f, steerS_ = 0.0f;
  float caughtAtX_ = 0.0f, caughtAtY_ = 0.0f;  // where the arc met the catch radius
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
