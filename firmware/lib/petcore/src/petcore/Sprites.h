#pragma once
// Sprites from a pet's asset pack (built by art/pack/build_pack.py; the format is described
// there). The pack is one read-only block of bytes, reached through a PackSource: in the
// simulator and tests a block in memory, on the Core2 its own flash partition. Nothing here
// copies or owns the pack; only its index is copied, and each picture's bytes as it is decoded.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "petcore/Tuning.h"
#include "petcore/Platform.h"  // kTransparent

namespace petcore {

struct Sprite {
  int w = 0, h = 0;
  int ox = 0, oy = 0;  // top-left corner relative to the sprite's anchor (e.g. the egg's base)
  const uint8_t* data = nullptr;  // run-length-encoded rows (nullptr until fetched, for a flash pack)
  size_t size = 0;
  uint32_t offset = 0;  // where the rows start in the pack
};

// A sound clip stored in the pack: 16-bit signed mono PCM, read in place.
struct SoundClip {
  const int16_t* pcm = nullptr;
  size_t samples = 0;
  int sampleRate = 0;
};

// Where a pack's bytes come from. On the Core2 the pack is too big to map into memory whole: the
// ESP32 maps at most 4 MB of flash as data (its cache MMU's data window), shared with the
// firmware's own constants. So a picture is read when it is first decoded, and only the sounds,
// which play from the pack while the game runs on, are mapped in.
class PackSource {
 public:
  virtual ~PackSource() = default;
  virtual size_t size() const = 0;
  // Copy n bytes at offset into dst; false if that is out of range or the read fails.
  virtual bool read(size_t offset, void* dst, size_t n) const = 0;
  // The whole pack in memory, if it is (then pictures are decoded in place), else nullptr.
  virtual const uint8_t* bytes() const { return nullptr; }
  // Bytes [offset, offset + n) in memory for as long as the source lives, or nullptr.
  virtual const uint8_t* map(size_t offset, size_t n) = 0;
};

// A pack already in memory: a file loaded from disk, or bytes in a test.
class MemoryPackSource : public PackSource {
 public:
  MemoryPackSource() = default;
  MemoryPackSource(const uint8_t* bytes, size_t length) : bytes_(bytes), length_(length) {}
  size_t size() const override { return length_; }
  bool read(size_t offset, void* dst, size_t n) const override;
  const uint8_t* bytes() const override { return bytes_; }
  const uint8_t* map(size_t offset, size_t n) override;

 private:
  const uint8_t* bytes_ = nullptr;
  size_t length_ = 0;
};

class SpritePack {
 public:
  SpritePack() = default;
  SpritePack(const SpritePack&) = delete;  // may point at its own memory_ source
  SpritePack& operator=(const SpritePack&) = delete;
  // Check the header and index; false (and an empty pack) if anything is out of bounds.
  bool open(const uint8_t* bytes, size_t length);
  // The same from any source, which must outlive the pack. Maps the sounds in; if that fails
  // the pack still opens, silent.
  bool open(PackSource& source);
  bool soundsMapped() const { return sounds_ != nullptr; }
  int count() const { return count_; }
  bool find(const char* name, Sprite& out) const;
  bool at(int index, Sprite& out, std::string* name = nullptr) const;
  // Entries with h = 0 are sounds (w = sample rate), e.g. "snd/crack1".
  bool findSound(const char* name, SoundClip& out) const;
  // Point sprite.data at its rows: in place for a pack in memory, else read into scratch.
  bool fetch(Sprite& sprite, std::vector<uint8_t>& scratch) const;

