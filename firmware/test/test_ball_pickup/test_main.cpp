// Picking the ball up (found in a device play-test): a new touch on the ball always takes it,
// even straight after stroking the pet (whose pose lingers a moment) and while the pet asks
// again, sighs, lies played out or trots home; a stroke sliding onto the ball leaves it be.
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/Ball.h"
#include "petcore/Fetch.h"

using namespace petcore;
using namespace petcore::tuning;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;

const Ball& ballOf(harness::Rig& r) { return r.app->fetchScene().ball(); }

// Where the ball is drawn (its centre), as a finger would find it.
void ballSpot(harness::Rig& r, int& x, int& y) {
  const Ball& b = ballOf(r);
  x = static_cast<int>(b.x());
  y = static_cast<int>(b.y() - b.z() - kBallRadius);
}

void touch(harness::Rig& r, int x, int y) {
  r.input.next.touching = true;
  r.input.next.touchX = x;
  r.input.next.touchY = y;
  r.tick();
}

// Flick the ball across the room and tell the pet; it's willing.
void throwAcross(Fetch& fetch, Ball& ball, float vx = 250.0f) {
  float x = ball.x(), y = ball.y() - ball.z() - kBallRadius;
  ball.touch(true, x, y, kDt, 160.0f);
  for (int i = 0; i < 4; ++i) ball.touch(true, x += vx * kDt, y -= 150.0f * kDt, kDt, 160.0f);
  TEST_ASSERT_TRUE(ball.touch(false, x, y, kDt, 160.0f));
  ball.setCanLeave(true);
  fetch.thrown(true);
}

// Let the fetch play until one of `events` happens; false if it never does.
bool playUntil(Fetch& fetch, Ball& ball, uint16_t events) {
  for (float t = 0.0f; t < 20.0f; t += kDt) {
    ball.update(kDt);
    ball.takeEvents();
    fetch.update(kDt, ball);
    if (fetch.takeEvents() & events) return true;
  }
  return false;
}
}  // namespace

void test_a_touch_on_the_ball_just_after_a_stroke_picks_it_up() {
  harness::Rig r;
  // Patting its head: the pat pose lingers a moment after the finger lifts.
  for (int i = 0; i < 30; ++i) touch(r, 145 + ((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10), 100);
  r.tick(2);
  TEST_ASSERT_TRUE(r.app->stroking());
  int x, y;
  ballSpot(r, x, y);
  touch(r, x, y);
  TEST_ASSERT_TRUE(ballOf(r).phase() == Ball::Phase::Held);
}

void test_a_stroke_sliding_onto_the_ball_leaves_it_be() {
  harness::Rig r;
  int bx, by;
  ballSpot(r, bx, by);
  // From the middle of the pet across to the ball, the finger never lifting.
  const int fromX = 150, fromY = 128;
  for (int i = 0; i <= 20; ++i) touch(r, fromX + (bx - fromX) * i / 20, fromY + (by - fromY) * i / 20);
  touch(r, bx, by);
  TEST_ASSERT_TRUE(ballOf(r).phase() == Ball::Phase::Resting);
}

void test_the_ball_can_be_taken_while_the_husky_asks_again() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  throwAcross(fetch, ball);
  TEST_ASSERT_TRUE(playUntil(fetch, ball, Fetch::kAgain));
  TEST_ASSERT_FALSE(fetch.free());
  TEST_ASSERT_TRUE(fetch.mayPickUp());
  // Picked up: it stops bouncing and waits for the throw.
  fetch.setHeld(true);
  TEST_ASSERT_TRUE(fetch.free());
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Ready);
}

void test_only_chasing_carrying_or_dropping_it_keeps_the_ball_out_of_reach() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  throwAcross(fetch, ball);
  bool sawBusy = false;
  for (float t = 0.0f; t < 20.0f; t += kDt) {
    ball.update(kDt);
    fetch.update(kDt, ball);
    const FetchPose p = fetch.pose();
    const bool goingForIt = p == FetchPose::Watch || p == FetchPose::Run || p == FetchPose::Grab ||
                            p == FetchPose::Carry || p == FetchPose::Drop;
    if (goingForIt) {
      sawBusy = true;
      TEST_ASSERT_FALSE(fetch.mayPickUp());
    }
    if (t > 0.5f && fetch.free()) break;
  }
  TEST_ASSERT_TRUE(sawBusy);
  TEST_ASSERT_TRUE(fetch.mayPickUp());
}

void test_a_played_out_pet_still_lets_you_take_the_ball() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  for (int i = 0; i < kFetchesBeforePuffed; ++i) {
    throwAcross(fetch, ball, i % 2 ? -250.0f : 250.0f);
    TEST_ASSERT_TRUE(playUntil(fetch, ball, Fetch::kBroughtBack));
    for (float t = 0.0f; t < 2.0f || !ball.resting(); t += kDt) {  // through "Again!", or into the flop
      ball.update(kDt);
      fetch.update(kDt, ball);
    }
  }
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Puffed);
  TEST_ASSERT_FALSE(fetch.free());
  TEST_ASSERT_TRUE(fetch.mayPickUp());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_touch_on_the_ball_just_after_a_stroke_picks_it_up);
  RUN_TEST(test_a_stroke_sliding_onto_the_ball_leaves_it_be);
  RUN_TEST(test_the_ball_can_be_taken_while_the_husky_asks_again);
  RUN_TEST(test_only_chasing_carrying_or_dropping_it_keeps_the_ball_out_of_reach);
  RUN_TEST(test_a_played_out_pet_still_lets_you_take_the_ball);
  return UNITY_END();
}
