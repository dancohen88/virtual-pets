// The bath (docs/design.md, "Bath (slice 5)"): into the tub, scrub with a moving finger to foam it
// up and clean it, tap the jug to rinse, then it's wet until the device is shaken (or it shakes
// itself dry after a while).
#include <unity.h>

#include "../support/AppHarness.h"
#include "petcore/BabyView.h"
#include "petcore/BathScene.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Sprites.h"

#include <cstring>
#include <string>
#include <vector>

using namespace petcore;
using Phase = Bathing::Phase;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;

// A finger scrubbing back and forth over 60 px at ~300 px/s; returns the hygiene earned.
float scrub(Bathing& b, float seconds, bool onPet = true) {
  float got = 0.0f;
  const int frames = static_cast<int>(seconds / kDt + 0.5f);
  for (int i = 0; i < frames; ++i) {
    const float x = 100.0f + static_cast<float>((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
    got += b.update(kDt, true, x, 100.0f, onPet, false, false);
  }
  return got;
}
float idle(Bathing& b, float seconds, bool shake = false, bool jug = false) {
  float got = 0.0f;
  for (float t = 0.0f; t < seconds; t += kDt) {
    got += b.update(kDt, false, 0.0f, 0.0f, false, jug, shake);
    jug = false;
    shake = false;
  }
  return got;
}
void tapJug(Bathing& b) { b.update(kDt, false, 0.0f, 0.0f, false, true, false); }
}  // namespace

void test_scrubbing_for_about_ten_seconds_cleans_it_fully() {
  Bathing b;
  b.start();
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
  const float got = scrub(b, 10.0f);
  TEST_ASSERT_TRUE(got >= tuning::kLevelMax * 0.95f);
  TEST_ASSERT_TRUE(got < tuning::kLevelMax * 1.1f);
}

void test_scrubbing_piles_up_foam() {
  Bathing b;
  b.start();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
  scrub(b, 1.0f);
  TEST_ASSERT_TRUE(b.scrubbing());
  TEST_ASSERT_TRUE(b.foam() > 0.0f && b.foam() < 1.0f);
  scrub(b, 20.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, b.foam());
}

void test_a_still_finger_a_tap_or_a_finger_off_the_pet_doesnt_scrub() {
  Bathing b;
  b.start();
  float got = 0.0f;
  for (int i = 0; i < 60; ++i) got += b.update(kDt, true, 100.0f, 100.0f, true, false, false);
  got += b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  got += b.update(kDt, true, 50.0f, 50.0f, true, false, false);  // a tap
  got += b.update(kDt, true, 52.0f, 51.0f, true, false, false);
  got += b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  got += scrub(b, 2.0f, false);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, got);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
}

void test_out_of_the_tub_rubbing_earns_nothing() {
  Bathing b;
  TEST_ASSERT_EQUAL(Phase::None, b.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scrub(b, 3.0f));
}

void test_the_jug_rinses_the_foam_off_and_out_it_hops_wet() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  TEST_ASSERT_TRUE(b.justRinsed());
  TEST_ASSERT_EQUAL(Phase::Rinsing, b.phase());
  idle(b, tuning::kRinseS * 0.5f);
  TEST_ASSERT_TRUE(b.foam() > 0.0f);  // washing away
  idle(b, tuning::kRinseS * 0.5f + 0.1f);
  TEST_ASSERT_EQUAL(Phase::Wet, b.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, b.foam());
  TEST_ASSERT_TRUE(b.wet());
  TEST_ASSERT_FALSE(b.inTub());
}

void test_the_jug_does_nothing_before_theres_foam_to_rinse() {
  Bathing b;
  b.start();
  tapJug(b);
  TEST_ASSERT_FALSE(b.justRinsed());
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
}

void test_wet_shake_the_device_and_it_shakes_itself_dry() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  idle(b, tuning::kRinseS + 0.1f);
  b.update(kDt, false, 0.0f, 0.0f, false, false, true);
  TEST_ASSERT_TRUE(b.justShook());
  TEST_ASSERT_EQUAL(Phase::Shaking, b.phase());
  b.update(kDt, false, 0.0f, 0.0f, false, false, false);
  TEST_ASSERT_FALSE(b.justShook());  // once
  idle(b, tuning::kShakeOffS);
  TEST_ASSERT_EQUAL(Phase::None, b.phase());
  TEST_ASSERT_FALSE(b.wet());
}

void test_left_wet_it_shakes_itself_dry_eventually() {
  Bathing b;
  b.start();
  scrub(b, 3.0f);
  tapJug(b);
  idle(b, tuning::kRinseS + 0.1f);
  idle(b, tuning::kSelfShakeS - 1.0f);
  TEST_ASSERT_EQUAL(Phase::Wet, b.phase());
  idle(b, 1.5f);
  TEST_ASSERT_EQUAL(Phase::Shaking, b.phase());
}

