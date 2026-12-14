// Growing up (Growth.h; docs/design.md, "Growth after hatching"): when the baby is ready to become
// a teen, the signs the day before, and that it waits for the owner to see it happen.
#include <unity.h>

#include "petcore/Growth.h"
#include "petcore/Life.h"
#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayEight = localMsFromCivil(2026, 11, 23, 8, 0);  // a holiday: bed 21:00, up 07:00
constexpr uint32_t kHour = 60;                                      // minutes

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}

CareStats agedHours(uint32_t hours) {
  CareStats s;
  s.minutes[0] = hours * kHour;  // every simulated minute is counted somewhere: the pet's age
  return s;
}

void tend(Simulation& sim) {
  const Needs& n = sim.state().needs;
  sim.eat(tuning::kLevelMax - n[Need::Hunger]);
  sim.stroke(tuning::kLevelMax - n[Need::Affection]);
  sim.wash(tuning::kLevelMax - n[Need::Hygiene]);
}
// A caring owner, hour by hour: tended while awake, a nap when it flags, woken when rested.
void careForAnHour(Simulation& sim) {
  sim.advanceBy(kMsPerHour);
  if (sim.state().dozing) sim.wake();
  if (!sim.state().sleeping) tend(sim);
  if (!sim.state().sleeping && sim.state().needs[Need::Energy] < tuning::kBalancedLevel + 15.0f) sim.putToBed();
}
// Only the bare minimum: a meal when it's starving, woken in the morning.
void neglectForAnHour(Simulation& sim) {
  sim.advanceBy(kMsPerHour);
  if (sim.state().dozing) sim.wake();
  if (sim.state().needs[Need::Hunger] < 10.0f) sim.eat(tuning::kMealAmount);
}
// Hours until it's ready to grow, and the hour the signs started, under a way of caring for it.
struct Timeline {
  int signsAt = -1;
  int readyAt = -1;
};
template <typename Care>
Timeline growUp(Care care) {
  Simulation sim(holiday(), kMondayEight);
  Timeline t;
  for (int h = 1; h <= 24 * 7 && t.readyAt < 0; ++h) {
    care(sim);
    if (t.signsAt < 0 && sim.state().growthSigns) t.signsAt = h;
    if (sim.state().readyToGrow) t.readyAt = h;
  }
  return t;
}
}  // namespace

// ---------------------------------------------------------------- the rules, from the care facts

void test_points_come_from_meals_baths_nights_play_balance_and_affection() {
  CareStats s;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, growth::points(s));
  s.mealFood = 2 * tuning::kMealAmount;
  s.hygieneScrubbed = tuning::kLevelMax;
  s.nightsSlept = 1;
  s.fetches = 4;
  s.balancedMinutes = 10 * kHour;
  s.affectionGiven = tuning::kLevelMax;
  const float expected = 2 * tuning::kGrowthPerMeal + tuning::kGrowthPerBath + tuning::kGrowthPerNight +
                         4 * tuning::kGrowthPerFetch + 10 * tuning::kGrowthPerBalancedHour +
                         tuning::kGrowthPerAffection;
  TEST_ASSERT_EQUAL_FLOAT(expected, growth::points(s));
}

void test_never_before_the_youngest_age_however_good_the_care() {
  CareStats s = agedHours(tuning::kTeenEarliestHours - 1);
  s.nightsSlept = 1000;  // points to spare
  TEST_ASSERT_FALSE(growth::ready(s));
  s.minutes[0] += kHour;
  TEST_ASSERT_TRUE(growth::ready(s));
}

void test_always_by_the_oldest_age_whatever_the_care() {
  CareStats s = agedHours(tuning::kTeenLatestHours - 1);  // no points at all
  TEST_ASSERT_FALSE(growth::ready(s));
  s.minutes[1] += kHour;  // a minute in any mode counts towards its age
  TEST_ASSERT_TRUE(growth::ready(s));
}

void test_in_between_it_grows_once_it_has_the_points() {
  CareStats s = agedHours(tuning::kTeenEarliestHours + 6);
  s.nightsSlept = 1;
  TEST_ASSERT_FALSE(growth::ready(s));
  s.balancedMinutes = static_cast<uint32_t>(tuning::kTeenPoints / tuning::kGrowthPerBalancedHour) * kHour;
  TEST_ASSERT_TRUE(growth::ready(s));
}

// ---------------------------------------------------------------- living it

