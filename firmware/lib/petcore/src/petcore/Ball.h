#pragma once
// The free ball (docs/design.md, "The free ball and fetch"): it lies on the floor where it was
// last dropped; touch it, flick and let go, and it flies. A gentle flick lands it in the room, a
// hard sideways one sends it out (when the pet is going after it), a hard one up the screen
// bonks it off the back wall. A tap tosses it gently away from the pet.
//
// The room is seen 3/4 on, so the ball has a spot on the floor (x across, y for how far back:
// smaller is further away) and a height z above it; it's drawn at (x, y - z - kBallRadius).
// Flight runs in fixed sub-steps, so a flick ends the same way at any frame rate. Like
// TreatToss, this is the gesture and the physics only; Fetch decides what the pet does.

#include <cstdint>

#include "petcore/Tuning.h"

namespace petcore {

class Ball {
 public:
  // Resting: on the floor, ready to throw. Held: under the finger. Flying, then Rolling, then
  // Resting again. Out: it left the room past a screen edge. Carried: in the pet's mouth.
  enum class Phase { Resting, Held, Flying, Rolling, Out, Carried };
  // What happened since the last takeEvents(), for sounds.
  enum Event : uint8_t { kBounced = 1, kHitWall = 2, kWentOut = 4, kStopped = 8 };

  Ball(float x, float y) : x_(x), y_(y) {}

  // The finger, every frame. `awayFromX`: the pet's middle, which a tap tosses the ball away
  // from. Returns true on the frame it's thrown.
  bool touch(bool touching, float x, float y, float dt, float awayFromX);
  void update(float dt);
  uint8_t takeEvents() {
    const uint8_t e = events_;
    events_ = 0;
    return e;
  }

  // May it leave the room past a screen edge this throw? Only when the pet will go after it:
  // otherwise it bounces off the edge, so it's never lost.
  void setCanLeave(bool canLeave) { canLeave_ = canLeave; }
  void carry() { phase_ = Phase::Carried; thrown_ = false; vx_ = vy_ = vz_ = 0.0f; }
  // Let go from the pet's mouth: it falls from height z onto the floor at (x, y), bounces a
  // little and rests there. Not a throw: nobody fetches it.
  void drop(float x, float y, float z);
  // Back on the floor at (x, y), resting (a loaded save, a new scene).
  void place(float x, float y);

  Phase phase() const { return phase_; }
  bool resting() const { return phase_ == Phase::Resting; }
  bool moving() const { return phase_ == Phase::Flying || phase_ == Phase::Rolling; }
  // Thrown by the player and not yet picked up: the throw the pet fetches.
  bool thrown() const { return thrown_; }
  bool hit(float x, float y) const;  // a fingertip on the ball, as drawn
  float x() const { return x_; }
  float y() const { return y_; }
  float z() const { return z_; }
  float spin() const { return spin_; }  // radians, for drawing it rolling
  int outSide() const { return outSide_; }  // -1 left, 1 right, once Out

 private:
  void subStep(float h);
  void startFlight(float vx, float vy);

  Phase phase_ = Phase::Resting;
  float x_, y_, z_ = 0.0f;
  float vx_ = 0.0f, vy_ = 0.0f, vz_ = 0.0f;
  float spin_ = 0.0f;
  float carry_ = 0.0f;  // flight time not yet sub-stepped
  bool thrown_ = false, canLeave_ = true, bonked_ = false;
  int outSide_ = 0;
  uint8_t events_ = 0;
  bool wasTouching_ = false;  // only a fresh touch picks it up, not a finger slid onto it

  // Recent finger positions while held, to measure the flick's speed on release.
  static constexpr int kSamples = 8;
  float sx_[kSamples] = {}, sy_[kSamples] = {}, st_[kSamples] = {};
  int samples_ = 0;
  float heldT_ = 0.0f, grabX_ = 0.0f, grabY_ = 0.0f;
};

}  // namespace petcore
