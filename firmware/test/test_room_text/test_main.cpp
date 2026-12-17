// The room's text: every line the players read is size 2 (12 x 16 px a letter) in the pill style
// (petcore/Pill.h), never the size-1 font, and a button's word sits on its own bar so it can't run
// into the hint above.

#include <unity.h>

#include <string>

#include <cstring>
#include <vector>

#include "../support/AppHarness.h"
#include "petcore/Sprites.h"
#include "petcore/Tuning.h"

using namespace petcore;

namespace {
// A pack of 2x1 pictures, each one RUN of a colour (format in art/pack/build_pack.py): enough
// for the App to draw the real room rather than its placeholder.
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

struct Room {
  std::vector<uint8_t> bytes = packOf({"baby/idle0", "baby/eat0", "baby/sleep0"});
  SpritePack pack;
  bool opened = pack.open(bytes.data(), bytes.size());
  harness::Rig r{false, false, false, &pack};
  Room() { TEST_ASSERT_TRUE(opened); }
};

bool drewTime(const harness::FakeDisplay& d) {
  for (const std::string& t : d.text) {
    if (t.find(':') != std::string::npos) return true;
  }
  return false;
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_the_quiet_room_has_only_the_clock_pill_in_large_text() {
  Room room;
  harness::Rig& r = room.r;
  r.tick(31);  // past a whole redraw
  TEST_ASSERT_TRUE(drewTime(r.display));
  TEST_ASSERT_FALSE(r.display.drew("A or B: look after me"));  // gone: the players know the buttons
  TEST_ASSERT_EQUAL_STRING("", r.display.small.empty() ? "" : r.display.small.front().c_str());
}

void test_the_chosen_slot_is_named_in_large_text() {
  Room room;
  harness::Rig& r = room.r;
  r.tapAt(20, 10);  // a tap on the clock opens the panel
  r.tick(30);
  bool named = false;
  for (int i = 0; i < kCareCount; ++i) named = named || r.display.drew(careLabel(i));
  TEST_ASSERT_TRUE(named);
  TEST_ASSERT_EQUAL_STRING("", r.display.small.empty() ? "" : r.display.small.front().c_str());
}

// A meal says what to do in the top pill only: the bottom "A Back" / "A Walk away" bar
// covered the bowl and the eating pet, and the players don't need it.
void test_a_meal_says_what_to_do_without_a_bottom_bar() {
  Room room;
  harness::Rig& r = room.r;
  r.chooseSlot(0);  // Feed
  r.tick(30);
  TEST_ASSERT_TRUE(r.display.drew("Tap the bowl"));
  TEST_ASSERT_FALSE(r.display.drew("Back"));  // no bottom bar
  TEST_ASSERT_FALSE(drewTime(r.display));     // the hint takes the clock's place while it's up
  TEST_ASSERT_EQUAL_STRING("", r.display.small.empty() ? "" : r.display.small.front().c_str());
}

void test_the_bowl_asks_to_be_tapped_as_soon_as_it_slides_in() {
  Room room;
  harness::Rig& r = room.r;
  r.chooseSlot(0);  // Feed: the bowl is still sliding in
  TEST_ASSERT_TRUE(r.display.drew("Tap the bowl"));
  TEST_ASSERT_FALSE(r.display.drew("Walk away"));
}

// "Not now" says why in the hint pill for a moment, rather than a bare beep (#44).
void test_feeding_a_sleeping_pet_says_why_not_then_clears() {
  Room room;
  harness::Rig& r = room.r;
  r.life.pet().putToBed();
  r.tick(3);
  r.chooseSlot(0);  // Feed
  TEST_ASSERT_TRUE(r.display.drew("Shh... it's asleep"));
  TEST_ASSERT_TRUE(r.display.small.empty());
  r.tick(static_cast<int>(tuning::kRefusalS * 30) + 2);
  TEST_ASSERT_FALSE(r.display.drew("Shh... it's asleep"));
}

void test_hint_pills_fit_the_screen() {
  for (const char* s : {"Shh... it's asleep", "Had its medicine", "Still eating!", "No treats till morning",
                        "Already in the bath", "Tap the bowl", "Flick it up!", "Scrub the pet", "Tap the jug to rinse", "Shake to dry off",
                        "Not sleepy yet!", "Stroke me!"}) {
    TEST_ASSERT_TRUE(pillW(s) <= 316);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_quiet_room_has_only_the_clock_pill_in_large_text);
  RUN_TEST(test_the_chosen_slot_is_named_in_large_text);
  RUN_TEST(test_a_meal_says_what_to_do_without_a_bottom_bar);
  RUN_TEST(test_the_bowl_asks_to_be_tapped_as_soon_as_it_slides_in);
  RUN_TEST(test_feeding_a_sleeping_pet_says_why_not_then_clears);
  RUN_TEST(test_hint_pills_fit_the_screen);
  return UNITY_END();
}
