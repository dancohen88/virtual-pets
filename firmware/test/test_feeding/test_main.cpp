// Meals and treats (Stage 5, slice 1): a meal fills hunger gulp by gulp as the pet eats it;
// treats come from a daily stash, topped up each morning, and are what make the pet plump.
#include <unity.h>

#include "petcore/Meal.h"
#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;

void setUp() {}
void tearDown() {}

namespace {
// Saturday 10:00, holiday schedule: the pet is "around" and the weekend wake time is 08:30.
const int64_t kSaturdayTen = timeutil::localMsFromCivil(2026, 11, 28, 10, 0);

Simulation aroundSim() {
  Schedule s;
  s.holiday = true;
  return Simulation(s, kSaturdayTen);
}

Simulation hungrySim() {
  Simulation sim = aroundSim();
  sim.advanceBy(5 * kMsPerHour);  // hunger 100 -> 50
  return sim;
}

// Run a meal to the end in fixed frames, feeding the pet what it eats; returns seconds taken.
float runMeal(Meal& meal, Simulation& sim, float dt) {
  float t = 0.0f;
  for (int i = 0; i < 100000 && meal.phase() != Meal::Phase::Done; ++i) {
    if (meal.phase() == Meal::Phase::Waiting) meal.tapBowl();
    sim.eat(meal.update(dt));
    t += dt;
  }
  return t;
}

// Step a meal until it reaches a phase (or gives up).
void runUntil(Meal& meal, Simulation& sim, Meal::Phase phase, float dt = 1.0f / 30.0f) {
  for (int i = 0; i < 100000 && meal.phase() != phase; ++i) sim.eat(meal.update(dt));
}
}  // namespace

// ------------------------------------------------------------------ meals

void test_hunger_does_not_change_until_the_pet_eats() {
  Simulation sim = hungrySim();
  const float before = sim.state().needs[Need::Hunger];
  Meal meal(tuning::kHuskyEating);
  runUntil(meal, sim, Meal::Phase::Waiting);
  for (int i = 0; i < 300; ++i) sim.eat(meal.update(1.0f / 30.0f));  // 10 s with no tap
  TEST_ASSERT_TRUE(meal.phase() == Meal::Phase::Waiting);             // the bowl waits
  meal.tapBowl();
  sim.eat(meal.update(1.0f / 30.0f));  // the tap pours; nothing eaten yet
  TEST_ASSERT_EQUAL_FLOAT(before, sim.state().needs[Need::Hunger]);
}

void test_a_meal_is_the_same_food_for_both_pets() {
  Simulation a = hungrySim(), b = hungrySim();
  const float before = a.state().needs[Need::Hunger];
  Meal sausage(tuning::kSausageDogEating), husky(tuning::kHuskyEating);
  runMeal(sausage, a, 1.0f / 30.0f);
  runMeal(husky, b, 1.0f / 30.0f);
  TEST_ASSERT_EQUAL_FLOAT(before + tuning::kMealAmount, a.state().needs[Need::Hunger]);
  TEST_ASSERT_EQUAL_FLOAT(before + tuning::kMealAmount, b.state().needs[Need::Hunger]);
}

void test_the_sausage_dog_inhales_it_and_the_husky_takes_its_time() {
  Simulation a = hungrySim(), b = hungrySim();
  Meal sausage(tuning::kSausageDogEating), husky(tuning::kHuskyEating);
  const float sausageSeconds = runMeal(sausage, a, 1.0f / 30.0f);
  const float huskySeconds = runMeal(husky, b, 1.0f / 30.0f);
  TEST_ASSERT_TRUE(sausageSeconds < huskySeconds);
  TEST_ASSERT_EQUAL_INT(tuning::kSausageDogEating.gulps, sausage.gulpsTaken());
  TEST_ASSERT_EQUAL_INT(tuning::kHuskyEating.gulps, husky.gulpsTaken());
}

void test_hunger_fills_gulp_by_gulp() {
  Simulation sim = hungrySim();
  const float before = sim.state().needs[Need::Hunger];
  Meal meal(tuning::kHuskyEating);
  runUntil(meal, sim, Meal::Phase::Waiting);
  meal.tapBowl();
  runUntil(meal, sim, Meal::Phase::Eating);
  int seen = 0;
  float last = sim.state().needs[Need::Hunger];
  while (meal.phase() == Meal::Phase::Eating) {
    sim.eat(meal.update(1.0f / 30.0f));
    if (meal.justGulped()) {
      ++seen;
      TEST_ASSERT_TRUE(sim.state().needs[Need::Hunger] > last);  // each gulp adds a little
      last = sim.state().needs[Need::Hunger];
    } else {
      TEST_ASSERT_EQUAL_FLOAT(last, sim.state().needs[Need::Hunger]);  // nothing between gulps
    }
  }
  TEST_ASSERT_EQUAL_INT(tuning::kHuskyEating.gulps, seen);
  TEST_ASSERT_TRUE(last > before);
}

void test_frame_rate_does_not_change_the_meal() {
  Simulation a = hungrySim(), b = hungrySim();
  Meal fast(tuning::kHuskyEating), slow(tuning::kHuskyEating);
  runMeal(fast, a, 1.0f / 60.0f);
  runMeal(slow, b, 1.0f / 10.0f);
  TEST_ASSERT_EQUAL_FLOAT(a.state().needs[Need::Hunger], b.state().needs[Need::Hunger]);
  TEST_ASSERT_EQUAL_INT(fast.gulpsTaken(), slow.gulpsTaken());
}

