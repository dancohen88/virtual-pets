// Growing up on screen (GrowUp.h; docs/design.md, "Growing up on screen"): the signs the day
// before, the "!" once it's ready, and the moment that makes it a teen in front of the owner.
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/GrowUp.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr int kOnPetX = 160, kOnPetY = 130;  // a tap on the placeholder pet
int framesFor(float seconds) { return static_cast<int>(seconds / harness::Rig::kDt) + 1; }
bool teen(const harness::Rig& r) { return r.life.pet().state().growth == Growth::Teen; }
// Held in the hand: a brief tilt now and then keeps the screen on (it goes dark after 60 s untouched).
void handled(harness::Rig& r, int frame) {
  r.motion.next.gx = frame % (20 * 30) == 0 ? 0.4f : 0.0f;
}
}  // namespace

void test_a_pet_not_due_shows_nothing() {
  harness::Rig r;
  r.tick(framesFor(tuning::kGrowAutoStartS + 2.0f));
  TEST_ASSERT_FALSE(r.app->growPrompting());
  TEST_ASSERT_FALSE(r.app->growingUp());
  TEST_ASSERT_TRUE(r.app->growSign() == GrowSign::None);
  TEST_ASSERT_FALSE(teen(r));
}

void test_a_ready_pet_shows_the_prompt_and_a_tap_on_it_starts_the_moment() {
  harness::Rig r;
  r.life.pet().devReadyToGrow();
  r.tick(2);
  TEST_ASSERT_TRUE(r.app->growPrompting());
  TEST_ASSERT_FALSE(r.app->growingUp());
  r.tapAt(kOnPetX, kOnPetY);
  TEST_ASSERT_TRUE(r.app->growingUp());
  TEST_ASSERT_FALSE(r.app->growPrompting());
}

void test_the_moment_makes_it_a_teen_at_the_flash_under_its_banner() {
  harness::Rig r;
  r.life.pet().devReadyToGrow();
  r.tick(2);
  r.tapAt(kOnPetX, kOnPetY);
  r.tick(framesFor(GrowUp::kFlashS - 0.3f));
  TEST_ASSERT_FALSE(teen(r));  // still the puppy while it glows
  bool banner = false;
  for (int i = framesFor(GrowUp::kEndS - GrowUp::kFlashS + 1.0f); i > 0; --i) {
    r.tick();
    banner = banner || r.display.drew("I feel weird!");
  }
  TEST_ASSERT_TRUE(teen(r));
  TEST_ASSERT_TRUE(banner);
  TEST_ASSERT_FALSE(r.app->growingUp());
  TEST_ASSERT_FALSE(r.app->growPrompting());
}

void test_left_untapped_it_starts_by_itself() {
  harness::Rig r;
  r.life.pet().devReadyToGrow();
  for (int i = 0; i < framesFor(tuning::kGrowAutoStartS - 1.0f); ++i) {  // held, but the pet not tapped
    handled(r, i);
    r.tick();
  }
  TEST_ASSERT_FALSE(r.app->growingUp());
  r.tick(framesFor(2.0f));
  TEST_ASSERT_TRUE(r.app->growingUp());
}

// Found on a device: the husky grew up overnight with nobody there. Something lit the screen (a
// restart, a knock on the desk) and the "!" started the moment by itself half a minute later. Now
// the "!" counts down only while someone has touched the device lately; it waits for them.
void test_with_nobody_handling_it_the_moment_waits() {
  harness::Rig r;
  r.life.pet().devReadyToGrow();
  r.tick(framesFor(tuning::kGrowAutoStartS + 5.0f));  // lit, but nobody has touched it
  TEST_ASSERT_TRUE(r.app->growPrompting());
  TEST_ASSERT_FALSE(r.app->growingUp());
  r.motion.next.gx = 0.4f;  // picked up
  r.tick();
  r.motion.next.gx = 0.0f;
  r.tick(framesFor(tuning::kGrowAutoStartS + 1.0f));
  TEST_ASSERT_TRUE(r.app->growingUp());
}

// Found on a device: it grew up in the middle of a bath. With the "!" up, scrubbing the pet in
// the tub is a tap on the pet, which started the moment; only the moment's own start waited for
// a free pet. Now a tap starts it only when the pet is free too.
void test_a_tap_mid_bath_doesnt_start_growing_up() {
  harness::Rig r;
  r.life.pet().devReadyToGrow();
  r.tick(2);
  TEST_ASSERT_TRUE(r.app->growPrompting());
  r.chooseSlot(4);  // Bath: into the tub
  r.tick(30);
  r.tapAt(kOnPetX, kOnPetY);  // scrubbing
  r.tick(2);
  TEST_ASSERT_FALSE(r.app->growingUp());
  r.tick(framesFor(tuning::kGrowAutoStartS + 2.0f));  // nor by itself, while it's in the tub
  TEST_ASSERT_FALSE(r.app->growingUp());
  TEST_ASSERT_FALSE(teen(r));
}

void test_the_signs_come_now_and_then_each_in_turn() {
  harness::Rig r;
  r.life.pet().devGrowthSigns();
  bool seen[4] = {};
  r.tick(framesFor(tuning::kGrowFirstSignS - 1.0f));
  TEST_ASSERT_TRUE(r.app->growSign() == GrowSign::None);  // not straight away
  for (int i = framesFor(3.0f * tuning::kGrowSignEveryS + 2.0f); i > 0; --i) {
    handled(r, i);
    r.tick();
    seen[static_cast<int>(r.app->growSign())] = true;
  }
  TEST_ASSERT_TRUE(seen[static_cast<int>(GrowSign::Pace)]);
  TEST_ASSERT_TRUE(seen[static_cast<int>(GrowSign::Rumble)]);
  TEST_ASSERT_TRUE(seen[static_cast<int>(GrowSign::Stretch)]);
  TEST_ASSERT_FALSE(r.app->growPrompting());  // signs only: not ready yet
  TEST_ASSERT_FALSE(teen(r));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_pet_not_due_shows_nothing);
  RUN_TEST(test_a_ready_pet_shows_the_prompt_and_a_tap_on_it_starts_the_moment);
  RUN_TEST(test_the_moment_makes_it_a_teen_at_the_flash_under_its_banner);
  RUN_TEST(test_left_untapped_it_starts_by_itself);
  RUN_TEST(test_with_nobody_handling_it_the_moment_waits);
  RUN_TEST(test_a_tap_mid_bath_doesnt_start_growing_up);
  RUN_TEST(test_the_signs_come_now_and_then_each_in_turn);
  return UNITY_END();
}
