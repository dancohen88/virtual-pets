#include "petcore/Meal.h"

namespace petcore {

using namespace tuning;

void Meal::tapBowl() {
  if (phase_ == Phase::Waiting) enter(Phase::Pouring);
}

void Meal::leave() {
  if (phase_ == Phase::BowlOut || phase_ == Phase::Done) return;
  // Leaving while the bowl is still sliding in: slide back out from where it got to.
  const float from = phase_ == Phase::BowlIn ? 1.0f - phaseProgress() : 0.0f;
  enter(Phase::BowlOut);
  t_ = from * kBowlSlideSeconds;
}

float Meal::phaseSeconds() const {
  switch (phase_) {
    case Phase::BowlIn:
    case Phase::BowlOut: return kBowlSlideSeconds;
    case Phase::Pouring: return kPourSeconds;
    case Phase::Eating: return style_.secondsPerGulp;  // one gulp
    case Phase::Empty: return kBowlEmptySeconds;
    case Phase::Waiting:
    case Phase::Done: return 0.0f;  // no time limit / finished
  }
  return 0.0f;
}

float Meal::phaseProgress() const {
  const float s = phaseSeconds();
  if (s <= 0.0f) return phase_ == Phase::Done ? 1.0f : 0.0f;
  const float p = t_ / s;
  return p > 1.0f ? 1.0f : p;
}

float Meal::foodLeft() const {
  if (!poured_) return 0.0f;
  return 1.0f - static_cast<float>(gulps_) / static_cast<float>(style_.gulps);
}

void Meal::enter(Phase p) {
  phase_ = p;
  t_ = 0.0f;
  if (p == Phase::Pouring) poured_ = true;
}

float Meal::update(float dt) {
  justGulped_ = false;
  float swallowed = 0.0f;
  t_ += dt;
  // Several phases can end in one long step; carry the leftover time into the next.
  for (;;) {
    const float s = phaseSeconds();
    if (s <= 0.0f || t_ < s) break;  // Waiting and Done never end on their own
    const float over = t_ - s;
    switch (phase_) {
      case Phase::BowlIn: enter(Phase::Waiting); break;
      case Phase::Pouring: enter(Phase::Eating); break;
      case Phase::Eating: {
        ++gulps_;
        justGulped_ = true;
        // The last gulp takes whatever is left, so a meal is exactly kMealAmount however the
        // division rounds.
        const float bite = gulps_ >= style_.gulps
                               ? kMealAmount - eaten_
                               : kMealAmount / static_cast<float>(style_.gulps);
        eaten_ += bite;
        swallowed += bite;
        enter(gulps_ >= style_.gulps ? Phase::Empty : Phase::Eating);
        break;
      }
      case Phase::Empty: enter(Phase::BowlOut); break;
      case Phase::BowlOut: enter(Phase::Done); break;
      case Phase::Waiting:
      case Phase::Done: break;
    }
    t_ = phase_ == Phase::Waiting || phase_ == Phase::Done ? 0.0f : over;
  }
  return swallowed;
}

}  // namespace petcore
