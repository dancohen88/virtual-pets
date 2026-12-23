// Every number and line drawn in a pill (petcore/Pill.h) fits inside it: the words' ink stays
// within the pill's rounded inside, clear of its 2 px rim, for every minute the clock can show,
// every count the treat badge can show, and every hint. Checked from what is actually drawn (the
// fills and the text's place), so a change of size, padding or font size is checked too.
#include <unity.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "petcore/Pill.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
const uint16_t kInk = rgb565(60, 35, 20);

// Records the fills and the text, as a device would draw them.
struct Probe : Display {
  struct Ellipse { int cx, cy, rx, ry; uint16_t c; };
  struct Box { int x, y, w, h; uint16_t c; };
  struct Text { int x, y; std::string s; int size; };
  std::vector<Ellipse> ellipses;
  std::vector<Box> boxes;
  std::vector<Text> texts;
  int width() const override { return 320; }
  int height() const override { return 240; }
  void beginFrame(uint16_t) override {}
  void fillRect(int x, int y, int w, int h, uint16_t c) override { boxes.push_back({x, y, w, h, c}); }
  void drawRect(int, int, int, int, uint16_t) override {}
  void fillEllipse(int cx, int cy, int rx, int ry, uint16_t c) override { ellipses.push_back({cx, cy, rx, ry, c}); }
  void fillTriangle(int, int, int, int, int, int, uint16_t) override {}
  void drawLine(int, int, int, int, uint16_t) override {}
  void drawText(int x, int y, const char* t, uint16_t, int size) override { texts.push_back({x, y, t, size}); }
  void drawImage(const uint16_t*, int, int, float, float, float, float, float, float, float) override {}
  void shadeEllipse(int, int, int, int, float) override {}
  void shadeRect(int, int, int, int, float) override {}
  void setClip(int, int, int, int) override {}
  void clearClip() override {}
  void endFrame() override {}
  void setBrightness(uint8_t) override {}

  // Inside the pill's fill (any non-ink fill shape), at least `margin` px in from its edge.
  bool inside(int px, int py, int margin) const {
    for (const Ellipse& e : ellipses) {
      if (e.c == kInk) continue;
      const float dx = static_cast<float>(px - e.cx), dy = static_cast<float>(py - e.cy);
      if (std::sqrt(dx * dx + dy * dy) <= static_cast<float>(e.rx - margin)) return true;
    }
    for (const Box& b : boxes) {
      if (b.c == kInk) continue;
      if (px >= b.x + margin && px < b.x + b.w - margin && py >= b.y + margin && py < b.y + b.h - margin) return true;
    }
    return false;
  }
};

// The ink box of a line in Font0 (5 x 7 glyphs, descenders in row 8): every corner must be inside.
void assertFits(const Probe& d, const char* what, int margin = 1) {
  TEST_ASSERT_EQUAL_MESSAGE(1, static_cast<int>(d.texts.size()), what);
  const Probe::Text& t = d.texts[0];
  bool descender = false;
  for (char c : t.s) descender = descender || std::strchr("gjpqy", c);
  const int left = t.x, right = t.x + static_cast<int>(t.s.size()) * 6 * t.size - t.size - 1;
  const int top = t.y, bottom = t.y + (descender ? 8 : 7) * t.size - 1;
  char msg[96];
  std::snprintf(msg, sizeof msg, "\"%s\" (%s) runs into its pill's edge", t.s.c_str(), what);
  for (int x : {left, right}) {
    for (int y : {top, bottom}) TEST_ASSERT_TRUE_MESSAGE(d.inside(x, y, margin), msg);
  }
}
}  // namespace

void test_every_minute_of_the_day_fits_the_clock_pill() {
  for (int m = 0; m < 24 * 60; ++m) {
    Probe d;
    const int w = drawClockPill(d, m);
    assertFits(d, "clock");
    TEST_ASSERT_TRUE(2 + w <= 90);  // clear of the room's window, whatever the hour
  }
}

void test_every_treat_count_fits_its_badge() {
  for (int n = 0; n <= 99; ++n) {
    Probe d;
    drawCountBadge(d, 100, 100, n);
    assertFits(d, "badge", 0);  // a one-digit circle: the glyph box's corner just inside (the glyphs round off there)
  }
}

void test_every_hint_fits_its_pill() {
  for (const char* s : {"Tap the bowl", "Flick it up!", "Scrub the pet", "Tap the jug to rinse", "Shake to dry off",
                        "Not sleepy yet!", "Stroke me!", "Shh... it's asleep", "Had its medicine", "Still eating!",
                        "No treats till morning", "Already in the bath", "Feed", "Treat", "Pet", "Sleep", "Bath",
                        "More", "Medicine"}) {
    Probe d;
    drawPill(d, 10, 10, s);
    assertFits(d, s);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_minute_of_the_day_fits_the_clock_pill);
  RUN_TEST(test_every_treat_count_fits_its_badge);
  RUN_TEST(test_every_hint_fits_its_pill);
  return UNITY_END();
}
