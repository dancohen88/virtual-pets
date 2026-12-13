#pragma once
// The bath (docs/design.md, "Bath (slice 5)"): into the tub; a finger scrubbing the pet foams it
// up and cleans it (hygiene while the finger moves, as stroking gives affection); a tap on the jug
// rinses the foam off once there's some, and out it hops, wet; shaking the device then makes it
// shake itself dry, and left wet it shakes itself dry after a while.
//
// Pure logic: the caller says where the finger is and whether that's on the pet, whether the jug
// was tapped and the device shaken; this returns the hygiene earned and the phase to show.

#include "petcore/Tuning.h"

namespace petcore {

class Bathing {
 public:
  enum class Phase { None, InTub, Rinsing, Wet, Shaking };

  void start();   // into the tub (a wet pet can go straight back in)
  void cancel();  // called away: out of the tub at once, wet if it had been scrubbed

  // One frame. Returns the hygiene earned (hand it to Simulation::wash).
  float update(float dt, bool touching, float x, float y, bool onPet, bool jugTapped, bool shake);

  Phase phase() const { return phase_; }
  bool inTub() const { return phase_ == Phase::InTub || phase_ == Phase::Rinsing; }
  bool wet() const { return phase_ == Phase::Wet || phase_ == Phase::Shaking; }
  bool active() const { return phase_ != Phase::None; }
  bool scrubbing() const { return scrubbing_; }  // a finger scrubbing the pet right now
  float foam() const { return foam_; }           // 0 .. 1, a full head of foam
  float phaseT() const { return phaseS_; }       // seconds into the current phase
  bool justRinsed() const { return rinsed_; }    // the jug tipped this frame
  bool justShook() const { return shook_; }      // started shaking itself dry this frame
  bool shookByOwner() const { return shookByOwner_; }  // ...because the owner shook it (not by itself)

 private:
  Phase phase_ = Phase::None;
  float phaseS_ = 0.0f;
  float foam_ = 0.0f;
  float rinseFrom_ = 0.0f;  // the foam when the jug tipped: it all washes away over kRinseS
  bool scrubbed_ = false;  // any scrubbing this bath (called away: it's wet)
  // The finger, as Stroking tracks it.
  bool wasTouching_ = false;
  float lastX_ = 0.0f, lastY_ = 0.0f;
  float travel_ = 0.0f;
  float stillS_ = 1e9f;
  bool scrubbing_ = false;
  bool rinsed_ = false;
  bool shook_ = false;
  bool shookByOwner_ = false;
};

}  // namespace petcore
