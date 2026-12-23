// Asset packs: reading the index and decoding run-length-encoded sprites.
#include <unity.h>

#include <cstdlib>

#include <cstring>
#include <utility>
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

// A pack laid out as art/pack/build_pack.py writes it: entries sorted by name, each blob 2-byte
// aligned. Pictures on both sides of the sounds, as in a real pack.
struct Entry {
  const char* name;
  int w, h;
  std::vector<uint8_t> blob;
};
std::vector<uint8_t> writePack(const std::vector<Entry>& entries) {
  std::vector<uint8_t> out = {'P', 'E', 'T', 'P', 1, 0, static_cast<uint8_t>(entries.size()), 0, 0, 0, 0, 0};
  size_t offset = 12 + 40 * entries.size();
  std::vector<uint8_t> data;
  for (const Entry& e : entries) {
    if (offset % 2) { ++offset; data.push_back(0); }
    uint8_t row[40] = {};
    std::strncpy(reinterpret_cast<char*>(row), e.name, 23);
    const uint32_t fields[] = {static_cast<uint32_t>(e.w), static_cast<uint32_t>(e.h)};
    row[24] = fields[0] & 0xFF; row[25] = fields[0] >> 8;
    row[26] = fields[1] & 0xFF; row[27] = fields[1] >> 8;
    for (int i = 0; i < 4; ++i) row[32 + i] = (offset >> (8 * i)) & 0xFF;
    for (int i = 0; i < 4; ++i) row[36 + i] = (e.blob.size() >> (8 * i)) & 0xFF;
    out.insert(out.end(), row, row + 40);
    data.insert(data.end(), e.blob.begin(), e.blob.end());
    offset += e.blob.size();
  }
  out.insert(out.end(), data.begin(), data.end());
  return out;
}
const std::vector<uint8_t> kGoldenRows(kGolden + 52, kGolden + 68);  // "test/a"'s run-length rows
std::vector<uint8_t> flashPack() {
  return writePack({{"a/pic", 5, 3, std::vector<uint8_t>{0xC0, 0xC0, 0xC0}},  // three empty rows, odd length
                    {"snd/x", 8000, 0, {1, 0, 2, 0, 3, 0}},
                    {"snd/y", 8000, 0, {4, 0}},
                    {"z/pic", 5, 3, kGoldenRows}});
}

// Like the Core2's pack partition: nothing to point at, bytes come by reading, and only a region
// asked for is mapped in. The map hands out a copy, so a pointer into anything else would show.
class FlashLike : public PackSource {
 public:
  explicit FlashLike(std::vector<uint8_t> bytes, bool canMap = true) : bytes_(std::move(bytes)), canMap_(canMap) {}
  size_t size() const override { return bytes_.size(); }
  bool read(size_t offset, void* dst, size_t n) const override {
    ++reads;
    if (offset > bytes_.size() || n > bytes_.size() - offset) return false;
    std::memcpy(dst, bytes_.data() + offset, n);
    return true;
  }
  const uint8_t* map(size_t offset, size_t n) override {
    maps.push_back({offset, n});
    if (!canMap_) return nullptr;
    mapped_.assign(bytes_.begin() + offset, bytes_.begin() + offset + n);
    return mapped_.data();
  }
  mutable int reads = 0;
  std::vector<std::pair<size_t, size_t>> maps;

 private:
  std::vector<uint8_t> bytes_, mapped_;
  bool canMap_;
};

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

void test_flash_pack_reads_each_picture_once_when_first_drawn() {
  FlashLike flash(flashPack());
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(flash));
  TEST_ASSERT_EQUAL_INT(4, pack.count());
  ImageCache cache(&pack);
  const int readsAfterOpen = flash.reads;
  const Image* img = cache.get("z/pic");
  TEST_ASSERT_NOT_NULL(img);
  const uint16_t expected[15] = {T, R, R, R, G, B, G, B, T, T, T, T, T, T, T};
  TEST_ASSERT_EQUAL_UINT16_ARRAY(expected, img->pixels.data(), 15);
  TEST_ASSERT_EQUAL_INT(readsAfterOpen + 1, flash.reads);
  cache.get("z/pic");  // cached: no second read
  TEST_ASSERT_EQUAL_INT(readsAfterOpen + 1, flash.reads);
  TEST_ASSERT_NOT_NULL(cache.get("a/pic"));
}