void test_shaking_in_the_tub_doesnt_dry_it() {
  Bathing b;
  b.start();
  scrub(b, 1.0f);
  idle(b, 0.5f, true);
  TEST_ASSERT_EQUAL(Phase::InTub, b.phase());
}

void test_called_away_mid_bath_it_hops_out_wet_if_it_was_scrubbed() {
  Bathing scrubbed, dry;
  scrubbed.start();
  scrub(scrubbed, 2.0f);
  scrubbed.cancel();
  TEST_ASSERT_EQUAL(Phase::Wet, scrubbed.phase());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scrubbed.foam());
  dry.start();
  dry.cancel();
  TEST_ASSERT_EQUAL(Phase::None, dry.phase());
}

// ---- through the whole App: the care panel must not freeze the bath's clock or eat its shake.

namespace {
// Bathe, scrub, then call the pet away (the Pet slot): it hops out wet. Returns with the panel shut.
void makeWet(harness::Rig& r) {
  r.chooseSlot(4);  // Bath
  r.scrub(2.0f);
  r.chooseSlot(2);  // Pet: the tub goes, wet because it was scrubbed
  r.tick(5);
}
// Keep the panel up for `seconds` the way a player's resting thumb would: a press of C every
// 3 s (anything pressed keeps it open; left alone it tucks itself away after 6 s).
void holdPanelOpen(harness::Rig& r, float seconds) {
  for (float t = 0.0f; t < seconds; t += 3.0f) {
    r.pressC();
    r.tick(88);
  }
}
}  // namespace

void test_app_wet_pet_dries_itself_even_while_the_panel_is_held_open() {
  harness::Rig r;
  makeWet(r);
  TEST_ASSERT_TRUE(r.app->petWet());
  r.pressA();  // thumb on A: the panel opens
  TEST_ASSERT_TRUE(r.app->panelOpen());
  holdPanelOpen(r, tuning::kSelfShakeS + 5.0f);
  TEST_ASSERT_TRUE(r.app->panelOpen());  // it never closed, yet...
  TEST_ASSERT_FALSE(r.app->petWet());    // ...the self-shake timer ran
}

void test_app_a_shake_dries_a_wet_pet_with_the_panel_open() {
  harness::Rig r;
  makeWet(r);
  r.pressA();
  TEST_ASSERT_TRUE(r.app->panelOpen());
  r.shake();
  r.tick(5);
  TEST_ASSERT_FALSE(r.app->panelOpen());
  r.tick(static_cast<int>(tuning::kShakeOffS * 30.0f) + 5);
  TEST_ASSERT_FALSE(r.app->petWet());
}

// ---- the drips follow the pet (from the device soak: a wet pet trotted off after the ball and
// its drips kept falling on the empty spot it had left).

namespace {
// A pack of 2x1 pictures, each one RUN of a colour (format in art/pack/build_pack.py).
std::vector<uint8_t> packOf(const std::vector<std::string>& names) {
  std::vector<uint8_t> b = {'P', 'E', 'T', 'P', 1, 0, static_cast<uint8_t>(names.size()), 0, 0, 0, 0, 0};
  auto u16 = [&](int v) { b.push_back(v & 0xFF), b.push_back((v >> 8) & 0xFF); };
  auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back((v >> (8 * i)) & 0xFF); };
  const uint32_t data = static_cast<uint32_t>(12 + 40 * names.size());
  for (size_t i = 0; i < names.size(); ++i) {
    char name[24] = {};
    std::strncpy(name, names[i].c_str(), sizeof name - 1);
    b.insert(b.end(), name, name + sizeof name);
    u16(2), u16(1), u16(-1), u16(-1);
    u32(data + static_cast<uint32_t>(3 * i)), u32(3);
  }
  for (size_t i = 0; i < names.size(); ++i) b.push_back((1 << 6) | 1), u16(0xC42A);
  return b;
}

// Remembers where each round thing (a drop) was drawn.
struct DropDisplay : harness::FakeDisplay {
  std::vector<int> xs;
  void fillEllipse(int x, int, int, int, uint16_t) override { xs.push_back(x); }
};
}  // namespace

