// The awards book (Awards.h): which stickers are earned when, and the moments queued for them.
#include <unity.h>

#include <cstring>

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

Schedule holiday() {
  Schedule s;
  s.holiday = true;
  return s;
}
bool has(const Simulation& sim, Sticker s) { return sim.state().awards.has(s); }

void tend(Simulation& sim) {
  const Needs& n = sim.state().needs;
  sim.eat(tuning::kLevelMax - n[Need::Hunger]);
  sim.stroke(tuning::kLevelMax - n[Need::Affection]);
  sim.wash(tuning::kLevelMax - n[Need::Hygiene]);
}
// A caring owner, hour by hour: tended while awake, a nap when it flags (energy drains all day,
// so a whole day balanced needs one), woken when rested.
void careFor(Simulation& sim, int hours) {
  for (int h = 0; h < hours; ++h) {
    sim.advanceBy(kMsPerHour);
    if (sim.state().dozing) sim.wake();
    if (!sim.state().sleeping) tend(sim);
    if (!sim.state().sleeping && sim.state().needs[Need::Energy] < tuning::kBalancedLevel + 15.0f) sim.putToBed();
  }
}
}  // namespace

void test_every_sticker_has_a_name_and_a_hint_that_fits_one_line() {
  for (const StickerInfo& s : kStickers) {
    TEST_ASSERT_NOT_NULL(s.name);
    TEST_ASSERT_TRUE(std::strlen(s.hint) <= 26);  // one size-2 line on a 320 px screen
    TEST_ASSERT_TRUE(std::strlen(s.name) <= 26);
  }
  TEST_ASSERT_EQUAL_INT(24, kStickerCount);
  TEST_ASSERT_TRUE(kStickerCount <= 32);  // they're bits of a 32-bit mask
}

void test_hello_world_comes_with_the_hatch_and_waits_for_its_moment() {
  Simulation sim(holiday(), kMondayEight);
  sim.advanceBy(kMsPerMinute);
  TEST_ASSERT_TRUE(has(sim, Sticker::Hello));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Sticker::Hello), sim.nextStickerMoment());
  sim.stickerShown(Sticker::Hello);
  TEST_ASSERT_EQUAL_INT(-1, sim.nextStickerMoment());
  TEST_ASSERT_TRUE(has(sim, Sticker::Hello));  // shown, still in the book
}

void test_firsts_meal_bath_and_night() {
  Simulation sim(holiday(), kMondayEight);
  sim.giveTreat();
  TEST_ASSERT_FALSE(has(sim, Sticker::FirstBreakfast));  // a treat isn't a meal
  sim.eat(10.0f);
  TEST_ASSERT_TRUE(has(sim, Sticker::FirstBreakfast));
  sim.wash(2.0f);
  TEST_ASSERT_TRUE(has(sim, Sticker::RubADub));
  TEST_ASSERT_FALSE(has(sim, Sticker::SweetDreams));
  sim.advanceBy(24 * kMsPerHour);  // a night in bed (bedtime puts it there)
  TEST_ASSERT_TRUE(has(sim, Sticker::SweetDreams));
}

void test_catches_bonks_and_the_ninja_streak() {
  Simulation sim(holiday(), kMondayEight);
  sim.note(PetEvent::TreatCaught);
  TEST_ASSERT_TRUE(has(sim, Sticker::NiceCatch));
  for (int i = 0; i < 3; ++i) sim.note(PetEvent::TreatCaught);
  sim.note(PetEvent::TreatMissed);  // four, then a miss: start again
  for (int i = 0; i < tuning::kSnackNinjaCatches - 1; ++i) sim.note(PetEvent::TreatCaught);
  TEST_ASSERT_FALSE(has(sim, Sticker::SnackNinja));
  sim.note(PetEvent::TreatCaught);
  TEST_ASSERT_TRUE(has(sim, Sticker::SnackNinja));
  TEST_ASSERT_FALSE(has(sim, Sticker::Bonk));
  sim.note(PetEvent::TreatBonked);
  TEST_ASSERT_TRUE(has(sim, Sticker::Bonk));
  TEST_ASSERT_EQUAL_INT(0, sim.state().awards.catchStreak);
}

void test_scene_moments_spot_splash_grumpy() {
  Simulation sim(holiday(), kMondayEight);
  sim.note(PetEvent::FavouriteSpot);
  sim.note(PetEvent::ShookDry);
  sim.note(PetEvent::ShakenAwake);
  TEST_ASSERT_TRUE(has(sim, Sticker::FoundTheSpot));
  TEST_ASSERT_TRUE(has(sim, Sticker::SplashZone));
  TEST_ASSERT_TRUE(has(sim, Sticker::GrumpyPants));
}

void test_toys_squeaks_and_tugs() {
  Simulation sim(holiday(), kMondayEight);
  sim.note(PetEvent::BallChased);
  sim.note(PetEvent::Squeak);
  sim.note(PetEvent::TugWon);
  TEST_ASSERT_TRUE(has(sim, Sticker::BallChaser));
  TEST_ASSERT_TRUE(has(sim, Sticker::FirstSqueak));
  TEST_ASSERT_TRUE(has(sim, Sticker::TugOfWar));
  for (int i = 1; i < tuning::kSqueakAThonSqueaks; ++i) sim.note(PetEvent::Squeak);
  for (int i = 1; i < tuning::kTugChampionWins; ++i) sim.note(PetEvent::TugWon);
  TEST_ASSERT_TRUE(has(sim, Sticker::SqueakAThon));
  TEST_ASSERT_TRUE(has(sim, Sticker::TugChampion));
}

