#include "petcore/Sprites.h"

#include <cstring>
#include <iterator>

namespace petcore {

namespace {

constexpr size_t kHeaderSize = 12;
constexpr size_t kEntrySize = 40;
constexpr size_t kNameLen = 24;
constexpr uint16_t kVersion = 1;

// Byte-by-byte little-endian reads: safe on any alignment, including memory-mapped flash.
uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
int16_t i16(const uint8_t* p) { return static_cast<int16_t>(u16(p)); }
uint32_t u32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

enum Op { kSkip = 0, kRun = 1, kLiteral = 2, kEnd = 3 };

}  // namespace

bool SpritePack::open(const uint8_t* bytes, size_t length) {
  bytes_ = nullptr;
  length_ = 0;
  count_ = 0;
  if (bytes == nullptr || length < kHeaderSize || std::memcmp(bytes, "PETP", 4) != 0) return false;
  if (u16(bytes + 4) != kVersion) return false;
  const int count = u16(bytes + 6);
  if (kHeaderSize + kEntrySize * static_cast<size_t>(count) > length) return false;
  for (int i = 0; i < count; ++i) {
    const uint8_t* e = bytes + kHeaderSize + kEntrySize * i;
    const uint32_t offset = u32(e + 32), size = u32(e + 36);
    if (offset > length || size > length - offset) return false;
    if (e[kNameLen - 1] != 0) return false;  // names must be NUL-terminated
  }
  bytes_ = bytes;
  length_ = length;
  count_ = count;
  return true;
}

bool SpritePack::at(int index, Sprite& out, std::string* name) const {
  if (index < 0 || index >= count_) return false;
  const uint8_t* e = bytes_ + kHeaderSize + kEntrySize * index;
  out.w = u16(e + 24);
  out.h = u16(e + 26);
  out.ox = i16(e + 28);
  out.oy = i16(e + 30);
  out.data = bytes_ + u32(e + 32);
  out.size = u32(e + 36);
  if (name) *name = reinterpret_cast<const char*>(e);
  return true;
}

bool SpritePack::find(const char* name, Sprite& out) const {
  for (int i = 0; i < count_; ++i) {  // a few dozen entries: a linear scan is plenty
    const char* entry = reinterpret_cast<const char*>(bytes_ + kHeaderSize + kEntrySize * i);
    if (std::strncmp(entry, name, kNameLen) == 0) return at(i, out);
  }
  return false;
}

bool SpritePack::findSound(const char* name, SoundClip& out) const {
  Sprite s;
  if (!find(name, s) || s.h != 0 || s.w <= 0) return false;
  if (reinterpret_cast<uintptr_t>(s.data) % 2 != 0) return false;  // the packer aligns PCM
  out.pcm = reinterpret_cast<const int16_t*>(s.data);
  out.samples = s.size / 2;
  out.sampleRate = s.w;
  return true;
}

bool decodeSprite(const Sprite& s, uint16_t* dst) {
  const uint8_t* p = s.data;
  const uint8_t* end = s.data + s.size;
  for (int y = 0; y < s.h; ++y) {
    uint16_t* row = dst + static_cast<size_t>(y) * s.w;
    int x = 0;
    while (x < s.w) {
      if (p >= end) return false;
      const int op = *p >> 6;
      const int n = (*p & 63) + 1;
      ++p;
      if (op == kEnd) {
        for (; x < s.w; ++x) row[x] = kTransparent;
        break;
      }
      if (x + n > s.w) return false;
      if (op == kSkip) {
        for (int i = 0; i < n; ++i) row[x++] = kTransparent;
      } else if (op == kRun) {
        if (end - p < 2) return false;
        const uint16_t c = u16(p);
        p += 2;
        for (int i = 0; i < n; ++i) row[x++] = c;
      } else {  // literal
        if (end - p < 2 * n) return false;
        for (int i = 0; i < n; ++i, p += 2) row[x++] = u16(p);
      }
    }
  }
  return true;
}

const Image* ImageCache::get(const char* name) {
  if (!available()) return nullptr;
  auto it = images_.find(name);
  if (it != images_.end()) return it->second.get();
  Sprite s;
  if (!pack_->find(name, s)) return nullptr;
  auto img = std::make_unique<Image>();
  img->w = s.w;
  img->h = s.h;
  img->ox = s.ox;
  img->oy = s.oy;
  img->pixels.resize(static_cast<size_t>(s.w) * s.h);
  if (!decodeSprite(s, img->pixels.data())) return nullptr;
  return (images_[name] = std::move(img)).get();
}

const Image* ImageCache::getNight(const char* name) {
  const std::string key = std::string(name) + "#night";
  auto it = images_.find(key);
  if (it != images_.end()) return it->second.get();
  const Image* day = get(name);
  if (!day) return nullptr;
  auto img = std::make_unique<Image>(*day);
  // Night in a lamp-lit room: a little dimmer and cooler, but the pet sits in the
  // night-light's warm pool, so not moonlight-blue (multipliers out of 256).
  constexpr int kR = 222, kG = 214, kB = 234;
  for (uint16_t& c : img->pixels) {
    if (c == kTransparent) continue;
    const int r = (((c >> 11) & 31) * kR) >> 8, g = (((c >> 5) & 63) * kG) >> 8, b = ((c & 31) * kB) >> 8;
    c = static_cast<uint16_t>((r << 11) | (g << 5) | b);
    if (c == kTransparent) c ^= 0x0020;  // never turn into the colour key
  }
  return (images_[key] = std::move(img)).get();
}

const Image* ImageCache::getGlow(const char* name, int level) {
  if (level <= 0) return get(name);
  if (level > kGlowSteps) level = kGlowSteps;
  const std::string key = std::string(name) + "#glow" + static_cast<char>('0' + level);
  auto it = images_.find(key);
  if (it != images_.end()) return it->second.get();
  const Image* day = get(name);
  if (!day) return nullptr;
  auto img = std::make_unique<Image>(*day);
  // Each channel moved level/kGlowSteps of the way to full (rgb565: 31, 63, 31).
  for (uint16_t& c : img->pixels) {
    if (c == kTransparent) continue;
    int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r += (31 - r) * level / kGlowSteps;
    g += (63 - g) * level / kGlowSteps;
    b += (31 - b) * level / kGlowSteps;
    c = static_cast<uint16_t>((r << 11) | (g << 5) | b);
    if (c == kTransparent) c ^= 0x0020;  // never turn into the colour key
  }
  return (images_[key] = std::move(img)).get();
}

void ImageCache::dropGlows() {
  for (auto it = images_.begin(); it != images_.end();) {
    it = it->first.find("#glow") != std::string::npos ? images_.erase(it) : std::next(it);
  }
}

}  // namespace petcore
