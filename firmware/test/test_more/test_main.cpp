// The More slot's screens (MoreScreens.h, docs/design.md "Shop" and "Awards book"): the care
// panel's sixth slot opens Shop, Book and Options; buying goes through the check; too few coins
// says how many more; owned things can't be bought twice; options are kept with the pet.
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/MoreScreens.h"

using namespace petcore;
using Page = MoreScreens::Page;

void setUp() {}
void tearDown() {}

namespace {
void pressB(harness::Rig& r) {
  r.input.next.b = true;
  r.tick();
}
// Open More from the care panel and go into one of its screens (0 Shop, 1 Book, 2 Options).
void openMore(harness::Rig& r, int screen = -1) {
  r.chooseSlot(kMoreSlot);
  for (int i = 0; i < screen; ++i) r.pressC();
  if (screen >= 0) pressB(r);
}
// Collect allowances (a holiday schedule: one every morning) until it has at least `coins`.
void earn(harness::Rig& r, int coins) {
  for (int d = 0; d < 30 && r.life.pet().state().coins < coins; ++d) r.life.advanceBy(24 * timeutil::kMsPerHour);
  TEST_ASSERT_TRUE(r.life.pet().state().coins >= coins);
}
}  // namespace

void test_the_more_slot_opens_the_menu_and_back_closes_it() {
  harness::Rig r;
  openMore(r);
  TEST_ASSERT_TRUE(r.app->more().isOpen());
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Menu), static_cast<int>(r.app->more().page()));
  TEST_ASSERT_FALSE(r.app->panelOpen());
  r.pressC();
  r.pressC();
  r.pressC();  // past Options: Back
  TEST_ASSERT_EQUAL(MoreScreens::kMenuCount, r.app->more().selected());
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().isOpen());
}

void test_a_tap_on_the_header_goes_back_a_level() {
  harness::Rig r;
  openMore(r, 1);
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Book), static_cast<int>(r.app->more().page()));
  r.tapAt(160, 10);
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Menu), static_cast<int>(r.app->more().page()));
  TEST_ASSERT_EQUAL(1, r.app->more().selected());  // back on the tile it came from
  r.tapAt(160, 10);
  TEST_ASSERT_FALSE(r.app->more().isOpen());
}

void test_buying_asks_first_then_spends_the_coins() {
  harness::Rig r;
  earn(r, 10);
  const int coins = r.life.pet().state().coins;
  openMore(r, 0);
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Shop), static_cast<int>(r.app->more().page()));
  pressB(r);  // the cheese cube
  TEST_ASSERT_TRUE(r.app->more().confirming());
  TEST_ASSERT_EQUAL(coins, r.life.pet().state().coins);  // nothing spent yet
  r.pressA();  // no
  TEST_ASSERT_FALSE(r.app->more().confirming());
  TEST_ASSERT_EQUAL(0, r.life.pet().state().inventory.treats[0]);
  pressB(r);
  pressB(r);  // yes
  TEST_ASSERT_FALSE(r.app->more().confirming());
  TEST_ASSERT_EQUAL(coins - tuning::kPriceTreatCheap, r.life.pet().state().coins);
  TEST_ASSERT_EQUAL(1, r.life.pet().state().inventory.treats[0]);
  r.tick(10);
  TEST_ASSERT_TRUE(r.display.drew("x1"));  // the tin's count by the icon
}

void test_too_few_coins_says_how_many_more_and_buys_nothing() {
  harness::Rig r;
  TEST_ASSERT_EQUAL(0, r.life.pet().state().coins);
  openMore(r, 0);
  r.pressC();
  r.pressC();  // the peanut cookie
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().confirming());
  r.tick();
  char need[24];
  std::snprintf(need, sizeof need, "Need %d more", tuning::kPriceTreatDear);
  TEST_ASSERT_TRUE(r.display.drew(need));
  TEST_ASSERT_EQUAL(0, r.life.pet().state().inventory.treats[2]);
}

