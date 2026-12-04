#pragma once
// One meal, from the bowl sliding in to it sliding out licked clean (docs/design.md, "Meals").
// The bowl waits for a tap; the tap pours the kibble; then the pet eats it one gulp at a time,
// and each gulp is food it has really swallowed: update() returns the hunger points eaten that
// step, for the caller to hand to Simulation::eat(). So hunger fills over the eating, not on the
// tap, and walking away mid-meal keeps what was eaten.
//
// This is game logic (it decides when the pet is fed), so it lives here and not in a view.
// Steps by whatever dt it's given: a gulp lands when its time is up, so the frame rate changes
// nothing but when the gulps are seen.

#include "petcore/Tuning.h"

namespace petcore {

class Meal {
 public:
  enum class Phase { BowlIn, Waiting, Pouring, Eating, Empty, BowlOut, Done };

  explicit Meal(const tuning::EatStyle& style) : style_(style) {}

  void tapBowl();  // pours the kibble (only while the bowl is waiting)
  void leave();    // the owner walks away: the bowl slides out, leftovers and all
  // Advance by dt seconds; returns the hunger points swallowed in this step (0 most steps).
  float update(float dt);

  Phase phase() const { return phase_; }
  float phaseProgress() const;  // 0..1 through the current phase (0 while Waiting)
  int gulpsTaken() const { return gulps_; }
  bool justGulped() const { return justGulped_; }  // a gulp landed in the last update()
  float foodLeft() const;                         // 0..1 of a full bowl
  const tuning::EatStyle& style() const { return style_; }

 private:
  float phaseSeconds() const;
  void enter(Phase p);

  tuning::EatStyle style_;
  Phase phase_ = Phase::BowlIn;
  float t_ = 0.0f;  // seconds into the current phase
  int gulps_ = 0;
  float eaten_ = 0.0f;
  bool poured_ = false;
  bool justGulped_ = false;
};

}  // namespace petcore