void test_flash_pack_maps_only_the_sounds() {
  const auto bytes = flashPack();
  FlashLike flash(bytes);
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(flash));
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(flash.maps.size()));
  // The span from the first sound's data to the end of the last: 6 + 2 bytes, after the 3-byte
  // picture and its alignment pad.
  const size_t firstSound = 12 + 40 * 4 + 3 + 1;
  TEST_ASSERT_EQUAL_UINT32(firstSound, flash.maps[0].first);
  TEST_ASSERT_EQUAL_UINT32(8, flash.maps[0].second);
  SoundClip x, y;
  TEST_ASSERT_TRUE(pack.findSound("snd/x", x));
  TEST_ASSERT_EQUAL_UINT32(3, x.samples);
  TEST_ASSERT_EQUAL_INT(8000, x.sampleRate);
  TEST_ASSERT_EQUAL_INT16(1, x.pcm[0]);
  TEST_ASSERT_EQUAL_INT16(3, x.pcm[2]);
  TEST_ASSERT_TRUE(pack.findSound("snd/y", y));
  TEST_ASSERT_EQUAL_INT16(4, y.pcm[0]);
  TEST_ASSERT_FALSE(pack.findSound("z/pic", y));  // a picture is not a sound
}

void test_flash_pack_without_its_sounds_still_draws() {
  FlashLike flash(flashPack(), /*canMap=*/false);
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(flash));
  SoundClip clip;
  TEST_ASSERT_FALSE(pack.findSound("snd/x", clip));  // silent, not a crash
  ImageCache cache(&pack);
  TEST_ASSERT_NOT_NULL(cache.get("z/pic"));
}

void test_flash_pack_rejects_an_index_past_its_end() {
  auto bytes = flashPack();
  bytes.resize(bytes.size() - 1);  // the last picture runs past the end
  FlashLike flash(bytes);
  SpritePack pack;
  TEST_ASSERT_FALSE(pack.open(flash));
  TEST_ASSERT_EQUAL_INT(0, pack.count());
}

// Four 5x3 pictures, 30 bytes each decoded.
std::vector<uint8_t> fourPictures() {
  return writePack({{"p/a", 5, 3, kGoldenRows}, {"p/b", 5, 3, kGoldenRows}, {"p/c", 5, 3, kGoldenRows},
                    {"p/d", 5, 3, kGoldenRows}});
}

void test_image_cache_trims_the_longest_unused_pictures_to_its_budget() {
  FlashLike flash(fourPictures());
  SpritePack pack;
  TEST_ASSERT_TRUE(pack.open(flash));
  ImageCache cache(&pack, /*budgetBytes=*/70);  // two pictures' worth
  cache.get("p/a");
  cache.get("p/b");
  const Image* c = cache.get("p/c");
  cache.get("p/a");  // a drawn again: now b is the longest unused
  TEST_ASSERT_EQUAL_UINT32(90, cache.bytes());
  cache.trim();  // between frames
  TEST_ASSERT_TRUE(cache.bytes() <= 70);
  const int reads = flash.reads;
  cache.get("p/a");  // the most recently drawn stays
  TEST_ASSERT_EQUAL_INT(reads, flash.reads);
  cache.get("p/b");  // dropped: read and decoded again, the same picture
  TEST_ASSERT_EQUAL_INT(reads + 1, flash.reads);
  const uint16_t expected[15] = {T, R, R, R, G, B, G, B, T, T, T, T, T, T, T};
  TEST_ASSERT_EQUAL_UINT16_ARRAY(expected, cache.get("p/b")->pixels.data(), 15);
  (void)c;
}

