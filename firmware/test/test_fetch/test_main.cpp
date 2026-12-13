// The free ball and fetch: flick the ball and it lands in the room, flies out of it or bonks off
// the back wall; the pet fetches it in character (the husky skids and asks again, the sausage dog
// snatches it back every other time), tires after a few in a row, and won't when it isn't up to
// it. A ball brought back fills the heart a little and earns Ball chaser.
#include <unity.h>

#include <cmath>

#include "petcore/Ball.h"
#include "petcore/Fetch.h"
#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using namespace petcore::tuning;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;
constexpr float kPetX = 160.0f;
const int64_t kMondayTen = timeutil::localMsFromCivil(2026, 11, 23, 10, 0);

// Pick the ball up where it's drawn and drag it at (vx, vy) px/s for a few frames, then let go.
bool flick(Ball& ball, float vx, float vy, int frames = 4, float dt = kDt) {
  float x = ball.x(), y = ball.y() - ball.z() - kBallRadius;
  bool thrown = ball.touch(true, x, y, dt, kPetX);
  for (int i = 0; i < frames; ++i) {
    x += vx * dt;
    y += vy * dt;
    thrown = ball.touch(true, x, y, dt, kPetX) || thrown;
  }
  return ball.touch(false, x, y, dt, kPetX) || thrown;
}

uint8_t fly(Ball& ball, float dt = kDt) {
  uint8_t events = 0;
  for (int i = 0; i < 100000 && ball.moving(); ++i) {
    ball.update(dt);
    events |= ball.takeEvents();
  }
  return events;
}

struct Run {
  uint16_t events = 0;
  int broughtBack = 0;
  bool wasAway = false, ran = false;
  float maxDx = 0.0f, minDx = 0.0f;
};

// Throw and let the pet go after it until it's free again (or `seconds` pass).
Run play(Fetch& fetch, Ball& ball, float seconds = 20.0f) {
  Run r;
  for (float t = 0.0f; t < seconds; t += kDt) {
    ball.update(kDt);
    ball.takeEvents();
    fetch.update(kDt, ball);
    const uint16_t e = fetch.takeEvents();
    r.events |= e;
    if (e & Fetch::kBroughtBack) ++r.broughtBack;
    r.wasAway = r.wasAway || fetch.away();
    r.ran = r.ran || fetch.pose() == FetchPose::Run;
    r.maxDx = std::fmax(r.maxDx, fetch.offsetX());
    r.minDx = std::fmin(r.minDx, fetch.offsetX());
    if (t > 0.5f && fetch.free() && ball.resting()) break;
  }
  return r;
}

void throwFor(Fetch& fetch, Ball& ball, float vx, float vy, bool willing = true) {
  const bool w = fetch.willing(willing);
  TEST_ASSERT_TRUE(flick(ball, vx, vy));
  ball.setCanLeave(w);
  fetch.thrown(w);
}
}  // namespace

// --- The ball ---

void test_a_gentle_flick_lands_it_in_the_room() {
  Ball ball(60.0f, 226.0f);
  TEST_ASSERT_TRUE(flick(ball, 250.0f, -150.0f));
  const uint8_t e = fly(ball);
  TEST_ASSERT_TRUE(ball.resting());
  TEST_ASSERT_TRUE(ball.thrown());
  TEST_ASSERT_TRUE(e & Ball::kBounced);
  TEST_ASSERT_FALSE(e & Ball::kWentOut);
  TEST_ASSERT_TRUE(ball.x() > 60.0f && ball.x() < 320.0f);
  TEST_ASSERT_TRUE(ball.y() >= kBallFloorBack && ball.y() <= kBallFloorFront);
}

void test_a_hard_sideways_flick_sends_it_out_of_the_room() {
  Ball ball(60.0f, 226.0f);
  flick(ball, 1200.0f, -60.0f);
  TEST_ASSERT_TRUE(fly(ball) & Ball::kWentOut);
  TEST_ASSERT_TRUE(ball.phase() == Ball::Phase::Out);
  TEST_ASSERT_EQUAL_INT(1, ball.outSide());
}

void test_a_ball_nobody_will_fetch_stays_in_the_room() {
  Ball ball(60.0f, 226.0f);
  flick(ball, 1200.0f, -60.0f);
  ball.setCanLeave(false);
  TEST_ASSERT_FALSE(fly(ball) & Ball::kWentOut);
  TEST_ASSERT_TRUE(ball.resting());
  TEST_ASSERT_TRUE(ball.x() >= kBallRadius && ball.x() <= 320.0f - kBallRadius);
}

