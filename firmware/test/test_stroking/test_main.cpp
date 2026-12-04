// Stroking: what a finger on the pet means. A moving finger on the head pats it; on the body it
// rolls the pet over for a belly rub; a quick touch is a boop. Affection only while it moves.
#include <unity.h>

#include "petcore/Stroking.h"

using namespace petcore;
using tuning::StrokeSpot;
using Pose = Stroking::Pose;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;

// A finger going back and forth over 60 px at ~300 px/s for `seconds`; returns the affection.
float rub(Stroking& s, float seconds, bool onHead, bool onPet = true) {
  float got = 0.0f;
  const int frames = static_cast<int>(seconds / kDt + 0.5f);
  for (int i = 0; i < frames; ++i) {
    const float x = 100.0f + static_cast<float>((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
    got += s.update(kDt, true, x, 100.0f, onPet, onHead);
  }
  return got;
}
// The finger held still where it is.
float hold(Stroking& s, float seconds, bool onHead = false) {
  float got = 0.0f;
  for (float t = 0.0f; t < seconds; t += kDt) got += s.update(kDt, true, 100.0f, 100.0f, true, onHead);
  return got;
}
float lift(Stroking& s, float seconds) {
  float got = 0.0f;
  for (float t = 0.0f; t < seconds; t += kDt) got += s.update(kDt, false, 0.0f, 0.0f, false, false);
  return got;
}
}  // namespace

void test_a_resting_finger_gives_no_affection() {
  Stroking s(tuning::kHuskyStroking);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, hold(s, 3.0f, true));
  TEST_ASSERT_FALSE(s.stroking());
}

void test_stroking_the_head_is_a_head_pat() {
  Stroking s(tuning::kHuskyStroking);
  rub(s, 0.5f, true);
  TEST_ASSERT_EQUAL(Pose::Pat, s.pose());
  TEST_ASSERT_TRUE(s.stroking());
  TEST_ASSERT_EQUAL(StrokeSpot::Head, s.spot());
}

void test_the_favourite_spot_fills_affection_faster() {
  Stroking husky(tuning::kHuskyStroking), sausage(tuning::kSausageDogStroking);
  const float huskyHead = rub(husky, 10.0f, true);
  const float sausageHead = rub(sausage, 10.0f, true);
  TEST_ASSERT_GREATER_THAN(sausageHead * 1.4f, huskyHead);
  TEST_ASSERT_TRUE(husky.favourite());
  TEST_ASSERT_FALSE(sausage.favourite());
}

void test_about_twenty_seconds_fills_it_at_the_favourite_spot() {
  Stroking s(tuning::kHuskyStroking);
  const float got = rub(s, 20.0f, true);
  TEST_ASSERT_TRUE(got >= tuning::kLevelMax);
  TEST_ASSERT_TRUE(got < tuning::kLevelMax * 1.4f);
}

void test_rubbing_the_body_rolls_it_over_sooner_if_it_loves_belly_rubs() {
  Stroking sausage(tuning::kSausageDogStroking), husky(tuning::kHuskyStroking);
  rub(sausage, 0.5f, false);
  rub(husky, 0.5f, false);
  TEST_ASSERT_NOT_EQUAL(Pose::None, sausage.pose());  // over at once
  TEST_ASSERT_EQUAL(Pose::None, husky.pose());        // not yet: he needs persuading
  rub(sausage, 0.5f, false);
  rub(husky, 1.0f, false);
  TEST_ASSERT_EQUAL(Pose::Belly, sausage.pose());
  TEST_ASSERT_EQUAL(Pose::Belly, husky.pose());
  TEST_ASSERT_EQUAL_FLOAT(1.0f, husky.rollProgress());
}

