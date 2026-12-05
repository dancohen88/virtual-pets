// The parent menu: a hidden knock (A, A, A, C), a PIN the parent chooses (no default), and the
// settings behind it: date & time (a correction, not time passing), the routine, holiday, alerts,
// a new egg. Whole-App tests drive it frame by frame on the shared rig; the editors' wrap-around
// and clamping are tested on ParentMenu directly.
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "../support/AppHarness.h"
#include "petcore/ParentMenu.h"
#include "petcore/Save.h"

using namespace petcore;
using Screen = ParentMenu::Screen;
using timeutil::kMsPerHour;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

namespace {

int framesTicked = 0;  // every frame the helpers advance, to run a control rig the same length

void tick(harness::Rig& r, int n = 1) {
  r.tick(n);
  framesTicked += n;
}
void pressA(harness::Rig& r) { r.input.next.a = true; tick(r); }
void pressB(harness::Rig& r) { r.input.next.b = true; tick(r); }
void pressC(harness::Rig& r) { r.input.next.c = true; tick(r); }
void times(harness::Rig& r, void (*press)(harness::Rig&), int n) {
  for (int i = 0; i < n; ++i) press(r);
}

void knock(harness::Rig& r) {
  pressA(r);
  tick(r, 2);
  pressA(r);
  tick(r, 2);
  pressA(r);
  tick(r, 2);
  pressC(r);
}

// Four digits then confirm each with B.
void enterPin(harness::Rig& r, const char* pin) {
  for (int i = 0; i < 4; ++i) {
    times(r, pressC, pin[i] - '0');
    pressB(r);
  }
}

// Knock, choose 1234 twice: the menu list is up.
void openWithNewPin(harness::Rig& r) {
  knock(r);
  enterPin(r, "1234");
  enterPin(r, "1234");
}

const ParentMenu& menu(harness::Rig& r) { return r.app->menu(); }

// ParentMenu on its own, with a PIN of 0000 already set: B x4 gets to the list.
struct Direct {
  ParentMenu m;
  int64_t now = localMsFromCivil(2026, 1, 31, 12, 0);
  ParentMenu::Commit commit;
  Direct() {
    Settings s;
    s.pinSet = true;
    s.pin = 0;
    m.open(s, Schedule{}, now);
    for (int i = 0; i < 4; ++i) b();
  }
  void press(bool a, bool b, bool c) {
    InputFrame in;
    in.a = a;
    in.b = b;
    in.c = c;
    m.update(in, now);
  }
  void a() { press(true, false, false); }
  void b() { press(false, true, false); }
  void c() { press(false, false, true); }
  bool take() { return m.takeCommit(commit); }
};

// Flash or a file, in memory.
class MemoryStorage : public Storage {
 public:
  std::map<std::string, std::vector<uint8_t>> blobs;
  bool save(const char* key, const uint8_t* data, size_t length) override {
    blobs[key].assign(data, data + length);
    return true;
  }
  size_t load(const char* key, uint8_t* data, size_t capacity) override {
    auto it = blobs.find(key);
    if (it == blobs.end() || it->second.size() > capacity) return 0;
    std::copy(it->second.begin(), it->second.end(), data);
    return it->second.size();
  }
};

}  // namespace

// ---- the knock

void test_the_knock_opens_the_menu_from_a_baby() {
  harness::Rig r;
  TEST_ASSERT_FALSE(r.app->menuOpen());
  knock(r);
  TEST_ASSERT_TRUE(r.app->menuOpen());
  TEST_ASSERT_FALSE(r.app->creditsOpen());
}

void test_the_knock_opens_the_menu_from_an_egg() {
  harness::Rig r;  // borrow its fakes for an egg
  const int64_t start = r.start;
  Life egg(Schedule{}, start);
  App app(egg, *r.clock, r.display, r.input, r.motion, r.sound, r.images, petTraits("husky"));
  auto press = [&](bool a, bool c) {
    r.input.next.a = a;
    r.input.next.c = c;
    r.base.now += 33;
    app.tick();
  };
  press(true, false);
  press(true, false);
  press(true, false);
  TEST_ASSERT_FALSE(app.menuOpen());
  press(false, true);
  TEST_ASSERT_TRUE(app.menuOpen());
}

void test_the_credits_knock_still_opens_the_credits_not_the_menu() {
  harness::Rig r;
  r.pressC();
  r.pressC();
  r.pressC();
  r.pressA();
  TEST_ASSERT_TRUE(r.app->creditsOpen());
  TEST_ASSERT_FALSE(r.app->menuOpen());
}