void test_walking_away_mid_meal_keeps_what_was_eaten() {
  Simulation sim = hungrySim();
  const float before = sim.state().needs[Need::Hunger];
  Meal meal(tuning::kHuskyEating);
  runUntil(meal, sim, Meal::Phase::Waiting);
  meal.tapBowl();
  while (meal.gulpsTaken() < 2) sim.eat(meal.update(1.0f / 30.0f));
  const float eaten = sim.state().needs[Need::Hunger] - before;
  meal.leave();
  runUntil(meal, sim, Meal::Phase::Done);
  TEST_ASSERT_TRUE(eaten > 0.0f && eaten < tuning::kMealAmount);
  TEST_ASSERT_EQUAL_FLOAT(before + eaten, sim.state().needs[Need::Hunger]);
}

void test_leaving_before_the_tap_feeds_nothing() {
  Simulation sim = hungrySim();
  const float before = sim.state().needs[Need::Hunger];
  Meal meal(tuning::kSausageDogEating);
  runUntil(meal, sim, Meal::Phase::Waiting);
  meal.leave();
  runUntil(meal, sim, Meal::Phase::Done);
  TEST_ASSERT_EQUAL_FLOAT(before, sim.state().needs[Need::Hunger]);
  TEST_ASSERT_EQUAL_INT(0, meal.gulpsTaken());
}

void test_a_full_pet_eats_anyway_and_gets_plump() {
  Simulation sim = aroundSim();  // already full
  Meal meal(tuning::kSausageDogEating);
  runMeal(meal, sim, 1.0f / 30.0f);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, sim.state().needs[Need::Hunger]);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, tuning::kMealAmount * tuning::kPlumpnessPerOverflowPoint,
                           sim.state().plumpness);
}

// ------------------------------------------------------------------ treats

void test_a_new_pet_has_a_full_stash() {
  Simulation sim = aroundSim();
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay, sim.state().treats);
}

void test_a_treat_gives_happiness_and_plumpness() {
  Simulation sim = aroundSim();
  sim.advanceBy(3 * kMsPerHour);  // affection has drained a little
  const float affection = sim.state().needs[Need::Affection];
  const float plump = sim.state().plumpness;
  TEST_ASSERT_TRUE(sim.giveTreat());
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay - 1, sim.state().treats);
  TEST_ASSERT_EQUAL_FLOAT(affection + tuning::kTreatAffection, sim.state().needs[Need::Affection]);
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, plump + tuning::kTreatPlumpness, sim.state().plumpness);
}

void test_treats_make_the_pet_plumper_than_a_meal_does() {
  // The design: meals fill hunger; treats are what make it plump.
  TEST_ASSERT_TRUE(tuning::kTreatPlumpness >
                   tuning::kMealAmount * tuning::kPlumpnessPerOverflowPoint);
}

void test_an_empty_stash_gives_nothing() {
  Simulation sim = aroundSim();
  for (int i = 0; i < tuning::kTreatsPerDay; ++i) TEST_ASSERT_TRUE(sim.giveTreat());
  const PetState before = sim.state();
  TEST_ASSERT_FALSE(sim.giveTreat());
  TEST_ASSERT_EQUAL_INT(0, sim.state().treats);
  TEST_ASSERT_EQUAL_FLOAT(before.needs[Need::Affection], sim.state().needs[Need::Affection]);
  TEST_ASSERT_EQUAL_FLOAT(before.plumpness, sim.state().plumpness);
}

void test_the_stash_is_topped_up_not_added_to_each_morning() {
  Simulation sim = aroundSim();  // Saturday 10:00; next wake Sunday 08:30
  sim.giveTreat();
  sim.advanceBy(22 * kMsPerHour + 29 * timeutil::kMsPerMinute);  // Sunday 08:29
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay - 1, sim.state().treats);
  sim.advanceBy(2 * timeutil::kMsPerMinute);  // 08:31
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay, sim.state().treats);
  sim.advanceBy(3 * 24 * kMsPerHour);  // days unvisited never stack up
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay, sim.state().treats);
}

void test_the_stash_tops_up_once_a_morning() {
  Simulation sim = aroundSim();
  sim.advanceBy(23 * kMsPerHour);  // Sunday 09:00, topped up at 08:30
  for (int i = 0; i < tuning::kTreatsPerDay; ++i) sim.giveTreat();
  sim.advanceBy(12 * kMsPerHour);  // Sunday 21:00: no second top-up today
  TEST_ASSERT_EQUAL_INT(0, sim.state().treats);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hunger_does_not_change_until_the_pet_eats);
  RUN_TEST(test_a_meal_is_the_same_food_for_both_pets);
  RUN_TEST(test_the_sausage_dog_inhales_it_and_the_husky_takes_its_time);
  RUN_TEST(test_hunger_fills_gulp_by_gulp);
  RUN_TEST(test_frame_rate_does_not_change_the_meal);
  RUN_TEST(test_walking_away_mid_meal_keeps_what_was_eaten);
  RUN_TEST(test_leaving_before_the_tap_feeds_nothing);
  RUN_TEST(test_a_full_pet_eats_anyway_and_gets_plump);
  RUN_TEST(test_a_new_pet_has_a_full_stash);
  RUN_TEST(test_a_treat_gives_happiness_and_plumpness);
  RUN_TEST(test_treats_make_the_pet_plumper_than_a_meal_does);
  RUN_TEST(test_an_empty_stash_gives_nothing);
  RUN_TEST(test_the_stash_is_topped_up_not_added_to_each_morning);
  RUN_TEST(test_the_stash_tops_up_once_a_morning);
  return UNITY_END();
}
