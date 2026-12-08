// Giving bought treats (TreatTin.h, docs/design.md "Giving a bought treat", GitHub #21): with
// treats in the tin, Treat opens it; a pick throws that treat, which comes out of the tin (not
// the daily stash); the favourite gets "Yum yum!", any other bought treat "Mmm!".
#include <unity.h>

#include "../support/AppHarness.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
void pressB(harness::Rig& r) {
  r.input.next.b = true;
  r.tick();
}
// Coins straight in: earning them over days would leave the pet sick (and Treat is Medicine then).
void earn(harness::Rig& r, int coins) { r.life.pet().devAddCoins(coins); }
// Pick up whatever's waiting and flick it up; then let it play out (caught or eaten off the floor).
void flick(harness::Rig& r) {
  const TreatToss* t = r.app->feed().toss();
  TEST_ASSERT_NOT_NULL(t);
  const float x = t->x(), y = t->y();
  for (int i = 0; i < 4; ++i) {
    r.input.next.touching = true;
    r.input.next.touchX = static_cast<int>(x - 4 * i);
    r.input.next.touchY = static_cast<int>(y - 30 * i);
    r.tick();
  }
  r.tick();  // released: thrown
}
// A weak flick, so it falls short and lands on the floor (then it's pounced on and eaten there).
void lob(harness::Rig& r) {
  const TreatToss* t = r.app->feed().toss();
  TEST_ASSERT_NOT_NULL(t);
  const float x = t->x(), y = t->y();
  for (int i = 0; i < 4; ++i) {
    r.input.next.touching = true;
    r.input.next.touchX = static_cast<int>(x);
    r.input.next.touchY = static_cast<int>(y - 6 * i);
    r.tick();
  }
  r.tick();  // released: thrown
}
// Whether `text` is drawn on any frame in the next `frames`.
bool drawsWithin(harness::Rig& r, const char* text, int frames) {
  for (int i = 0; i < frames; ++i) {
    r.tick();
    if (r.display.drew(text)) return true;
  }
  return false;
}
}  // namespace

void test_without_bought_treats_treat_throws_the_biscuit_as_before() {
  harness::Rig r;
  r.chooseSlot(kTreatSlot);
  TEST_ASSERT_FALSE(r.app->tin().isOpen());
  TEST_ASSERT_TRUE(r.app->feed().active());
  TEST_ASSERT_EQUAL(kBiscuitChoice, r.app->feed().treatKind());
}

void test_bought_treats_open_the_tin_with_the_biscuit_first() {
  harness::Rig r;
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::CheeseCube));
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::PeanutCookie));
  r.chooseSlot(kTreatSlot);
  TEST_ASSERT_TRUE(r.app->tin().isOpen());
  TEST_ASSERT_EQUAL(3, r.app->tin().count());  // biscuit, cheese, cookie (no jerky bought)
  TEST_ASSERT_EQUAL(kBiscuitChoice, r.app->tin().choice(0));
  TEST_ASSERT_EQUAL(0, r.app->tin().choice(1));
  TEST_ASSERT_EQUAL(2, r.app->tin().choice(2));
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("Biscuit"));
  TEST_ASSERT_FALSE(r.app->feed().active());  // nothing thrown yet
}

void test_a_picked_treat_comes_out_of_the_tin_not_the_stash() {
  harness::Rig r;
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::CheeseCube));
  const int stash = r.life.pet().state().treats;
  r.chooseSlot(kTreatSlot);
  r.pressC();  // the cheese cube
  pressB(r);
  TEST_ASSERT_FALSE(r.app->tin().isOpen());
  TEST_ASSERT_EQUAL(0, r.app->feed().treatKind());
  flick(r);
  TEST_ASSERT_EQUAL(0, r.life.pet().state().inventory.treats[0]);
  TEST_ASSERT_EQUAL(stash, r.life.pet().state().treats);
  TEST_ASSERT_TRUE(drawsWithin(r, "Mmm!", 150));  // the husky's favourite is the jerky, not cheese
}

void test_the_favourite_says_yum_yum() {
  harness::Rig r;  // the rig's pet is the husky: chicken jerky
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::ChickenJerky));
  r.chooseSlot(kTreatSlot);
  r.pressC();
  pressB(r);
  flick(r);
  TEST_ASSERT_TRUE(drawsWithin(r, "Yum", 150));
}

// Found on the device: a bought treat eaten off the floor kept re-starting its "Mmm" moment.
void test_a_bought_treat_eaten_off_the_floor_ends_its_moment() {
  harness::Rig r;
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::CheeseCube));
  r.chooseSlot(kTreatSlot);
  r.pressC();  // the cheese
  pressB(r);
  lob(r);
  TEST_ASSERT_TRUE(r.app->feed().toss() && r.app->feed().toss()->thrown());
  bool landed = false;
  for (int i = 0; i < 30 * 15 && r.app->feed().active(); ++i) {
    r.tick();
    if (r.app->feed().toss() && r.app->feed().toss()->phase() == TreatToss::Phase::Landed) landed = true;
  }
  TEST_ASSERT_TRUE_MESSAGE(landed, "the lob should land, not be caught");
  TEST_ASSERT_FALSE_MESSAGE(r.app->feed().active(), "the treat scene should be over within 15 s");
}

void test_back_puts_the_tin_away_with_nothing_given() {
  harness::Rig r;
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::CheeseCube));
  const int stash = r.life.pet().state().treats;
  r.chooseSlot(kTreatSlot);
  r.pressA();  // wraps to Back
  TEST_ASSERT_EQUAL(r.app->tin().count(), r.app->tin().selected());
  pressB(r);
  TEST_ASSERT_FALSE(r.app->tin().isOpen());
  TEST_ASSERT_FALSE(r.app->feed().active());
  TEST_ASSERT_EQUAL(1, r.life.pet().state().inventory.treats[0]);
  TEST_ASSERT_EQUAL(stash, r.life.pet().state().treats);
}

void test_with_the_stash_empty_the_tin_still_opens_for_bought_ones() {
  harness::Rig r;
  earn(r, 10);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::CheeseCube));
  while (r.life.pet().state().treats > 0) r.life.pet().giveTreat();
  r.chooseSlot(kTreatSlot);
  TEST_ASSERT_TRUE(r.app->tin().isOpen());
  TEST_ASSERT_EQUAL(1, r.app->tin().count());
  TEST_ASSERT_EQUAL(0, r.app->tin().choice(0));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_without_bought_treats_treat_throws_the_biscuit_as_before);
  RUN_TEST(test_bought_treats_open_the_tin_with_the_biscuit_first);
  RUN_TEST(test_a_picked_treat_comes_out_of_the_tin_not_the_stash);
  RUN_TEST(test_the_favourite_says_yum_yum);
  RUN_TEST(test_a_bought_treat_eaten_off_the_floor_ends_its_moment);
  RUN_TEST(test_back_puts_the_tin_away_with_nothing_given);
  RUN_TEST(test_with_the_stash_empty_the_tin_still_opens_for_bought_ones);
  return UNITY_END();
}