void test_a_hard_flick_up_the_screen_bonks_off_the_back_wall() {
  Ball ball(60.0f, 226.0f);
  flick(ball, 40.0f, -1200.0f);
  const uint8_t e = fly(ball);
  TEST_ASSERT_TRUE(e & Ball::kHitWall);
  TEST_ASSERT_TRUE(ball.resting());
}

void test_a_tap_tosses_it_gently_away_from_the_pet() {
  Ball open(120.0f, 226.0f);  // room to its left: tossed that way, away from the pet
  TEST_ASSERT_TRUE(flick(open, 0.0f, 0.0f, 0));
  TEST_ASSERT_FALSE(fly(open) & Ball::kWentOut);
  TEST_ASSERT_TRUE(open.x() < 120.0f);
  Ball corner(40.0f, 226.0f);  // in the corner: tossed back across the room, not out of it
  flick(corner, 0.0f, 0.0f, 0);
  TEST_ASSERT_FALSE(fly(corner) & Ball::kWentOut);
  TEST_ASSERT_TRUE(corner.x() > 40.0f);
  Ball right(290.0f, 226.0f);
  flick(right, 0.0f, 0.0f, 0);
  TEST_ASSERT_FALSE(fly(right) & Ball::kWentOut);
  TEST_ASSERT_TRUE(right.x() < 290.0f);
}

void test_only_a_fresh_touch_on_the_ball_picks_it_up() {
  Ball ball(60.0f, 226.0f);
  TEST_ASSERT_FALSE(ball.touch(true, 200.0f, 120.0f, kDt, kPetX));  // elsewhere: the pet's being stroked
  ball.touch(true, 60.0f, 214.0f, kDt, kPetX);                      // slid onto it: still not picked up
  TEST_ASSERT_TRUE(ball.phase() == Ball::Phase::Resting);
}

void test_a_flick_ends_the_same_at_any_frame_rate() {
  float xs[3], ys[3];
  const float dts[3] = {1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 17.0f};
  for (int i = 0; i < 3; ++i) {
    Ball ball(60.0f, 226.0f);
    // The same finger path whatever the frame rate: 0.12 s at (300, -200) px/s.
    const int frames = static_cast<int>(std::lround(0.12f / dts[i]));
    flick(ball, 300.0f, -200.0f, frames, dts[i]);
    fly(ball, dts[i]);
    xs[i] = ball.x();
    ys[i] = ball.y();
  }
  for (int i = 1; i < 3; ++i) {
    TEST_ASSERT_FLOAT_WITHIN(12.0f, xs[0], xs[i]);  // finger sampling differs a little, not the flight
    TEST_ASSERT_FLOAT_WITHIN(8.0f, ys[0], ys[i]);
  }
}

void test_a_dropped_ball_rests_where_it_falls_and_isnt_a_throw() {
  Ball ball(60.0f, 226.0f);
  ball.drop(200.0f, 220.0f, 30.0f);
  fly(ball);
  TEST_ASSERT_TRUE(ball.resting());
  TEST_ASSERT_FALSE(ball.thrown());
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 200.0f, ball.x());
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 220.0f, ball.y());
}

// --- Fetch ---

void test_it_fetches_a_ball_from_the_room_and_drops_it_in_front() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  throwFor(fetch, ball, 250.0f, -150.0f);
  const Run r = play(fetch, ball);
  TEST_ASSERT_EQUAL_INT(1, r.broughtBack);
  TEST_ASSERT_TRUE(r.events & Fetch::kPickedUp);
  TEST_ASSERT_FALSE(r.wasAway);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, fetch.offsetX());  // back at its spot
  TEST_ASSERT_EQUAL_INT(1, fetch.facing());
  TEST_ASSERT_TRUE(ball.resting());
  TEST_ASSERT_FALSE(ball.thrown());
  TEST_ASSERT_FLOAT_WITHIN(0.5f, FetchBody{}.homeY + kFetchDropAhead, ball.y());  // in front of its feet
}

void test_it_runs_out_of_the_room_after_a_long_throw_and_comes_back_with_it() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  throwFor(fetch, ball, -1200.0f, -60.0f);
  const Run r = play(fetch, ball);
  const uint16_t want = Fetch::kWentOut | Fetch::kAwayLanded | Fetch::kAwayGrabbed | Fetch::kCameBack | Fetch::kBroughtBack;
  TEST_ASSERT_EQUAL_UINT16(want, r.events & want);
  TEST_ASSERT_TRUE(r.wasAway);
  TEST_ASSERT_TRUE(r.minDx < -(FetchBody{}.homeX + FetchBody{}.halfWidth));  // wholly off the left edge
  TEST_ASSERT_TRUE(ball.resting());
  TEST_ASSERT_TRUE(ball.x() > 0.0f && ball.x() < 320.0f);
}

