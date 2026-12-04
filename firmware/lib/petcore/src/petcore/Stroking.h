#pragma once
// Stroking the baby (docs/design.md, "Stroking"): what a finger on the pet means, frame by frame.
// A finger moving on the head is a head pat; moving on the body it's a rub, and after a moment
// (the pet's rollDelayS) the pet rolls onto its back for a belly rub, where anywhere on it counts.
// Affection arrives while the finger keeps moving, faster at the pet's favourite spot. A quick
// touch that barely moves is a boop. Lift the finger and the pat ends; on its back, it waits a
// moment, then rolls back up.
//
// Pure logic: the caller says where the finger is and whether that's on the pet or its head (its
// hit tests); this returns the affection earned and the pose to show. No drawing, no sound.

#include "petcore/Tuning.h"

namespace petcore {

class Stroking {
 public:
  enum class Pose { None, Pat, RollOver, Belly, RollBack };

  explicit Stroking(const tuning::StrokeStyle& style) : style_(style) {}

  // One frame. Returns the affection earned this frame (hand it to Simulation::stroke).
  float update(float dt, bool touching, float x, float y, bool onPet, bool onHead);

  Pose pose() const { return pose_; }
  // 0 standing .. 1 on its back (for the roll frames; 1 while Belly, 0 while None or Pat).
  float rollProgress() const { return roll_; }
  bool stroking() const { return stroking_; }  // a moving finger on the pet right now
  tuning::StrokeSpot spot() const { return spot_; }  // where, while stroking()
  bool favourite() const { return spot_ == style_.favourite; }
  bool justBooped() const { return booped_; }
  bool justRolledOver() const { return rolledOver_; }  // started rolling onto its back this frame
  bool active() const { return pose_ != Pose::None || contact_; }  // anything going on
  const tuning::StrokeStyle& style() const { return style_; }

 private:
  tuning::StrokeStyle style_;
  Pose pose_ = Pose::None;
  float roll_ = 0.0f;
  bool wasTouching_ = false;
  bool contact_ = false;       // this touch began on the pet (one from elsewhere never strokes)
  float lastX_ = 0.0f, lastY_ = 0.0f;
  float travel_ = 0.0f;        // how far this touch has moved, px
  float touchS_ = 0.0f;        // how long this touch has lasted
  float stillS_ = 1e9f;        // seconds since the finger last moved fast enough
  float rubS_ = 0.0f;          // seconds of body rub towards rolling over
  float liftS_ = 0.0f;         // seconds since the finger lifted (or stopped stroking)
  bool stroking_ = false;
  tuning::StrokeSpot spot_ = tuning::StrokeSpot::Head;
  bool booped_ = false;
  bool rolledOver_ = false;
};

}  // namespace petcore