void test_image_cache_drops_nothing_mid_frame() {
  FlashLike flash(fourPictures());
  SpritePack pack;
  pack.open(flash);
  ImageCache cache(&pack, 70);
  const Image* a = cache.get("p/a");
  cache.get("p/b");
  cache.get("p/c");
  cache.get("p/d");  // over budget, but a frame may still be drawing a
  TEST_ASSERT_EQUAL_INT(4, static_cast<int>(cache.count()));
  TEST_ASSERT_EQUAL_PTR(a, cache.get("p/a"));
}

void test_image_cache_without_a_budget_keeps_everything() {
  FlashLike flash(fourPictures());
  SpritePack pack;
  pack.open(flash);
  ImageCache cache(&pack, 0);
  for (const char* n : {"p/a", "p/b", "p/c", "p/d"}) cache.get(n);
  cache.getNight("p/a");
  cache.trim();
  TEST_ASSERT_EQUAL_INT(5, static_cast<int>(cache.count()));
  TEST_ASSERT_EQUAL_UINT32(150, cache.bytes());
  cache.clear();
  TEST_ASSERT_EQUAL_UINT32(0, cache.bytes());
}

// From the soak (#42): small pictures sat in the ESP32's internal RAM. Every picture's pixels,
// decoded, recoloured or dropped, go through PixelMemory, which the Core2 points at PSRAM; when
// that memory is full a picture still gets plain memory rather than failing.
namespace {
size_t hookBytes = 0;
int hookAllocs = 0, hookFrees = 0;
bool hookFull = false;
}  // namespace

void test_picture_pixels_use_the_platforms_memory() {
  auto* const oldAlloc = PixelMemory::allocate;
  auto* const oldFree = PixelMemory::release;
  hookBytes = 0, hookAllocs = 0, hookFrees = 0, hookFull = false;
  PixelMemory::allocate = [](size_t n) -> void* {
    if (hookFull) return nullptr;
    hookBytes += n;
    ++hookAllocs;
    return std::malloc(n);
  };
  PixelMemory::release = [](void* p) {
    if (p) ++hookFrees;
    std::free(p);
  };
  {
    SpritePack pack;
    pack.open(kGolden, sizeof kGolden);
    ImageCache cache(&pack);
    const Image* a = cache.get("test/a");
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_EQUAL_INT(1, hookAllocs);
    TEST_ASSERT_EQUAL_size_t(a->pixels.size() * sizeof(uint16_t), hookBytes);
    TEST_ASSERT_NOT_NULL(cache.getNight("test/a"));  // a recoloured copy: its own pixels, the same way
    TEST_ASSERT_EQUAL_INT(2, hookAllocs);
    hookFull = true;                                  // that memory full: plain memory instead
    TEST_ASSERT_NOT_NULL(cache.getSick("test/a", false));
    TEST_ASSERT_EQUAL_UINT16(sickColour(R, tuning::kSausageDogSick), cache.getSick("test/a", false)->pixels[1]);
    cache.clear();
    TEST_ASSERT_EQUAL_INT(3, hookFrees);              // all three released through the hook
  }
  PixelMemory::allocate = oldAlloc;
  PixelMemory::release = oldFree;
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_opens_and_finds_the_golden_sprite);
  RUN_TEST(test_decodes_skip_run_literal_and_end);
  RUN_TEST(test_rejects_bad_headers);
  RUN_TEST(test_corrupt_rows_fail_instead_of_overrunning);
  RUN_TEST(test_image_cache_decodes_once);
  RUN_TEST(test_flash_pack_reads_each_picture_once_when_first_drawn);
  RUN_TEST(test_flash_pack_maps_only_the_sounds);
  RUN_TEST(test_flash_pack_without_its_sounds_still_draws);
  RUN_TEST(test_flash_pack_rejects_an_index_past_its_end);
  RUN_TEST(test_image_cache_trims_the_longest_unused_pictures_to_its_budget);
  RUN_TEST(test_image_cache_drops_nothing_mid_frame);
  RUN_TEST(test_image_cache_without_a_budget_keeps_everything);
  RUN_TEST(test_picture_pixels_use_the_platforms_memory);
  return UNITY_END();
}