void test_the_husky_skids_past_and_asks_again() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  throwFor(fetch, ball, 1200.0f, -60.0f);
  const Run r = play(fetch, ball);
  TEST_ASSERT_TRUE(r.events & Fetch::kSkid);
  TEST_ASSERT_TRUE(r.events & Fetch::kAgain);
  TEST_ASSERT_TRUE(r.minDx < -kHuskyFetching.overshootPx + 1.0f);  // came in from the right, ran past its spot
  TEST_ASSERT_EQUAL_INT(1, r.broughtBack);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, fetch.offsetX());
}

void test_the_husky_doesnt_skid_on_a_ball_at_its_feet() {
  Ball ball(150.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  throwFor(fetch, ball, 0.0f, 0.0f);  // a tap: a short toss
  const Run r = play(fetch, ball);
  TEST_ASSERT_FALSE(r.events & Fetch::kSkid);
  TEST_ASSERT_EQUAL_INT(1, r.broughtBack);
}

void test_the_sausage_dog_snatches_every_other_ball_back() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  throwFor(fetch, ball, 250.0f, -150.0f);
  play(fetch, ball);
  TEST_ASSERT_FALSE(fetch.teasing());  // the first one it gives up
  throwFor(fetch, ball, -250.0f, -150.0f);
  const Run second = play(fetch, ball);
  TEST_ASSERT_EQUAL_INT(1, second.broughtBack);
  TEST_ASSERT_TRUE(fetch.teasing());
  // You reach for it: it grabs it first, trots off and drops it again; that one isn't a fetch.
  TEST_ASSERT_TRUE(ball.hit(ball.x(), ball.y() - kBallRadius));
  fetch.snatch(ball);
  TEST_ASSERT_TRUE(ball.phase() == Ball::Phase::Carried);
  TEST_ASSERT_EQUAL_STRING("Mine!", fetch.saying());
  const Run after = play(fetch, ball);
  TEST_ASSERT_TRUE(after.events & Fetch::kSnatched);
  TEST_ASSERT_EQUAL_INT(0, after.broughtBack);
  TEST_ASSERT_TRUE(fetch.free());
  TEST_ASSERT_FALSE(fetch.teasing());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, kFetchTrotPx, std::fabs(fetch.offsetX()));
  TEST_ASSERT_TRUE(ball.resting());
  // The next throw it fetches back to its own spot.
  throwFor(fetch, ball, 250.0f, -150.0f);
  TEST_ASSERT_EQUAL_INT(1, play(fetch, ball).broughtBack);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, fetch.offsetX());
}

void test_a_pet_not_up_to_it_watches_the_ball_go_and_sighs() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  throwFor(fetch, ball, 1200.0f, -60.0f, false);
  const Run r = play(fetch, ball);
  TEST_ASSERT_TRUE(r.events & Fetch::kSighed);
  TEST_ASSERT_FALSE(r.ran);
  TEST_ASSERT_EQUAL_INT(0, r.broughtBack);
  TEST_ASSERT_TRUE(ball.resting());  // not lost out of the room
  TEST_ASSERT_TRUE(ball.thrown() || ball.resting());
  TEST_ASSERT_TRUE(fetch.free());
}

void test_five_in_a_row_and_its_played_out_for_a_while() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  for (int i = 0; i < kFetchesBeforePuffed; ++i) {
    TEST_ASSERT_TRUE(fetch.willing(true));
    throwFor(fetch, ball, i % 2 ? -250.0f : 250.0f, -150.0f);
    if (i < kFetchesBeforePuffed - 1) play(fetch, ball);
  }
  // The fifth: brought back, then it flops down.
  for (float t = 0.0f; t < 20.0f && !(fetch.takeEvents() & Fetch::kPuffed); t += kDt) {
    ball.update(kDt);
    fetch.update(kDt, ball);
  }
  TEST_ASSERT_TRUE(fetch.puffed());
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Puffed);
  TEST_ASSERT_FALSE(fetch.free());
  // After a short flop it's up again (so the rest of its care isn't held up), still not willing.
  for (float t = 0.0f; t < kFetchFlopS + 0.5f; t += kDt) {
    ball.update(kDt);
    fetch.update(kDt, ball);
  }
  TEST_ASSERT_TRUE(fetch.free());
  TEST_ASSERT_FALSE(fetch.willing(true));
  // Thrown anyway: it flops down again where it is, and the ball stays in the room.
  throwFor(fetch, ball, 1200.0f, -60.0f);
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Puffed);
  const Run r = play(fetch, ball);
  TEST_ASSERT_FALSE(r.ran);
  TEST_ASSERT_TRUE(ball.resting());
  for (float t = 0.0f; t < kFetchPuffedS + 1.0f; t += 0.5f) fetch.update(0.5f, ball);
  TEST_ASSERT_FALSE(fetch.puffed());
  TEST_ASSERT_TRUE(fetch.willing(true));
  TEST_ASSERT_EQUAL_INT(0, fetch.inARow());
}

