// The care panel's rules (docs/design.md, "Needs you can see (slice 6)"): it opens on the most
// urgent need, A/C step along and wrap round, and left alone it tucks itself away.
#include <unity.h>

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
  TEST_ASSERT_EQUAL(kBath, m.selected());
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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_it_opens_on_the_most_urgent_need);
  RUN_TEST(test_treat_is_never_the_most_urgent_and_ties_go_to_the_first);
  RUN_TEST(test_a_and_c_step_along_and_wrap_round);
  RUN_TEST(test_left_alone_it_tucks_itself_away_and_pressing_keeps_it_up);
  return UNITY_END();
}
