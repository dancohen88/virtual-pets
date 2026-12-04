#include "petcore/Stroking.h"

#include <cmath>

namespace petcore {

using namespace tuning;

float Stroking::update(float dt, bool touching, float x, float y, bool onPet, bool onHead) {
  booped_ = false;
  rolledOver_ = false;
  float affection = 0.0f;

  if (touching && !wasTouching_) {  // a new touch: it only strokes if it starts on the pet
    contact_ = onPet;
    travel_ = 0.0f;
    touchS_ = 0.0f;
    stillS_ = 1e9f;
    lastX_ = x;
    lastY_ = y;
  }

  stroking_ = false;
  if (touching && contact_) {
    const float d = std::hypot(x - lastX_, y - lastY_);
    lastX_ = x;
    lastY_ = y;
    travel_ += d;
    touchS_ += dt;
    stillS_ = (dt > 0.0f && d / dt >= kStrokeMinSpeed) ? 0.0f : stillS_ + dt;
    // Moving (or only just paused), and past a tap's worth of travel so a jittery tap isn't a stroke.
    stroking_ = onPet && stillS_ < kStrokeGraceS && travel_ > kBoopMaxTravel;
  }

  const bool onBack = pose_ == Pose::RollOver || pose_ == Pose::Belly;
  if (stroking_) {
    liftS_ = 0.0f;
    spot_ = (onBack || !onHead) ? StrokeSpot::Belly : StrokeSpot::Head;
    if (spot_ == StrokeSpot::Head) {
      // (A body rub that brushes the head box only pauses the count to rolling over: on the
      // big-headed husky a rub across its body keeps clipping the head.)
      if (pose_ == Pose::None && rubS_ <= 0.0f) pose_ = Pose::Pat;
    } else if (!onBack) {
      rubS_ += dt;  // rubbing its side: over it goes, sooner for a pet that loves it
      if (rubS_ >= style_.rollDelayS || pose_ == Pose::RollBack) {
        if (pose_ != Pose::RollBack) rolledOver_ = true;
        pose_ = Pose::RollOver;  // (getting up again? back down it goes, from where it was)
      }
    }
    affection = (spot_ == style_.favourite ? kStrokeFavouritePerSecond : kStrokeOtherPerSecond) * dt;
  } else {
    liftS_ += dt;
    if (!touching) rubS_ = 0.0f;
    if (pose_ == Pose::Pat && !(touching && contact_) && liftS_ >= kPatLingerS) pose_ = Pose::None;
    if (pose_ == Pose::Belly && !(touching && contact_) && liftS_ >= kRollBackAfterS) pose_ = Pose::RollBack;
  }

  if (!touching && wasTouching_ && contact_) {  // let go
    if (travel_ <= kBoopMaxTravel && touchS_ <= kBoopMaxS && (pose_ == Pose::None || pose_ == Pose::Pat)) {
      booped_ = true;
      affection += kBoopAffection;
    }
    contact_ = false;
  }

  // The roll itself takes kRollSeconds each way.
  if (pose_ == Pose::RollOver) {
    roll_ += dt / kRollSeconds;
    if (roll_ >= 1.0f) {
      roll_ = 1.0f;
      pose_ = Pose::Belly;
    }
  } else if (pose_ == Pose::RollBack) {
    roll_ -= dt / kRollSeconds;
    if (roll_ <= 0.0f) {
      roll_ = 0.0f;
      pose_ = Pose::None;
    }
  }

  wasTouching_ = touching;
  return affection;
}

}  // namespace petcore
