// Alerts (AlertPolicy.h): the pet calls when it needs you, only while you're around, as often as
// the parent's alert level allows; a sleeping device wakes on a timer to check.
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/AlertPolicy.h"

using namespace petcore;
using namespace harness;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayNoon = localMsFromCivil(2026, 11, 23, 12, 0);

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}
PetState hungry() {
  PetState p;
  p.needs[Need::Hunger] = 30.0f;  // under the hint level, over critical
  return p;
}
int minuteOfDay(int64_t ms) { return static_cast<int>((ms % timeutil::kMsPerDay) / kMsPerMinute); }
}  // namespace

void test_a_content_pet_does_not_call() {
  TEST_ASSERT_FALSE(alertDue(PetState{}, holiday(), AlertLevel::Persistent, kMondayNoon));
}

void test_a_hungry_pet_calls_while_you_are_around() {
  TEST_ASSERT_TRUE(alertDue(hungry(), holiday(), AlertLevel::Normal, kMondayNoon));
}

void test_it_never_calls_at_night_at_school_or_asleep() {
  const int64_t night = localMsFromCivil(2026, 11, 23, 23, 0);
  TEST_ASSERT_FALSE(alertDue(hungry(), holiday(), AlertLevel::Persistent, night));
  const int64_t schoolTime = localMsFromCivil(2026, 11, 23, 10, 0);
  TEST_ASSERT_FALSE(alertDue(hungry(), Schedule{}, AlertLevel::Persistent, schoolTime));  // a school day
  PetState inBed = hungry();
  inBed.sleeping = true;
  TEST_ASSERT_FALSE(alertDue(inBed, holiday(), AlertLevel::Persistent, kMondayNoon));
}

void test_off_means_never() {
  TEST_ASSERT_FALSE(alertDue(hungry(), holiday(), AlertLevel::Off, kMondayNoon));
  TEST_ASSERT_EQUAL_INT64(-1, nextAlertCheckMs(hungry(), holiday(), AlertLevel::Off, kMondayNoon));
}

void test_rare_waits_for_a_critical_need_or_sickness() {
  TEST_ASSERT_FALSE(alertDue(hungry(), holiday(), AlertLevel::Rare, kMondayNoon));
  PetState starving = hungry();
  starving.needs[Need::Hunger] = 10.0f;
  TEST_ASSERT_TRUE(alertDue(starving, holiday(), AlertLevel::Rare, kMondayNoon));
  PetState sick;
  sick.sick = true;
  TEST_ASSERT_TRUE(alertDue(sick, holiday(), AlertLevel::Rare, kMondayNoon));
}

void test_it_waits_the_level_s_gap_between_calls() {
  PetState p = hungry();
  p.lastAlertMs = kMondayNoon;
  const int64_t gap = alertGapMs(AlertLevel::Normal);
  TEST_ASSERT_FALSE(alertDue(p, holiday(), AlertLevel::Normal, kMondayNoon + gap - 1));
  TEST_ASSERT_TRUE(alertDue(p, holiday(), AlertLevel::Normal, kMondayNoon + gap));
  TEST_ASSERT_TRUE(alertGapMs(AlertLevel::Persistent) < gap && gap < alertGapMs(AlertLevel::Rare));
}

void test_the_wake_timer_skips_the_night() {
  const int64_t lateEvening = localMsFromCivil(2026, 11, 23, 20, 50);  // bed at 21:00, up at 07:00
  const int64_t at = nextAlertCheckMs(hungry(), holiday(), AlertLevel::Normal, lateEvening);
  TEST_ASSERT_EQUAL_INT(7 * 60, minuteOfDay(at));
  TEST_ASSERT_TRUE(at > lateEvening);
}

void test_the_wake_timer_waits_out_the_gap_after_a_call() {
  PetState p = hungry();
  p.lastAlertMs = kMondayNoon;
  const int64_t at = nextAlertCheckMs(p, holiday(), AlertLevel::Normal, kMondayNoon);
  TEST_ASSERT_EQUAL_INT64(kMondayNoon + alertGapMs(AlertLevel::Normal), at);
}

// Through the whole App: a hungry pet left alone calls once the screen is dark, once per gap.
void test_the_app_calls_once_the_screen_is_dark() {
  Rig rig(true);
  rig.life.advanceBy(kMsPerHour);  // 7 h without food: hungry, still evening (bed at 22:00)
  rig.tick(tuning::kScreenOffAfterFrames - 30);
  TEST_ASSERT_EQUAL_INT(0, rig.power.buzzes);  // lit: you're already here
  rig.tick(60);
  TEST_ASSERT_EQUAL_INT(1, rig.power.buzzes);
  rig.tick(30 * 30);
  TEST_ASSERT_EQUAL_INT(1, rig.power.buzzes);  // not again within the gap
}

void test_deep_sleep_sets_the_alert_timer() {
  Rig rig;
  rig.power.percent = 80;
  rig.tick(tuning::kScreenOffAfterFrames + tuning::kDeepSleepAfterDarkFrames + 30);
  TEST_ASSERT_TRUE(rig.power.deepSleeps >= 1);
  TEST_ASSERT_TRUE(rig.power.lastWakeAfterMs > 0);
  TEST_ASSERT_TRUE(rig.power.lastWakeAfterMs <= tuning::kAlertCheckMin * kMsPerMinute);
}

// The device's timer counts real time, so at speed (a SPEED build) the wait is that much shorter.
void test_the_alert_timer_is_real_time_whatever_the_clock_speed() {
  Rig rig;
  rig.clock->setSpeed(60.0);
  rig.power.percent = 80;
  rig.tick(tuning::kScreenOffAfterFrames + tuning::kDeepSleepAfterDarkFrames + 30);
  TEST_ASSERT_TRUE(rig.power.deepSleeps >= 1);
  TEST_ASSERT_TRUE(rig.power.lastWakeAfterMs > 0);
  TEST_ASSERT_TRUE(rig.power.lastWakeAfterMs <= tuning::kAlertCheckMin * kMsPerMinute / 60);
}

void test_a_timer_wake_stays_dark_and_sleeps_again_soon() {
  Rig rig(false, true);
  rig.power.percent = 80;
  TEST_ASSERT_EQUAL_INT(0, rig.display.brightness);
  rig.tick(tuning::kTimerWakeAwakeFrames + 30);
  TEST_ASSERT_TRUE(rig.power.deepSleeps >= 1);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_content_pet_does_not_call);
  RUN_TEST(test_a_hungry_pet_calls_while_you_are_around);
  RUN_TEST(test_it_never_calls_at_night_at_school_or_asleep);
  RUN_TEST(test_off_means_never);
  RUN_TEST(test_rare_waits_for_a_critical_need_or_sickness);
  RUN_TEST(test_it_waits_the_level_s_gap_between_calls);
  RUN_TEST(test_the_wake_timer_skips_the_night);
  RUN_TEST(test_the_wake_timer_waits_out_the_gap_after_a_call);
  RUN_TEST(test_the_app_calls_once_the_screen_is_dark);
  RUN_TEST(test_deep_sleep_sets_the_alert_timer);
  RUN_TEST(test_the_alert_timer_is_real_time_whatever_the_clock_speed);
  RUN_TEST(test_a_timer_wake_stays_dark_and_sleeps_again_soon);
  return UNITY_END();
}
