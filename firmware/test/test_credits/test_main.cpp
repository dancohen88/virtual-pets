// The credits screen (GitHub issue #7): a hidden single-tap knock C, C, C, A within 3 s opens it,
// a tap closes it, and it carries BigSoundBank's required line exactly as written.
#include <unity.h>

#include <string>

#include "../support/AppHarness.h"
#include "petcore/Credits.h"
#include "petcore/Knock.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {
const char* const kExactLine = "Additional sounds: Joseph SARDIN - BigSoundBank.com";

// Tap C, C, C, A with `gap` frames between taps.
void knock(harness::Rig& r, int gap) {
  r.pressC();
  r.tick(gap);
  r.pressC();
  r.tick(gap);
  r.pressC();
  r.tick(gap);
  r.pressA();
}
}  // namespace

// ---- the knock detector

void test_knock_completes_only_in_order_and_in_time() {
  const int pattern[3] = {2, 2, 0};
  Knock k(pattern, 3, 10);
  TEST_ASSERT_FALSE(k.update(2));
  TEST_ASSERT_FALSE(k.update(-1));
  TEST_ASSERT_FALSE(k.update(2));
  TEST_ASSERT_TRUE(k.update(0));
  TEST_ASSERT_FALSE(k.update(0));  // done: the knock starts over

  TEST_ASSERT_FALSE(k.update(2));
  TEST_ASSERT_FALSE(k.update(1));  // a wrong tap starts over...
  TEST_ASSERT_FALSE(k.update(2));  // ...and the first C of a fresh knock
  TEST_ASSERT_FALSE(k.update(2));
  TEST_ASSERT_TRUE(k.update(0));

  TEST_ASSERT_FALSE(k.update(2));
  TEST_ASSERT_FALSE(k.update(2));
  for (int i = 0; i < 12; ++i) k.update(-1);  // too slow
  TEST_ASSERT_FALSE(k.update(0));
}

// ---- the words

void test_the_bigsoundbank_line_is_exact() {
  TEST_ASSERT_EQUAL_STRING(kExactLine, kBigSoundBankLine);
  bool found = false;
  for (int p = 0; p < credits::pageCount(); ++p) {
    for (const std::string& para : credits::paragraphs(p)) found = found || para == kExactLine;
  }
  TEST_ASSERT_TRUE(found);
}

void test_the_game_name_and_licences_are_on_the_first_page() {
  const std::vector<std::string> first = credits::paragraphs(0);
  TEST_ASSERT_EQUAL_STRING("Virtual Pets", first[0].c_str());
  bool code = false, art = false;
  for (const std::string& s : first) {
    code = code || s == "Code: MIT";
    art = art || s == "Art: CC BY-NC 4.0";
  }
  TEST_ASSERT_TRUE(code);
  TEST_ASSERT_TRUE(art);
}

void test_wrapped_text_is_readable_and_keeps_the_words() {
  for (int p = 0; p < credits::pageCount(); ++p) {
    const std::vector<credits::Line> lines = credits::layout(p, 320);
    for (const credits::Line& l : lines) {
      TEST_ASSERT_TRUE(l.size >= 2 || l.text.empty());  // size 1 is 1 mm tall
      TEST_ASSERT_TRUE(static_cast<int>(l.text.size()) * 6 * l.size <= 320 - 2 * credits::kMarginPx);
    }
    // Wrapped lines of a paragraph rejoin, with spaces, to the paragraph as written.
    const std::vector<std::string> paras = credits::paragraphs(p);
    for (size_t i = 0; i < paras.size(); ++i) {
      std::string joined;
      for (const credits::Line& l : lines) {
        if (l.paragraph != static_cast<int>(i) || l.text.empty()) continue;
        joined += (joined.empty() ? "" : " ") + l.text;
      }
      TEST_ASSERT_EQUAL_STRING(paras[i].c_str(), joined.c_str());
    }
  }
}

// ---- through the App

