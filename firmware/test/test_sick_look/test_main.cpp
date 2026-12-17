// The sick look on every pose (#42, from the device soak): the art only has a sick idle loop, so a
// sick pet that ate, bathed or played flipped back to full colour. Now every pose of a sick pet is
// drawn through ImageCache::getSick, the art's own sick and medicine loops excepted.
#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "../support/AppHarness.h"
#include "petcore/BabyView.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Sprites.h"
#include "petcore/Tuning.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
constexpr uint16_t kFur = 0xC42A;  // a caramel fur (rgb565)
constexpr uint16_t kInk = 0x18A2;  // a near-black outline

uint16_t rgb(int r, int g, int b) { return static_cast<uint16_t>(((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255)); }

// A pack of 2x1 pictures, each one RUN of a colour (format in art/pack/build_pack.py).
std::vector<uint8_t> packOf(const std::vector<std::pair<std::string, uint16_t>>& pics) {
  std::vector<uint8_t> b = {'P', 'E', 'T', 'P', 1, 0, static_cast<uint8_t>(pics.size()), 0, 0, 0, 0, 0};
  auto u16 = [&](int v) { b.push_back(v & 0xFF), b.push_back((v >> 8) & 0xFF); };
  auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back((v >> (8 * i)) & 0xFF); };
  const uint32_t data = static_cast<uint32_t>(12 + 40 * pics.size());
  for (size_t i = 0; i < pics.size(); ++i) {
    char name[24] = {};
    std::strncpy(name, pics[i].first.c_str(), sizeof name - 1);
    b.insert(b.end(), name, name + sizeof name);
    u16(2), u16(1), u16(-1), u16(-1);
    u32(data + static_cast<uint32_t>(3 * i)), u32(3);
  }
  for (const auto& p : pics) b.push_back((1 << 6) | 1), u16(p.second);  // RUN 2 of the colour
  return b;
}

struct Rig {
  std::vector<uint8_t> bytes = packOf({{"baby/idle0", kFur}, {"baby/eat0", kFur}, {"baby/sick0", kFur}});
  SpritePack pack;
  bool opened = pack.open(bytes.data(), bytes.size());  // before the view counts its frames
  ImageCache images{&pack};
  harness::FakeDisplay display;
  HomeView home{display, images};
  BabyView baby{display, images, home};
  Rig() { TEST_ASSERT_TRUE(opened); }
  bool drew(const Image* img) {
    display.beginFrame(0);
    baby.update(1.0f / 30.0f, false);
    baby.render([] {});
    for (const uint16_t* p : display.images) if (img && p == img->pixels.data()) return true;
    return false;
  }
};
}  // namespace

// kFur moved `mix`/256 of the way to (tr, tg, tb), channel by channel.
uint16_t furTowards(int tr, int tg, int tb, int mix) {
  const auto to = [mix](int v, int t) { return v + (t - v) * mix / 256; };
  const int r = 197, g = 133, b = 82;  // kFur in 8 bits, as sickColour reads it (33 * 255 / 63, rounded down)
  return rgb(to(r, tr), to(g, tg), to(b, tb));
}

void test_the_sick_colour_keeps_the_ink_and_pales_the_fur() {
  const tuning::SickLook& look = tuning::kSausageDogSick;
  TEST_ASSERT_EQUAL_HEX16(kInk, sickColour(kInk, look));
  TEST_ASSERT_EQUAL_HEX16(kTransparent, sickColour(kTransparent, look));
  TEST_ASSERT_EQUAL_HEX16(furTowards(look.tint[0], look.tint[1], look.tint[2], look.mix), sickColour(kFur, look));
}

void test_the_sick_colour_never_becomes_the_colour_key() {
  for (const tuning::SickLook* look : {&tuning::kSausageDogSick, &tuning::kHuskySick}) {
    for (int c = 0; c < 0x10000; ++c) {
      if (c == kTransparent) continue;
      TEST_ASSERT_TRUE(sickColour(static_cast<uint16_t>(c), *look) != kTransparent);
    }
  }
}

// #44: the pale blue-grey sat too close to the husky's own grey coat to read as poorly, so each
// pet has its own sick look (decided 2026-12-17 from the true-size mockup): the sausage dog keeps
// the pale blue-grey, the husky turns a sickly green. The App hands the cache its pet's look.
void test_each_pet_has_its_own_sick_colour() {
  std::vector<uint8_t> bytes = packOf({{"baby/idle0", kFur}});
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(bytes.data(), bytes.size()));
  {
    harness::Rig husky(false, false, false, &pack);  // the harness builds the husky's App
    TEST_ASSERT_EQUAL_HEX16(furTowards(178, 196, 110, 108), husky.images.getSick("baby/idle0", false)->pixels[0]);
  }
  ImageCache sausage(&pack);
  sausage.setSickLook(petTraits("sausage_dog").sick);
  TEST_ASSERT_EQUAL_HEX16(furTowards(166, 186, 196, 108), sausage.getSick("baby/idle0", false)->pixels[0]);
}

void test_a_sick_pet_eating_is_drawn_sick() {
  Rig r;
  r.baby.setMood(BabyMood::Sick);
  r.baby.setSick(true);
  r.baby.setPose(BabyPose::Eat);
  TEST_ASSERT_TRUE(r.drew(r.images.getSick("baby/eat0", false)));
}

void test_a_well_pet_eating_is_drawn_as_it_is() {
  Rig r;
  r.baby.setPose(BabyPose::Eat);
  TEST_ASSERT_TRUE(r.drew(r.images.get("baby/eat0")));
}

void test_the_arts_own_sick_loop_is_not_paled_twice() {
  Rig r;
  r.baby.setMood(BabyMood::Sick);
  r.baby.setSick(true);
  TEST_ASSERT_TRUE(r.drew(r.images.get("baby/sick0")));
}

void test_sick_at_night_is_paler_and_darker_and_kept_apart() {
  Rig r;
  const Image* day = r.images.getSick("baby/idle0", false);
  const Image* night = r.images.getSick("baby/idle0", true);
  TEST_ASSERT_TRUE(day != night);
  TEST_ASSERT_TRUE(day->pixels[0] != night->pixels[0]);
  TEST_ASSERT_EQUAL_PTR(day, r.images.getSick("baby/idle0", false));  // made once
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_sick_colour_keeps_the_ink_and_pales_the_fur);
  RUN_TEST(test_the_sick_colour_never_becomes_the_colour_key);
  RUN_TEST(test_each_pet_has_its_own_sick_colour);
  RUN_TEST(test_a_sick_pet_eating_is_drawn_sick);
  RUN_TEST(test_a_well_pet_eating_is_drawn_as_it_is);
  RUN_TEST(test_the_arts_own_sick_loop_is_not_paled_twice);
  RUN_TEST(test_sick_at_night_is_paler_and_darker_and_kept_apart);
  return UNITY_END();
}