// A buy straight after the last one it could afford: "Need N more" replaces "Bought!" rather
// than showing beside it (#44).
void test_too_few_coins_right_after_buying_doesnt_also_say_bought() {
  harness::Rig r;
  earn(r, tuning::kPriceTreatCheap);
  openMore(r, 0);
  while (r.life.pet().state().coins >= tuning::kPriceTreatCheap) {  // cheese cubes until it can't
    pressB(r);
    pressB(r);
  }
  pressB(r);  // one more: too few coins
  r.tick(18);  // into the time "Bought!" would show
  bool need = false;
  for (const std::string& t : r.display.text) need = need || t.rfind("Need ", 0) == 0;
  TEST_ASSERT_TRUE(need);
  TEST_ASSERT_FALSE(r.display.drew("Bought!"));
}

void test_an_owned_toy_cant_be_bought_again() {
  harness::Rig r;
  earn(r, tuning::kPriceSqueakyToy + 5);
  TEST_ASSERT_TRUE(r.life.pet().buy(ShopItem::SqueakyToy));  // as once toys are on sale
  const int coins = r.life.pet().state().coins;
  openMore(r, 0);
  for (int i = 0; i < 3; ++i) r.pressC();  // the squeaky toy
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().confirming());
  TEST_ASSERT_EQUAL(coins, r.life.pet().state().coins);
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("OWNED"));
}

void test_toys_and_skins_say_soon_and_cant_be_bought_yet() {
  harness::Rig r;
  earn(r, tuning::kPriceSkin2 + 5);
  openMore(r, 0);
  for (int i = 0; i < 3; ++i) r.pressC();  // the squeaky toy
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("SOON"));
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().confirming());
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("Coming soon"));
  for (int i = 0; i < 2; ++i) r.pressC();  // the first skin
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().confirming());
  TEST_ASSERT_FALSE(r.life.pet().state().inventory.toys[0]);
  TEST_ASSERT_FALSE(r.life.pet().state().inventory.skins[0]);
}

void test_a_tap_on_the_shelf_picks_and_a_second_tap_asks() {
  harness::Rig r;
  earn(r, 10);
  openMore(r, 0);
  r.tapAt(152 + 54 + 20, 34 + 20);  // the shelf's second item: picked
  TEST_ASSERT_EQUAL(1, r.app->more().selected());
  TEST_ASSERT_FALSE(r.app->more().confirming());
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("Chicken jerky"));
  r.tapAt(152 + 54 + 20, 34 + 20);  // again: the check
  TEST_ASSERT_TRUE(r.app->more().confirming());
}

void test_options_change_volume_and_brightness_and_keep_them() {
  harness::Rig r;
  openMore(r, 2);
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Options), static_cast<int>(r.app->more().page()));
  pressB(r);  // sound: loud -> quiet
  TEST_ASSERT_EQUAL(static_cast<int>(Volume::Quiet), static_cast<int>(r.life.settings().volume));
  r.pressC();
  pressB(r);  // screen: normal -> bright
  TEST_ASSERT_EQUAL(2, r.life.settings().brightness);
  TEST_ASSERT_EQUAL(tuning::kBrightnessStep[2], r.display.brightness);
}

void test_home_skins_cycle_only_through_owned_ones() {
  harness::Rig r;
  openMore(r, 2);
  r.pressC();
  r.pressC();
  pressB(r);  // none owned: stays as it came
  TEST_ASSERT_EQUAL(-1, r.life.pet().state().inventory.skinWorn);
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("Buy one in the shop"));
}

void test_credits_open_from_options() {
  harness::Rig r;
  openMore(r, 2);
  for (int i = 0; i < 3; ++i) r.pressC();
  pressB(r);
  TEST_ASSERT_FALSE(r.app->more().isOpen());
  TEST_ASSERT_TRUE(r.app->creditsOpen());
}

void test_book_pages_turn_and_wrap_round() {
  harness::Rig r;
  openMore(r, 1);
  r.pressC();
  TEST_ASSERT_EQUAL(1, r.app->more().bookPage());
  TEST_ASSERT_EQUAL(kStickersPerPage, r.app->more().bookPick());
  r.pressA();
  r.pressA();
  TEST_ASSERT_EQUAL(MoreScreens::kBookPages - 1, r.app->more().bookPage());
  r.tapAt(164 + 76 + 10, 30 + 50 + 10);  // the page's fourth thumbnail
  TEST_ASSERT_EQUAL((MoreScreens::kBookPages - 1) * kStickersPerPage + 3, r.app->more().bookPick());
  r.tick();
  TEST_ASSERT_TRUE(r.display.drew("A secret!"));  // the last page is funny moments, all secret
}

