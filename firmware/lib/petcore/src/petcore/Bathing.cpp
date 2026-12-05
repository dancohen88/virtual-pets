#include "petcore/Bathing.h"

#include <cmath>

namespace petcore {

using namespace tuning;

void Bathing::start() {
  phase_ = Phase::InTub;
  phaseS_ = 0.0f;
  foam_ = 0.0f;
  scrubbed_ = false;
  wasTouching_ = false;
  scrubbing_ = false;
}

void Bathing::cancel() {
  if (!inTub()) return;
  phase_ = scrubbed_ ? Phase::Wet : Phase::None;
  phaseS_ = 0.0f;
  foam_ = 0.0f;
  scrubbing_ = false;
}

float Bathing::update(float dt, bool touching, float x, float y, bool onPet, bool jugTapped, bool shake) {
  rinsed_ = false;
  shook_ = false;
  phaseS_ += dt;
  float hygiene = 0.0f;

  // The finger: moving on the pet, past a tap's worth of travel, is a scrub.
  if (touching && !wasTouching_) {
    travel_ = 0.0f;
    stillS_ = 1e9f;
    lastX_ = x;
    lastY_ = y;
  }
  scrubbing_ = false;
  if (touching) {
    const float d = std::hypot(x - lastX_, y - lastY_);
    lastX_ = x;
    lastY_ = y;
    travel_ += d;
    stillS_ = (dt > 0.0f && d / dt >= kStrokeMinSpeed) ? 0.0f : stillS_ + dt;
    scrubbing_ = phase_ == Phase::InTub && onPet && stillS_ < kStrokeGraceS && travel_ > kBoopMaxTravel;
  }
  wasTouching_ = touching;

  switch (phase_) {
    case Phase::None: break;
    case Phase::InTub:
      if (scrubbing_) {
        scrubbed_ = true;
        hygiene = kScrubPerSecond * dt;
        foam_ += dt / kFoamFullS;
        if (foam_ > 1.0f) foam_ = 1.0f;
      }
      if (jugTapped && foam_ >= kRinseMinFoam) {
        phase_ = Phase::Rinsing;
        phaseS_ = 0.0f;
        rinseFrom_ = foam_;
        rinsed_ = true;
      }
      break;
    case Phase::Rinsing:
      foam_ = rinseFrom_ * (1.0f - phaseS_ / kRinseS);  // washing away
      if (phaseS_ >= kRinseS) {
        foam_ = 0.0f;
        phase_ = Phase::Wet;  // out it hops, dripping
        phaseS_ = 0.0f;
      }
      break;
    case Phase::Wet:
      if (shake || phaseS_ >= kSelfShakeS) {
        phase_ = Phase::Shaking;
        phaseS_ = 0.0f;
        shook_ = true;
        shookByOwner_ = shake && phaseS_ < kSelfShakeS;
      }
      break;
    case Phase::Shaking:
      if (phaseS_ >= kShakeOffS) {
        phase_ = Phase::None;
        phaseS_ = 0.0f;
      }
      break;
  }
  return hygiene;
}

}  // namespace petcore
