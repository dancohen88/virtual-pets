// Settling the pet in bed (docs/design.md, "Sleep (slice 4)"): rock the device gently and its
// eyes droop until it drifts off; a wide-awake pet wriggles back out; rough handling isn't rocking.
#include <unity.h>

#include <cmath>

#include "petcore/Settling.h"

using namespace petcore;
using Outcome = Settling::Outcome;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;
constexpr float kPi = 3.14159265f;

// Rock side to side, `amplitude` degrees each way, one full back-and-forth every `period` s.
// Returns the first outcome other than None (or None if it never came).
Outcome rock(Settling& s, float seconds, float amplitude = 20.0f, float period = 1.6f, float* t0 = nullptr) {
  static float t = 0.0f;
  if (t0) t = *t0;
  for (float end = t + seconds; t < end; t += kDt) {
    const Outcome o = s.update(kDt, amplitude * std::sin(2.0f * kPi * t / period), false);
    if (o != Outcome::None) return o;
  }
  return Outcome::None;
}
Outcome still(Settling& s, float seconds, float lean = 0.0f) {
  for (float t = 0.0f; t < seconds; t += kDt) {
    const Outcome o = s.update(kDt, lean, false);
    if (o != Outcome::None) return o;
  }
  return Outcome::None;
}
}  // namespace

void test_a_few_seconds_of_gentle_rocking_sends_a_tired_pet_to_sleep() {
  Settling s;
  s.start(true);
  TEST_ASSERT_TRUE(s.active());
  float zero = 0.0f;
  TEST_ASSERT_EQUAL(Outcome::None, rock(s, 2.0f, 20.0f, 1.6f, &zero));
  TEST_ASSERT_TRUE(s.rocking());
  TEST_ASSERT_TRUE(s.droop() > 0.1f && s.droop() < 1.0f);  // eyes drooping, not asleep yet
  TEST_ASSERT_EQUAL(Outcome::FellAsleep, rock(s, 6.0f));
  TEST_ASSERT_FALSE(s.active());
}

void test_it_takes_about_four_seconds_of_rocking() {
  Settling s;
  s.start(true);
  float zero = 0.0f, t = 0.0f;
  rock(s, 0.0f, 20.0f, 1.6f, &zero);
  Outcome o = Outcome::None;
  for (; o == Outcome::None && t < 20.0f; t += kDt) o = rock(s, kDt);
  TEST_ASSERT_EQUAL(Outcome::FellAsleep, o);
  TEST_ASSERT_TRUE(t > 3.5f && t < 7.0f);
}

void test_holding_it_still_or_tilted_is_not_rocking() {
  Settling s;
  s.start(true);
  still(s, 3.0f, 25.0f);  // tilted, but held there
  TEST_ASSERT_FALSE(s.rocking());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.droop());
}

void test_hand_tremor_is_not_rocking() {
  Settling s;
  s.start(true);
  float zero = 0.0f;
  rock(s, 3.0f, 2.0f, 0.5f, &zero);  // tiny, quick jiggles
  TEST_ASSERT_FALSE(s.rocking());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.droop());
}

void test_rocking_too_fast_is_not_rocking() {
  Settling s;
  s.start(true);
  float zero = 0.0f;
  rock(s, 3.0f, 25.0f, 0.3f, &zero);  // rattling it about
  TEST_ASSERT_FALSE(s.rocking());
}

void test_slow_big_rocks_count_too() {
  Settling s;
  s.start(true);
  float zero = 0.0f;
  TEST_ASSERT_EQUAL(Outcome::FellAsleep, rock(s, 12.0f, 40.0f, 3.0f, &zero));
}

void test_stop_rocking_and_it_slowly_perks_up() {
  Settling s;
  s.start(true);
  float zero = 0.0f;
  rock(s, 2.5f, 20.0f, 1.6f, &zero);
  const float drooped = s.droop();
  still(s, 4.0f);
  TEST_ASSERT_FALSE(s.rocking());
  TEST_ASSERT_TRUE(s.droop() < drooped);
  TEST_ASSERT_TRUE(s.droop() > 0.0f);  // slowly, not at once
}

void test_a_wide_awake_pet_wriggles_out_after_a_little_rocking() {
  Settling s;
  s.start(false);
  float zero = 0.0f;
  const Outcome o = rock(s, 6.0f, 20.0f, 1.6f, &zero);
  TEST_ASSERT_EQUAL(Outcome::WriggledOut, o);
  TEST_ASSERT_FALSE(s.active());
}

// Rocking a handheld firmly jolts it at each turn, which the device reads as a shake (found on the
// device: the bed slid away mid-lullaby). A jolt doesn't throw it out of bed.
void test_a_jolt_while_rocking_doesnt_throw_it_out_of_bed() {
  Settling s;
  s.start(true);
  float zero = 0.0f;
  rock(s, 1.5f, 20.0f, 1.6f, &zero);
  TEST_ASSERT_EQUAL(Outcome::None, s.update(kDt, 0.0f, true));
  TEST_ASSERT_TRUE(s.active());
  TEST_ASSERT_EQUAL(Outcome::FellAsleep, rock(s, 8.0f));
}

void test_it_remembers_whether_it_was_sleepy() {
  Settling tired, awake;
  tired.start(true);
  awake.start(false);
  TEST_ASSERT_TRUE(tired.sleepy());
  TEST_ASSERT_FALSE(awake.sleepy());
}

void test_left_in_bed_unrocked_it_climbs_back_out() {
  Settling s;
  s.start(true);
  TEST_ASSERT_EQUAL(Outcome::None, still(s, tuning::kSettleGiveUpS - 1.0f));
  TEST_ASSERT_EQUAL(Outcome::WriggledOut, still(s, 2.0f));
}

void test_not_in_bed_nothing_happens() {
  Settling s;
  float zero = 0.0f;
  TEST_ASSERT_EQUAL(Outcome::None, rock(s, 8.0f, 20.0f, 1.6f, &zero));
  TEST_ASSERT_FALSE(s.active());
  s.start(true);
  s.cancel();
  TEST_ASSERT_FALSE(s.active());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.droop());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_few_seconds_of_gentle_rocking_sends_a_tired_pet_to_sleep);
  RUN_TEST(test_it_takes_about_four_seconds_of_rocking);
  RUN_TEST(test_holding_it_still_or_tilted_is_not_rocking);
  RUN_TEST(test_hand_tremor_is_not_rocking);
  RUN_TEST(test_rocking_too_fast_is_not_rocking);
  RUN_TEST(test_slow_big_rocks_count_too);
  RUN_TEST(test_stop_rocking_and_it_slowly_perks_up);
  RUN_TEST(test_a_wide_awake_pet_wriggles_out_after_a_little_rocking);
  RUN_TEST(test_a_jolt_while_rocking_doesnt_throw_it_out_of_bed);
  RUN_TEST(test_it_remembers_whether_it_was_sleepy);
  RUN_TEST(test_left_in_bed_unrocked_it_climbs_back_out);
  RUN_TEST(test_not_in_bed_nothing_happens);
  return UNITY_END();
}