void test_a_slow_knock_does_not_open_it() {
  harness::Rig r;
  r.pressA();
  r.tick(50);
  r.pressA();
  r.tick(50);
  r.pressA();
  r.pressC();  // more than 3 s since the first A
  TEST_ASSERT_FALSE(r.app->menuOpen());
}

// ---- the PIN

void test_the_first_open_asks_for_a_new_pin_and_a_mismatch_starts_over() {
  harness::Rig r;
  TEST_ASSERT_FALSE(r.life.settings().pinSet);  // no default PIN
  knock(r);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::PinChoose), static_cast<int>(menu(r).screen()));
  enterPin(r, "1234");
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::PinConfirm), static_cast<int>(menu(r).screen()));
  enterPin(r, "1235");  // doesn't match
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::Notice), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_FALSE(r.life.settings().pinSet);
  tick(r, ParentMenu::kNoticeFrames + 2);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::PinChoose), static_cast<int>(menu(r).screen()));  // start over
  enterPin(r, "1234");
  enterPin(r, "1234");
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_TRUE(r.life.settings().pinSet);
  TEST_ASSERT_EQUAL(1234, r.life.settings().pin);
}

void test_the_right_pin_opens_the_list_and_a_wrong_one_closes_the_menu() {
  harness::Rig r;
  openWithNewPin(r);
  r.tapAt(5, 5);  // a tap outside the list closes it
  TEST_ASSERT_FALSE(r.app->menuOpen());

  knock(r);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::PinEnter), static_cast<int>(menu(r).screen()));
  enterPin(r, "1235");
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::Notice), static_cast<int>(menu(r).screen()));
  tick(r, ParentMenu::kNoticeFrames + 2);
  TEST_ASSERT_FALSE(r.app->menuOpen());

  knock(r);
  enterPin(r, "1234");
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
}

// ---- date & time

void test_setting_the_time_forward_moves_the_whole_life_without_ageing_the_pet() {
  harness::Rig r;
  framesTicked = 0;
  openWithNewPin(r);
  // Date & time: Year, Month, Day, then Hour +5 (Saturday noon -> 17:00), Minute, save.
  pressB(r);
  times(r, pressB, 3);
  times(r, pressC, 5);
  pressB(r);
  pressB(r);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
  tick(r, 3);

  harness::Rig control;  // the same frames with no correction
  control.tick(framesTicked);
  for (int i = 0; i < kNeedCount; ++i) {
    TEST_ASSERT_EQUAL_FLOAT(control.life.pet().state().needs.level[i], r.life.pet().state().needs.level[i]);
  }
  // The editor sets whole minutes, so it lands within a minute of noon + 5 h.
  const int64_t off = r.life.localTimeMs() - (r.start + 5 * kMsPerHour);
  TEST_ASSERT_TRUE(off > -timeutil::kMsPerMinute && off < timeutil::kMsPerMinute);
  TEST_ASSERT_TRUE(r.base.now >= r.start + 5 * kMsPerHour);  // the real clock was set too
}

void test_the_date_editor_clamps_the_day_to_the_month() {
  Direct d;
  d.b();  // Date & time
  d.b();  // Year -> Month
  d.c();  // January -> February; the 31st can't stay
  for (int i = 0; i < 4; ++i) d.b();
  TEST_ASSERT_TRUE(d.take());
  TEST_ASSERT_EQUAL(static_cast<int>(ParentMenu::Commit::Kind::TimeSet), static_cast<int>(d.commit.kind));
  TEST_ASSERT_EQUAL_INT64(localMsFromCivil(2026, 2, 28, 12, 0), d.commit.timeMs);
}

// ---- the routine

void test_schedule_edits_reach_life_and_times_wrap_around_midnight() {
  harness::Rig r;
  openWithNewPin(r);
  pressC(r);  // Weekdays
  pressB(r);
  times(r, pressC, 4);  // wake 07:00 -> 08:00
  times(r, pressB, 4);  // through school start, school end, bedtime: the last B saves
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_EQUAL(8 * 60, r.life.schedule().weekday.wakeMin);
  TEST_ASSERT_EQUAL(15 * 60 + 30, r.life.schedule().weekday.schoolEndMin);  // untouched
  TEST_ASSERT_TRUE(r.life.schedule().holiday);                              // still the rig's holiday

  pressC(r);  // Weekends
  pressB(r);
  pressA(r);  // wake 08:30 -> 08:15
  pressB(r);
  pressB(r);
  TEST_ASSERT_EQUAL(8 * 60 + 15, r.life.schedule().weekend.wakeMin);

  Direct d;
  d.c();
  d.c();  // Weekends
  d.b();
  for (int i = 0; i < 35; ++i) d.a();  // 08:30 down in quarter hours, past midnight
  d.b();
  d.b();
  TEST_ASSERT_TRUE(d.take());
  // 510 min - 35 * 15 = -15: wraps to 23:45
  TEST_ASSERT_EQUAL(23 * 60 + 45, d.commit.schedule.weekend.wakeMin);
}

