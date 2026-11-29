// Day/night by the clock, and each day's random window weather.
#include <unity.h>

#include "petcore/TimeUtil.h"
#include "petcore/Tuning.h"
#include "petcore/Weather.h"

using namespace petcore;
using timeutil::kMsPerDay;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

void test_daylight_runs_eight_to_four() {
  TEST_ASSERT_FALSE(isDaylight(localMsFromCivil(2026, 12, 1, 7, 59)));
  TEST_ASSERT_TRUE(isDaylight(localMsFromCivil(2026, 12, 1, 8, 0)));
  TEST_ASSERT_TRUE(isDaylight(localMsFromCivil(2026, 12, 1, 15, 59)));
  TEST_ASSERT_FALSE(isDaylight(localMsFromCivil(2026, 12, 1, 16, 0)));
  TEST_ASSERT_FALSE(isDaylight(localMsFromCivil(2026, 12, 1, 23, 30)));
}

void test_a_day_keeps_its_weather() {
  for (int d = 1; d <= 28; ++d) {
    const Weather morning = weatherOn(localMsFromCivil(2026, 12, d, 0, 0));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(morning),
                          static_cast<int>(weatherOn(localMsFromCivil(2026, 12, d, 12, 0))));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(morning),
                          static_cast<int>(weatherOn(localMsFromCivil(2026, 12, d, 23, 59))));
  }
}

void test_weather_mix_matches_the_chances() {
  int rain = 0, snow = 0, changes = 0;
  const int days = 2000;
  const int64_t start = localMsFromCivil(2026, 1, 1);
  Weather prev = weatherOn(start);
  for (int d = 0; d < days; ++d) {
    const Weather w = weatherOn(start + d * kMsPerDay);
    rain += w == Weather::Rain;
    snow += w == Weather::Snow;
    changes += w != prev;
    prev = w;
  }
  // Within a few percent of the tuned chances over 2000 days.
  TEST_ASSERT_INT_WITHIN(days * 4 / 100, days * tuning::kRainChancePercent / 100, rain);
  TEST_ASSERT_INT_WITHIN(days * 4 / 100, days * tuning::kSnowChancePercent / 100, snow);
  TEST_ASSERT_GREATER_THAN(days / 3, changes);  // not stuck in long runs
}

void test_seed_varies_the_sequence() {
  const int64_t start = localMsFromCivil(2026, 12, 1);
  int differ = 0;
  for (int d = 0; d < 30; ++d) {
    differ += weatherOn(start + d * kMsPerDay, 0) != weatherOn(start + d * kMsPerDay, 12345);
  }
  TEST_ASSERT_GREATER_THAN(5, differ);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_daylight_runs_eight_to_four);
  RUN_TEST(test_a_day_keeps_its_weather);
  RUN_TEST(test_weather_mix_matches_the_chances);
  RUN_TEST(test_seed_varies_the_sequence);
  return UNITY_END();
}
