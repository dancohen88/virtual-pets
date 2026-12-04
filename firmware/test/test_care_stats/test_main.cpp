// Care stats (CareStats.h): how the pet has been raised, counted from the hatch, as facts that
// growth and the adult stage will be worked out from later.
#include <unity.h>

#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;

void setUp() {}
void tearDown() {}

namespace {
// Monday 2026-11-23, 10:00 on a holiday (no school): around all day, bed at 21:00, up at 07:00.
const int64_t kMondayTen = timeutil::localMsFromCivil(2026, 11, 23, 10, 0);

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}
}  // namespace

void test_a_new_pet_starts_with_nothing_counted() {
  Simulation sim(holiday(), kMondayTen);
  const CareStats& s = sim.state().stats;
  TEST_ASSERT_EQUAL_UINT32(0, s.totalMinutes());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.foodEaten);
  TEST_ASSERT_EQUAL_UINT32(0, s.nightsSlept);
}

void test_every_simulated_minute_is_counted_once_by_what_it_was_doing() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(2 * kMsPerHour + 30 * 1000);  // the half minute carries over, not counted yet
  const CareStats& s = sim.state().stats;
  TEST_ASSERT_EQUAL_UINT32(120, s.totalMinutes());
  TEST_ASSERT_EQUAL_UINT32(120, s.minutes[static_cast<int>(Mode::Around)]);
  sim.setFaceDown(true);
  sim.advanceBy(10 * kMsPerMinute);
  TEST_ASSERT_EQUAL_UINT32(10, sim.state().stats.minutes[static_cast<int>(Mode::Napping)]);
}

void test_need_levels_add_up_so_an_average_can_be_taken() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(kMsPerMinute);
  // Full needs, one minute in: each level rounds to 100 (energy and the rest barely moved).
  for (int i = 0; i < kNeedCount; ++i) TEST_ASSERT_EQUAL_UINT32(100, sim.state().stats.needLevelSum[i]);
  TEST_ASSERT_EQUAL_UINT32(100, sim.state().stats.healthSum);
}

void test_a_well_kept_pet_counts_balanced_and_a_neglected_one_counts_critical() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(kMsPerHour);
  TEST_ASSERT_EQUAL_UINT32(60, sim.state().stats.balancedMinutes);
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.criticalMinutes[static_cast<int>(Need::Hunger)]);

  sim.advanceBy(10 * kMsPerHour);  // into the night, never fed: hunger runs low
  const CareStats& s = sim.state().stats;
  TEST_ASSERT_TRUE(s.balancedMinutes < 11 * 60);
  TEST_ASSERT_TRUE(s.criticalMinutes[static_cast<int>(Need::Hunger)] > 0);
}

void test_what_the_owner_gives_is_totalled_including_food_past_full() {
  Simulation sim(holiday(), kMondayTen);
  sim.eat(tuning::kMealAmount);  // already full: it all goes to plumpness, but it was still eaten
  sim.stroke(3.0f);
  sim.wash(4.0f);
  TEST_ASSERT_TRUE(sim.giveTreat());
  const CareStats& s = sim.state().stats;
  TEST_ASSERT_EQUAL_FLOAT(tuning::kMealAmount + tuning::kTreatHunger, s.foodEaten);
  TEST_ASSERT_EQUAL_FLOAT(3.0f + tuning::kTreatAffection, s.affectionGiven);
  TEST_ASSERT_EQUAL_FLOAT(4.0f, s.hygieneScrubbed);
  TEST_ASSERT_EQUAL_UINT32(1, s.treatsGiven);
}

void test_an_empty_stash_gives_no_treat_and_counts_none() {
  Simulation sim(holiday(), kMondayTen);
  for (int i = 0; i < tuning::kTreatsPerDay; ++i) sim.giveTreat();
  TEST_ASSERT_FALSE(sim.giveTreat());
  TEST_ASSERT_EQUAL_UINT32(tuning::kTreatsPerDay, sim.state().stats.treatsGiven);
}

void test_a_spoiled_pet_counts_plump_minutes_and_none_balanced() {
  Simulation sim(holiday(), kMondayTen);
  for (int i = 0; i < 100; ++i) sim.eat(tuning::kMealAmount);  // far past full: plump
  TEST_ASSERT_TRUE(sim.state().plumpness >= tuning::kSpoiledPlumpness);
  sim.advanceBy(30 * kMsPerMinute);
  TEST_ASSERT_EQUAL_UINT32(30, sim.state().stats.plumpMinutes);
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.balancedMinutes);
}

void test_a_night_in_bed_counts_once_when_the_night_ends() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(11 * kMsPerHour);  // 21:00 bedtime: off to bed by itself
  TEST_ASSERT_TRUE(sim.state().sleeping);
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.nightsSlept);
  sim.advanceBy(11 * kMsPerHour);  // 08:00 next day: the night ended at 07:00
  TEST_ASSERT_EQUAL_UINT32(1, sim.state().stats.nightsSlept);
  TEST_ASSERT_EQUAL_UINT32(1, sim.state().stats.sleepsCompleted);  // rested: dozing, waiting
  TEST_ASSERT_TRUE(sim.state().dozing);
}

void test_a_pet_woken_in_the_night_does_not_count_the_night() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(12 * kMsPerHour);  // 22:00, asleep
  sim.wake();                      // shaken awake: up until put back to bed
  sim.advanceBy(10 * kMsPerHour);  // 08:00, never went back
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.nightsSlept);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_new_pet_starts_with_nothing_counted);
  RUN_TEST(test_every_simulated_minute_is_counted_once_by_what_it_was_doing);
  RUN_TEST(test_need_levels_add_up_so_an_average_can_be_taken);
  RUN_TEST(test_a_well_kept_pet_counts_balanced_and_a_neglected_one_counts_critical);
  RUN_TEST(test_what_the_owner_gives_is_totalled_including_food_past_full);
  RUN_TEST(test_an_empty_stash_gives_no_treat_and_counts_none);
  RUN_TEST(test_a_spoiled_pet_counts_plump_minutes_and_none_balanced);
  RUN_TEST(test_a_night_in_bed_counts_once_when_the_night_ends);
  RUN_TEST(test_a_pet_woken_in_the_night_does_not_count_the_night);
  return UNITY_END();
}