// Found on the device: on the big-headed husky a rub across its body keeps brushing the head box,
// which used to start the roll-over count again every time. Brushing the head only pauses it.
void test_a_body_rub_that_brushes_the_head_still_rolls_it_over() {
  Stroking s(tuning::kHuskyStroking);
  for (int i = 0; i < 90; ++i) {  // 3 s, every fourth frame on the head
    const float x = 100.0f + static_cast<float>((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
    s.update(kDt, true, x, 100.0f, true, i % 4 == 3);
  }
  TEST_ASSERT_NOT_EQUAL(Pose::None, s.pose());
  TEST_ASSERT_NOT_EQUAL(Pose::Pat, s.pose());
}

void test_rolling_over_is_announced_once() {
  Stroking s(tuning::kSausageDogStroking);
  int rolls = 0;
  for (int i = 0; i < 60; ++i) {
    s.update(kDt, true, 100.0f + (i % 2) * 15.0f, 100.0f, true, false);
    if (s.justRolledOver()) ++rolls;
  }
  TEST_ASSERT_EQUAL_INT(1, rolls);
}

void test_on_its_back_anywhere_on_it_is_a_belly_rub() {
  Stroking s(tuning::kHuskyStroking);
  rub(s, 2.5f, false);
  TEST_ASSERT_EQUAL(Pose::Belly, s.pose());
  rub(s, 0.5f, true);  // the "head box" while it lies on its back
  TEST_ASSERT_EQUAL(Pose::Belly, s.pose());
  TEST_ASSERT_EQUAL(StrokeSpot::Belly, s.spot());
}

void test_let_go_and_it_rolls_back_up_after_a_moment() {
  Stroking s(tuning::kSausageDogStroking);
  rub(s, 1.0f, false);
  TEST_ASSERT_EQUAL(Pose::Belly, s.pose());
  lift(s, tuning::kRollBackAfterS * 0.8f);
  TEST_ASSERT_EQUAL(Pose::Belly, s.pose());  // still enjoying it
  lift(s, tuning::kRollBackAfterS * 0.4f + tuning::kRollSeconds + 0.1f);
  TEST_ASSERT_EQUAL(Pose::None, s.pose());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.rollProgress());
}

void test_a_resting_hand_on_its_belly_keeps_it_there() {
  Stroking s(tuning::kSausageDogStroking);
  rub(s, 1.0f, false);
  hold(s, 3.0f);
  TEST_ASSERT_EQUAL(Pose::Belly, s.pose());
}

void test_rubbing_again_while_it_gets_up_sends_it_back_over() {
  Stroking s(tuning::kHuskyStroking);
  rub(s, 2.0f, false);
  lift(s, tuning::kRollBackAfterS + tuning::kRollSeconds * 0.5f);
  TEST_ASSERT_EQUAL(Pose::RollBack, s.pose());
  rub(s, 0.15f, false);  // a new touch: past a tap's worth of travel within a few frames
  TEST_ASSERT_EQUAL(Pose::RollOver, s.pose());
  TEST_ASSERT_TRUE(s.rollProgress() > 0.2f);  // from about where it was, not from standing
}

void test_the_pat_ends_soon_after_the_finger_lifts() {
  Stroking s(tuning::kHuskyStroking);
  rub(s, 1.0f, true);
  lift(s, tuning::kPatLingerS * 0.5f);
  TEST_ASSERT_EQUAL(Pose::Pat, s.pose());
  lift(s, tuning::kPatLingerS);
  TEST_ASSERT_EQUAL(Pose::None, s.pose());
}

void test_a_quick_tap_is_a_boop() {
  Stroking s(tuning::kHuskyStroking);
  float got = s.update(kDt, true, 120.0f, 90.0f, true, false);
  got += s.update(kDt, true, 122.0f, 91.0f, true, false);
  TEST_ASSERT_FALSE(s.justBooped());
  got += s.update(kDt, false, 0.0f, 0.0f, false, false);
  TEST_ASSERT_TRUE(s.justBooped());
  TEST_ASSERT_EQUAL_FLOAT(tuning::kBoopAffection, got);
  s.update(kDt, false, 0.0f, 0.0f, false, false);
  TEST_ASSERT_FALSE(s.justBooped());  // once
}

void test_a_long_press_or_a_stroke_is_not_a_boop() {
  Stroking a(tuning::kHuskyStroking), b(tuning::kHuskyStroking);
  hold(a, 1.0f);
  a.update(kDt, false, 0.0f, 0.0f, false, false);
  TEST_ASSERT_FALSE(a.justBooped());
  rub(b, 0.3f, true);
  b.update(kDt, false, 0.0f, 0.0f, false, false);
  TEST_ASSERT_FALSE(b.justBooped());
}

void test_a_touch_that_starts_off_the_pet_never_strokes_it() {
  Stroking s(tuning::kSausageDogStroking);
  s.update(kDt, true, 10.0f, 10.0f, false, false);  // down on the floor...
  const float got = rub(s, 2.0f, false);           // ...then dragged over the pet
  TEST_ASSERT_EQUAL_FLOAT(0.0f, got);
  TEST_ASSERT_EQUAL(Pose::None, s.pose());
  s.update(kDt, false, 0.0f, 0.0f, false, false);
  TEST_ASSERT_FALSE(s.justBooped());
}

void test_sliding_off_the_pet_pauses_the_affection() {
  Stroking s(tuning::kHuskyStroking);
  rub(s, 0.5f, true);
  const float off = rub(s, 1.0f, true, false);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, off);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_resting_finger_gives_no_affection);
  RUN_TEST(test_stroking_the_head_is_a_head_pat);
  RUN_TEST(test_the_favourite_spot_fills_affection_faster);
  RUN_TEST(test_about_twenty_seconds_fills_it_at_the_favourite_spot);
  RUN_TEST(test_rubbing_the_body_rolls_it_over_sooner_if_it_loves_belly_rubs);
  RUN_TEST(test_a_body_rub_that_brushes_the_head_still_rolls_it_over);
  RUN_TEST(test_rolling_over_is_announced_once);
  RUN_TEST(test_on_its_back_anywhere_on_it_is_a_belly_rub);
  RUN_TEST(test_let_go_and_it_rolls_back_up_after_a_moment);
  RUN_TEST(test_a_resting_hand_on_its_belly_keeps_it_there);
  RUN_TEST(test_rubbing_again_while_it_gets_up_sends_it_back_over);
  RUN_TEST(test_the_pat_ends_soon_after_the_finger_lifts);
  RUN_TEST(test_a_quick_tap_is_a_boop);
  RUN_TEST(test_a_long_press_or_a_stroke_is_not_a_boop);
  RUN_TEST(test_a_touch_that_starts_off_the_pet_never_strokes_it);
  RUN_TEST(test_sliding_off_the_pet_pauses_the_affection);
  return UNITY_END();
}
