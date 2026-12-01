// The bath (docs/design.md, "Bath (slice 5)"): into the tub, scrub with a moving finger to foam it
// up and clean it, tap the jug to rinse, then it's wet until the device is shaken (or it shakes
// itself dry after a while).
#include <unity.h>

#include "petcore/Bathing.h"

using namespace petcore;
using Phase = Bathing::Phase;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;

// A finger scrubbing back and forth over 60 px at ~300 px/s; returns the hygiene earned.
float scrub(Bathing& b, float seconds, bool onPet = true) {
  float got = 0.0f;
  const int frames = static_cast<int>(seconds / kDt + 0.5f);
  for (int i = 0; i < frames; ++i) {
    const float x = 100.0f + static_cast<float>((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
    got += b.update(kDt, true, x, 100.0f, onPet, false, false);
  }
  return got;
}
float idle(Bathing& b, float seconds, bool shake = false, bool jug = false) {
  float got = 0.0f;
  for (float t = 0.0f; t < seconds; t += kDt) {
    got += b.update(kDt, false, 0.0f, 0.0f, false, jug, shake);
    jug = false;
    shake = false;
  }
  return got;
}
void tapJug(Bathing& b) { b.update(kDt, false, 0.0f, 0.0f, false, true, false); }
}  // namespace

void test_scrubbing_for_about_ten_seconds_cleans_it_fully() {
  Bathing b;
  b.start();
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
  const float got = scrub(b, 10.0f);
  TEST_ASSERT_TRUE(got >= tuning::kLevelMax * 0.95f);
  TEST_ASSERT_TRUE(got < tuning::kLevelMax * 1.1f);
}

void test_scrubbing_piles_up_foam() {
  Bathing b;
  b.start();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
  scrub(b, 1.0f);
  TEST_ASSERT_TRUE(b.scrubbing());
  TEST_ASSERT_TRUE(b.foam() > 0.0f && b.foam() < 1.0f);
  scrub(b, 20.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, b.foam());
}

void test_a_still_finger_a_tap_or_a_finger_off_the_pet_doesnt_scrub() {
  Bathing b;
  b.start();
  float got = 0.0f;
  for (int i = 0; i < 60; ++i) got += b.update(kDt, true, 100.0f, 100.0f, true, false, false);
  got += b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  got += b.update(kDt, true, 50.0f, 50.0f, true, false, false);  // a tap
  got += b.update(kDt, true, 52.0f, 51.0f, true, false, false);
  got += b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  got += scrub(b, 2.0f, false);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, got);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
}

void test_out_of_the_tub_rubbing_earns_nothing() {
  Bathing b;
  TEST_ASSERT_EQUAL(Phase::None, b.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scrub(b, 3.0f));
}

void test_the_jug_rinses_the_foam_off_and_out_it_hops_wet() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  TEST_ASSERT_TRUE(b.justRinsed());
  TEST_ASSERT_EQUAL(Phase::Rinsing, b.phase());
  idle(b, tuning::kRinseS * 0.5f);
  TEST_ASSERT_TRUE(b.foam() > 0.0f);  // washing away
  idle(b, tuning::kRinseS * 0.5f + 0.1f);
  TEST_ASSERT_EQUAL(Phase::Wet, b.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
  TEST_ASSERT_TRUE(b.wet());
  TEST_ASSERT_FALSE(b.inTub());
}

void test_the_jug_does_nothing_before_theres_foam_to_rinse() {
  Bathing b;
  b.start();
  tapJug(b);
  TEST_ASSERT_FALSE(b.justRinsed());
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
}

void test_wet_shake_the_device_and_it_shakes_itself_dry() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  idle(b, tuning::kRinseS + 0.1f);
  b.update(kDt, false, 0.0f, 0.0f, false, false, true);
  TEST_ASSERT_TRUE(b.justShook());
  TEST_ASSERT_EQUAL(Phase::Shaking, b.phase());
  b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  TEST_ASSERT_FALSE(b.justShook());  // once
  idle(b, tuning::kShakeOffS);
  TEST_ASSERT_EQUAL(Phase::None, b.phase());
  TEST_ASSERT_FALSE(b.wet());
}

void test_left_wet_it_shakes_itself_dry_eventually() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  idle(b, tuning::kRinseS + 0.1f);
  idle(b, tuning::kSelfShakeS - 1.0f);
  TEST_ASSERT_EQUAL(Phase::Wet, b.phase());
  idle(b, 1.5f);
  TEST_ASSERT_EQUAL(Phase::Shaking, b.phase());
}

void test_shaking_in_the_tub_doesnt_dry_it() {
  Bathing b;
  b.start();
  scrub(b, 1.0f);
  idle(b, 0.5f, true);
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
}

void test_called_away_mid_bath_it_hops_out_wet_if_it_was_scrubbed() {
  Bathing scrubbed, dry;
  scrubbed.start();
  scrub(scrubbed, 2.0f);
  scrubbed.cancel();
  TEST_ASSERT_EQUAL(Phase::Wet, scrubbed.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scrubbed.foam());
  dry.start();
  dry.cancel();
  TEST_ASSERT_EQUAL(Phase::None, dry.phase());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_scrubbing_for_about_ten_seconds_cleans_it_fully);
  RUN_TEST(test_scrubbing_piles_up_foam);
  RUN_TEST(test_a_still_finger_a_tap_or_a_finger_off_the_pet_doesnt_scrub);
  RUN_TEST(test_out_of_the_tub_rubbing_earns_nothing);
  RUN_TEST(test_the_jug_rinses_the_foam_off_and_out_it_hops_wet);
  RUN_TEST(test_the_jug_does_nothing_before_theres_foam_to_rinse);
  RUN_TEST(test_wet_shake_the_device_and_it_shakes_itself_dry);
  RUN_TEST(test_left_wet_it_shakes_itself_dry_eventually);
  RUN_TEST(test_shaking_in_the_tub_doesnt_dry_it);
  RUN_TEST(test_called_away_mid_bath_it_hops_out_wet_if_it_was_scrubbed);
  return UNITY_END();
}
