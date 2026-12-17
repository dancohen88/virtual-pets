// The care panel's rules (docs/design.md, "Needs you can see (slice 6)"): it opens on the most
// urgent need, A/C step along and wrap round, and left alone it tucks itself away.
#include <unity.h>

#include <cmath>

#include "../support/AppHarness.h"
#include "petcore/CarePanel.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr int kFeed = 0, kTreat = 1, kPet = 2, kSleep = 3, kBath = 4;

Needs needsWith(float hunger, float affection, float energy, float hygiene) {
  Needs n;
  n[Need::Hunger] = hunger;
  n[Need::Affection] = affection;
  n[Need::Energy] = energy;
  n[Need::Hygiene] = hygiene;
  return n;
}
}  // namespace

void test_it_opens_on_the_most_urgent_need() {
  CareMenu m;
  m.open(needsWith(80, 70, 20, 60));
  TEST_ASSERT_TRUE(m.isOpen());
  TEST_ASSERT_EQUAL(kSleep, m.selected());
  m.open(needsWith(80, 70, 90, 10));
  TEST_ASSERT_EQUAL(kBath, m.selected());
  m.open(needsWith(5, 70, 90, 60));
  TEST_ASSERT_EQUAL(kFeed, m.selected());
  m.open(needsWith(50, 40, 90, 60));
  TEST_ASSERT_EQUAL(kPet, m.selected());
}

void test_treat_is_never_the_most_urgent_and_ties_go_to_the_first() {
  CareMenu m;
  m.open(needsWith(100, 100, 100, 100));  // all content: the first slot
  TEST_ASSERT_EQUAL(kFeed, m.selected());
  m.open(needsWith(50, 30, 30, 90));
  TEST_ASSERT_EQUAL(kPet, m.selected());
  TEST_ASSERT_EQUAL(-1, careNeed(kTreat));
}

void test_a_and_c_step_along_and_wrap_round() {
  CareMenu m;
  m.open(needsWith(10, 90, 90, 90));
  m.move(-1);
  TEST_ASSERT_EQUAL(kMoreSlot, m.selected());  // wraps round to the last slot, More
  m.move(-1);
  TEST_ASSERT_EQUAL(kBath, m.selected());
  m.move(1);
  m.move(1);
  m.move(1);
  TEST_ASSERT_EQUAL(kTreat, m.selected());
}

void test_left_alone_it_tucks_itself_away_and_pressing_keeps_it_up() {
  CareMenu m;
  m.open(needsWith(90, 90, 90, 90));
  for (int i = 0; i < 150; ++i) TEST_ASSERT_FALSE(m.update(1.0f / 30.0f));  // 5 s
  m.move(1);                                                                // pressed: stays up
  for (int i = 0; i < 150; ++i) TEST_ASSERT_FALSE(m.update(1.0f / 30.0f));
  bool closed = false;
  for (int i = 0; i < 40 && !closed; ++i) closed = m.update(1.0f / 30.0f);
  TEST_ASSERT_TRUE(closed);
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_FALSE(m.update(1.0f / 30.0f));  // says so once
}

// ---- through the whole App: whole-device gestures are never the panel's to swallow.

// The tray floats 4 px in from the screen's sides (#44), so its slots are 52 px, not 53; a tap in
// the margin still counts as the end slot, and a slot's centre taps that slot.
void test_the_tray_s_slots_and_margins_take_taps() {
  harness::FakeDisplay display;
  harness::QuietSound sound;
  ImageCache images(nullptr);
  HomeView home(display, images);
  SoundBank sfx(nullptr, sound);
  CarePanel panel(display, home, sfx);
  const Needs needs = needsWith(80, 80, 80, 80);
  panel.open(needs);
  TEST_ASSERT_EQUAL(-1, panel.hit(panel.slotX(2), kPanelY + 16));  // still sliding up
  for (int i = 0; i < 30; ++i) panel.update(1.0f / 30.0f, needs);
  for (int s = 0; s < kCareCount; ++s) TEST_ASSERT_EQUAL(s, panel.hit(panel.slotX(s), kPanelY + 16));
  TEST_ASSERT_EQUAL(30, panel.slotX(0));
  TEST_ASSERT_EQUAL(290, panel.slotX(kCareCount - 1));
  TEST_ASSERT_EQUAL(0, panel.hit(0, kPanelY + 16));
  TEST_ASSERT_EQUAL(kCareCount - 1, panel.hit(display.width() - 1, kPanelY + 16));
  TEST_ASSERT_EQUAL(-1, panel.hit(160, 100));  // above the tray: the room
}

