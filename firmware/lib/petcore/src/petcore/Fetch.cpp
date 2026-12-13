#include "petcore/Fetch.h"

#include <cmath>

namespace petcore {

using namespace tuning;

namespace {
constexpr float kScreenW = 320.0f;
constexpr float kSighAfterS = 0.6f;  // won't fetch: watches the ball this long, then sighs
}  // namespace

void Fetch::go(State s) {
  state_ = s;
  t_ = 0.0f;
}

float Fetch::mouthX() const { return body_.homeX + dx_ + static_cast<float>(face_) * body_.dropX; }

float Fetch::offscreenDx(int side) const {
  return side > 0 ? kScreenW - body_.homeX + body_.halfWidth + 6.0f : -(body_.homeX + body_.halfWidth + 6.0f);
}

bool Fetch::runTo(float target, float speed, float dt) {
  const float d = target - dx_, step = speed * dt;
  if (std::fabs(d) <= step) {
    dx_ = target;
    return true;
  }
  dx_ += d > 0.0f ? step : -step;
  return false;
}

void Fetch::reset() {
  if (state_ != State::Idle && state_ != State::Tease && state_ != State::Home) return;  // mid-fetch: let it finish
  dx_ = 0.0f;
  face_ = 1;
  go(State::Idle);
}

void Fetch::thrown(bool willing, bool tired) {
  if (puffedS_ > 0.0f) {  // still played out: it flops down again rather than chase it
    say(style_.puffedSay, kFetchTiredSayS);
    go(State::Puffed);
    return;
  }
  if (!willing) {
    if (tired) say("Too tired", kFetchTiredSayS);  // sick or sulking: just the sigh
    go(State::Sigh);
    return;
  }
  face_ = 1;
  go(State::Watch);
}

void Fetch::setHeld(bool held) {
  if (held && !held_ && (state_ == State::Again || state_ == State::Sigh)) go(State::Idle);
  held_ = held;
}

void Fetch::snatch(Ball& ball) {
  if (state_ != State::Tease) return;
  say("Mine!");
  events_ |= kSnatched;
  snatchDrop_ = true;
  if (body_.snatchTakeS <= 0.0f) ball.carry();
  go(State::Snatch);  // its jaws back round the ball (the drop played backwards), then off
}

void Fetch::bringBack() {
  go(State::Back);
  if (std::fabs(dx_) < 1.0f) {
    dx_ = 0.0f;
    arrive();
    return;
  }
  face_ = dx_ > 0.0f ? -1 : 1;
  // Overshooting only reads after a proper run: not on a ball that landed at its feet.
  overshooting_ = style_.overshootPx > 0.0f && std::fabs(dx_) > 2.0f * style_.overshootPx;
  target_ = overshooting_ ? static_cast<float>(face_) * style_.overshootPx : 0.0f;
}

void Fetch::arrive() {
  face_ = 1;  // back to its usual 3/4 facing to give it up
  released_ = false;
  go(State::Drop);
}

void Fetch::release(Ball& ball) {
  // Let go at the jaws (the art's "@drop"); it lands in front of its feet, at least.
  const float centreY = body_.homeY + body_.dropY;
  float floorY = body_.homeY + kFetchDropAhead;
  if (centreY + kBallRadius > floorY) floorY = centreY + kBallRadius;
  ball.drop(mouthX(), floorY, floorY - kBallRadius - centreY);
  released_ = true;
}

void Fetch::dropped() {
  if (snatchDrop_) {
    snatchDrop_ = false;
    say("hehe");
    go(State::Idle);
    return;
  }
  events_ |= kBroughtBack;
  ++fetches_;
  inARow_ = sinceFetchS_ <= kFetchRowGapS ? inARow_ + 1 : 1;
  sinceFetchS_ = 0.0f;
  if (inARow_ >= kFetchesBeforePuffed) {
    puffedS_ = kFetchPuffedS;
    events_ |= kPuffed;
    say(style_.puffedSay, kFetchTiredSayS);
    go(State::Puffed);
    return;
  }
  if (style_.asksAgain) {
    say("Again!");
    events_ |= kAgain;
    go(State::Again);
    return;
  }
  go(style_.teaseEvery > 0 && fetches_ % style_.teaseEvery == 0 ? State::Tease : State::Idle);
}

void Fetch::update(float dt, Ball& ball) {
  t_ += dt;
  sayS_ -= dt;
  sinceFetchS_ += dt;
  if (puffedS_ > 0.0f) {
    puffedS_ -= dt;
    if (puffedS_ <= 0.0f) inARow_ = 0;
  }
  switch (state_) {
    case State::Idle:
      // Left off its spot (it trotted off with a snatched ball): back home after a moment.
      if (std::fabs(dx_) > 0.5f && t_ >= kFetchHomeAfterS) {
        face_ = dx_ > 0.0f ? -1 : 1;
        go(State::Home);
      }
      break;
    case State::Tease:
      break;
    case State::Puffed:
      if (t_ >= kFetchFlopS) go(State::Idle);
      break;
    case State::Home:
      if (runTo(0.0f, style_.backSpeed * 0.6f, dt)) {
        face_ = 1;
        go(State::Idle);
      }
      break;
    case State::Watch:
      if (ball.phase() == Ball::Phase::Out) {
        side_ = ball.outSide();
        face_ = side_;
        target_ = offscreenDx(side_);
        events_ |= kWentOut;
        go(State::Out);
      } else if (ball.resting() && ball.thrown()) {
        face_ = ball.x() > body_.homeX + dx_ ? 1 : -1;
        target_ = ball.x() - body_.homeX - static_cast<float>(face_) * body_.grabX;
        go(State::Chase);
      }
      break;
    case State::Chase:
      if (runTo(target_, style_.runSpeed, dt)) go(State::Grab);
      break;
    case State::Grab:
      if (t_ >= body_.grabS) {
        ball.carry();
        events_ |= kPickedUp;
        bringBack();
      }
      break;
    case State::Out:
      if (runTo(target_, style_.runSpeed, dt)) {
        awayLanded_ = awayGrabbed_ = false;
        go(State::Away);
      }
      break;
    case State::Away:
      if (!awayLanded_ && t_ >= kFetchAwayLandS) {
        awayLanded_ = true;
        events_ |= kAwayLanded;
      }
      if (!awayGrabbed_ && t_ >= kFetchAwayGrabS) {
        awayGrabbed_ = true;
        events_ |= kAwayGrabbed;
      }
      if (t_ >= kFetchAwayS) {
        ball.carry();
        events_ |= kCameBack;
        bringBack();  // from just off the edge it went out by, facing back in
      }
      break;
    case State::Back:
      if (runTo(target_, style_.backSpeed, dt)) {
        if (overshooting_) {
          overshooting_ = false;
          events_ |= kSkid;
          go(State::Skid);
        } else {
          arrive();
        }
      }
      break;
    case State::Skid:
      if (t_ >= kFetchSkidS) {
        face_ = -face_;
        target_ = 0.0f;
        go(State::Back);
      }
      break;
    case State::Snatch:
      if (ball.phase() != Ball::Phase::Carried && t_ >= body_.snatchTakeS) ball.carry();
      if (t_ >= body_.snatchS) {
        if (ball.phase() != Ball::Phase::Carried) ball.carry();
        face_ = mouthX() > kScreenW / 2.0f ? -1 : 1;  // off the way its head has room to go
        target_ = dx_ + static_cast<float>(face_) * kFetchTrotPx;
        go(State::Trot);
      }
      break;
    case State::Trot:
      if (runTo(target_, style_.backSpeed * 0.8f, dt)) arrive();
      break;
    case State::Drop:
      if (!released_ && t_ >= body_.releaseS) release(ball);
      if (t_ >= body_.dropS) {
        if (!released_) release(ball);
        dropped();
      }
      break;
    case State::Again:
      if (t_ >= kFetchAgainS) go(State::Idle);
      break;
    case State::Sigh:
      if (t_ >= kSighAfterS && t_ - dt < kSighAfterS) events_ |= kSighed;
      if (t_ >= kFetchSighS) go(State::Idle);
      break;
  }
}

FetchPose Fetch::pose() const {
  switch (state_) {
    case State::Idle:
    case State::Tease: return held_ ? FetchPose::Ready : FetchPose::Idle;
    case State::Watch: return FetchPose::Watch;
    case State::Chase:
    case State::Out:
    case State::Away:
    case State::Home: return FetchPose::Run;
    case State::Grab: return FetchPose::Grab;
    case State::Back:
    case State::Trot: return FetchPose::Carry;
    case State::Skid: return FetchPose::Skid;
    case State::Drop: return FetchPose::Drop;
    case State::Snatch: return FetchPose::Snatch;
    case State::Again: return FetchPose::Again;
    case State::Sigh: return t_ < kSighAfterS ? FetchPose::Watch : FetchPose::Sigh;
    case State::Puffed: return FetchPose::Puffed;
  }
  return FetchPose::Idle;
}

}  // namespace petcore
