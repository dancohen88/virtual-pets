// Sick and medicine (docs/design.md, "Stakes"): long neglect makes the pet sick; medicine and
// then a sleep until rested cure it. Never one tap.
#include <unity.h>

#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayTen = timeutil::localMsFromCivil(2026, 11, 23, 10, 0);

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}

// Everything topped up by the owner, as a caring player would.
void tend(Simulation& sim) {
  const Needs& n = sim.state().needs;
  sim.eat(tuning::kLevelMax - n[Need::Hunger]);
  sim.stroke(tuning::kLevelMax - n[Need::Affection]);
  sim.wash(tuning::kLevelMax - n[Need::Hygiene]);
}

// Left alone hour by hour until it falls sick, then woken (as the owner's tap would) and tended.
Simulation sickPet() {
  Simulation sim(holiday(), kMondayTen);
  for (int h = 0; h < 96 && !sim.state().sick; ++h) sim.advanceBy(kMsPerHour);
  TEST_ASSERT_TRUE(sim.state().sick);
  sim.wake();
  tend(sim);
  return sim;
}

// Hours on to the first moment it has slept until rested (or a cap).
void sleepUntilRested(Simulation& sim) {
  const uint32_t before = sim.state().stats.sleepsCompleted;
  for (int h = 0; h < 48 && sim.state().stats.sleepsCompleted == before; ++h) {
    sim.advanceBy(kMsPerHour);
    tend(sim);
  }
  TEST_ASSERT_TRUE(sim.state().stats.sleepsCompleted > before);
}
// A sick pet in the middle of the day, rested by face-down naps (energy 90+, so not sleepy by the
// ordinary rule), with or without its medicine.
Simulation restedSickPet(bool dosed) {
  Simulation sim = sickPet();
  if (dosed) TEST_ASSERT_TRUE(sim.giveMedicine());
  for (int h = 0; h < 96; ++h) {
    const int hour = static_cast<int>((sim.localTimeMs() % timeutil::kMsPerDay) / kMsPerHour);
    if (sim.state().needs[Need::Energy] >= 90.0f && hour >= 10 && hour <= 14 && !sim.state().sleeping) break;
    if (sim.state().sleeping) sim.wake();
    sim.setFaceDown(true);
    sim.advanceBy(kMsPerHour);
    tend(sim);
  }
  sim.setFaceDown(false);
  TEST_ASSERT_TRUE(sim.state().needs[Need::Energy] >= 90.0f);
  TEST_ASSERT_TRUE(sim.state().sick);
  return sim;
}
}  // namespace

void test_long_neglect_makes_it_sick() {
  Simulation sim = sickPet();
  TEST_ASSERT_TRUE(sim.state().health < tuning::kSickHealth);
  TEST_ASSERT_TRUE(sim.state().stats.sickMinutes > 0 || sim.state().sick);
}

void test_a_well_kept_pet_never_falls_sick() {
  Simulation sim(holiday(), kMondayTen);
  for (int h = 0; h < 72; ++h) {
    sim.advanceBy(kMsPerHour);
    tend(sim);
    if (sim.state().dozing) sim.wake();
  }
  TEST_ASSERT_FALSE(sim.state().sick);
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.sickMinutes);
}

void test_a_healthy_pet_refuses_medicine() {
  Simulation sim(holiday(), kMondayTen);
  TEST_ASSERT_FALSE(sim.giveMedicine());
  TEST_ASSERT_FALSE(sim.state().medicated);
  TEST_ASSERT_EQUAL_UINT32(0, sim.state().stats.medicineGiven);
}

void test_one_dose_is_enough_a_second_is_refused() {
  Simulation sim = sickPet();
  TEST_ASSERT_TRUE(sim.giveMedicine());
  TEST_ASSERT_FALSE(sim.giveMedicine());
  TEST_ASSERT_EQUAL_UINT32(1, sim.state().stats.medicineGiven);
}

void test_medicine_alone_does_not_cure_on_the_spot() {
  Simulation sim = sickPet();
  sim.giveMedicine();
  sim.advanceBy(2 * kMsPerHour);
  TEST_ASSERT_TRUE(sim.state().sick);
}