void test_a_long_gap_starts_a_new_row() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  for (int i = 0; i < kFetchesBeforePuffed + 2; ++i) {
    if (fetch.teasing()) {
      fetch.snatch(ball);
      play(fetch, ball);
    }
    throwFor(fetch, ball, i % 2 ? -250.0f : 250.0f, -150.0f);
    play(fetch, ball);
    for (float t = 0.0f; t < kFetchRowGapS + 1.0f; t += 0.5f) fetch.update(0.5f, ball);
  }
  TEST_ASSERT_FALSE(fetch.puffed());
  TEST_ASSERT_EQUAL_INT(1, fetch.inARow());
}

void test_left_off_its_spot_it_trots_home_after_a_moment() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  for (int i = 0; i < 2; ++i) {
    throwFor(fetch, ball, i % 2 ? -250.0f : 250.0f, -150.0f);
    play(fetch, ball);
  }
  fetch.snatch(ball);
  play(fetch, ball);
  TEST_ASSERT_TRUE(std::fabs(fetch.offsetX()) > 1.0f);
  for (float t = 0.0f; t < kFetchHomeAfterS + 3.0f; t += kDt) fetch.update(kDt, ball);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, fetch.offsetX());
  TEST_ASSERT_EQUAL_INT(1, fetch.facing());
  TEST_ASSERT_TRUE(fetch.free());
}

void test_holding_the_ball_it_waits_ready() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  fetch.setHeld(true);
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Ready);
  fetch.setHeld(false);
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Idle);
}

// --- The Simulation ---

void test_a_ball_brought_back_fills_the_heart_a_little_and_earns_ball_chaser() {
  Simulation sim(Schedule{}, kMondayTen);
  const float heart = sim.state().needs[Need::Affection], energy = sim.state().needs[Need::Energy];
  TEST_ASSERT_TRUE(sim.canFetch());
  TEST_ASSERT_FALSE(sim.state().awards.has(Sticker::BallChaser));
  sim.fetched();
  TEST_ASSERT_FLOAT_WITHIN(0.01f, std::fmin(kLevelMax, heart + kFetchAffection), sim.state().needs[Need::Affection]);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, energy - kFetchEnergy, sim.state().needs[Need::Energy]);
  TEST_ASSERT_EQUAL_UINT32(1, sim.state().stats.fetches);
  TEST_ASSERT_TRUE(sim.state().awards.has(Sticker::BallChaser));
}

void test_no_fetch_in_bed_or_while_sulking() {
  Simulation sim(Schedule{}, kMondayTen);
  sim.putToBed();
  TEST_ASSERT_FALSE(sim.canFetch());
  Schedule holiday;
  holiday.holiday = true;
  Simulation sulky(holiday, kMondayTen);
  for (int m = 0; m < 12 * 60 && !sulky.state().sulking; m += 10) sulky.advanceBy(10 * timeutil::kMsPerMinute);
  TEST_ASSERT_TRUE(sulky.state().sulking);
  TEST_ASSERT_FALSE(sulky.canFetch());
}

// --- Saying why it won't (a speech bubble) ---
void test_too_tired_it_sighs_and_says_so() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kSausageDogFetching, FetchBody{});
  TEST_ASSERT_TRUE(flick(ball, 1200.0f, -60.0f));
  fetch.thrown(false, true);
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Watch);  // watches it go, then sighs
  TEST_ASSERT_EQUAL_STRING("Too tired", fetch.saying());
  const Run r = play(fetch, ball);
  TEST_ASSERT_TRUE(r.events & Fetch::kSighed);
  TEST_ASSERT_FALSE(r.ran);
}

void test_sick_or_sulking_it_only_sighs() {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(kHuskyFetching, FetchBody{});
  TEST_ASSERT_TRUE(flick(ball, 1200.0f, -60.0f));
  fetch.thrown(false, false);
  TEST_ASSERT_NULL(fetch.saying());
  TEST_ASSERT_TRUE(play(fetch, ball).events & Fetch::kSighed);
}

