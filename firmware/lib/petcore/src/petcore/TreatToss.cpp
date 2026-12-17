#include "petcore/TreatToss.h"

#include <cmath>

namespace petcore {

using namespace tuning;

namespace {
constexpr float kSubStep = 1.0f / 240.0f;   // fixed flight step: same flight at any frame rate
constexpr float kSettleSpeed = 120.0f;      // hitting the floor slower than this: it stays put
constexpr float kSpinPerPx = 0.03f;         // tumble (rad/s) per px/s of sideways speed

float dist(float ax, float ay, float bx, float by) {
  return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}
}  // namespace

TreatToss::TreatToss(const TossTarget& target, float restX, float restY)
    : target_(target), x_(restX), y_(restY), restX_(restX), restY_(restY) {}

bool TreatToss::pickedUp(float x, float y) const {
  return dist(x, y, x_, y_) <= kTreatGrabRadius;
}

bool TreatToss::touch(bool touching, float x, float y, float dt) {
  heldT_ += dt;
  if (phase_ == Phase::Waiting) {
    if (touching && !wasTouching_ && pickedUp(x, y)) {
      phase_ = Phase::Held;
      samples_ = 0;
    }
  }
  if (phase_ == Phase::Held && touching) {
    // The biscuit sits under the fingertip, kept on screen.
    x_ = x < target_.left ? target_.left : (x > target_.right ? target_.right : x);
    y_ = y;
    // Keep a short history of finger positions (oldest first).
    if (samples_ == kSamples) {
      for (int i = 1; i < kSamples; ++i) {
        sx_[i - 1] = sx_[i];
        sy_[i - 1] = sy_[i];
        st_[i - 1] = st_[i];
      }
      --samples_;
    }
    sx_[samples_] = x;
    sy_[samples_] = y;
    st_[samples_] = heldT_;
    ++samples_;
  }
  bool thrownNow = false;
  if (phase_ == Phase::Held && !touching) {
    // Released: the flick's speed is the finger's motion over the last kTreatFlickWindowS.
    vx_ = vy_ = 0.0f;
    if (samples_ >= 2) {
      const int last = samples_ - 1;
      int first = last;
      while (first > 0 && st_[last] - st_[first] < kTreatFlickWindowS) --first;
      const float span = st_[last] - st_[first];
      if (span > 0.0f) {
        vx_ = (sx_[last] - sx_[first]) / span;
        vy_ = (sy_[last] - sy_[first]) / span;
      }
    }
    const float speed = std::sqrt(vx_ * vx_ + vy_ * vy_);
    if (speed < kTreatMinFlickSpeed) {
      // Just a tap or a slow drag: the biscuit goes back where it was, and no treat is used.
      phase_ = Phase::Waiting;
      x_ = restX_;
      y_ = restY_;
      vx_ = vy_ = 0.0f;
    } else {
      if (speed > kTreatMaxSpeed) {
        vx_ *= kTreatMaxSpeed / speed;
        vy_ *= kTreatMaxSpeed / speed;
      }
      spinRate_ = vx_ * kSpinPerPx;
      phase_ = Phase::Flying;
      carry_ = 0.0f;
      thrownNow = true;
    }
  }
  wasTouching_ = touching;
  return thrownNow;
}

void TreatToss::update(float dt) {
  if (phase_ != Phase::Flying && phase_ != Phase::Bonked) return;
  carry_ += dt;
  while (carry_ >= kSubStep && (phase_ == Phase::Flying || phase_ == Phase::Bonked)) {
    subStep(kSubStep);
    carry_ -= kSubStep;
  }
}

// As it leaves the finger, fly a copy of this toss ahead, unsteered (the flight is deterministic).
// If it ends caught, remember the gap from where it was caught to the mouth and how long the
// flight takes: the drawn spot closes that gap over the whole flight, smoothly, and is in the jaws
// at the catch. (Planned at the top of the arc, a low toss had only a few frames of fall to close
// the gap in, and it still jumped.)
void TreatToss::planSteer() {
  planned_ = true;
  TreatToss ahead = *this;
  float t = 0.0f;
  while (ahead.phase_ == Phase::Flying && t < 4.0f) {
    ahead.subStep(kSubStep);
    t += kSubStep;
  }
  if (ahead.phase_ != Phase::Caught) return;
  steerX_ = target_.mouthX - ahead.caughtAtX_;
  steerY_ = target_.mouthY - ahead.caughtAtY_;
  steerT_ = t;
}

float TreatToss::steerAmount() const {
  if (phase_ == Phase::Caught) return 0.0f;  // the catch puts it in the mouth itself
  if (steerT_ <= 0.0f) return steerX_ == 0.0f && steerY_ == 0.0f ? 0.0f : 1.0f;
  const float u = steerS_ >= steerT_ ? 1.0f : steerS_ / steerT_;
  return u * u * (3.0f - 2.0f * u);  // smoothstep: eases off the arc, eases into the jaws
}

void TreatToss::subStep(float h) {
  if (phase_ == Phase::Flying && !planned_) planSteer();
  if (steerT_ > 0.0f) steerS_ += h;
  vy_ += kTreatGravity * h;
  x_ += vx_ * h;
  y_ += vy_ * h;
  spin_ += spinRate_ * h;

  // Walls: bounce back in, losing most of the speed.
  if (x_ < target_.left) {
    x_ = target_.left;
    vx_ = -vx_ * kTreatBounce;
  } else if (x_ > target_.right) {
    x_ = target_.right;
    vx_ = -vx_ * kTreatBounce;
  }

  if (phase_ == Phase::Flying) {
    // Caught only on its way down, as a dog snaps a tossed treat out of the air: a biscuit let go
    // right by the mouth isn't an instant catch, and a toss has to arc.
    if (vy_ > 0.0f && dist(x_, y_, target_.mouthX, target_.mouthY) <= kTreatCatchRadius) {
      phase_ = Phase::Caught;  // snap! Steered, it is drawn in the jaws by now: put it there.
      caughtAtX_ = x_;
      caughtAtY_ = y_;
      x_ = target_.mouthX;
      y_ = target_.mouthY;
      return;
    }
    if (dist(x_, y_, target_.headX, target_.headY) <= kTreatBonkRadius) {
      // Bonk: knocked away from the head and down; no catching it after that.
      phase_ = Phase::Bonked;
      const float away = x_ >= target_.headX ? 1.0f : -1.0f;
      vx_ = vx_ * kTreatBounce + away * 60.0f;
      vy_ = std::fabs(vy_) * kTreatBounce;
      spinRate_ = away * 14.0f;
    }
  }

  // The floor: bounce, then settle.
  if (y_ >= target_.floorY && vy_ > 0.0f) {
    y_ = target_.floorY;
    if (vy_ < kSettleSpeed) {
      phase_ = Phase::Landed;
      vx_ = vy_ = 0.0f;
      spinRate_ = 0.0f;
      return;
    }
    vy_ = -vy_ * kTreatBounce;
    vx_ *= 0.5f;  // floor friction
    spinRate_ *= 0.5f;
  }
}

}  // namespace petcore