void test_holiday_toggles_through_the_schedule() {
  harness::Rig r;
  openWithNewPin(r);
  times(r, pressC, 3);  // Holiday
  TEST_ASSERT_TRUE(r.life.schedule().holiday);
  pressB(r);
  TEST_ASSERT_FALSE(r.life.schedule().holiday);
  pressB(r);
  TEST_ASSERT_TRUE(r.life.schedule().holiday);
}

void test_alerts_cycle_and_are_stored() {
  harness::Rig r;
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Normal), static_cast<int>(r.life.settings().alerts));
  openWithNewPin(r);
  times(r, pressC, 4);  // Alerts
  pressB(r);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Persistent), static_cast<int>(r.life.settings().alerts));
  pressB(r);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Off), static_cast<int>(r.life.settings().alerts));
}

// ---- new egg

void test_a_new_egg_asks_first_and_keeps_the_schedule_and_pin() {
  harness::Rig r;
  openWithNewPin(r);
  times(r, pressC, 4);
  pressB(r);  // alerts -> Persistent, so there's a setting to carry over
  pressC(r);  // New egg
  pressB(r);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::NewEgg), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_EQUAL(0, menu(r).selected());  // No is highlighted
  pressB(r);                                // No: back to the list, the pet stays
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_TRUE(r.life.stage() == LifeStage::Baby);

  pressB(r);  // ask again
  pressC(r);  // Yes
  pressB(r);
  TEST_ASSERT_FALSE(r.app->menuOpen());
  tick(r, 3);
  TEST_ASSERT_TRUE(r.life.stage() == LifeStage::Egg);
  TEST_ASSERT_TRUE(r.life.schedule().holiday);
  TEST_ASSERT_TRUE(r.life.settings().pinSet);
  TEST_ASSERT_EQUAL(1234, r.life.settings().pin);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Persistent), static_cast<int>(r.life.settings().alerts));
  TEST_ASSERT_TRUE(r.life.localTimeMs() >= r.start);
}

void test_changing_the_pin_replaces_it() {
  harness::Rig r;
  openWithNewPin(r);
  times(r, pressC, 6);  // Change PIN
  pressB(r);
  enterPin(r, "0042");
  enterPin(r, "0042");
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::List), static_cast<int>(menu(r).screen()));
  TEST_ASSERT_EQUAL(42, r.life.settings().pin);
}

// ---- saving

void test_menu_changes_are_saved_at_once() {
  harness::Rig r;
  MemoryStorage storage;
  SaveStore store(storage);
  App app(r.life, *r.clock, r.display, r.input, r.motion, r.sound, r.images, petTraits("husky"), &store);
  auto press = [&](bool a, bool b, bool c) {
    r.input.next.a = a;
    r.input.next.b = b;
    r.input.next.c = c;
    r.base.now += 33;
    app.tick();
  };
  press(true, false, false);
  press(false, false, false);
  press(true, false, false);
  press(false, false, false);
  press(true, false, false);
  press(false, false, false);
  press(false, false, true);
  TEST_ASSERT_TRUE(app.menuOpen());
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < 4; ++i) {
      press(false, false, true);  // digit 1
      press(false, true, false);
    }
  }
  Life loaded(Schedule{}, 0);
  SaveStore reader(storage);
  TEST_ASSERT_TRUE(reader.load(loaded));
  TEST_ASSERT_TRUE(loaded.settings().pinSet);
  TEST_ASSERT_EQUAL(1111, loaded.settings().pin);
}

