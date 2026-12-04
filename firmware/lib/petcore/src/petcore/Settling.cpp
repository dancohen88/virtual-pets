#include "petcore/Settling.h"

namespace petcore {

using namespace tuning;

void Settling::start(bool tired) {
  *this = Settling();
  active_ = true;
  tired_ = tired;
}

void Settling::swing(float degrees, float seconds) {
  const bool good = degrees >= kRockMinDeg && degrees <= kRockMaxDeg && seconds >= kRockMinSwingS &&
                    seconds <= kRockMaxSwingS;
  if (good) {
    ++swings_;
    lastSwingS_ = seconds;
  } else {
    swings_ = 0;  // too small, too slow or too rough: start counting again
  }
}

Settling::Outcome Settling::update(float dt, float leanDeg, bool shake) {
  if (!active_) return Outcome::None;
  (void)shake;  // a jolt isn't rough handling: firm rocking reads as a shake on the device

  // Follow the lean through a low-pass filter, and find its reversals.
  lean_ = primed_ ? lean_ + (leanDeg - lean_) * kRockSmoothing : leanDeg;
  if (!primed_) {
    primed_ = true;
    turn_ = extreme_ = lean_;
  }
  sinceTurnS_ += dt;
  if (dir_ == 0) {
    if (lean_ - turn_ >= kRockHysteresisDeg || turn_ - lean_ >= kRockHysteresisDeg) {
      dir_ = lean_ > turn_ ? 1 : -1;
      extreme_ = lean_;
    }
  } else if ((lean_ - extreme_) * static_cast<float>(dir_) > 0.0f) {
    extreme_ = lean_;  // still swinging the same way
  } else if ((extreme_ - lean_) * static_cast<float>(dir_) >= kRockHysteresisDeg) {
    // It turned back: one swing, from the last turn to this extreme.
    swing((extreme_ - turn_) * static_cast<float>(dir_), sinceTurnS_);
    turn_ = extreme_;
    extreme_ = lean_;
    dir_ = -dir_;
    sinceTurnS_ = 0.0f;
  }
  if (sinceTurnS_ > kRockMaxSwingS) swings_ = 0;  // stopped (or held tilted)

  if (rocking()) {
    idleS_ = 0.0f;
    droop_ += dt / kRockToSleepS;
  } else {
    idleS_ += dt;
    droop_ -= dt / kDroopRecoverS;
    if (droop_ < 0.0f) droop_ = 0.0f;
  }

  if (!tired_ && droop_ >= kWriggleAtDroop) {
    cancel();
    return Outcome::WriggledOut;  // not tired: it's had enough of this
  }
  if (droop_ >= 1.0f) {
    cancel();
    return Outcome::FellAsleep;
  }
  if (idleS_ >= kSettleGiveUpS && droop_ <= 0.0f) {
    cancel();
    return Outcome::WriggledOut;  // nobody's rocking it: back out it climbs
  }
  return Outcome::None;
}

}  // namespace petcore