void test_left_alone_it_goes_back_to_the_room() {
  harness::Rig r;
  openMore(r, 0);
  r.tick(static_cast<int>(MoreScreens::kIdleS * 30) + 5);
  TEST_ASSERT_FALSE(r.app->more().isOpen());
}

void test_options_survive_a_save_and_an_older_save_keeps_the_defaults() {
  Settings s;
  s.volume = Volume::Off;
  s.brightness = 0;
  SaveWriter w;
  s.save(w);
  Settings back;
  SaveReader rd(w.data(), w.size());
  back.load(rd);
  TEST_ASSERT_EQUAL(static_cast<int>(Volume::Off), static_cast<int>(back.volume));
  TEST_ASSERT_EQUAL(0, back.brightness);

  SaveWriter old;  // the Stage 6 fields only
  old.flag(false);
  old.i32(0);
  old.i32(static_cast<int32_t>(AlertLevel::Rare));
  Settings fromOld;
  SaveReader ro(old.data(), old.size());
  fromOld.load(ro);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Rare), static_cast<int>(fromOld.alerts));
  TEST_ASSERT_EQUAL(static_cast<int>(Volume::Loud), static_cast<int>(fromOld.volume));
  TEST_ASSERT_EQUAL(1, fromOld.brightness);
}

void test_an_earned_sticker_gets_its_moment_then_is_marked_seen() {
  harness::Rig r;
  TEST_ASSERT_FALSE(r.app->stickerMoment());
  r.life.pet().note(PetEvent::TreatBonked);  // "Bonk!"
  r.tick();
  TEST_ASSERT_TRUE(r.app->stickerMoment());
  r.tick(static_cast<int>(StickerMoment::kPopS * 30) + 15);
  TEST_ASSERT_TRUE(r.display.drew("NEW STICKER!"));
  TEST_ASSERT_EQUAL(static_cast<int>(Sticker::Bonk), r.life.pet().nextStickerMoment());
  TEST_ASSERT_TRUE(r.display.drew("Bonk!"));
  r.tapAt(160, 120);  // hurries it to the album
  r.tick(static_cast<int>((StickerMoment::kEndS - StickerMoment::kFlyS) * 30) + 2);
  TEST_ASSERT_FALSE(r.app->stickerMoment());
  TEST_ASSERT_EQUAL(-1, r.life.pet().nextStickerMoment());
  TEST_ASSERT_FALSE(r.app->panelOpen());  // the tap was the moment's, not the room's
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_more_slot_opens_the_menu_and_back_closes_it);
  RUN_TEST(test_a_tap_on_the_header_goes_back_a_level);
  RUN_TEST(test_buying_asks_first_then_spends_the_coins);
  RUN_TEST(test_too_few_coins_says_how_many_more_and_buys_nothing);
  RUN_TEST(test_too_few_coins_right_after_buying_doesnt_also_say_bought);
  RUN_TEST(test_an_owned_toy_cant_be_bought_again);
  RUN_TEST(test_toys_and_skins_say_soon_and_cant_be_bought_yet);
  RUN_TEST(test_a_tap_on_the_shelf_picks_and_a_second_tap_asks);
  RUN_TEST(test_options_change_volume_and_brightness_and_keep_them);
  RUN_TEST(test_home_skins_cycle_only_through_owned_ones);
  RUN_TEST(test_credits_open_from_options);
  RUN_TEST(test_book_pages_turn_and_wrap_round);
  RUN_TEST(test_left_alone_it_goes_back_to_the_room);
  RUN_TEST(test_options_survive_a_save_and_an_older_save_keeps_the_defaults);
  RUN_TEST(test_an_earned_sticker_gets_its_moment_then_is_marked_seen);
  return UNITY_END();
}
