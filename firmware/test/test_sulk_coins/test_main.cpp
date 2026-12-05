// Sulking (a few affectionate visits bring it round, never one session, never a bribe) and the
// morning coin allowance (more for balanced care, never taken away, deterministic luck).
#include <unity.h>

#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayTen = timeutil::localMsFromCivil(2026, 11, 23, 10, 0);

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}

// Ignored all day until it sulks (about 20:30), still up (bed at 21:00).
Simulation sulkingPet() {
  Simulation sim(holiday(), kMondayTen);
  for (int m = 0; m < 12 * 60 && !sim.state().sulking; m += 10) sim.advanceBy(10 * kMsPerMinute);
  TEST_ASSERT_TRUE(sim.state().sulking);
  TEST_ASSERT_FALSE(sim.state().sleeping);
  return sim;
}

void visit(Simulation& sim) {
  sim.stroke(tuning::kSulkVisitAffection);
  sim.advanceBy((tuning::kSulkVisitGapMin + 1) * kMsPerMinute);
}

void tend(Simulation& sim) {
  const Needs& n = sim.state().needs;
  sim.eat(tuning::kLevelMax - n[Need::Hunger]);
  sim.stroke(tuning::kLevelMax - n[Need::Affection]);
  sim.wash(tuning::kLevelMax - n[Need::Hygiene]);
}
}  // namespace

void test_running_out_of_affection_makes_it_sulk() {
  Simulation sim = sulkingPet();
  TEST_ASSERT_TRUE(sim.state().needs[Need::Affection] < tuning::kSulkAffection);
  TEST_ASSERT_EQUAL_INT(tuning::kSulkVisits, sim.state().sulkVisitsLeft);
}

void test_one_long_session_counts_as_one_visit() {
  Simulation sim = sulkingPet();
  for (int i = 0; i < 10; ++i) sim.stroke(tuning::kSulkVisitAffection);
  TEST_ASSERT_TRUE(sim.state().sulking);
  TEST_ASSERT_EQUAL_INT(tuning::kSulkVisits - 1, sim.state().sulkVisitsLeft);
}

void test_small_strokes_add_up_within_a_visit() {
  Simulation sim = sulkingPet();
  for (int i = 0; i < 5; ++i) sim.stroke(tuning::kSulkVisitAffection / 5.0f + 0.01f);
  TEST_ASSERT_EQUAL_INT(tuning::kSulkVisits - 1, sim.state().sulkVisitsLeft);
}

void test_a_few_visits_apart_bring_it_round() {
  Simulation sim = sulkingPet();
  for (int i = 0; i < tuning::kSulkVisits - 1; ++i) visit(sim);
  TEST_ASSERT_TRUE(sim.state().sulking);
  visit(sim);
  TEST_ASSERT_FALSE(sim.state().sulking);
}

void test_visits_too_close_together_count_once() {
  Simulation sim = sulkingPet();
  sim.stroke(tuning::kSulkVisitAffection);
  sim.advanceBy(10 * kMsPerMinute);
  sim.stroke(tuning::kSulkVisitAffection);
  TEST_ASSERT_EQUAL_INT(tuning::kSulkVisits - 1, sim.state().sulkVisitsLeft);
}

void test_treats_do_not_end_a_sulk() {
  Simulation sim = sulkingPet();
  for (int i = 0; i < tuning::kTreatsPerDay; ++i) sim.giveTreat();
  TEST_ASSERT_TRUE(sim.state().sulking);
  TEST_ASSERT_EQUAL_INT(tuning::kSulkVisits, sim.state().sulkVisitsLeft);
}

void test_no_coins_until_the_first_morning() {
  Simulation sim(holiday(), kMondayTen);
  sim.advanceBy(12 * kMsPerHour);  // 22:00
  TEST_ASSERT_EQUAL_INT(0, sim.state().coins);
  sim.advanceBy(10 * kMsPerHour);  // 08:00: the allowance came at 07:00
  TEST_ASSERT_TRUE(sim.state().coins >= tuning::kAllowanceBase);
  TEST_ASSERT_TRUE(sim.state().coins <=
                   tuning::kAllowanceBase + tuning::kAllowanceCareBonus + tuning::kAllowanceLuck);
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(sim.state().coins), sim.state().stats.coinsEarned);
}

void test_a_well_kept_day_pays_more_than_a_neglected_one() {
  Simulation kept(holiday(), kMondayTen);
  Simulation left(holiday(), kMondayTen);  // same start: the same luck
  for (int h = 0; h < 22; ++h) {
    kept.advanceBy(kMsPerHour);
    left.advanceBy(kMsPerHour);
    tend(kept);
  }
  TEST_ASSERT_TRUE(kept.state().coins > left.state().coins);
}

void test_every_morning_pays_even_unvisited_and_nothing_is_taken() {
  Simulation sim(holiday(), kMondayTen);
  int last = 0;
  for (int d = 0; d < 3; ++d) {
    sim.advanceBy(24 * kMsPerHour);
    TEST_ASSERT_TRUE(sim.state().coins >= last + tuning::kAllowanceBase);
    last = sim.state().coins;
  }
}

void test_two_pets_hatched_at_different_times_have_their_own_luck() {
  Simulation a(holiday(), kMondayTen);
  Simulation b(holiday(), kMondayTen + 1);
  TEST_ASSERT_NOT_EQUAL(a.state().luck, b.state().luck);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_running_out_of_affection_makes_it_sulk);
  RUN_TEST(test_one_long_session_counts_as_one_visit);
  RUN_TEST(test_small_strokes_add_up_within_a_visit);
  RUN_TEST(test_a_few_visits_apart_bring_it_round);
  RUN_TEST(test_visits_too_close_together_count_once);
  RUN_TEST(test_treats_do_not_end_a_sulk);
  RUN_TEST(test_no_coins_until_the_first_morning);
  RUN_TEST(test_a_well_kept_day_pays_more_than_a_neglected_one);
  RUN_TEST(test_every_morning_pays_even_unvisited_and_nothing_is_taken);
  RUN_TEST(test_two_pets_hatched_at_different_times_have_their_own_luck);
  return UNITY_END();
}
