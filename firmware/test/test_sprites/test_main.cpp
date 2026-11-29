// Asset packs: reading the index and decoding run-length-encoded sprites.
#include <unity.h>

#include <cstring>
#include <vector>

#include "petcore/Sprites.h"

using namespace petcore;

void setUp() {}
void tearDown() {}

namespace {

constexpr uint16_t R = 0xF800, G = 0x07E0, B = 0x001F, T = kTransparent;

// Written by art/pack/build_pack.py (write_pack) for one 5x3 sprite "test/a", anchor offset
// (-2, -3), rows:  . R R R G  /  B G B . .  /  . . . . .   (. = transparent)
// A contract test: if the Python encoder and this decoder ever disagree, this fails.
const uint8_t kGolden[] = {
    0x50, 0x45, 0x54, 0x50, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x74, 0x65, 0x73,
    0x74, 0x2F, 0x61, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x03, 0x00, 0xFE, 0xFF, 0xFD, 0xFF, 0x34,
    0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x42, 0x00, 0xF8, 0x80, 0xE0, 0x07, 0x82,
    0x1F, 0x00, 0xE0, 0x07, 0x1F, 0x00, 0xC0, 0xC0};

std::vector<uint8_t> golden() { return std::vector<uint8_t>(kGolden, kGolden + sizeof kGolden); }

}  // namespace

void test_opens_and_finds_the_golden_sprite() {
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(kGolden, sizeof kGolden));
  TEST_ASSERT_EQUAL_INT(1, pack.count());
  Sprite s;
  TEST_ASSERT_TRUE(pack.find("test/a", s));
  TEST_ASSERT_EQUAL_INT(5, s.w);
  TEST_ASSERT_EQUAL_INT(3, s.h);
  TEST_ASSERT_EQUAL_INT(-2, s.ox);
  TEST_ASSERT_EQUAL_INT(-3, s.oy);
  TEST_ASSERT_FALSE(pack.find("test/b", s));
  TEST_ASSERT_FALSE(pack.find("test", s));  // a prefix is not a match
}

void test_decodes_skip_run_literal_and_end() {
  SpritePack pack;
  pack.open(kGolden, sizeof kGolden);
  Sprite s;
  pack.find("test/a", s);
  uint16_t px[15];
  TEST_ASSERT_TRUE(decodeSprite(s, px));
  const uint16_t expected[15] = {T, R, R, R, G, B, G, B, T, T, T, T, T, T, T};
  TEST_ASSERT_EQUAL_UINT16_ARRAY(expected, px, 15);
}

void test_rejects_bad_headers() {
  SpritePack pack;
  auto bytes = golden();
  bytes[0] = 'X';  // magic
  TEST_ASSERT_FALSE(pack.open(bytes.data(), bytes.size()));
  bytes = golden();
  bytes[4] = 2;  // a future version
  TEST_ASSERT_FALSE(pack.open(bytes.data(), bytes.size()));
  bytes = golden();
  bytes[6] = 9;  // more entries than the file holds
  TEST_ASSERT_FALSE(pack.open(bytes.data(), bytes.size()));
  TEST_ASSERT_FALSE(pack.open(kGolden, sizeof kGolden - 1));  // data runs past the end
  TEST_ASSERT_EQUAL_INT(0, pack.count());
}

void test_corrupt_rows_fail_instead_of_overrunning() {
  SpritePack pack;
  pack.open(kGolden, sizeof kGolden);
  Sprite s;
  pack.find("test/a", s);
  uint16_t px[15];

  Sprite truncated = s;
  truncated.size = 5;  // stops mid-run
  TEST_ASSERT_FALSE(decodeSprite(truncated, px));

  auto bytes = golden();
  bytes[52] = 0x05;  // first op: SKIP 6 in a 5-wide row
  Sprite overrun = s;
  overrun.data = bytes.data() + 52;
  TEST_ASSERT_FALSE(decodeSprite(overrun, px));
}

void test_image_cache_decodes_once() {
  SpritePack pack;
  pack.open(kGolden, sizeof kGolden);
  ImageCache cache(&pack);
  TEST_ASSERT_TRUE(cache.available());
  const Image* a = cache.get("test/a");
  TEST_ASSERT_NOT_NULL(a);
  TEST_ASSERT_EQUAL_PTR(a, cache.get("test/a"));
  TEST_ASSERT_EQUAL_UINT16(R, a->pixels[1]);
  TEST_ASSERT_NULL(cache.get("nope"));

  ImageCache none(nullptr);
  TEST_ASSERT_FALSE(none.available());
  TEST_ASSERT_NULL(none.get("test/a"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_opens_and_finds_the_golden_sprite);
  RUN_TEST(test_decodes_skip_run_literal_and_end);
  RUN_TEST(test_rejects_bad_headers);
  RUN_TEST(test_corrupt_rows_fail_instead_of_overrunning);
  RUN_TEST(test_image_cache_decodes_once);
  return UNITY_END();
}
