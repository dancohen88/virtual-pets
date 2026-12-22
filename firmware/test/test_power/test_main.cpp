// Battery life (PowerPolicy.h): deep sleep once dark a while on battery, a clean switch-off when
// nearly flat, never while something must finish.
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/PowerPolicy.h"

using namespace petcore;
using namespace harness;

void setUp() {}
void tearDown() {}

namespace {
PowerReading onBattery(int darkFrames, int percent = 80) {
  PowerReading r;
  r.darkFrames = darkFrames;
  r.batteryPercent = percent;
  return r;
}
}  // namespace

void test_lit_or_briefly_dark_it_stays_awake() {
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(onBattery(0)));
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(onBattery(tuning::kDeepSleepAfterDarkFrames - 1)));
}

void test_dark_long_enough_on_battery_it_deep_sleeps() {
  TEST_ASSERT_EQUAL(PowerAction::DeepSleep, decidePower(onBattery(tuning::kDeepSleepAfterDarkFrames)));
}

void test_on_usb_it_never_sleeps() {
  PowerReading r = onBattery(tuning::kDeepSleepAfterDarkFrames * 10);
  r.externalPower = true;
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(r));
  r.batteryPercent = 1;  // flat but plugged in: charging, so no switch-off either
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(r));
}

void test_busy_waits_for_the_hatch_or_menu() {
  PowerReading r = onBattery(tuning::kDeepSleepAfterDarkFrames);
  r.busy = true;
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(r));
}

void test_nearly_flat_it_switches_off_even_while_lit() {
  TEST_ASSERT_EQUAL(PowerAction::PowerOff, decidePower(onBattery(0, tuning::kBatteryOffPercent)));
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(onBattery(0, tuning::kBatteryOffPercent + 1)));
}

void test_an_unknown_battery_is_never_treated_as_flat() {
  TEST_ASSERT_EQUAL(PowerAction::Stay, decidePower(onBattery(0, -1)));
  TEST_ASSERT_FALSE(batteryLow(onBattery(0, -1)));
}

void test_low_is_shown_from_the_threshold_but_not_on_usb() {
  TEST_ASSERT_TRUE(batteryLow(onBattery(0, tuning::kBatteryLowPercent)));
  TEST_ASSERT_FALSE(batteryLow(onBattery(0, tuning::kBatteryLowPercent + 1)));
  PowerReading r = onBattery(0, 5);
  r.externalPower = true;
  TEST_ASSERT_FALSE(batteryLow(r));
}

// Through the whole App: left alone on battery, it goes dark and then deep sleeps, once.
void test_the_app_deep_sleeps_after_the_screen_has_been_dark_a_while() {
  Rig rig;
  rig.power.percent = 80;
  rig.tick(tuning::kScreenOffAfterFrames + tuning::kDeepSleepAfterDarkFrames - 30);
  TEST_ASSERT_EQUAL_INT(0, rig.power.deepSleeps);
  rig.tick(60);
  TEST_ASSERT_TRUE(rig.power.deepSleeps >= 1);
  TEST_ASSERT_EQUAL_INT(0, rig.power.powerOffs);
}

// An egg never calls, so it sleeps with no timer (0). M5Unified reads 0 as "don't sleep": handed
// over as it was, a boxed egg stayed awake until its battery ran down (found in the dry run, #43).
void test_with_no_timer_the_device_is_told_so_never_zero() {
  constexpr uint64_t kNoTimer = ~0ULL;
  Rig rig(false, false, true);
  rig.power.percent = 80;
  rig.tick(tuning::kScreenOffAfterFrames + tuning::kDeepSleepAfterDarkFrames + 30);
  TEST_ASSERT_TRUE(rig.power.deepSleeps >= 1);
  TEST_ASSERT_EQUAL_INT64(0, rig.power.lastWakeAfterMs);
  TEST_ASSERT_TRUE(sleepTimerUs(rig.power.lastWakeAfterMs, kNoTimer) == kNoTimer);
  TEST_ASSERT_TRUE(sleepTimerUs(1500, kNoTimer) == 1500000ULL);
}

void test_the_app_stays_awake_on_usb() {
  Rig rig;
  rig.power.percent = 80;
  rig.power.usb = true;
  rig.tick(tuning::kScreenOffAfterFrames + tuning::kDeepSleepAfterDarkFrames + 60);
  TEST_ASSERT_EQUAL_INT(0, rig.power.deepSleeps);
}

void test_the_app_switches_off_when_nearly_flat() {
  Rig rig;
  rig.power.percent = tuning::kBatteryOffPercent;
  rig.tick(tuning::kBatteryPollFrames + 1);
  TEST_ASSERT_TRUE(rig.power.powerOffs >= 1);
}

void test_app_shows_the_low_battery_cue_until_the_charger_goes_in() {
  harness::Rig rig;
  rig.power.percent = 80;
  rig.tick(tuning::kBatteryPollFrames + 1);
  TEST_ASSERT_FALSE(rig.app->batteryCueShown());
  rig.power.percent = tuning::kBatteryLowPercent - 5;
  rig.tick(tuning::kBatteryPollFrames + 1);
  TEST_ASSERT_TRUE(rig.app->batteryCueShown());
  rig.power.usb = true;
  rig.tick(tuning::kBatteryPollFrames + 1);
  TEST_ASSERT_FALSE(rig.app->batteryCueShown());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_lit_or_briefly_dark_it_stays_awake);
  RUN_TEST(test_dark_long_enough_on_battery_it_deep_sleeps);
  RUN_TEST(test_on_usb_it_never_sleeps);
  RUN_TEST(test_busy_waits_for_the_hatch_or_menu);
  RUN_TEST(test_nearly_flat_it_switches_off_even_while_lit);
  RUN_TEST(test_an_unknown_battery_is_never_treated_as_flat);
  RUN_TEST(test_low_is_shown_from_the_threshold_but_not_on_usb);
  RUN_TEST(test_the_app_deep_sleeps_after_the_screen_has_been_dark_a_while);
  RUN_TEST(test_with_no_timer_the_device_is_told_so_never_zero);
  RUN_TEST(test_the_app_stays_awake_on_usb);
  RUN_TEST(test_the_app_switches_off_when_nearly_flat);
  RUN_TEST(test_app_shows_the_low_battery_cue_until_the_charger_goes_in);
  return UNITY_END();
}
