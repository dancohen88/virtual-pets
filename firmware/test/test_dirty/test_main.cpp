// Dirty rectangles: clipping, merging and cutting into buffer-sized tiles.
#include <unity.h>

#include "petcore/Dirty.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
int totalArea(const Rect* t, int n) {
  int a = 0;
  for (int i = 0; i < n; ++i) a += t[i].area();
  return a;
}
}  // namespace

void test_full_screen_becomes_strips_that_fit() {
  DirtyRects d;
  d.addFull();
  Rect t[32];
  const int n = d.tiles(320, 240, 320 * 60, t, 32);
  TEST_ASSERT_EQUAL_INT(4, n);
  TEST_ASSERT_EQUAL_INT(320 * 240, totalArea(t, n));
  for (int i = 0; i < n; ++i) TEST_ASSERT_LESS_OR_EQUAL(320 * 60, t[i].area());
}

void test_overlapping_and_near_rects_merge() {
  DirtyRects d;
  d.add({10, 10, 50, 50});
  d.add({55, 20, 50, 50});    // overlaps the first
  d.add({110, 20, 20, 20});   // 5 px from the merged box: near enough to merge
  d.add({250, 200, 20, 20});  // far away: stays separate
  Rect t[32];
  const int n = d.tiles(320, 240, 100000, t, 32);
  TEST_ASSERT_EQUAL_INT(2, n);
}

void test_clipped_to_the_screen() {
  DirtyRects d;
  d.add({-20, 230, 60, 40});
  Rect t[4];
  const int n = d.tiles(320, 240, 100000, t, 4);
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_INT(0, t[0].x);
  TEST_ASSERT_EQUAL_INT(230, t[0].y);
  TEST_ASSERT_EQUAL_INT(40, t[0].w);
  TEST_ASSERT_EQUAL_INT(10, t[0].h);
}

void test_too_many_rects_fold_into_one() {
  DirtyRects d;
  for (int i = 0; i < 40; ++i) d.add({i * 7, i * 5, 3, 3});
  TEST_ASSERT_LESS_OR_EQUAL(DirtyRects::kMax, d.count());
}

void test_transformed_bounds_of_a_rotated_image() {
  // A 20x40 image pivoted at its centre, turned 90 degrees, is 40 wide and 20 tall.
  const Rect r = transformedBounds(100, 100, 20, 40, 10, 20, 90, 1, 1, 0);
  TEST_ASSERT_INT_WITHIN(1, 80, r.x);
  TEST_ASSERT_INT_WITHIN(1, 90, r.y);
  TEST_ASSERT_INT_WITHIN(2, 40, r.w);
  TEST_ASSERT_INT_WITHIN(2, 20, r.h);
}

void test_changes_under_a_cover_are_hidden_but_not_what_sticks_out() {
  DirtyRects d;
  d.add({60, 60, 50, 50});    // wholly beneath: gone
  d.add({290, 80, 30, 100});  // sticks out on the right: 20 px stay
  d.add({0, 0, 10, 10});      // clear of it: untouched
  d.hideUnder({20, 20, 280, 200});
  Rect t[8];
  TEST_ASSERT_EQUAL_INT(2, d.tiles(320, 240, 100000, t, 8));
  TEST_ASSERT_EQUAL_INT(20 * 100 + 10 * 10, t[0].area() + t[1].area());
  d.clear();
  d.addFull();
  d.hideUnder({20, 20, 280, 200});
  TEST_ASSERT_TRUE(d.full());  // a full redraw draws the cover too
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_full_screen_becomes_strips_that_fit);
  RUN_TEST(test_overlapping_and_near_rects_merge);
  RUN_TEST(test_clipped_to_the_screen);
  RUN_TEST(test_too_many_rects_fold_into_one);
  RUN_TEST(test_transformed_bounds_of_a_rotated_image);
  RUN_TEST(test_changes_under_a_cover_are_hidden_but_not_what_sticks_out);
  return UNITY_END();
}