void test_good_care_grows_it_sooner_than_neglect_and_both_in_the_window() {
  const Timeline cared = growUp(careForAnHour);
  const Timeline neglected = growUp(neglectForAnHour);
  TEST_ASSERT_TRUE(cared.readyAt >= static_cast<int>(tuning::kTeenEarliestHours));
  TEST_ASSERT_TRUE(cared.readyAt >= 72);  // a puppy for at least 3 days, however good the care (decided 2026-12-14)
  TEST_ASSERT_TRUE(cared.readyAt < 84);  // a well-looked-after puppy: about 3 days, a puppy at least that long
  TEST_ASSERT_EQUAL_INT(static_cast<int>(tuning::kTeenLatestHours), neglected.readyAt);  // late, never never
  TEST_ASSERT_TRUE(cared.readyAt < neglected.readyAt);
}

void test_the_signs_come_about_a_day_before() {
  for (const Timeline& t : {growUp(careForAnHour), growUp(neglectForAnHour)}) {
    TEST_ASSERT_TRUE(t.signsAt > 0);
    const int lead = t.readyAt - t.signsAt;
    TEST_ASSERT_TRUE(lead >= 18);
    TEST_ASSERT_TRUE(lead <= static_cast<int>(tuning::kGrowthSignsHours));
  }
}

void test_the_signs_come_with_an_appetite() {
  Simulation sim(holiday(), kMondayEight);
  while (!sim.state().growthSigns) sim.advanceBy(kMsPerHour);
  while (sim.mode() != Mode::Around || sim.state().sleeping) {  // a minute awake around the house
    if (sim.state().dozing) sim.wake();
    sim.advanceBy(kMsPerHour);
  }
  sim.eat(tuning::kLevelMax);
  const float full = sim.state().needs[Need::Hunger];
  sim.advanceBy(kMsPerMinute);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, tuning::kHungerDrainPerHour * tuning::kGrowthAppetite / 60.0f,
                           full - sim.state().needs[Need::Hunger]);
}

void test_ready_it_waits_for_the_owner_then_becomes_a_teen() {
  Simulation sim(holiday(), kMondayEight);
  TEST_ASSERT_FALSE(sim.grow());  // not yet: nothing happens
  TEST_ASSERT_EQUAL(Growth::Baby, sim.state().growth);
  sim.advanceBy(static_cast<int64_t>(tuning::kTeenLatestHours + 30) * kMsPerHour);  // ready, nobody watching
  TEST_ASSERT_TRUE(sim.state().readyToGrow);
  TEST_ASSERT_EQUAL(Growth::Baby, sim.state().growth);  // still a baby until it's seen
  TEST_ASSERT_TRUE(sim.grow());
  TEST_ASSERT_EQUAL(Growth::Teen, sim.state().growth);
  TEST_ASSERT_EQUAL_UINT32(sim.state().stats.totalMinutes(), sim.state().teenAtMinute);
  TEST_ASSERT_FALSE(sim.state().readyToGrow);
  TEST_ASSERT_FALSE(sim.state().growthSigns);
  TEST_ASSERT_FALSE(sim.grow());  // once
}

void test_a_teen_stays_a_teen_until_there_are_adults() {
  Simulation sim(holiday(), kMondayEight);
  sim.advanceBy(static_cast<int64_t>(tuning::kTeenLatestHours) * kMsPerHour);
  TEST_ASSERT_TRUE(sim.grow());
  sim.advanceBy(60LL * 24 * kMsPerHour);  // two months on
  TEST_ASSERT_EQUAL(Growth::Teen, sim.state().growth);
  TEST_ASSERT_FALSE(sim.state().readyToGrow);
  TEST_ASSERT_FALSE(sim.state().growthSigns);
  // And no growing-pains appetite: an hour around the house drains the usual hunger.
  while (sim.mode() != Mode::Around || sim.state().sleeping) {
    if (sim.state().dozing) sim.wake();
    sim.advanceBy(kMsPerHour);
  }
  sim.eat(tuning::kLevelMax);
  const float full = sim.state().needs[Need::Hunger];
  sim.advanceBy(kMsPerMinute);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, tuning::kHungerDrainPerHour / 60.0f, full - sim.state().needs[Need::Hunger]);
}

// ---------------------------------------------------------------- catch-up and saving

