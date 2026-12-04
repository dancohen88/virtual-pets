// The parent menu corrects the clock or changes the routine (Life::setClock / setSchedule):
// a correction is not time passing, and deadlines still ahead follow the corrected clock.
#include <unity.h>

#include "petcore/Life.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;
using timeutil::kMsPerSecond;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayTen = localMsFromCivil(2026, 11, 23, 10, 0);

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}

// A baby on a holiday Monday at 10:00, an hour after hatching (START=baby style).
Life babyAt(int64_t& clock) {
  clock = kMondayTen;
  Life life(holiday(), clock);
  life.devHatchNow();
  clock += kMsPerHour;
  life.advanceTo(clock);
  TEST_ASSERT_EQUAL(LifeStage::Baby, life.stage());
  return life;
}

int minuteOfDay(int64_t localMs) {
  return static_cast<int>((localMs % timeutil::kMsPerDay) / kMsPerMinute);
}
}  // namespace

void test_setting_the_clock_forward_does_not_age_the_pet() {
  int64_t clock = 0;
  Life life = babyAt(clock);
  const PetState before = life.pet().state();
  clock += 5 * kMsPerHour;  // the clock was 5 h slow
  life.setClock(clock);
  life.advanceTo(clock);
  TEST_ASSERT_EQUAL_FLOAT(before.needs[Need::Hunger], life.pet().state().needs[Need::Hunger]);
  TEST_ASSERT_EQUAL_UINT32(before.stats.totalMinutes(), life.pet().state().stats.totalMinutes());
  TEST_ASSERT_EQUAL_INT64(clock, life.localTimeMs());
}

void test_after_a_correction_time_passes_normally_from_the_new_reading() {
  int64_t clock = 0;
  Life life = babyAt(clock);
  const uint32_t minutes = life.pet().state().stats.totalMinutes();
  clock -= 3 * kMsPerHour;  // the clock was 3 h fast: back is fine too
  life.setClock(clock);
  clock += 30 * kMsPerMinute;
  life.advanceTo(clock);
  TEST_ASSERT_EQUAL_UINT32(minutes + 30, life.pet().state().stats.totalMinutes());
  TEST_ASSERT_EQUAL_INT64(clock, life.localTimeMs());
}

void test_bedtime_follows_the_corrected_clock() {
  int64_t clock = 0;
  Life life = babyAt(clock);  // 11:00 by its clock
  clock = localMsFromCivil(2026, 11, 23, 20, 50);  // really ten to nine at night
  life.setClock(clock);
  TEST_ASSERT_FALSE(life.pet().state().sleeping);
  clock += 15 * kMsPerMinute;  // past 21:00
  life.advanceTo(clock);
  TEST_ASSERT_TRUE(life.pet().state().sleeping);
}

void test_a_new_bedtime_applies_tonight() {
  int64_t clock = 0;
  Life life = babyAt(clock);  // 11:00
  Schedule s = holiday();
  s.weekday.bedtimeMin = 19 * 60;
  life.setSchedule(s);
  clock = localMsFromCivil(2026, 11, 23, 19, 5);
  life.advanceTo(clock);
  TEST_ASSERT_TRUE(life.pet().state().sleeping);
}

void test_a_correction_keeps_the_egg_as_it_was() {
  int64_t clock = kMondayTen;
  Life life(holiday(), clock);
  for (int s = 0; s < 60; ++s) {
    life.strokeEgg();
    clock += kMsPerSecond;
    life.advanceTo(clock);
  }
  const EggState before = life.egg().state();
  clock += 4 * kMsPerHour;
  life.setClock(clock);
  life.advanceTo(clock);
  TEST_ASSERT_EQUAL_FLOAT(before.warmth, life.egg().state().warmth);
  TEST_ASSERT_EQUAL_INT64(before.warmMs, life.egg().state().warmMs);
}

void test_a_cracked_egg_opens_hatch_day_at_the_new_wake_time() {
  int64_t clock = kMondayTen;
  Life life(holiday(), clock);
  // Keep it warm until the first crack.
  for (int i = 0; i < 24 * 60 && life.egg().state().cracks == 0; ++i) {
    life.strokeEgg();
    clock += kMsPerMinute;
    life.advanceTo(clock);
  }
  TEST_ASSERT_EQUAL_INT(1, life.egg().state().cracks);
  Schedule s = holiday();
  s.weekday.wakeMin = 6 * 60;  // Tuesday is a weekday profile
  life.setSchedule(s);
  TEST_ASSERT_EQUAL_INT(6 * 60, minuteOfDay(life.egg().state().hatchDayOpensMs));
}

void test_a_corrected_life_saves_and_carries_on_exactly() {
  int64_t clock = 0;
  Life original = babyAt(clock);
  clock += 2 * kMsPerHour + 12345;
  original.setClock(clock);
  SaveWriter w;
  original.save(w);
  SaveRecord rec;
  uint8_t buf[kSaveCapacity];
  const size_t n = sealRecord(w, 1, buf, sizeof buf);
  TEST_ASSERT_TRUE(rec.open(buf, n));
  Life loaded(holiday(), clock);
  TEST_ASSERT_TRUE(loaded.load(rec));
  clock += 20 * kMsPerHour;
  original.advanceTo(clock);
  loaded.advanceTo(clock);
  TEST_ASSERT_TRUE(original.pet().state().stats == loaded.pet().state().stats);
  TEST_ASSERT_EQUAL_FLOAT(original.pet().state().needs[Need::Hunger], loaded.pet().state().needs[Need::Hunger]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_setting_the_clock_forward_does_not_age_the_pet);
  RUN_TEST(test_after_a_correction_time_passes_normally_from_the_new_reading);
  RUN_TEST(test_bedtime_follows_the_corrected_clock);
  RUN_TEST(test_a_new_bedtime_applies_tonight);
  RUN_TEST(test_a_correction_keeps_the_egg_as_it_was);
  RUN_TEST(test_a_cracked_egg_opens_hatch_day_at_the_new_wake_time);
  RUN_TEST(test_a_corrected_life_saves_and_carries_on_exactly);
  return UNITY_END();
}
