// The egg's guide for new players (EggGuide.h; docs/design.md, "The first switch-on"; #41): the
// welcome card on each wake during the egg's first 2 h of screen-on time, the hand that shows
// how, the egg's hints when something needs doing, and the banners at the crack and hatch day.
#include <unity.h>

#include <cstring>
#include <string>

#include "../support/AppHarness.h"
#include "petcore/EggGuide.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;
int framesFor(float seconds) { return static_cast<int>(seconds / kDt + 0.5f); }

// The guide on its own, over a fake screen.
struct Guide {
  harness::FakeDisplay display;
  ImageCache images{nullptr};
  HomeView home{display, images};
  EggGuide guide{display, home};
  EggState s;
  EggPhase phase = EggPhase::Incubating;
  bool handled = false;

  Guide() { s.screenOnMs = tuning::kWelcomeScreenOnMs; }  // past the welcome: no card
  void run(float seconds) {
    for (int i = framesFor(seconds); i > 0; --i) guide.update(kDt, s, phase, handled, EggSpot{});
  }
  bool says(const char* words) const { return guide.saying() && std::strcmp(guide.saying(), words) == 0; }
};

bool drewStarting(const harness::FakeDisplay& d, const char* prefix) {
  for (const std::string& t : d.text) {
    if (t.rfind(prefix, 0) == 0) return true;
  }
  return false;
}

// Untouched for a minute: the screen goes dark. A tap wakes it (that tap is swallowed).
void goDark(harness::Rig& r) { r.tick(tuning::kScreenOffAfterFrames + 10); }
void wake(harness::Rig& r) {
  r.tapAt(5, 120);
  r.tick(2);
}
}  // namespace

// ---- the welcome card, through the whole app

void test_a_new_egg_greets_the_first_switch_on_with_the_card_not_the_status_line() {
  harness::Rig r(false, false, true);
  TEST_ASSERT_TRUE(r.app->guide().cardOpen());
  TEST_ASSERT_TRUE(r.display.drew("Something's inside!"));
  TEST_ASSERT_TRUE(r.display.drew("Stroke me warm"));
  TEST_ASSERT_TRUE(r.display.drew("Keep me level"));
  TEST_ASSERT_FALSE(drewStarting(r.display, "egg  warm time"));  // the developer line is gone
}

void test_a_tap_puts_the_card_away_and_the_egg_shows_how() {
  harness::Rig r(false, false, true);
  r.tapAt(160, 200);
  TEST_ASSERT_FALSE(r.app->guide().cardOpen());
  bool warm = false, level = false, hand = false;
  for (int i = framesFor(8.5f); i > 0; --i) {
    r.tick();
    warm = warm || r.display.drew("Keep me warm!");
    level = level || r.display.drew("Don't tip me over!");
    hand = hand || r.app->guide().handShown();
  }
  TEST_ASSERT_TRUE(warm);
  TEST_ASSERT_TRUE(level);
  TEST_ASSERT_TRUE(hand);
  TEST_ASSERT_NULL(r.app->guide().saying());  // then it's quiet: the egg is warm and level
  TEST_ASSERT_FALSE(r.display.drew("Something's inside!"));
}

void test_the_card_comes_back_on_each_wake_within_the_first_two_hours() {
  harness::Rig r(false, false, true);
  r.tapAt(160, 200);
  goDark(r);
  wake(r);
  TEST_ASSERT_TRUE(r.app->guide().cardOpen());
  TEST_ASSERT_TRUE(r.display.drew("Something's inside!"));
}

void test_after_two_hours_of_screen_on_time_a_wake_shows_no_card() {
  harness::Rig r(false, false, true);
  r.tapAt(160, 200);
  r.life.eggScreenTime(tuning::kWelcomeScreenOnMs);
  goDark(r);
  wake(r);
  TEST_ASSERT_FALSE(r.app->guide().cardOpen());
  TEST_ASSERT_FALSE(r.display.drew("Something's inside!"));
}

void test_time_boxed_up_doesnt_use_up_the_welcome() {
  // Readied days before launch: the screen was dark all that time, so launch morning still
  // gets the card.
  harness::Rig r(false, false, true);
  const int64_t before = r.life.egg().state().screenOnMs;
  goDark(r);
  r.base.now += 3 * timeutil::kMsPerDay;
  r.tick(5);
  wake(r);
  TEST_ASSERT_TRUE(r.life.egg().state().screenOnMs - before < 2 * 60 * 1000);  // only the minute it was lit
  TEST_ASSERT_TRUE(r.app->guide().cardOpen());
}

void test_screen_on_time_counts_in_real_time_whatever_the_clock_speed() {
  harness::Rig r(false, false, true);
  const int64_t before = r.life.egg().state().screenOnMs;
  r.tick(300);  // 10 s of frames
  const int64_t ms = r.life.egg().state().screenOnMs - before;
  TEST_ASSERT_INT_WITHIN(50, 10000, ms);
}

// ---- hints, banners: the guide on its own

