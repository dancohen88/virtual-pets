#pragma once
// Sprites from a pet's asset pack (built by art/pack/build_pack.py; the format is described
// there). The pack is one read-only block of bytes: on the Core2 it is flash mapped into
// memory, in the simulator a file loaded from disk. Nothing here copies or owns it.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "petcore/Platform.h"  // kTransparent

namespace petcore {

struct Sprite {
  int w = 0, h = 0;
  int ox = 0, oy = 0;  // top-left corner relative to the sprite's anchor (e.g. the egg's base)
  const uint8_t* data = nullptr;  // run-length-encoded rows
  size_t size = 0;
};

// A sound clip stored in the pack: 16-bit signed mono PCM, read in place.
struct SoundClip {
  const int16_t* pcm = nullptr;
  size_t samples = 0;
  int sampleRate = 0;
};

class SpritePack {
 public:
  // Check the header and index; false (and an empty pack) if anything is out of bounds.
  bool open(const uint8_t* bytes, size_t length);
  int count() const { return count_; }
  bool find(const char* name, Sprite& out) const;
  bool at(int index, Sprite& out, std::string* name = nullptr) const;
  // Entries with h = 0 are sounds (w = sample rate), e.g. "snd/crack1".
  bool findSound(const char* name, SoundClip& out) const;

 private:
  const uint8_t* bytes_ = nullptr;
  size_t length_ = 0;
  int count_ = 0;
};

// Expand a sprite into w*h RGB565 pixels, kTransparent where nothing is drawn.
// False if the data is corrupt (the buffer is then partly written).
bool decodeSprite(const Sprite& sprite, uint16_t* dst);

// A decoded sprite ready to draw.
struct Image {
  int w = 0, h = 0;
  int ox = 0, oy = 0;
  std::vector<uint16_t> pixels;
};

// Decodes sprites on first use and keeps them: decoding is cheap, but not free every frame.
// On the Core2 large buffers land in PSRAM (8 MB), so a scene's worth of frames fits easily.
class ImageCache {
 public:
  explicit ImageCache(const SpritePack* pack) : pack_(pack) {}
  bool available() const { return pack_ != nullptr && pack_->count() > 0; }
  const Image* get(const char* name);  // nullptr if the pack has no such sprite
  // The same sprite darker and bluer, for night scenes (made once, cached alongside).
  const Image* getNight(const char* name);
  // The same sprite mixed towards white, `level` steps of kGlowSteps (kGlowSteps: a white
  // silhouette), for the growing-up glow. Made on demand; dropGlows() frees them all afterwards.
  static constexpr int kGlowSteps = 6;
  const Image* getGlow(const char* name, int level);
  void dropGlows();
  // A sprite's size and anchor offset without decoding it (some sprites are only a rectangle).
  bool info(const char* name, Sprite& out) const { return available() && pack_->find(name, out); }
  const SpritePack* pack() const { return pack_; }
  void clear() { images_.clear(); }

 private:
  const SpritePack* pack_;
  std::unordered_map<std::string, std::unique_ptr<Image>> images_;
};

}  // namespace petcore
