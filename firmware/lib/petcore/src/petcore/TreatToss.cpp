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
  if (phase_ == Phase::Caught && swallowT_ < kTreatSwallowS) {
    // Ease-out slide into the mouth: no physics, so it is the same at any frame rate.
    swallowT_ += dt;
    const float t = swallowT_ >= kTreatSwallowS ? 1.0f : swallowT_ / kTreatSwallowS;
    const float e = 1.0f - (1.0f - t) * (1.0f - t);
    x_ = catchX_ + (target_.mouthX - catchX_) * e;
    y_ = catchY_ + (target_.mouthY - catchY_) * e;
    return;
  }
  if (phase_ != Phase::Flying && phase_ != Phase::Bonked) return;
  carry_ += dt;
  while (carry_ >= kSubStep && (phase_ == Phase::Flying || phase_ == Phase::Bonked)) {
    subStep(kSubStep);
    carry_ -= kSubStep;
  }
}

void TreatToss::subStep(float h) {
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
      phase_ = Phase::Caught;  // snap!
      catchX_ = x_;
      catchY_ = y_;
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