void test_a_cold_egg_asks_after_a_few_seconds_shows_three_and_asks_again_every_twenty() {
  Guide g;
  g.s.warmth = tuning::kEggWarmThreshold - 10.0f;
  g.run(tuning::kEggHintDelayS - 0.2f);
  TEST_ASSERT_NULL(g.guide.saying());
  g.run(0.4f);
  TEST_ASSERT_TRUE(g.says("Brrr! Stroke me"));
  g.run(1.0f);
  TEST_ASSERT_TRUE(g.guide.handShown());  // the hand shows how
  g.run(tuning::kEggHintShowS);
  TEST_ASSERT_NULL(g.guide.saying());
  g.run(tuning::kEggHintEveryS - tuning::kEggHintShowS - 1.0f);
  TEST_ASSERT_TRUE(g.says("Brrr! Stroke me"));
}

void test_toppled_is_asked_about_before_cold() {
  Guide g;
  g.s.warmth = tuning::kEggWarmThreshold - 10.0f;
  g.s.toppled = true;
  g.run(tuning::kEggHintDelayS + 0.5f);
  TEST_ASSERT_TRUE(g.says("Oops! Tap me up"));
}

void test_a_warm_level_egg_says_nothing() {
  Guide g;
  for (int i = 0; i < 4; ++i) {
    g.run(10.0f);
    TEST_ASSERT_NULL(g.guide.saying());
    TEST_ASSERT_FALSE(g.guide.handShown());
  }
}

void test_righting_it_stops_the_hint() {
  Guide g;
  g.s.toppled = true;
  g.run(tuning::kEggHintDelayS + 0.5f);
  TEST_ASSERT_NOT_NULL(g.guide.saying());
  g.s.toppled = false;
  g.run(kDt);
  TEST_ASSERT_NULL(g.guide.saying());
}

void test_cracking_while_watched_slides_down_its_banner_and_hints_wait_for_it() {
  Guide g;
  g.run(1.0f);
  g.phase = EggPhase::Cracked;
  g.s.warmth = tuning::kEggWarmThreshold - 10.0f;
  g.run(1.0f);
  TEST_ASSERT_EQUAL_STRING("Hatching tomorrow!", g.guide.banner());
  g.run(tuning::kEggHintDelayS);
  TEST_ASSERT_NULL(g.guide.saying());  // the banner has the moment
  g.run(tuning::kGuideBannerS);
  TEST_ASSERT_NULL(g.guide.banner());
}

void test_waking_a_cracked_egg_shows_the_banner_again() {
  Guide g;
  g.phase = EggPhase::Cracked;
  g.run(tuning::kGuideBannerS + 1.0f);
  TEST_ASSERT_NULL(g.guide.banner());
  g.guide.woke(g.s, g.phase);
  g.run(0.5f);
  TEST_ASSERT_EQUAL_STRING("Hatching tomorrow!", g.guide.banner());
}

void test_on_hatch_day_it_asks_to_be_held_only_when_left_alone() {
  Guide g;
  g.phase = EggPhase::HatchDay;
  g.guide.woke(g.s, g.phase);
  g.run(0.5f);
  TEST_ASSERT_EQUAL_STRING("Hatch day!", g.guide.banner());
  g.handled = true;
  g.run(tuning::kGuideBannerS + tuning::kEggHintDelayS + 1.0f);
  TEST_ASSERT_NULL(g.guide.saying());
  g.handled = false;
  g.run(tuning::kEggHintDelayS + 0.5f);
  TEST_ASSERT_TRUE(g.says("Stay with me!"));
}

void test_the_card_waits_for_its_tap_and_covers_the_hints() {
  Guide g;
  g.s.screenOnMs = 0;
  g.s.warmth = tuning::kEggWarmThreshold - 10.0f;
  g.guide.woke(g.s, g.phase);
  g.run(30.0f);
  TEST_ASSERT_TRUE(g.guide.cardOpen());
  TEST_ASSERT_NULL(g.guide.saying());
  g.guide.dismiss();
  g.run(1.0f);
  TEST_ASSERT_TRUE(g.says("Keep me warm!"));  // the demonstration first, then the cold hint
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_new_egg_greets_the_first_switch_on_with_the_card_not_the_status_line);
  RUN_TEST(test_a_tap_puts_the_card_away_and_the_egg_shows_how);
  RUN_TEST(test_the_card_comes_back_on_each_wake_within_the_first_two_hours);
  RUN_TEST(test_after_two_hours_of_screen_on_time_a_wake_shows_no_card);
  RUN_TEST(test_time_boxed_up_doesnt_use_up_the_welcome);
  RUN_TEST(test_screen_on_time_counts_in_real_time_whatever_the_clock_speed);
  RUN_TEST(test_a_cold_egg_asks_after_a_few_seconds_shows_three_and_asks_again_every_twenty);
  RUN_TEST(test_toppled_is_asked_about_before_cold);
  RUN_TEST(test_a_warm_level_egg_says_nothing);
  RUN_TEST(test_righting_it_stops_the_hint);
  RUN_TEST(test_cracking_while_watched_slides_down_its_banner_and_hints_wait_for_it);
  RUN_TEST(test_waking_a_cracked_egg_shows_the_banner_again);
  RUN_TEST(test_on_hatch_day_it_asks_to_be_held_only_when_left_alone);
  RUN_TEST(test_the_card_waits_for_its_tap_and_covers_the_hints);
  return UNITY_END();
}