 private:
  MemoryPackSource memory_;
  PackSource* source_ = nullptr;
  std::vector<uint8_t> index_;  // the header and index, copied
  int count_ = 0;
  const uint8_t* sounds_ = nullptr;  // the mapped span of sound data, from soundsAt_
  size_t soundsAt_ = 0, soundsLength_ = 0;
};

// Expand a sprite into w*h RGB565 pixels, kTransparent where nothing is drawn.
// False if the data is corrupt (the buffer is then partly written).
bool decodeSprite(const Sprite& sprite, uint16_t* dst);

// A decoded sprite ready to draw.
// Where pictures' pixels live. The Core2 points these at PSRAM: left to plain malloc, the ESP32
// puts any allocation of 4 KB or less in its small internal RAM, so every picture under ~45x45
// (icons, treats, blink layers: ~190 a pet) would sit there, outside the cache's budget. On the
// soak (#42) internal RAM fell to 55 KB of ~200 with 175 pictures cached. allocate() may return
// null (that memory is full): the picture then takes plain malloc instead. release() frees either.
struct PixelMemory {
  static void* (*allocate)(size_t bytes);
  static void (*release)(void* p);
};

template <class T>
struct PixelAllocator {
  using value_type = T;
  PixelAllocator() = default;
  template <class U>
  PixelAllocator(const PixelAllocator<U>&) {}
  T* allocate(size_t n) {
    void* p = PixelMemory::allocate(n * sizeof(T));
    if (!p) p = std::malloc(n * sizeof(T));
    if (!p) std::abort();  // out of memory everywhere: as a plain vector would end
    return static_cast<T*>(p);
  }
  void deallocate(T* p, size_t) { PixelMemory::release(p); }
  template <class U>
  bool operator==(const PixelAllocator<U>&) const { return true; }
  template <class U>
  bool operator!=(const PixelAllocator<U>&) const { return false; }
};

struct Image {
  int w = 0, h = 0;
  int ox = 0, oy = 0;
  std::vector<uint16_t, PixelAllocator<uint16_t>> pixels;
};

// Decodes sprites on first use and keeps them: decoding is cheap, but not free every frame.
// On the Core2 they land in PSRAM, of which the ESP32 reaches only 4 MB, and every picture of a
// pet decoded would be 8-10 MB. So the cache has a budget: past it, trim() drops the pictures
// drawn longest ago (least recently used, LRU) until it is a quarter under, and they decode
// again from the pack if they come back.
// One pixel as a sick pet shows it: the ink kept, the rest moved towards the look's tint.
uint16_t sickColour(uint16_t rgb565, const tuning::SickLook& look);

class ImageCache {
 public:
  static constexpr size_t kDefaultBudgetBytes = 2500 * 1000;  // decoded pixels; leaves ~1.5 MB of PSRAM
  // budgetBytes 0: no limit.
  explicit ImageCache(const SpritePack* pack, size_t budgetBytes = kDefaultBudgetBytes)
      : pack_(pack), budget_(budgetBytes) {}
  bool available() const { return pack_ != nullptr && pack_->count() > 0; }
  // A picture valid until the next trim() or clear(); nullptr if the pack has no such sprite.
  const Image* get(const char* name);
  // The same sprite darker and bluer, for night scenes (made once, cached alongside).
  const Image* getNight(const char* name);
  // The same sprite looking unwell (the pet's SickLook), and darker too at night: a sick pet keeps
  // its sick look through every pose, not only the sick loop the art draws (made once, cached).
  const Image* getSick(const char* name, bool night);
  // Whose sick look getSick uses (App sets its pet's; the sausage dog's until then). Drops any
  // sick pictures already made in the old look.
  void setSickLook(const tuning::SickLook& look);
  // The same sprite mixed towards white, `level` steps of kGlowSteps (kGlowSteps: a white
  // silhouette), for the growing-up glow. Made on demand; dropGlows() frees them all afterwards.
  static constexpr int kGlowSteps = 6;
  const Image* getGlow(const char* name, int level);
  void dropGlows();
  // A sprite's size and anchor offset without decoding it (some sprites are only a rectangle).
  bool info(const char* name, Sprite& out) const { return available() && pack_->find(name, out); }
  const SpritePack* pack() const { return pack_; }
  // Between frames only: drops nothing unless over budget. Never called mid-frame, so a picture
  // from get() can be held for the rest of the frame.
  void trim();
  void clear();
  size_t bytes() const { return bytes_; }  // decoded pixels held
  size_t count() const { return images_.size(); }

 private:
  struct Entry {
    std::unique_ptr<Image> image;
    uint32_t used = 0;  // when last asked for, in get() calls
  };
  const Image* hit(Entry& e) {
    e.used = ++uses_;
    return e.image.get();
  }
  const Image* keep(const std::string& key, std::unique_ptr<Image> image);
  static size_t sizeOf(const Image& image) { return image.pixels.size() * sizeof(uint16_t); }

  const SpritePack* pack_;
  size_t budget_;
  tuning::SickLook sickLook_ = tuning::kSausageDogSick;
  size_t bytes_ = 0;
  uint32_t uses_ = 0;
  std::unordered_map<std::string, Entry> images_;
  std::vector<uint8_t> scratch_;  // a picture's rows read from flash, reused
};

}  // namespace petcore