void test_a_wet_pet_drips_where_it_is_not_where_it_was() {
  std::vector<uint8_t> bytes = packOf({"baby/idle0", "baby/wet0"});
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(bytes.data(), bytes.size()));
  ImageCache images{&pack};
  DropDisplay display;
  harness::QuietSound quiet;
  SoundBank sfx{&pack, quiet};
  HomeView home{display, images};
  BabyView baby{display, images, home};
  BathScene bath{display, home, baby, sfx, petTraits("sausage_dog")};
  Schedule sched;
  sched.holiday = true;
  Simulation sim(sched, timeutil::localMsFromCivil(2026, 11, 23, 12, 0));

  bath.start();  // scrubbed, then called away: out it hops, wet
  for (int i = 0; i < 60; ++i) {
    InputFrame in;
    in.touching = true;
    in.touchX = 150 + ((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
    in.touchY = 150;
    bath.input(in, MotionFrame{}, sim, true);
    bath.update(kDt, sim);
  }
  bath.cancel();
  TEST_ASSERT_TRUE(bath.wet());

  constexpr float kAway = 100.0f;  // off after the ball
  baby.setTravel(kAway, 1);
  for (int i = 0; i < 60; ++i) bath.update(kDt, sim);  // long enough for drops from before to land
  display.beginFrame(0);
  bath.render();
  TEST_ASSERT_TRUE(display.xs.size() > 0);  // it is dripping...
  for (int x : display.xs) TEST_ASSERT_INT_WITHIN(20, static_cast<int>(baby.anchorX() + kAway), x);  // ...under itself
}

// From the soak: a smelly, sick husky's frames sat at the 33 ms budget. The device's frame report
// showed 71% of the screen redrawn every frame: the smell lines' animation marked the pet's whole
// box, every frame, for three thin wavy lines over its head.
namespace {
// A pack with one big, see-through picture: 160x110 above its feet, as big as the real pets.
std::vector<uint8_t> bigPetPack() {
  const int w = 160, h = 110;
  std::vector<uint8_t> b = {'P', 'E', 'T', 'P', 1, 0, 1, 0, 0, 0, 0, 0};
  auto u16 = [&](int v) { b.push_back(v & 0xFF), b.push_back((v >> 8) & 0xFF); };
  auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back((v >> (8 * i)) & 0xFF); };
  char name[24] = "baby/idle0";
  b.insert(b.end(), name, name + sizeof name);
  u16(w), u16(h), u16(-w / 2), u16(-h);
  u32(12 + 40), u32(h);
  for (int y = 0; y < h; ++y) b.push_back(3 << 6);  // END: each row see-through
  return b;
}
long dirtyArea(const DirtyRects& d) {
  Rect t[40];
  const int n = d.tiles(320, 240, 1 << 30, t, 40);
  long a = 0;
  for (int i = 0; i < n; ++i) a += static_cast<long>(t[i].w) * t[i].h;
  return a;
}
}  // namespace

void test_a_smelly_pet_redraws_its_smell_not_its_whole_body() {
  std::vector<uint8_t> bytes = bigPetPack();
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(bytes.data(), bytes.size()));
  ImageCache images{&pack};
  harness::FakeDisplay display;
  harness::QuietSound quiet;
  SoundBank sfx{&pack, quiet};
  HomeView home{display, images};
  BabyView baby{display, images, home};
  BathScene bath{display, home, baby, sfx, petTraits("husky")};
  Schedule sched;
  sched.holiday = true;
  Simulation sim(sched, timeutil::localMsFromCivil(2026, 11, 23, 12, 0));
  sim.advanceBy(5 * 24 * timeutil::kMsPerHour);  // days unwashed
  TEST_ASSERT_TRUE(sim.state().needs[Need::Hygiene] < tuning::kSmellyLevel);

  for (int i = 0; i < 10; ++i) {
    bath.update(kDt, sim);
    DirtyRects d;
    bath.addDirty(d);
  }
  const Rect& pet = baby.bounds();
  const long petArea = static_cast<long>(pet.w) * pet.h;
  DirtyRects d;
  bath.update(kDt, sim);
  bath.addDirty(d);
  TEST_ASSERT_TRUE(dirtyArea(d) > 0);               // the lines still animate...
  TEST_ASSERT_TRUE(dirtyArea(d) * 3 < petArea);    // ...in a box well short of its whole body
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_scrubbing_for_about_ten_seconds_cleans_it_fully);
  RUN_TEST(test_scrubbing_piles_up_foam);
  RUN_TEST(test_a_still_finger_a_tap_or_a_finger_off_the_pet_doesnt_scrub);
  RUN_TEST(test_out_of_the_tub_rubbing_earns_nothing);
  RUN_TEST(test_the_jug_rinses_the_foam_off_and_out_it_hops_wet);
  RUN_TEST(test_the_jug_does_nothing_before_theres_foam_to_rinse);
  RUN_TEST(test_wet_shake_the_device_and_it_shakes_itself_dry);
  RUN_TEST(test_left_wet_it_shakes_itself_dry_eventually);
  RUN_TEST(test_shaking_in_the_tub_doesnt_dry_it);
  RUN_TEST(test_called_away_mid_bath_it_hops_out_wet_if_it_was_scrubbed);
  RUN_TEST(test_app_wet_pet_dries_itself_even_while_the_panel_is_held_open);
  RUN_TEST(test_app_a_shake_dries_a_wet_pet_with_the_panel_open);
  RUN_TEST(test_a_wet_pet_drips_where_it_is_not_where_it_was);
  RUN_TEST(test_a_smelly_pet_redraws_its_smell_not_its_whole_body);
  return UNITY_END();
}