void test_medicine_then_a_sleep_cures_it() {
  Simulation sim = sickPet();
  sim.giveMedicine();
  sleepUntilRested(sim);
  TEST_ASSERT_FALSE(sim.state().sick);
  TEST_ASSERT_FALSE(sim.state().medicated);
  TEST_ASSERT_TRUE(sim.state().health >= tuning::kCuredHealth);
}

void test_sleep_without_medicine_does_not_cure_it() {
  Simulation sim = sickPet();
  sleepUntilRested(sim);
  TEST_ASSERT_TRUE(sim.state().sick);
}

void test_medicine_speeds_recovery() {
  Simulation plain = sickPet();
  Simulation dosed = sickPet();
  dosed.giveMedicine();
  for (int h = 0; h < 3; ++h) {
    plain.advanceBy(kMsPerHour);
    dosed.advanceBy(kMsPerHour);
    tend(plain);
    tend(dosed);
  }
  TEST_ASSERT_TRUE(dosed.state().health > plain.state().health);
}

void test_sick_and_medicated_are_saved() {
  Simulation sim = sickPet();
  sim.giveMedicine();
  SaveWriter w;
  sim.save(w);
  Simulation loaded(holiday(), kMondayTen);
  SaveReader r(w.data(), w.size());  // save() writes the fields only, no section header
  loaded.load(r);
  TEST_ASSERT_TRUE(loaded.state().sick);
  TEST_ASSERT_TRUE(loaded.state().medicated);
}

void test_a_dosed_sick_pet_goes_to_bed_however_rested() {
  // Found in the device soak: a well-tended sick pet wasn't tired enough for bed in the day, so it
  // couldn't take the sleep that cures it until nightfall. Dosed, it's always ready for bed.
  Simulation sim = restedSickPet(true);
  TEST_ASSERT_TRUE(sim.readyForBed());
}

void test_undosed_a_rested_sick_pet_is_not_sleepy() {
  Simulation sim = restedSickPet(false);
  TEST_ASSERT_FALSE(sim.readyForBed());
}

void test_the_cure_takes_a_real_sleep_however_rested() {
  // Rested already, it would doze (and be cured) within the hour: the cure waits for
  // kCureSleepMinutes in bed, so it's never one tap.
  Simulation sim = restedSickPet(true);
  sim.putToBed();
  sim.advanceBy(tuning::kCureSleepMinutes * timeutil::kMsPerMinute - kMsPerHour / 2);
  TEST_ASSERT_TRUE(sim.state().sick);
  TEST_ASSERT_FALSE(sim.state().dozing);
  sim.advanceBy(kMsPerHour);
  TEST_ASSERT_FALSE(sim.state().sick);
  TEST_ASSERT_TRUE(sim.state().dozing);
}

void test_the_minutes_asleep_are_saved() {
  Simulation sim = restedSickPet(true);
  sim.putToBed();
  sim.advanceBy(kMsPerHour);
  SaveWriter w;
  sim.save(w);
  Simulation loaded(holiday(), kMondayTen);
  SaveReader r(w.data(), w.size());
  loaded.load(r);
  TEST_ASSERT_EQUAL_UINT32(60, loaded.state().sleptMinutes);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_long_neglect_makes_it_sick);
  RUN_TEST(test_a_well_kept_pet_never_falls_sick);
  RUN_TEST(test_a_healthy_pet_refuses_medicine);
  RUN_TEST(test_one_dose_is_enough_a_second_is_refused);
  RUN_TEST(test_medicine_alone_does_not_cure_on_the_spot);
  RUN_TEST(test_medicine_then_a_sleep_cures_it);
  RUN_TEST(test_sleep_without_medicine_does_not_cure_it);
  RUN_TEST(test_medicine_speeds_recovery);
  RUN_TEST(test_sick_and_medicated_are_saved);
  RUN_TEST(test_a_dosed_sick_pet_goes_to_bed_however_rested);
  RUN_TEST(test_undosed_a_rested_sick_pet_is_not_sleepy);
  RUN_TEST(test_the_cure_takes_a_real_sleep_however_rested);
  RUN_TEST(test_the_minutes_asleep_are_saved);
  return UNITY_END();
}