void test_breakfast_club_needs_seven_mornings_running() {
  Simulation sim(holiday(), kMondayEight);
  for (int d = 0; d < 6; ++d) {
    sim.eat(5.0f);                    // 08:00: breakfast
    sim.advanceBy(24 * kMsPerHour);
    if (sim.state().dozing) sim.wake();
  }
  TEST_ASSERT_EQUAL_INT(6, sim.state().awards.breakfastStreak);
  TEST_ASSERT_FALSE(has(sim, Sticker::BreakfastClub));
  sim.advanceBy(4 * kMsPerHour);      // 12:00: too late for breakfast
  sim.eat(5.0f);
  TEST_ASSERT_EQUAL_INT(6, sim.state().awards.breakfastStreak);
  sim.advanceBy(20 * kMsPerHour);     // 08:00 next day: a day was skipped
  sim.eat(5.0f);
  TEST_ASSERT_EQUAL_INT(1, sim.state().awards.breakfastStreak);
}

void test_a_cared_for_week_earns_the_habits() {
  Simulation sim(holiday(), kMondayEight);
  careFor(sim, 8 * 24);
  TEST_ASSERT_TRUE(has(sim, Sticker::SqueakyClean));
  TEST_ASSERT_TRUE(has(sim, Sticker::EarlyToBed));
  TEST_ASSERT_TRUE(has(sim, Sticker::BestFriends));
  TEST_ASSERT_TRUE(has(sim, Sticker::PerfectBalance));
  TEST_ASSERT_FALSE(has(sim, Sticker::OldPals));
}

void test_a_neglected_pet_earns_no_habits() {
  Simulation sim(holiday(), kMondayEight);
  sim.advanceBy(8 * 24 * kMsPerHour);
  TEST_ASSERT_FALSE(has(sim, Sticker::SqueakyClean));
  TEST_ASSERT_FALSE(has(sim, Sticker::BestFriends));
  TEST_ASSERT_FALSE(has(sim, Sticker::PerfectBalance));
}

void test_old_pals_after_thirty_days() {
  Simulation sim(holiday(), kMondayEight);
  sim.advanceBy(30 * 24 * kMsPerHour);
  TEST_ASSERT_TRUE(has(sim, Sticker::OldPals));
}

void test_plump_and_collector() {
  Simulation sim(holiday(), kMondayEight);
  for (int i = 0; i < 100; ++i) sim.eat(tuning::kMealAmount);
  TEST_ASSERT_TRUE(has(sim, Sticker::RolyPoly));
  for (int d = 0; d < 20; ++d) sim.advanceBy(24 * kMsPerHour);
  TEST_ASSERT_TRUE(sim.buy(ShopItem::SqueakyToy));
  TEST_ASSERT_FALSE(has(sim, Sticker::Collector));
  TEST_ASSERT_TRUE(sim.buy(ShopItem::Rope));
  TEST_ASSERT_TRUE(has(sim, Sticker::Collector));
}

void test_the_book_is_saved_moments_included() {
  int64_t clock = kMondayEight;
  Life life(holiday(), clock);
  life.devHatchNow();
  clock += kMsPerHour;
  life.advanceTo(clock);
  life.pet().note(PetEvent::TreatBonked);
  life.pet().stickerShown(Sticker::Hello);
  SaveWriter w;
  life.save(w);
  uint8_t buf[kSaveCapacity];
  SaveRecord rec;
  TEST_ASSERT_TRUE(rec.open(buf, sealRecord(w, 1, buf, sizeof buf)));
  Life loaded(holiday(), clock);
  TEST_ASSERT_TRUE(loaded.load(rec));
  const AwardsBook& a = loaded.pet().state().awards;
  TEST_ASSERT_TRUE(a.has(Sticker::Bonk));
  TEST_ASSERT_TRUE(a.has(Sticker::Hello));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Sticker::Bonk), a.nextUnseen());  // Hello was shown already
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_sticker_has_a_name_and_a_hint_that_fits_one_line);
  RUN_TEST(test_hello_world_comes_with_the_hatch_and_waits_for_its_moment);
  RUN_TEST(test_firsts_meal_bath_and_night);
  RUN_TEST(test_catches_bonks_and_the_ninja_streak);
  RUN_TEST(test_scene_moments_spot_splash_grumpy);
  RUN_TEST(test_toys_squeaks_and_tugs);
  RUN_TEST(test_breakfast_club_needs_seven_mornings_running);
  RUN_TEST(test_a_cared_for_week_earns_the_habits);
  RUN_TEST(test_a_neglected_pet_earns_no_habits);
  RUN_TEST(test_old_pals_after_thirty_days);
  RUN_TEST(test_plump_and_collector);
  RUN_TEST(test_the_book_is_saved_moments_included);
  return UNITY_END();
}
