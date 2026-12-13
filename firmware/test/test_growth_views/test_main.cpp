// The views follow the growth stage (BabyView::setGrowth): a teen draws the pack's "teen/..." art
// and its points, a pack without teen art keeps the baby's, and the fetch placement re-measures.
#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "../support/AppHarness.h"
#include "petcore/BabyView.h"
#include "petcore/FetchScene.h"
#include "petcore/HomeView.h"
#include "petcore/Sprites.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
struct Entry {
  std::string name;
  int w, h, ox, oy;
};

// A pack index with no pixels: enough for lookups by name (sizes, offsets and points), which is
// all the growth switch reads. Layout as written by art/pack/build_pack.py.
std::vector<uint8_t> packOf(const std::vector<Entry>& entries) {
  std::vector<uint8_t> b = {'P', 'E', 'T', 'P', 1, 0, static_cast<uint8_t>(entries.size()), 0, 0, 0, 0, 0};
  const uint32_t end = static_cast<uint32_t>(12 + 40 * entries.size());
  auto u16 = [&](int v) { b.push_back(v & 0xFF), b.push_back((v >> 8) & 0xFF); };
  auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back((v >> (8 * i)) & 0xFF); };
  for (const Entry& e : entries) {
    char name[24] = {};
    std::strncpy(name, e.name.c_str(), sizeof name - 1);
    b.insert(b.end(), name, name + sizeof name);
    u16(e.w), u16(e.h), u16(e.ox), u16(e.oy);
    u32(end), u32(0);
  }
  return b;
}

// A baby and (optionally) a teen: an idle frame each, a head box and a grab point, the teen's
// bigger and further out.
std::vector<Entry> art(bool withTeen) {
  std::vector<Entry> e = {
      {"baby/idle0", 60, 40, -30, -40}, {"baby/@headbox0", 1, 1, 10, -40}, {"baby/@headbox1", 1, 1, 30, -20},
      {"baby/@grab", 1, 1, 34, -6},
  };
  if (withTeen) {
    e.insert(e.end(), {{"teen/idle0", 100, 70, -50, -70}, {"teen/@headbox0", 1, 1, 20, -70},
                       {"teen/@headbox1", 1, 1, 50, -36}, {"teen/@grab", 1, 1, 58, -8}});
  }
  return e;
}

struct Views {
  std::vector<uint8_t> bytes;
  SpritePack pack;
  ImageCache images{&pack};
  harness::FakeDisplay display;
  HomeView home{display, images};
  explicit Views(bool withTeen) : bytes(packOf(art(withTeen))) { TEST_ASSERT_TRUE(pack.open(bytes.data(), bytes.size())); }
};
}  // namespace

void test_a_baby_draws_the_baby_art() {
  Views v(true);
  BabyView baby(v.display, v.images, v.home);
  TEST_ASSERT_EQUAL_STRING("baby", baby.artGroup());
  TEST_ASSERT_EQUAL_INT(20, baby.headBox().w);
}

void test_a_teen_draws_the_teen_art_and_its_points() {
  Views v(true);
  BabyView baby(v.display, v.images, v.home);
  baby.setGrowth(Growth::Teen);
  TEST_ASSERT_EQUAL_STRING("teen", baby.artGroup());
  TEST_ASSERT_EQUAL_INT(30, baby.headBox().w);  // the teen's head box, measured again
  TEST_ASSERT_EQUAL_INT(34, baby.headBox().h);
  TEST_ASSERT_TRUE(baby.bounds().w >= 100);    // and its bigger frame
  const FetchBody body = FetchScene::bodyFrom(v.images, baby);
  TEST_ASSERT_EQUAL_FLOAT(58.0f, body.grabX);  // the ball is picked up where the teen's jaws are
}

void test_without_teen_art_a_teen_keeps_the_baby_art() {
  Views v(false);
  BabyView baby(v.display, v.images, v.home);
  baby.setGrowth(Growth::Teen);
  TEST_ASSERT_EQUAL_STRING("baby", baby.artGroup());
  TEST_ASSERT_TRUE(baby.available());
  TEST_ASSERT_EQUAL_FLOAT(34.0f, FetchScene::bodyFrom(v.images, baby).grabX);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_baby_draws_the_baby_art);
  RUN_TEST(test_a_teen_draws_the_teen_art_and_its_points);
  RUN_TEST(test_without_teen_art_a_teen_keeps_the_baby_art);
  return UNITY_END();
}
