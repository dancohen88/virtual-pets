// The shop's game side (Shop.h): buying with coins, what's owned, shop treats and skins, saved.
#include <unity.h>

#include "petcore/Life.h"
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
// A pet left to collect allowances until it has at least `coins`.
Simulation saverWith(int coins) {
  Simulation sim(holiday(), kMondayTen);
  for (int d = 0; d < 60 && sim.state().coins < coins; ++d) sim.advanceBy(24 * kMsPerHour);
  TEST_ASSERT_TRUE(sim.state().coins >= coins);
  return sim;
}
}  // namespace

void test_the_catalogue_matches_the_launch_stock() {
  int treats = 0, toys = 0, skins = 0;
  for (const ItemInfo& i : kCatalogue) {
    if (i.kind == ItemKind::Treat) ++treats;
    if (i.kind == ItemKind::Toy) ++toys;
    if (i.kind == ItemKind::Skin) ++skins;
  }
  TEST_ASSERT_EQUAL_INT(3, treats);
  TEST_ASSERT_EQUAL_INT(2, toys);
  TEST_ASSERT_EQUAL_INT(2, skins);
}

void test_prices_follow_the_design_treats_cheap_toys_days_skins_a_week() {
  const int goodDay = tuning::kAllowanceBase + tuning::kAllowanceCareBonus;
  TEST_ASSERT_TRUE(itemInfo(ShopItem::PeanutCookie).price * 2 <= goodDay);  // a day buys a few
  TEST_ASSERT_TRUE(itemInfo(ShopItem::SqueakyToy).price >= 2 * goodDay);
  TEST_ASSERT_TRUE(itemInfo(ShopItem::SqueakyToy).price <= 4 * goodDay);
  TEST_ASSERT_TRUE(itemInfo(ShopItem::Skin1).price >= 6 * goodDay);
  TEST_ASSERT_TRUE(itemInfo(ShopItem::Skin2).price <= 9 * goodDay);
}

void test_cannot_buy_without_the_coins() {
  Simulation sim(holiday(), kMondayTen);
  TEST_ASSERT_FALSE(sim.buy(ShopItem::CheeseCube));
  TEST_ASSERT_EQUAL_INT(0, sim.state().inventory.treats[0]);
}

void test_buying_spends_coins_and_adds_the_item() {
  Simulation sim = saverWith(itemInfo(ShopItem::SqueakyToy).price);
  const int before = sim.state().coins;
  TEST_ASSERT_TRUE(sim.buy(ShopItem::SqueakyToy));
  TEST_ASSERT_EQUAL_INT(before - itemInfo(ShopItem::SqueakyToy).price, sim.state().coins);
  TEST_ASSERT_TRUE(sim.state().inventory.owns(ShopItem::SqueakyToy));
}

void test_a_toy_or_skin_is_bought_once() {
  Simulation sim = saverWith(2 * itemInfo(ShopItem::Rope).price);
  TEST_ASSERT_TRUE(sim.buy(ShopItem::Rope));
  const int coins = sim.state().coins;
  TEST_ASSERT_FALSE(sim.buy(ShopItem::Rope));
  TEST_ASSERT_EQUAL_INT(coins, sim.state().coins);
}

void test_treats_stack_up_to_a_full_tin() {
  Simulation sim = saverWith(itemInfo(ShopItem::CheeseCube).price * (tuning::kShopTreatMax + 1));
  for (int i = 0; i < tuning::kShopTreatMax; ++i) TEST_ASSERT_TRUE(sim.buy(ShopItem::CheeseCube));
  TEST_ASSERT_FALSE(sim.buy(ShopItem::CheeseCube));
  TEST_ASSERT_EQUAL_INT(tuning::kShopTreatMax, sim.state().inventory.treats[0]);
}

void test_the_secret_favourite_gives_twice_the_happiness() {
  Simulation a = saverWith(10), b = saverWith(10);
  a.buy(ShopItem::ChickenJerky);
  b.buy(ShopItem::ChickenJerky);
  // From the same low-ish affection, so neither hits the top.
  a.advanceBy(3 * kMsPerHour);
  b.advanceBy(3 * kMsPerHour);
  const float start = a.state().needs[Need::Affection];
  TEST_ASSERT_TRUE(a.giveShopTreat(1, false));
  TEST_ASSERT_TRUE(b.giveShopTreat(1, true));
  const float plain = a.state().needs[Need::Affection] - start;
  const float fav = b.state().needs[Need::Affection] - start;
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f * plain, fav);
  TEST_ASSERT_FALSE(a.giveShopTreat(1, false));  // that was the only one
}

void test_a_skin_can_only_be_worn_once_owned() {
  Simulation sim = saverWith(itemInfo(ShopItem::Skin1).price);
  TEST_ASSERT_FALSE(sim.wearSkin(0));
  TEST_ASSERT_TRUE(sim.buy(ShopItem::Skin1));
  TEST_ASSERT_TRUE(sim.wearSkin(0));
  TEST_ASSERT_EQUAL_INT(0, sim.state().inventory.skinWorn);
  TEST_ASSERT_FALSE(sim.wearSkin(1));
  TEST_ASSERT_TRUE(sim.wearSkin(-1));
  TEST_ASSERT_EQUAL_INT(-1, sim.state().inventory.skinWorn);
}

void test_what_was_bought_is_saved() {
  int64_t clock = kMondayTen;
  Life life(holiday(), clock);
  life.devHatchNow();
  clock += 10 * 24 * kMsPerHour;  // ten neglected mornings: enough for a toy and a treat
  life.advanceTo(clock);
  TEST_ASSERT_TRUE(life.pet().buy(ShopItem::CheeseCube));
  TEST_ASSERT_TRUE(life.pet().buy(ShopItem::SqueakyToy));
  SaveWriter w;
  life.save(w);
  uint8_t buf[kSaveCapacity];
  SaveRecord rec;
  TEST_ASSERT_TRUE(rec.open(buf, sealRecord(w, 1, buf, sizeof buf)));
  Life loaded(holiday(), clock);
  TEST_ASSERT_TRUE(loaded.load(rec));
  TEST_ASSERT_EQUAL_INT(1, loaded.pet().state().inventory.treats[0]);
  TEST_ASSERT_TRUE(loaded.pet().state().inventory.toys[0]);
  TEST_ASSERT_EQUAL_INT(life.pet().state().coins, loaded.pet().state().coins);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_catalogue_matches_the_launch_stock);
  RUN_TEST(test_prices_follow_the_design_treats_cheap_toys_days_skins_a_week);
  RUN_TEST(test_cannot_buy_without_the_coins);
  RUN_TEST(test_buying_spends_coins_and_adds_the_item);
  RUN_TEST(test_a_toy_or_skin_is_bought_once);
  RUN_TEST(test_treats_stack_up_to_a_full_tin);
  RUN_TEST(test_the_secret_favourite_gives_twice_the_happiness);
  RUN_TEST(test_a_skin_can_only_be_worn_once_owned);
  RUN_TEST(test_what_was_bought_is_saved);
  return UNITY_END();
}