void test_app_a_shake_wakes_a_sleeping_pet_with_the_panel_open() {
  harness::Rig r(true);
  r.life.pet().putToBed();
  r.tick(3);
  TEST_ASSERT_TRUE(r.life.pet().state().sleeping);
  r.pressA();
  TEST_ASSERT_TRUE(r.app->panelOpen());
  r.shake();
  TEST_ASSERT_FALSE(r.life.pet().state().sleeping);
  TEST_ASSERT_FALSE(r.app->panelOpen());
}

void test_app_a_shake_arriving_with_the_button_press_still_wakes_it() {
  harness::Rig r(true);
  r.life.pet().putToBed();
  r.tick(3);
  r.input.next.a = true;  // the thumb lands on A in the very frame of the shake
  r.motion.shakeOnce = true;
  r.tick();
  TEST_ASSERT_FALSE(r.life.pet().state().sleeping);
}

void test_app_a_shake_wakes_a_dozing_pet_with_the_panel_open() {
  harness::Rig r(true);
  r.life.pet().putToBed();
  for (int i = 0; i < 36 && !r.life.pet().state().dozing; ++i) {  // rest until it dozes, waiting for a tap
    r.life.pet().advanceBy(10 * timeutil::kMsPerMinute);
  }
  r.tick(3);
  TEST_ASSERT_TRUE(r.life.pet().state().dozing);
  r.pressA();
  r.shake();
  TEST_ASSERT_FALSE(r.life.pet().state().sleeping);
}

void test_app_rocking_in_bed_still_settles_the_pet_with_the_panel_open() {
  harness::Rig r(true);
  r.chooseSlot(3);  // Sleep: into bed, to be rocked
  TEST_ASSERT_FALSE(r.life.pet().state().sleeping);
  r.pressA();       // thumb on A: the panel opens over the bed
  TEST_ASSERT_TRUE(r.app->panelOpen());
  for (int f = 0; f < 30 * 12 && !r.life.pet().state().sleeping; ++f) {
    const float lean = 0.349f * std::sin(6.2832f * static_cast<float>(f) / (30.0f * 1.6f));
    r.motion.next.gx = std::sin(lean);
    r.motion.next.gy = std::cos(lean);
    if (f % 90 == 0) r.input.next.c = true;  // keeps the panel up
    r.tick();
  }
  TEST_ASSERT_TRUE(r.life.pet().state().sleeping);
}

void test_sick_it_opens_on_medicine_in_the_treat_slot() {
  CareMenu m;
  m.open(needsWith(10, 90, 90, 90), true);
  TEST_ASSERT_EQUAL(kTreatSlot, m.selected());
  m.open(needsWith(10, 90, 90, 90), false);  // dosed: back to the most urgent need
  TEST_ASSERT_EQUAL(kFeed, m.selected());
}

void test_app_medicine_from_the_panel_doses_a_sick_pet() {
  harness::Rig r;
  for (int h = 0; h < 96 && !r.life.pet().state().sick; ++h) r.life.advanceBy(timeutil::kMsPerHour);
  TEST_ASSERT_TRUE(r.life.pet().state().sick);
  r.life.pet().wake();  // as the owner's tap would
  const int treats = r.life.pet().state().treats;
  r.chooseSlot(kTreatSlot);
  TEST_ASSERT_TRUE(r.life.pet().state().medicated);
  TEST_ASSERT_EQUAL(treats, r.life.pet().state().treats);  // no treat given
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_app_a_shake_wakes_a_sleeping_pet_with_the_panel_open);
  RUN_TEST(test_app_a_shake_arriving_with_the_button_press_still_wakes_it);
  RUN_TEST(test_app_a_shake_wakes_a_dozing_pet_with_the_panel_open);
  RUN_TEST(test_app_rocking_in_bed_still_settles_the_pet_with_the_panel_open);
  RUN_TEST(test_it_opens_on_the_most_urgent_need);
  RUN_TEST(test_treat_is_never_the_most_urgent_and_ties_go_to_the_first);
  RUN_TEST(test_a_and_c_step_along_and_wrap_round);
  RUN_TEST(test_left_alone_it_tucks_itself_away_and_pressing_keeps_it_up);
  RUN_TEST(test_sick_it_opens_on_medicine_in_the_treat_slot);
  RUN_TEST(test_the_tray_s_slots_and_margins_take_taps);
  RUN_TEST(test_app_medicine_from_the_panel_doses_a_sick_pet);
  return UNITY_END();
}