void test_settings_survive_a_save_and_an_older_save_has_no_pin() {
  Life life(Schedule{}, localMsFromCivil(2026, 12, 5, 12, 0));
  life.settings().pinSet = true;
  life.settings().pin = 4321;
  life.settings().alerts = AlertLevel::Rare;

  SaveWriter w;
  life.save(w);
  uint8_t buf[kSaveCapacity];
  size_t n = sealRecord(w, 1, buf, sizeof buf);
  TEST_ASSERT_TRUE(n > 0);
  SaveRecord rec;
  TEST_ASSERT_TRUE(rec.open(buf, n));
  Life back(Schedule{}, 0);
  TEST_ASSERT_TRUE(back.load(rec));
  TEST_ASSERT_TRUE(back.settings().pinSet);
  TEST_ASSERT_EQUAL(4321, back.settings().pin);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Rare), static_cast<int>(back.settings().alerts));

  // The same record as older firmware wrote it: every section except 6.
  SaveWriter old;
  for (SaveTag tag : {SaveTag::Life, SaveTag::Schedule, SaveTag::Egg}) {
    SaveReader r(nullptr, 0);
    TEST_ASSERT_TRUE(rec.section(tag, r));
    old.beginSection(tag);
    uint8_t byte;
    while (!r.atEnd() && r.u8(byte)) old.u8(byte);
    old.endSection();
  }
  n = sealRecord(old, 2, buf, sizeof buf);
  SaveRecord oldRec;
  TEST_ASSERT_TRUE(oldRec.open(buf, n));
  SaveReader none(nullptr, 0);
  TEST_ASSERT_FALSE(oldRec.section(SaveTag::Settings, none));
  Life fromOld(Schedule{}, 0);
  fromOld.settings().pinSet = true;  // whatever was in memory must not leak through
  TEST_ASSERT_TRUE(fromOld.load(oldRec));
  TEST_ASSERT_FALSE(fromOld.settings().pinSet);
  TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::Normal), static_cast<int>(fromOld.settings().alerts));
}

// ---- around it

void test_thirty_seconds_untouched_closes_the_menu_and_the_screen_stays_lit() {
  harness::Rig r;
  openWithNewPin(r);
  tick(r, 25 * 30);  // past the 20 s the screen would normally dim
  TEST_ASSERT_TRUE(r.app->menuOpen());
  TEST_ASSERT_EQUAL(tuning::kBrightnessOn, r.display.brightness);
  tick(r, 5 * 30 + 5);
  TEST_ASSERT_FALSE(r.app->menuOpen());
}

void test_every_screen_draws_text_at_size_two_or_more() {
  harness::Rig r;
  knock(r);
  tick(r);
  TEST_ASSERT_TRUE(r.display.minTextSize >= 2);  // choose a PIN
  enterPin(r, "1234");
  enterPin(r, "1234");
  TEST_ASSERT_TRUE(r.display.minTextSize >= 2);  // the list
  pressB(r);
  TEST_ASSERT_TRUE(r.display.minTextSize >= 2);  // the time editor
  times(r, pressB, 5);
  times(r, pressC, 5);  // New egg
  pressB(r);
  TEST_ASSERT_TRUE(r.display.minTextSize >= 2);  // the new-egg question
  TEST_ASSERT_TRUE(r.display.drew("Start over with a"));
}

void test_the_menu_never_changes_the_pets_needs() {
  harness::Rig r;
  harness::Rig control;
  framesTicked = 0;
  openWithNewPin(r);
  times(r, pressC, 3);
  pressB(r);
  pressB(r);
  tick(r, 40);
  control.tick(framesTicked);
  for (int i = 0; i < kNeedCount; ++i) {
    TEST_ASSERT_EQUAL_FLOAT(control.life.pet().state().needs.level[i], r.life.pet().state().needs.level[i]);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_knock_opens_the_menu_from_a_baby);
  RUN_TEST(test_the_knock_opens_the_menu_from_an_egg);
  RUN_TEST(test_the_credits_knock_still_opens_the_credits_not_the_menu);
  RUN_TEST(test_a_slow_knock_does_not_open_it);
  RUN_TEST(test_the_first_open_asks_for_a_new_pin_and_a_mismatch_starts_over);
  RUN_TEST(test_the_right_pin_opens_the_list_and_a_wrong_one_closes_the_menu);
  RUN_TEST(test_setting_the_time_forward_moves_the_whole_life_without_ageing_the_pet);
  RUN_TEST(test_the_date_editor_clamps_the_day_to_the_month);
  RUN_TEST(test_schedule_edits_reach_life_and_times_wrap_around_midnight);
  RUN_TEST(test_holiday_toggles_through_the_schedule);
  RUN_TEST(test_alerts_cycle_and_are_stored);
  RUN_TEST(test_a_new_egg_asks_first_and_keeps_the_schedule_and_pin);
  RUN_TEST(test_changing_the_pin_replaces_it);
  RUN_TEST(test_menu_changes_are_saved_at_once);
  RUN_TEST(test_settings_survive_a_save_and_an_older_save_has_no_pin);
  RUN_TEST(test_thirty_seconds_untouched_closes_the_menu_and_the_screen_stays_lit);
  RUN_TEST(test_every_screen_draws_text_at_size_two_or_more);
  RUN_TEST(test_the_menu_never_changes_the_pets_needs);
  return UNITY_END();
}