// Five in a row: it flops down saying its line; thrown again while played out, it says it again.
void playOut(const FetchStyle& style, const char* line) {
  Ball ball(60.0f, 226.0f);
  Fetch fetch(style, FetchBody{});
  for (int i = 0; i < kFetchesBeforePuffed; ++i) {
    if (fetch.teasing()) {  // the sausage dog's tease: reach for it, let it trot off and drop it
      fetch.snatch(ball);
      play(fetch, ball);
    }
    throwFor(fetch, ball, i % 2 ? -250.0f : 250.0f, -150.0f);
    if (i < kFetchesBeforePuffed - 1) play(fetch, ball);
  }
  for (float t = 0.0f; t < 20.0f && !(fetch.takeEvents() & Fetch::kPuffed); t += kDt) {
    ball.update(kDt);
    fetch.update(kDt, ball);
  }
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Puffed);
  TEST_ASSERT_EQUAL_STRING(line, fetch.saying());
  for (float t = 0.0f; t < kFetchFlopS + 0.5f; t += kDt) {
    ball.update(kDt);
    fetch.update(kDt, ball);
  }
  TEST_ASSERT_TRUE(fetch.free());
  TEST_ASSERT_NULL(fetch.saying());
  throwFor(fetch, ball, 1200.0f, -60.0f, fetch.willing(true));
  TEST_ASSERT_TRUE(fetch.pose() == FetchPose::Puffed);
  TEST_ASSERT_EQUAL_STRING(line, fetch.saying());
}

void test_played_out_each_pet_says_its_line() {
  playOut(kSausageDogFetching, "Puff puff");
  playOut(kHuskyFetching, "Phew!");
}

void test_too_tired_is_only_tiredness() {
  Simulation sim(Schedule{}, kMondayTen);
  TEST_ASSERT_FALSE(sim.tooTiredToFetch());
  for (int i = 0; i < 100 && sim.canFetch(); ++i) sim.fetched();  // each one tires it a little
  TEST_ASSERT_FALSE(sim.canFetch());
  TEST_ASSERT_TRUE(sim.tooTiredToFetch());
  sim.putToBed();
  TEST_ASSERT_FALSE(sim.tooTiredToFetch());  // asleep: no bubble
  Schedule holiday;
  holiday.holiday = true;
  Simulation sulky(holiday, kMondayTen);
  for (int m = 0; m < 12 * 60 && !sulky.state().sulking; m += 10) sulky.advanceBy(10 * timeutil::kMsPerMinute);
  TEST_ASSERT_TRUE(sulky.state().sulking);
  TEST_ASSERT_FALSE(sulky.tooTiredToFetch());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_gentle_flick_lands_it_in_the_room);
  RUN_TEST(test_a_hard_sideways_flick_sends_it_out_of_the_room);
  RUN_TEST(test_a_ball_nobody_will_fetch_stays_in_the_room);
  RUN_TEST(test_a_hard_flick_up_the_screen_bonks_off_the_back_wall);
  RUN_TEST(test_a_tap_tosses_it_gently_away_from_the_pet);
  RUN_TEST(test_only_a_fresh_touch_on_the_ball_picks_it_up);
  RUN_TEST(test_a_flick_ends_the_same_at_any_frame_rate);
  RUN_TEST(test_a_dropped_ball_rests_where_it_falls_and_isnt_a_throw);
  RUN_TEST(test_it_fetches_a_ball_from_the_room_and_drops_it_in_front);
  RUN_TEST(test_it_runs_out_of_the_room_after_a_long_throw_and_comes_back_with_it);
  RUN_TEST(test_the_husky_skids_past_and_asks_again);
  RUN_TEST(test_the_husky_doesnt_skid_on_a_ball_at_its_feet);
  RUN_TEST(test_the_sausage_dog_snatches_every_other_ball_back);
  RUN_TEST(test_a_pet_not_up_to_it_watches_the_ball_go_and_sighs);
  RUN_TEST(test_five_in_a_row_and_its_played_out_for_a_while);
  RUN_TEST(test_a_long_gap_starts_a_new_row);
  RUN_TEST(test_left_off_its_spot_it_trots_home_after_a_moment);
  RUN_TEST(test_holding_the_ball_it_waits_ready);
  RUN_TEST(test_a_ball_brought_back_fills_the_heart_a_little_and_earns_ball_chaser);
  RUN_TEST(test_no_fetch_in_bed_or_while_sulking);
  RUN_TEST(test_too_tired_it_sighs_and_says_so);
  RUN_TEST(test_sick_or_sulking_it_only_sighs);
  RUN_TEST(test_played_out_each_pet_says_its_line);
  RUN_TEST(test_too_tired_is_only_tiredness);
  return UNITY_END();
}
