// The treat flick: pick the biscuit up, flick it, and it's caught, bonks the pet's head, or lands
// on the floor for the pet to eat. Every outcome ends with the treat eaten (caught or landed).
#include <unity.h>

#include <cmath>

#include "petcore/TreatToss.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;
constexpr float kRestX = 160.0f, kRestY = 215.0f;

// The pet's mouth right above the biscuit; the top of its head higher and further back, as on
// both pets (they face right, the jaws ahead of the head).
TossTarget mouthAbove() { return TossTarget{160.0f, 140.0f, 118.0f, 105.0f, 222.0f}; }
// The pet looking away: its head right above the biscuit, its mouth off to the right.
TossTarget headAbove() { return TossTarget{215.0f, 150.0f, 160.0f, 110.0f, 222.0f}; }

// Pick the biscuit up and drag it at (vx, vy) px/s for a few frames, then let go.
// Returns how many frames reported the throw.
int flick(TreatToss& toss, float vx, float vy, int frames = 4) {
  int throws = 0;
  float x = kRestX, y = kRestY;
  throws += toss.touch(true, x, y, kDt);
  for (int i = 0; i < frames; ++i) {
    x += vx * kDt;
    y += vy * kDt;
    throws += toss.touch(true, x, y, kDt);
  }
  throws += toss.touch(false, x, y, kDt);
  return throws;
}

void fly(TreatToss& toss, float dt = kDt) {
  for (int i = 0; i < 100000 && !toss.done(); ++i) toss.update(dt);
}

// Remember whether a toss ever bonked on its way down.
bool flyWatchingForBonk(TreatToss& toss) {
  bool bonked = false;
  for (int i = 0; i < 100000 && !toss.done(); ++i) {
    toss.update(kDt);
    bonked = bonked || toss.phase() == TreatToss::Phase::Bonked;
  }
  return bonked;
}
}  // namespace

void test_a_flick_at_the_mouth_is_caught() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  TEST_ASSERT_EQUAL_INT(1, flick(toss, 0.0f, -500.0f));
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Caught);
}

void test_a_weak_flick_falls_short_and_lands() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  TEST_ASSERT_EQUAL_INT(1, flick(toss, 0.0f, -200.0f, 2));
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Landed);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 222.0f, toss.y());  // resting on the floor
}

void test_a_wide_flick_lands_on_the_floor() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  flick(toss, 400.0f, -450.0f);
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Landed);
  TEST_ASSERT_TRUE(toss.landedX() > 190.0f);  // off to the right, where the pet must go
}

void test_a_flick_into_the_head_bonks_then_lands() {
  TreatToss toss(headAbove(), kRestX, kRestY);
  flick(toss, 0.0f, -700.0f);
  TEST_ASSERT_TRUE(flyWatchingForBonk(toss));
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Landed);
}

void test_a_biscuit_never_leaves_the_screen_sideways() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  flick(toss, 3000.0f, -300.0f);  // a wild sideways swipe
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Landed);
  TEST_ASSERT_TRUE(toss.landedX() >= 0.0f && toss.landedX() <= 320.0f);
}

// Issue #37: the catch radius is generous (26 px), so a small pet's snack could be caught well
// short of its mouth and then vanish. It must slide the rest of the way in before it is gone.
void test_a_caught_biscuit_slides_into_the_mouth_before_it_is_gone() {
  const TossTarget t = mouthAbove();
  TreatToss toss(t, kRestX, kRestY);
  flick(toss, 0.0f, -500.0f);
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Caught);
  const float d0 = std::hypot(toss.x() - t.mouthX, toss.y() - t.mouthY);
  TEST_ASSERT_TRUE(d0 > 2.0f);          // the catch fired short of the mouth...
  TEST_ASSERT_FALSE(toss.inMouth());    // ...and it is still drawn there
  float last = d0;
  for (int i = 0; i < 3; ++i) {
    toss.update(kDt);
    const float d = std::hypot(toss.x() - t.mouthX, toss.y() - t.mouthY);
    TEST_ASSERT_TRUE(d <= last);        // closing in, never away
    last = d;
  }
  TEST_ASSERT_TRUE(toss.inMouth());     // only then is it gone
  TEST_ASSERT_FLOAT_WITHIN(0.01f, t.mouthX, toss.x());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, t.mouthY, toss.y());
}

void test_it_is_only_caught_on_the_way_down() {
  // Let go right at the mouth, rising and drifting right: it shoots past the jaws going up and
  // comes down well wide of them, so it lands. (Catching it rising would make a nudge enough.)
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  flick(toss, 150.0f, -600.0f);
  fly(toss);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Landed);
}

void test_a_tap_without_a_flick_puts_the_biscuit_back() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  TEST_ASSERT_EQUAL_INT(0, flick(toss, 0.0f, 0.0f));
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Waiting);
  TEST_ASSERT_EQUAL_FLOAT(kRestX, toss.x());
  TEST_ASSERT_EQUAL_FLOAT(kRestY, toss.y());
}

void test_touching_elsewhere_does_not_pick_it_up() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  TEST_ASSERT_FALSE(toss.touch(true, 40.0f, 60.0f, kDt));
  TEST_ASSERT_FALSE(toss.touch(true, 40.0f, 20.0f, kDt));
  TEST_ASSERT_FALSE(toss.touch(false, 40.0f, 20.0f, kDt));
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Waiting);
}

void test_a_held_biscuit_follows_the_finger() {
  TreatToss toss(mouthAbove(), kRestX, kRestY);
  toss.touch(true, kRestX, kRestY, kDt);
  toss.touch(true, kRestX + 10.0f, kRestY - 20.0f, kDt);
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Held);
  TEST_ASSERT_EQUAL_FLOAT(kRestX + 10.0f, toss.x());
  TEST_ASSERT_EQUAL_FLOAT(kRestY - 20.0f, toss.y());
}

void test_frame_rate_does_not_change_where_it_lands() {
  TreatToss a(mouthAbove(), kRestX, kRestY), b(mouthAbove(), kRestX, kRestY);
  flick(a, 500.0f, -600.0f);
  flick(b, 500.0f, -600.0f);
  fly(a, 1.0f / 30.0f);
  fly(b, 1.0f / 90.0f);
  TEST_ASSERT_TRUE(a.phase() == b.phase());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, a.landedX(), b.landedX());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_flick_at_the_mouth_is_caught);
  RUN_TEST(test_a_weak_flick_falls_short_and_lands);
  RUN_TEST(test_a_wide_flick_lands_on_the_floor);
  RUN_TEST(test_a_flick_into_the_head_bonks_then_lands);
  RUN_TEST(test_a_biscuit_never_leaves_the_screen_sideways);
  RUN_TEST(test_a_caught_biscuit_slides_into_the_mouth_before_it_is_gone);
  RUN_TEST(test_it_is_only_caught_on_the_way_down);
  RUN_TEST(test_a_tap_without_a_flick_puts_the_biscuit_back);
  RUN_TEST(test_touching_elsewhere_does_not_pick_it_up);
  RUN_TEST(test_a_held_biscuit_follows_the_finger);
  RUN_TEST(test_frame_rate_does_not_change_where_it_lands);
  return UNITY_END();
}
