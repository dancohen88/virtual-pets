#include "petcore/Ball.h"

#include <cmath>

namespace petcore {

using namespace tuning;

namespace {
constexpr float kSubStep = 1.0f / 240.0f;  // fixed flight step: same flight at any frame rate
constexpr float kScreenW = 320.0f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
}  // namespace

bool Ball::hit(float x, float y) const {
  const float cx = x_, cy = y_ - z_ - kBallRadius;
  return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= kBallGrabRadius * kBallGrabRadius;
}

void Ball::place(float x, float y) {
  phase_ = Phase::Resting;
  x_ = clampf(x, kBallRadius, kScreenW - kBallRadius);
  y_ = clampf(y, kBallFloorBack, kBallFloorFront);
  z_ = vx_ = vy_ = vz_ = 0.0f;
  thrown_ = false;
}

void Ball::drop(float x, float y, float z) {
  x_ = clampf(x, kBallRadius, kScreenW - kBallRadius);
  y_ = clampf(y, kBallFloorBack, kBallFloorFront);
  z_ = z > 0.0f ? z : 0.0f;
  vx_ = vy_ = 0.0f;
  vz_ = 30.0f;  // a little hop out of the mouth
  phase_ = Phase::Flying;
  thrown_ = false;
  canLeave_ = false;
  bonked_ = false;
  carry_ = 0.0f;
}

bool Ball::touch(bool touching, float x, float y, float dt, float awayFromX) {
  heldT_ += dt;
  if (phase_ == Phase::Resting && touching && !wasTouching_ && hit(x, y)) {
    phase_ = Phase::Held;
    samples_ = 0;
    grabX_ = x;
    grabY_ = y;
  }
  if (phase_ == Phase::Held && touching) {
    // Under the fingertip: its spot on the floor just below the finger, lifted to meet it when
    // the finger goes up past the floor's far edge.
    x_ = clampf(x, kBallRadius, kScreenW - kBallRadius);
    y_ = clampf(y + kBallRadius, kBallFloorBack, kBallFloorFront);
    z_ = y_ - kBallRadius - y;
    if (z_ < 0.0f) z_ = 0.0f;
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
    float vx = 0.0f, vy = 0.0f;
    if (samples_ >= 2) {
      const int last = samples_ - 1;
      int first = last;
      while (first > 0 && st_[last] - st_[first] < kTreatFlickWindowS) --first;
      const float span = st_[last] - st_[first];
      if (span > 0.0f) {
        vx = (sx_[last] - sx_[first]) / span;
        vy = (sy_[last] - sy_[first]) / span;
      }
    }
    const float speed = std::sqrt(vx * vx + vy * vy);
    if (speed < kBallMinFlickSpeed) {
      // A tap or a slow drag: a gentle toss away from the pet, unless that's straight into the
      // wall beside it; then back across the room.
      float side = x_ < awayFromX ? -1.0f : 1.0f;
      if ((side < 0.0f ? x_ : kScreenW - x_) < kBallTossRoom) side = -side;
      startFlight(side * kBallTossX, kBallTossDepth);
    } else {
      if (speed > kBallMaxSpeed) {
        vx *= kBallMaxSpeed / speed;
        vy *= kBallMaxSpeed / speed;
      }
      startFlight(vx, vy * kBallDepthFromFlick);
    }
    thrownNow = true;
  }
  wasTouching_ = touching;
  return thrownNow;
}

void Ball::startFlight(float vx, float vy) {
  vx_ = vx;
  vy_ = vy;
  vz_ = clampf(std::sqrt(vx * vx + vy * vy) * kBallLiftFromFlick, kBallMinLift, kBallMaxLift);
  phase_ = Phase::Flying;
  thrown_ = true;
  bonked_ = false;
  carry_ = 0.0f;
}

void Ball::update(float dt) {
  if (!moving()) return;
  carry_ += dt;
  while (carry_ >= kSubStep && moving()) {
    subStep(kSubStep);
    carry_ -= kSubStep;
  }
}

void Ball::subStep(float h) {
  if (phase_ == Phase::Flying) {
    vz_ -= kBallGravity * h;
    z_ += vz_ * h;
  } else {  // rolling: friction on the floor
    vx_ *= std::pow(kBallRollKeepX, h);
    vy_ *= std::pow(kBallRollKeepDepth, h);
  }
  x_ += vx_ * h;
  y_ += vy_ * h;
  spin_ += vx_ * h / kBallRadius;

  // The back wall, once per throw (a bonk), and the front: back onto the floor.
  if (y_ < kBallFloorBack) {
    y_ = kBallFloorBack;
    vy_ = std::fabs(vy_) * kBallWallBounce;
    if (!bonked_) events_ |= kHitWall;
    bonked_ = true;
  } else if (y_ > kBallFloorFront) {
    y_ = kBallFloorFront;
    vy_ = -std::fabs(vy_) * kBallWallBounce;
  }
  // The screen edges: out of the room, or (when the pet won't go after it) back off the edge.
  if (x_ < -kBallRadius - 2.0f || x_ > kScreenW + kBallRadius + 2.0f) {
    if (canLeave_) {
      outSide_ = x_ < 0.0f ? -1 : 1;
      phase_ = Phase::Out;
      events_ |= kWentOut;
      return;
    }
  }
  if (!canLeave_) {
    if (x_ < kBallRadius) {
      x_ = kBallRadius;
      vx_ = std::fabs(vx_) * kBallWallBounce;
    } else if (x_ > kScreenW - kBallRadius) {
      x_ = kScreenW - kBallRadius;
      vx_ = -std::fabs(vx_) * kBallWallBounce;
    }
  }

  if (phase_ == Phase::Flying && z_ <= 0.0f && vz_ < 0.0f) {
    z_ = 0.0f;
    if (-vz_ >= kBallSettleSpeed) {
      vz_ = -vz_ * kBallBounce;
      vx_ *= kBallBounceKeepX;
      vy_ *= kBallBounceKeepDepth;
      events_ |= kBounced;
    } else {
      vz_ = 0.0f;
      phase_ = Phase::Rolling;
    }
  }
  if (phase_ == Phase::Rolling && std::sqrt(vx_ * vx_ + vy_ * vy_) < kBallStopSpeed) {
    vx_ = vy_ = 0.0f;
    phase_ = Phase::Resting;
    events_ |= kStopped;
  }
}

}  // namespace petcore
