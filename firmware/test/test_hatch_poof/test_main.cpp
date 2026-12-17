// The hatch's ending (HatchPoof; docs/design.md, the hatch): a hatch seen live ends in a puff on
// the puppy's first frame, which hides the cut from the egg to the puppy's room. A pet loaded as
// a baby never poofs, and the hatch's sticker waits for the puff to clear.
#include <unity.h>

#include "../support/AppHarness.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
// From a fresh egg, straight to its hatch, ticking through it until the puff (at most a minute).
bool hatchLive(harness::Rig& r) {
  r.life.devHatchNow();
  for (int i = 0; i < 30 * 60; ++i) {
    if (r.app->poofing()) return true;
    TEST_ASSERT_FALSE(r.life.stage() == LifeStage::Baby && r.app->stickerMoment());
    r.base.now += tuning::kHatchingMs / 600;  // the game clock through the hatching
    r.tick();
  }
  return false;
}
}  // namespace

void test_a_hatch_seen_live_ends_in_the_poof_then_it_clears() {
  harness::Rig r(false, false, true);
  TEST_ASSERT_TRUE(hatchLive(r));
  TEST_ASSERT_FALSE(r.app->stickerMoment());  // the hatch's sticker waits for the puff
  r.tick(30);                                  // a second later
  TEST_ASSERT_FALSE(r.app->poofing());
}

void test_a_pet_loaded_as_a_baby_doesnt_poof() {
  harness::Rig r;  // a baby already, as from a save
  r.tick(2);
  TEST_ASSERT_FALSE(r.app->poofing());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_hatch_seen_live_ends_in_the_poof_then_it_clears);
  RUN_TEST(test_a_pet_loaded_as_a_baby_doesnt_poof);
  return UNITY_END();
}