void test_catch_up_grows_it_at_the_same_minute_however_time_is_split() {
  Simulation whole(holiday(), kMondayEight), pieces(holiday(), kMondayEight);
  const int64_t span = static_cast<int64_t>(tuning::kTeenLatestHours + 5) * kMsPerHour;
  whole.advanceBy(span);
  for (int64_t done = 0; done < span;) {
    const int64_t bit = done % 7 == 0 ? 37 * kMsPerMinute + 1234 : 3 * kMsPerHour + 1;
    const int64_t n = bit < span - done ? bit : span - done;
    pieces.advanceBy(n);
    done += n;
  }
  TEST_ASSERT_TRUE(whole.state().readyToGrow);
  TEST_ASSERT_EQUAL(whole.state().readyToGrow, pieces.state().readyToGrow);
  TEST_ASSERT_EQUAL(whole.state().growthSigns, pieces.state().growthSigns);
  TEST_ASSERT_EQUAL_FLOAT(whole.state().needs[Need::Hunger], pieces.state().needs[Need::Hunger]);
}

void test_a_teen_is_saved_and_loaded_as_a_teen() {
  Simulation sim(holiday(), kMondayEight);
  sim.advanceBy(static_cast<int64_t>(tuning::kTeenLatestHours) * kMsPerHour);
  sim.grow();
  SaveWriter w;
  sim.save(w);
  Simulation loaded(holiday(), kMondayEight);
  SaveReader r(w.data(), w.size());
  loaded.load(r);
  TEST_ASSERT_EQUAL(Growth::Teen, loaded.state().growth);
  TEST_ASSERT_EQUAL_UINT32(sim.state().teenAtMinute, loaded.state().teenAtMinute);
}

void test_a_save_from_before_growth_loads_as_a_baby_and_catches_up_on_growing() {
  Simulation old(holiday(), kMondayEight);
  old.advanceBy(static_cast<int64_t>(tuning::kTeenLatestHours + 2) * kMsPerHour);
  SaveWriter w;
  old.save(w);
  const size_t beforeGrowth = w.size() - (4 + 1 + 1 + 4);  // the growth fields: stage, ready, signs, teenAt
  Simulation loaded(holiday(), kMondayEight);
  SaveReader r(w.data(), beforeGrowth);
  loaded.load(r);
  SaveWriter stats;  // the care stats come back from their own section, as Life::load does
  old.state().stats.save(stats);
  SaveReader rs(stats.data(), stats.size());
  loaded.loadStats(rs);
  TEST_ASSERT_EQUAL(Growth::Baby, loaded.state().growth);
  TEST_ASSERT_FALSE(loaded.state().readyToGrow);  // not known yet...
  loaded.advanceBy(kMsPerMinute);
  TEST_ASSERT_TRUE(loaded.state().readyToGrow);  // ...worked out again from its care facts at the next step
}

void test_a_development_start_as_a_teen_grows_up_as_it_hatches() {
  Life life(holiday(), kMondayEight);
  life.devHatchNow(Life::DevStart::Teen);
  life.advanceBy(tuning::kHatchingMs + kMsPerMinute);
  TEST_ASSERT_EQUAL(LifeStage::Baby, life.stage());  // hatched...
  TEST_ASSERT_EQUAL(Growth::Teen, life.pet().state().growth);  // ...and a teen at once
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_points_come_from_meals_baths_nights_play_balance_and_affection);
  RUN_TEST(test_never_before_the_youngest_age_however_good_the_care);
  RUN_TEST(test_always_by_the_oldest_age_whatever_the_care);
  RUN_TEST(test_in_between_it_grows_once_it_has_the_points);
  RUN_TEST(test_good_care_grows_it_sooner_than_neglect_and_both_in_the_window);
  RUN_TEST(test_the_signs_come_about_a_day_before);
  RUN_TEST(test_the_signs_come_with_an_appetite);
  RUN_TEST(test_ready_it_waits_for_the_owner_then_becomes_a_teen);
  RUN_TEST(test_a_teen_stays_a_teen_until_there_are_adults);
  RUN_TEST(test_catch_up_grows_it_at_the_same_minute_however_time_is_split);
  RUN_TEST(test_a_teen_is_saved_and_loaded_as_a_teen);
  RUN_TEST(test_a_save_from_before_growth_loads_as_a_baby_and_catches_up_on_growing);
  RUN_TEST(test_a_development_start_as_a_teen_grows_up_as_it_hatches);
  return UNITY_END();
}
