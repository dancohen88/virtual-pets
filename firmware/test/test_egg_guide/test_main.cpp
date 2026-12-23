// The egg's guide for new players (EggGuide.h; docs/design.md, "The first switch-on"; #41): the
// welcome card on each wake during the egg's first 2 h of screen-on time, the hand that shows
// how, and the egg's hints when something needs doing; nothing gives away when it will hatch.
#include <unity.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "../support/AppHarness.h"
#include "petcore/EggGuide.h"
#include "petcore/EggView.h"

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

  Guide() {
    s.screenOnMs = tuning::kWelcomeScreenOnMs;  // past the welcome: no card
    s.warmth = 80.0f;                             // and warm: nothing to ask for
  }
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

void test_nothing_announces_the_crack_or_hatch_day() {
  // The players' surprise (#41): no banner or words give away when it will hatch.
  Guide g;
  for (EggPhase p : {EggPhase::Cracked, EggPhase::HatchDay}) {
    g.phase = p;
    g.handled = true;
    g.guide.woke(g.s, p);
    for (int i = framesFor(30.0f); i > 0; --i) {
      g.guide.update(kDt, g.s, g.phase, g.handled, EggSpot{});
      TEST_ASSERT_NULL(g.guide.saying());
    }
    g.guide.render();
    for (const std::string& t : g.display.text) {
      TEST_ASSERT_TRUE(t.find("atch") == std::string::npos);  // "Hatch day!", "Hatching tomorrow!"
    }
  }
}

void test_on_hatch_day_it_asks_to_be_held_only_when_left_alone() {
  Guide g;
  g.phase = EggPhase::HatchDay;
  g.handled = true;
  g.run(tuning::kEggHintDelayS + 1.0f);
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

// ---- how much of the screen each frame redraws (the Core2 draws only the dirty regions)

// The egg, its room and the guide as App::renderEgg marks them, without the once-a-second clock.
struct Scene : Guide {
  harness::QuietSound sound;
  SoundBank sfx{nullptr, sound};
  EggView egg{display, sfx, images, home};
  Rect tiles[40];
  int n = 0;

  int frame() {  // one frame; returns the pixels it redraws
    egg.update(s, kDt);
    guide.update(kDt, s, phase, handled, {egg.eggX(), egg.eggCentreY(), egg.eggTopY()});
    DirtyRects d;
    if (guide.takeRedraw()) d.addFull();
    egg.addDirty(&s, d);
    guide.addDirty(d);
    n = d.tiles(320, 240, 320 * 64, tiles, 40);
    egg.render(s);
    int px = 0;
    for (int i = 0; i < n; ++i) px += tiles[i].area();
    return px;
  }
  void settle() { for (int i = framesFor(10.0f); i > 0; --i) frame(); }
};

void test_the_card_hides_the_egg_moving_beneath_it_from_the_redraw() {
  Scene g;
  g.s.screenOnMs = 0;
  g.guide.woke(g.s, g.phase);
  g.settle();
  int most = 0;
  for (int i = framesFor(3.0f); i > 0; --i) most = std::max(most, g.frame());
  TEST_ASSERT_TRUE(g.guide.cardOpen());
  TEST_ASSERT_LESS_THAN(320 * 240 / 8, most);  // at most the blinking line and the card's edges
  g.guide.dismiss();
  TEST_ASSERT_EQUAL_INT(320 * 240, g.frame());  // and all of it once the card goes
}

void test_a_steady_thermometer_isnt_redrawn() {
  Scene g;
  g.s.warmth = 85.0f;
  g.settle();
  for (int i = framesFor(3.0f); i > 0; --i) {
    g.frame();
    for (int t = 0; t < g.n; ++t) TEST_ASSERT_LESS_THAN(286, g.tiles[t].right());
  }
  g.s.warmth = 40.0f;  // cooling: the mercury moves, so it is
  bool redrawn = false;
  for (int i = 0; i < 15; ++i) {
    g.frame();
    for (int t = 0; t < g.n; ++t) redrawn = redrawn || g.tiles[t].right() > 300;
  }
  TEST_ASSERT_TRUE(redrawn);
  g.settle();
  g.egg.updateHatch(kDt);  // the hatch has no thermometer: its place is cleared
  DirtyRects d;
  g.egg.addDirty(nullptr, d);
  g.n = d.tiles(320, 240, 320 * 64, g.tiles, 40);
  bool cleared = false;
  for (int t = 0; t < g.n; ++t) cleared = cleared || g.tiles[t].right() > 300;
  TEST_ASSERT_TRUE(cleared);
}

void test_a_resting_egg_redraws_little_more_than_itself() {
  Scene g;
  g.s.warmth = 85.0f;
  g.settle();
  int left = 320, right = 0;
  g.frame();
  for (int t = 0; t < g.n; ++t) {
    left = std::min(left, g.tiles[t].x);
    right = std::max(right, g.tiles[t].right());
  }
  // The placeholder egg's box is 168 px wide and its shadow narrower still, so the shadow's box
  // must not widen it.
  TEST_ASSERT_LESS_OR_EQUAL(170, right - left);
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
  RUN_TEST(test_nothing_announces_the_crack_or_hatch_day);
  RUN_TEST(test_on_hatch_day_it_asks_to_be_held_only_when_left_alone);
  RUN_TEST(test_the_card_waits_for_its_tap_and_covers_the_hints);
  RUN_TEST(test_the_card_hides_the_egg_moving_beneath_it_from_the_redraw);
  RUN_TEST(test_a_steady_thermometer_isnt_redrawn);
  RUN_TEST(test_a_resting_egg_redraws_little_more_than_itself);
  return UNITY_END();
}