void test_the_knock_opens_the_credits_and_a_tap_closes_them() {
  harness::Rig r;
  TEST_ASSERT_FALSE(r.app->creditsOpen());
  knock(r, 10);
  TEST_ASSERT_TRUE(r.app->creditsOpen());
  TEST_ASSERT_FALSE(r.app->panelOpen());  // the closing A didn't open the care panel
  r.tick(2);
  TEST_ASSERT_TRUE(r.display.drew("Virtual Pets"));
  TEST_ASSERT_TRUE(r.display.drew("Code: MIT"));
  TEST_ASSERT_TRUE(r.display.drew("Art: CC BY-NC 4.0"));
  TEST_ASSERT_TRUE(r.display.minTextSize >= 2);
  // The BigSoundBank line, as it is wrapped onto the screen, reads back as the exact line.
  std::string joined;
  for (const credits::Line& l : credits::layout(0, 320)) {
    if (l.paragraph == 5) joined += (joined.empty() ? "" : " ") + l.text;
  }
  TEST_ASSERT_EQUAL_STRING(kExactLine, joined.c_str());
  r.tapAt(100, 100);
  TEST_ASSERT_FALSE(r.app->creditsOpen());
  r.tick(2);
  TEST_ASSERT_FALSE(r.display.drew("Virtual Pets"));  // back to the pet, redrawn whole: the clock's pill
  bool clock = false;
  for (const std::string& t : r.display.text) clock = clock || t.find(':') != std::string::npos;
  TEST_ASSERT_TRUE(clock);
}

void test_c_turns_to_the_next_page_and_b_closes() {
  harness::Rig r;
  knock(r, 10);
  r.tick(2);
  TEST_ASSERT_FALSE(r.display.drew("Every clip and its licence: CREDITS.md in the project repo"));
  r.pressC();
  r.tick(1);
  TEST_ASSERT_TRUE(r.app->creditsOpen());
  TEST_ASSERT_FALSE(r.display.drew("Code: MIT"));
  TEST_ASSERT_TRUE(r.display.text.size() > 2);  // the second page
  r.input.next.b = true;
  r.tick();
  TEST_ASSERT_FALSE(r.app->creditsOpen());
}

void test_a_slow_or_wrong_sequence_does_not_open_them() {
  harness::Rig slow;
  knock(slow, 40);  // 3 gaps of 40 frames: well over 3 s
  TEST_ASSERT_FALSE(slow.app->creditsOpen());

  harness::Rig selfTest;  // the hardware self-test's knock, A, C, A, C
  selfTest.pressA();
  selfTest.tick(5);
  selfTest.pressC();
  selfTest.tick(5);
  selfTest.pressA();
  selfTest.tick(5);
  selfTest.pressC();
  TEST_ASSERT_FALSE(selfTest.app->creditsOpen());
}

void test_the_credits_dont_change_the_pet() {
  harness::Rig a, b;
  knock(a, 10);
  TEST_ASSERT_TRUE(a.app->creditsOpen());
  a.tick(120);
  b.tick(120 + 34);  // the same number of frames, with no credits
  TEST_ASSERT_EQUAL_FLOAT(b.life.pet().state().needs[Need::Hunger], a.life.pet().state().needs[Need::Hunger]);
  TEST_ASSERT_EQUAL_INT64(b.life.localTimeMs(), a.life.localTimeMs());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_knock_completes_only_in_order_and_in_time);
  RUN_TEST(test_the_bigsoundbank_line_is_exact);
  RUN_TEST(test_the_game_name_and_licences_are_on_the_first_page);
  RUN_TEST(test_wrapped_text_is_readable_and_keeps_the_words);
  RUN_TEST(test_the_knock_opens_the_credits_and_a_tap_closes_them);
  RUN_TEST(test_c_turns_to_the_next_page_and_b_closes);
  RUN_TEST(test_a_slow_or_wrong_sequence_does_not_open_them);
  RUN_TEST(test_the_credits_dont_change_the_pet);
  return UNITY_END();
}
