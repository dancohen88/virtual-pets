#pragma once
// A missed treat (docs/design.md, "Treats"): one that lands out of the pet's reach is fetched like
// the ball. It trots over, always head first (turning round to go left), bites it up where it lies,
// chews a moment and trots home to its spot, where the bowl, bed and tub expect it. One lying under
// its own body, between its jaws and its tail, it can't trot to head first: it shuffles back a step
// or two instead (no running backwards). One within reach it simply eats where it lies, as before.
//
// Like Fetch, it moves the pet as an offset from its spot and a facing; FeedScene draws the poses.
// Real seconds, presentation only: the treat was given when it was thrown.

#include <cmath>

#include "petcore/Fetch.h"
#include "petcore/Tuning.h"

namespace petcore {

class TreatTrot {
 public:
  enum class State { Idle, Out, Bite, Chew, Home };

  // The treat came to rest at screen x `treatX`. Returns false (nothing to do: eat it in place)
  // when its mouth is already over it.
  bool start(float treatX, const FetchBody& body, float outSpeed, float homeSpeed) {
    const float reach = body.homeX + body.grabX;  // its jaws, facing right on its spot
    if (std::fabs(treatX - reach) <= tuning::kTreatReachPx) return false;
    body_ = body;
    outSpeed_ = outSpeed;
    homeSpeed_ = homeSpeed;
    // Its jaws over the treat facing right, or facing left (the mirrored art). A side it can reach
    // by walking head first wins, the nearer if both; under its body neither can, so it backs up
    // the shorter way.
    const float right = treatX - body.homeX - body.grabX, left = treatX - body.homeX + body.grabX;
    const bool rightFwd = right >= dx_, leftFwd = left <= dx_;
    const bool useRight = rightFwd != leftFwd ? rightFwd : std::fabs(right - dx_) <= std::fabs(left - dx_);
    face_ = useRight ? 1 : -1;
    target_ = useRight ? right : left;
    backing_ = !(useRight ? rightFwd : leftFwd);
    go(State::Out);
    return true;
  }

  // Returns true on the frame it bites the treat up (gone from the floor: crunch).
  bool update(float dt) {
    t_ += dt;
    switch (state_) {
      case State::Out:
        if (runTo(target_, backing_ ? outSpeed_ * tuning::kTreatBackUpRate : outSpeed_, dt)) {
          backing_ = false;
          go(State::Bite);
        }
        break;
      case State::Bite:
        if (t_ >= body_.grabS) {
          go(State::Chew);
          return true;
        }
        break;
      case State::Chew:
        if (t_ >= tuning::kTreatChewS) {
          face_ = dx_ > 0.0f ? -1 : 1;  // turn for home
          go(State::Home);
        }
        break;
      case State::Home:
        if (runTo(0.0f, homeSpeed_, dt)) {
          face_ = 1;
          go(State::Idle);
        }
        break;
      case State::Idle: break;
    }
    return false;
  }

  void reset() {
    dx_ = 0.0f;
    face_ = 1;
    backing_ = false;
    go(State::Idle);
  }

  bool active() const { return state_ != State::Idle; }
  bool running() const { return (state_ == State::Out && !backing_) || state_ == State::Home; }  // head first
  bool backing() const { return state_ == State::Out && backing_; }  // a shuffle back: the standing pose
  State state() const { return state_; }
  float offsetX() const { return dx_; }
  int facing() const { return face_; }

 private:
  void go(State s) {
    state_ = s;
    t_ = 0.0f;
  }
  bool runTo(float target, float speed, float dt) {
    const float d = target - dx_, step = speed * dt;
    if (std::fabs(d) <= step) {
      dx_ = target;
      return true;
    }
    dx_ += d > 0.0f ? step : -step;
    return false;
  }

  FetchBody body_;
  State state_ = State::Idle;
  float t_ = 0.0f;
  float dx_ = 0.0f;
  int face_ = 1;
  float target_ = 0.0f;
  bool backing_ = false;
  float outSpeed_ = 200.0f, homeSpeed_ = 120.0f;
};

}  // namespace petcore
