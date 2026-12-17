// The treat flick: pick the biscuit up, flick it, and it's caught, bonks the pet's head, or lands
// on the floor for the pet to eat. Every outcome ends with the treat eaten (caught or landed).
#include <unity.h>

#include <cstdio>
#include <initializer_list>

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
void test_a_caught_biscuit_flies_into_the_mouth_with_no_jump() {
  // Its arc meets the catch radius 26 px off the jaws (any falling arc does: it reaches the rim
  // first). It's steered in as it falls, so on the frame it's caught it is drawn in the mouth, and no
  // frame jumps on the way.
  const TossTarget t = mouthAbove();
  TreatToss toss(t, kRestX, kRestY);
  flick(toss, 30.0f, -420.0f);
  float px = toss.x(), py = toss.y(), biggest = 0.0f;
  for (int i = 0; i < 1000 && !toss.done(); ++i) {
    toss.update(kDt);
    if (toss.phase() == TreatToss::Phase::Caught) break;
    biggest = std::fmax(biggest, std::hypot(toss.x() - px, toss.y() - py));
    px = toss.x(), py = toss.y();
  }
  TEST_ASSERT_TRUE(toss.phase() == TreatToss::Phase::Caught);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, t.mouthX, toss.x());  // caught in the jaws...
  TEST_ASSERT_FLOAT_WITHIN(0.01f, t.mouthY, toss.y());
  TEST_ASSERT_TRUE(toss.inMouth());                      // ...and gone at once
  const float lastStep = std::hypot(toss.x() - px, toss.y() - py);
  TEST_ASSERT_TRUE(lastStep <= biggest + 3.0f);          // the last move is no bigger than its flight's
}

// From the device: low flicks still looked like a teleport. Planned at the top of the arc, a toss
// that peaks just above the jaws had only two or three frames of fall to close its ~26 px gap.
// Across every flick that's caught, low or high, near or wide, the steer (the drawn spot's offset
// from the true flight, so wall bounces don't count) must bend gently: its frame-to-frame change
// of step at most 4 px (gravity's own is 1.2 px a frame at 30 fps), and it ends in the jaws.
void test_no_caught_flick_jumps_however_low_it_peaks() {
  int caught = 0;
  float worst = 0.0f, worstVx = 0.0f, worstVy = 0.0f;
  for (const TossTarget& t : {mouthAbove(), headAbove()}) {
    for (float vx = -300.0f; vx <= 300.0f; vx += 10.0f) {
      for (float vy = -800.0f; vy <= -150.0f; vy += 10.0f) {
        TreatToss toss(t, kRestX, kRestY);
        if (flick(toss, vx, vy) != 1) continue;
        auto offX = [&] { return toss.x() - toss.arcX(); };
        auto offY = [&] { return toss.y() - toss.arcY(); };
        float x0 = offX(), y0 = offY();
        toss.update(kDt);
        float x1 = offX(), y1 = offY(), kink = 0.0f;
        for (int i = 0; i < 300 && !toss.done(); ++i) {
          toss.update(kDt);
          // Caught, it's put in the jaws on the arc itself (offset 0): compare with the steer's end.
          const bool in = toss.phase() == TreatToss::Phase::Caught;
          const float x2 = in ? toss.x() - toss.caughtArcX() : offX(), y2 = in ? toss.y() - toss.caughtArcY() : offY();
          kink = std::fmax(kink, std::hypot(x2 - 2.0f * x1 + x0, y2 - 2.0f * y1 + y0));
          x0 = x1, y0 = y1, x1 = x2, y1 = y2;
        }
        if (toss.phase() != TreatToss::Phase::Caught) continue;
        ++caught;
        if (kink > worst) worst = kink, worstVx = vx, worstVy = vy;
      }
    }
  }
  char msg[96];
  std::snprintf(msg, sizeof msg, "worst kink %.1f px, flick (%.0f, %.0f), %d caught", worst, worstVx, worstVy, caught);
  TEST_ASSERT_TRUE(caught > 50);
  TEST_ASSERT_TRUE_MESSAGE(worst <= 4.0f, msg);
}

void test_steering_never_changes_which_flicks_are_caught() {
  // The steer only moves where it's drawn: the catch is decided by the arc it was flicked on, so a
  // flick that misses still misses however near the jaws it passes.
  for (float vx = -200.0f; vx <= 200.0f; vx += 10.0f) {
    for (float vy = -700.0f; vy <= -350.0f; vy += 25.0f) {
      TreatToss a(mouthAbove(), kRestX, kRestY), b(mouthAbove(), kRestX, kRestY);
      flick(a, vx, vy);
      flick(b, vx, vy);
      fly(a);                    // 30 fps
      fly(b, 1.0f / 7.0f);       // a slow frame rate: the same outcome
      TEST_ASSERT_TRUE(a.phase() == b.phase());
    }
  }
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
  RUN_TEST(test_a_caught_biscuit_flies_into_the_mouth_with_no_jump);
  RUN_TEST(test_no_caught_flick_jumps_however_low_it_peaks);
  RUN_TEST(test_steering_never_changes_which_flicks_are_caught);
  RUN_TEST(test_it_is_only_caught_on_the_way_down);
  RUN_TEST(test_a_tap_without_a_flick_puts_the_biscuit_back);
  RUN_TEST(test_touching_elsewhere_does_not_pick_it_up);
  RUN_TEST(test_a_held_biscuit_follows_the_finger);
  RUN_TEST(test_frame_rate_does_not_change_where_it_lands);
  return UNITY_END();
}
