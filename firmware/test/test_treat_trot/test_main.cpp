// A missed treat is fetched (docs/design.md, "Treats"): out of reach, the pet trots over, bites it
// up where it lies and trots home; within reach it eats it in place. From the device: a missed treat
// vanished off the floor across the room while the pet ate on its spot, which read as a teleport.
#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "../support/AppHarness.h"
#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Sprites.h"
#include "petcore/TreatTrot.h"

using namespace petcore;
using State = TreatTrot::State;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;

FetchBody body() {
  FetchBody b;
  b.homeX = 160.0f;
  b.grabX = 60.0f;  // its jaws 60 px ahead of its feet, facing right
  b.grabS = 0.25f;
  return b;
}

// Runs it to the bite; returns how many bites it reported on the way (should be 1).
int toBite(TreatTrot& t) {
  int bites = 0;
  for (int i = 0; i < 600 && t.state() != State::Chew; ++i) bites += t.update(kDt);
  return bites;
}
}  // namespace

void test_a_treat_within_reach_is_eaten_where_it_lies() {
  TreatTrot t;
  TEST_ASSERT_FALSE(t.start(220.0f + tuning::kTreatReachPx - 1.0f, body(), 220.0f, 130.0f));
  TEST_ASSERT_FALSE(t.active());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.offsetX());
}

void test_out_of_reach_ahead_it_trots_over_with_its_jaws_over_the_treat() {
  TreatTrot t;
  TEST_ASSERT_TRUE(t.start(300.0f, body(), 220.0f, 130.0f));
  TEST_ASSERT_TRUE(t.running());
  TEST_ASSERT_EQUAL_INT(1, t.facing());
  TEST_ASSERT_EQUAL_INT(1, toBite(t));
  TEST_ASSERT_EQUAL_FLOAT(300.0f, body().homeX + t.offsetX() + body().grabX);  // jaws on the treat
}

void test_behind_it_turns_round_and_trots_the_other_way() {
  TreatTrot t;
  TEST_ASSERT_TRUE(t.start(40.0f, body(), 220.0f, 130.0f));
  TEST_ASSERT_EQUAL_INT(-1, t.facing());  // mirrored, its jaws on the left
  toBite(t);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, body().homeX + t.offsetX() - body().grabX);
}

// From the first recording: a treat between its jaws and its feet had it run backwards.
void test_a_treat_under_its_body_has_it_shuffle_back_never_run_backwards() {
  TreatTrot t;
  TEST_ASSERT_TRUE(t.start(180.0f, body(), 220.0f, 130.0f));  // 40 px behind its jaws, ahead of its tail
  TEST_ASSERT_EQUAL_INT(1, t.facing());  // still facing it: the shorter way back
  TEST_ASSERT_TRUE(t.backing());
  TEST_ASSERT_FALSE(t.running());       // the standing pose, not the run
  toBite(t);
  TEST_ASSERT_EQUAL_FLOAT(180.0f, body().homeX + t.offsetX() + body().grabX);
}

void test_whenever_it_runs_it_runs_head_first() {
  for (float x = 0.0f; x <= 320.0f; x += 5.0f) {
    TreatTrot t;
    if (!t.start(x, body(), 220.0f, 130.0f)) continue;
    float last = t.offsetX();
    for (int i = 0; i < 900 && t.active(); ++i) {
      t.update(kDt);
      const float moved = t.offsetX() - last;
      if (t.running() && moved != 0.0f) TEST_ASSERT_TRUE(moved * static_cast<float>(t.facing()) > 0.0f);
      last = t.offsetX();
    }
  }
}

void test_it_bites_once_then_chews_and_trots_home_to_its_spot() {
  TreatTrot t;
  t.start(300.0f, body(), 220.0f, 130.0f);
  int bites = toBite(t);
  bool turned = false;
  for (int i = 0; i < 600 && t.active(); ++i) {
    bites += t.update(kDt);
    if (t.state() == State::Home) turned = turned || t.facing() == -1;
  }
  TEST_ASSERT_EQUAL_INT(1, bites);
  TEST_ASSERT_TRUE(turned);                     // it faced home on the way back
  TEST_ASSERT_FALSE(t.active());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.offsetX());   // back on its spot...
  TEST_ASSERT_EQUAL_INT(1, t.facing());         // ...facing the way it always does
}

void test_it_never_moves_more_than_its_speed_in_a_frame() {
  TreatTrot t;
  t.start(5.0f, body(), 220.0f, 130.0f);
  float last = t.offsetX();
  for (int i = 0; i < 900 && t.active(); ++i) {
    t.update(kDt);
    TEST_ASSERT_TRUE(std::fabs(t.offsetX() - last) <= 220.0f * kDt + 0.01f);  // a trot, no jumps
    last = t.offsetX();
  }
  TEST_ASSERT_FALSE(t.active());
}

void test_reset_puts_it_straight_back_on_its_spot() {
  TreatTrot t;
  t.start(300.0f, body(), 220.0f, 130.0f);
  for (int i = 0; i < 10; ++i) t.update(kDt);
  TEST_ASSERT_TRUE(t.offsetX() > 0.0f);
  t.reset();
  TEST_ASSERT_FALSE(t.active());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.offsetX());
  TEST_ASSERT_EQUAL_INT(1, t.facing());
}

// From the device-path check: eating turned to face a treat on its left, the same picture flipped,
// and the device's dirty regions didn't redraw it (one frame showed it still facing right).
namespace {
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
}  // namespace

void test_eating_turned_the_other_way_is_redrawn() {
  std::vector<uint8_t> bytes = packOf({"baby/idle0", "baby/eat0"});
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(bytes.data(), bytes.size()));
  ImageCache images{&pack};
  harness::FakeDisplay display;
  HomeView home{display, images};
  BabyView baby{display, images, home};
  baby.setPose(BabyPose::Eat);
  baby.setTravel(-40.0f, 1);  // off its spot: its box already covers either facing
  for (int i = 0; i < 3; ++i) {
    baby.update(kDt, false);
    DirtyRects d;
    baby.addDirty(d);
  }
  baby.setTravel(-40.0f, -1);  // turns to the treat on its left: the same picture, mirrored
  baby.update(kDt, false);
  DirtyRects d;
  baby.addDirty(d);
  TEST_ASSERT_TRUE(d.count() > 0);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_treat_within_reach_is_eaten_where_it_lies);
  RUN_TEST(test_out_of_reach_ahead_it_trots_over_with_its_jaws_over_the_treat);
  RUN_TEST(test_behind_it_turns_round_and_trots_the_other_way);
  RUN_TEST(test_a_treat_under_its_body_has_it_shuffle_back_never_run_backwards);
  RUN_TEST(test_whenever_it_runs_it_runs_head_first);
  RUN_TEST(test_it_bites_once_then_chews_and_trots_home_to_its_spot);
  RUN_TEST(test_it_never_moves_more_than_its_speed_in_a_frame);
  RUN_TEST(test_reset_puts_it_straight_back_on_its_spot);
  RUN_TEST(test_eating_turned_the_other_way_is_redrawn);
  return UNITY_END();
}
