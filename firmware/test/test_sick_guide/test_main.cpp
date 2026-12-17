// The sick pet's hints (SickGuide; art/sick/ mockup): what to do to make it better, in turn.
#include <unity.h>

#include <cstring>

#include "../support/AppHarness.h"
#include "petcore/CarePanel.h"
#include "petcore/HomeView.h"
#include "petcore/SickGuide.h"
#include "petcore/Sprites.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;
const Rect kHead{180, 120, 30, 30};

struct Rig {
  harness::FakeDisplay display;
  ImageCache images{nullptr};
  HomeView home{display, images};
  SickGuide guide{display, home};
  PetState s;
  bool free = true;
  // Run for `seconds`; true if the bubble said `words` at any point (nullptr: said nothing at all).
  bool says(const char* words, float seconds) {
    bool hit = false;
    for (float t = 0.0f; t < seconds; t += kDt) {
      guide.update(kDt, s, free, kHead);
      const char* now = guide.saying();
      if (words ? (now && std::strcmp(now, words) == 0) : now != nullptr) hit = true;
    }
    return hit;
  }
  bool handWithin(float seconds) {
    bool hit = false;
    for (float t = 0.0f; t < seconds; t += kDt) {
      guide.update(kDt, s, free, kHead);
      hit = hit || guide.handShown();
    }
    return hit;
  }
};
}  // namespace

void test_a_well_pet_says_nothing() {
  Rig r;
  TEST_ASSERT_FALSE(r.says(nullptr, 60.0f));
  TEST_ASSERT_FALSE(r.guide.active());
}

void test_undosed_it_feels_poorly_then_asks_for_medicine_with_the_hand() {
  Rig r;
  r.s.sick = true;
  TEST_ASSERT_FALSE(r.says(nullptr, 2.9f));                 // a few seconds first
  TEST_ASSERT_TRUE(r.says("I feel poorly...", 1.0f));
  TEST_ASSERT_TRUE(r.says("Medicine please!", 3.0f));
  TEST_ASSERT_TRUE(r.guide.handShown());                     // pointing at the buttons
  r.says(nullptr, 2.5f);                                     // the request finishes...
  TEST_ASSERT_FALSE(r.says(nullptr, 12.0f));                 // ...then quiet...
  TEST_ASSERT_TRUE(r.says("I feel poorly...", 6.0f));        // ...and again every 20 s
}

void test_busy_it_waits_and_starts_its_wait_again() {
  Rig r;
  r.s.sick = true;
  r.free = false;
  TEST_ASSERT_FALSE(r.says(nullptr, 10.0f));
  r.free = true;
  TEST_ASSERT_FALSE(r.says(nullptr, 2.9f));
  TEST_ASSERT_TRUE(r.says("I feel poorly...", 1.0f));
}

void test_dosed_it_asks_for_bed() {
  Rig r;
  r.s.sick = r.s.medicated = true;
  TEST_ASSERT_TRUE(r.says("Sleepy... bed please", 4.0f));
  TEST_ASSERT_TRUE(r.handWithin(3.0f) || r.guide.handShown());
  TEST_ASSERT_FALSE(r.says("Medicine please!", 40.0f));
}

void test_asleep_it_says_nothing() {
  Rig r;
  r.s.sick = r.s.medicated = r.s.sleeping = true;
  TEST_ASSERT_FALSE(r.says(nullptr, 40.0f));
}

void test_woken_before_its_cure_it_says_why() {
  Rig r;
  r.s.sick = r.s.medicated = r.s.sleeping = true;
  r.says(nullptr, 1.0f);
  r.s.sleeping = false;  // shaken awake, still sick
  TEST_ASSERT_TRUE(r.says("Still poorly...", 3.0f));
  TEST_ASSERT_TRUE(r.says("Let me sleep", 3.5f));
  TEST_ASSERT_FALSE(r.guide.takeCheer());
}

void test_cured_it_says_so_and_hops_once() {
  Rig r;
  r.s.sick = r.s.medicated = r.s.sleeping = true;
  r.says(nullptr, 1.0f);
  r.s.sick = r.s.medicated = false;  // the cure landed in its sleep...
  r.says(nullptr, 1.0f);
  r.s.sleeping = false;              // ...and up it gets
  int cheers = 0;
  bool better = false;
  for (float t = 0.0f; t < 5.0f; t += kDt) {
    r.guide.update(kDt, r.s, true, kHead);
    better = better || (r.guide.saying() && std::strcmp(r.guide.saying(), "I feel better!") == 0);
    cheers += r.guide.takeCheer();
  }
  TEST_ASSERT_TRUE(better);
  TEST_ASSERT_EQUAL_INT(1, cheers);
  TEST_ASSERT_FALSE(r.says(nullptr, 30.0f));  // and well again: nothing more
}

void test_a_well_pet_waking_says_nothing() {
  Rig r;
  r.s.sleeping = true;
  r.says(nullptr, 1.0f);
  r.s.sleeping = false;
  TEST_ASSERT_FALSE(r.says(nullptr, 10.0f));
}

void test_the_panel_opens_on_sleep_once_dosed() {
  CareMenu m;
  Needs needs;
  m.open(needs, true, false);
  TEST_ASSERT_EQUAL_INT(kTreatSlot, m.selected());  // medicine first
  m.open(needs, false, true);
  TEST_ASSERT_EQUAL_INT(kSleepSlot, m.selected());  // then bed
}

// From the device: a sick husky, never given medicine, said "Let me sleep" as it got up, then
// wouldn't settle in bed (a rested pet without medicine isn't ready for bed in the day, and sleep
// without medicine doesn't cure it). Undosed, it only says it's still poorly, then asks for medicine.
void test_up_without_medicine_it_never_asks_for_bed() {
  Rig r;
  r.s.sick = r.s.sleeping = true;  // a night's sleep, never dosed
  r.says(nullptr, 1.0f);
  r.s.sleeping = false;            // tapped awake in the morning, still sick
  TEST_ASSERT_TRUE(r.says("Still poorly...", 3.0f));
  TEST_ASSERT_FALSE(r.says("Let me sleep", 25.0f));
  TEST_ASSERT_TRUE(r.says("Medicine please!", 25.0f));  // ...and back to what would help
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_well_pet_says_nothing);
  RUN_TEST(test_undosed_it_feels_poorly_then_asks_for_medicine_with_the_hand);
  RUN_TEST(test_busy_it_waits_and_starts_its_wait_again);
  RUN_TEST(test_dosed_it_asks_for_bed);
  RUN_TEST(test_asleep_it_says_nothing);
  RUN_TEST(test_woken_before_its_cure_it_says_why);
  RUN_TEST(test_up_without_medicine_it_never_asks_for_bed);
  RUN_TEST(test_cured_it_says_so_and_hops_once);
  RUN_TEST(test_a_well_pet_waking_says_nothing);
  RUN_TEST(test_the_panel_opens_on_sleep_once_dosed);
  return UNITY_END();
}
