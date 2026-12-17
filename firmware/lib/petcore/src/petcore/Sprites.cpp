#include "petcore/Sprites.h"

#include <cstdlib>
#include "petcore/Tuning.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace petcore {

void* (*PixelMemory::allocate)(size_t) = [](size_t bytes) { return std::malloc(bytes); };
void (*PixelMemory::release)(void*) = [](void* p) { std::free(p); };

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

bool MemoryPackSource::read(size_t offset, void* dst, size_t n) const {
  if (bytes_ == nullptr || offset > length_ || n > length_ - offset) return false;
  std::memcpy(dst, bytes_ + offset, n);
  return true;
}

const uint8_t* MemoryPackSource::map(size_t offset, size_t n) {
  if (bytes_ == nullptr || offset > length_ || n > length_ - offset) return nullptr;
  return bytes_ + offset;
}

bool SpritePack::open(const uint8_t* bytes, size_t length) {
  memory_ = MemoryPackSource(bytes, length);
  return open(memory_);
}

bool SpritePack::open(PackSource& source) {
  source_ = nullptr;
  index_.clear();
  count_ = 0;
  sounds_ = nullptr;
  soundsAt_ = soundsLength_ = 0;
  const size_t length = source.size();
  uint8_t header[kHeaderSize];
  if (length < kHeaderSize || !source.read(0, header, kHeaderSize)) return false;
  if (std::memcmp(header, "PETP", 4) != 0 || u16(header + 4) != kVersion) return false;
  const int count = u16(header + 6);
  const size_t indexLength = kHeaderSize + kEntrySize * static_cast<size_t>(count);
  if (indexLength > length) return false;
  std::vector<uint8_t> index(indexLength);
  if (!source.read(0, index.data(), indexLength)) return false;
  size_t soundsFrom = length, soundsTo = 0;
  for (int i = 0; i < count; ++i) {
    const uint8_t* e = index.data() + kHeaderSize + kEntrySize * i;
    const uint32_t offset = u32(e + 32), size = u32(e + 36);
    if (offset > length || size > length - offset) return false;
    if (e[kNameLen - 1] != 0) return false;  // names must be NUL-terminated
    if (u16(e + 26) == 0 && size > 0) {  // a sound: h = 0
      soundsFrom = std::min<size_t>(soundsFrom, offset);
      soundsTo = std::max<size_t>(soundsTo, offset + size);
    }
  }
  if (soundsTo > soundsFrom) {
    sounds_ = source.map(soundsFrom, soundsTo - soundsFrom);
    if (sounds_) {
      soundsAt_ = soundsFrom;
      soundsLength_ = soundsTo - soundsFrom;
    }
  }
  index_ = std::move(index);
  source_ = &source;
  count_ = count;
  return true;
}

bool SpritePack::at(int index, Sprite& out, std::string* name) const {
  if (index < 0 || index >= count_) return false;
  const uint8_t* e = index_.data() + kHeaderSize + kEntrySize * index;
  out.w = u16(e + 24);
  out.h = u16(e + 26);
  out.ox = i16(e + 28);
  out.oy = i16(e + 30);
  out.offset = u32(e + 32);
  out.size = u32(e + 36);
  const uint8_t* whole = source_->bytes();
  out.data = whole ? whole + out.offset : nullptr;
  if (name) *name = reinterpret_cast<const char*>(e);
  return true;
}

bool SpritePack::find(const char* name, Sprite& out) const {
  for (int i = 0; i < count_; ++i) {  // a few hundred entries: a linear scan is still plenty
    const char* entry = reinterpret_cast<const char*>(index_.data() + kHeaderSize + kEntrySize * i);
    if (std::strncmp(entry, name, kNameLen) == 0) return at(i, out);
  }
  return false;
}

bool SpritePack::findSound(const char* name, SoundClip& out) const {
  Sprite s;
  if (!find(name, s) || s.h != 0 || s.w <= 0 || sounds_ == nullptr) return false;
  if (s.offset < soundsAt_ || s.offset + s.size > soundsAt_ + soundsLength_) return false;
  const uint8_t* pcm = sounds_ + (s.offset - soundsAt_);
  if (reinterpret_cast<uintptr_t>(pcm) % 2 != 0) return false;  // the packer aligns PCM
  out.pcm = reinterpret_cast<const int16_t*>(pcm);
  out.samples = s.size / 2;
  out.sampleRate = s.w;
  return true;
}

bool SpritePack::fetch(Sprite& s, std::vector<uint8_t>& scratch) const {
  if (s.data != nullptr) return true;  // in memory already
  if (source_ == nullptr) return false;
  scratch.resize(s.size);
  if (!source_->read(s.offset, scratch.data(), s.size)) return false;
  s.data = scratch.data();
  return true;
}

bool decodeSprite(const Sprite& s, uint16_t* dst) {
  if (s.data == nullptr) return false;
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

const Image* ImageCache::keep(const std::string& key, std::unique_ptr<Image> image) {
  bytes_ += sizeOf(*image);
  Entry& e = images_[key];
  e.image = std::move(image);
  return hit(e);
}

const Image* ImageCache::get(const char* name) {
  if (!available()) return nullptr;
  auto it = images_.find(name);
  if (it != images_.end()) return hit(it->second);
  Sprite s;
  if (!pack_->find(name, s) || !pack_->fetch(s, scratch_)) return nullptr;
  auto img = std::make_unique<Image>();
  img->w = s.w;
  img->h = s.h;
  img->ox = s.ox;
  img->oy = s.oy;
  img->pixels.resize(static_cast<size_t>(s.w) * s.h);
  if (!decodeSprite(s, img->pixels.data())) return nullptr;
  return keep(name, std::move(img));
}

namespace {
// Night in a lamp-lit room: a little dimmer and cooler, but the pet sits in the
// night-light's warm pool, so not moonlight-blue (multipliers out of 256).
void darkenForNight(Image& img) {
  constexpr int kR = 222, kG = 214, kB = 234;
  for (uint16_t& c : img.pixels) {
    if (c == kTransparent) continue;
    const int r = (((c >> 11) & 31) * kR) >> 8, g = (((c >> 5) & 63) * kG) >> 8, b = ((c & 31) * kB) >> 8;
    c = static_cast<uint16_t>((r << 11) | (g << 5) | b);
    if (c == kTransparent) c ^= 0x0020;  // never turn into the colour key
  }
}
}  // namespace

uint16_t sickColour(uint16_t c, const tuning::SickLook& look) {
  if (c == kTransparent) return c;
  // 8-bit channels, then lightness (max+min)/2: the ink (dark outlines, eyes) is kept as it is,
  // the rest moves look.mix/256 of the way to its tint, ramping in over the darkest tones.
  const int r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
  const int light = (std::max({r, g, b}) + std::min({r, g, b})) / 2;
  int mix = look.mix;                                               // out of 256
  if (light <= tuning::kSickInkLight) return c;
  if (light < tuning::kSickFullLight)
    mix = mix * (light - tuning::kSickInkLight) / (tuning::kSickFullLight - tuning::kSickInkLight);
  const auto to = [mix](int v, int target) { return v + (target - v) * mix / 256; };
  const int r2 = to(r, look.tint[0]), g2 = to(g, look.tint[1]), b2 = to(b, look.tint[2]);
  uint16_t out = static_cast<uint16_t>(((r2 * 31 + 127) / 255) << 11 | ((g2 * 63 + 127) / 255) << 5 | ((b2 * 31 + 127) / 255));
  if (out == kTransparent) out ^= 0x0020;  // never turn into the colour key
  return out;
}

const Image* ImageCache::getNight(const char* name) {
  const std::string key = std::string(name) + "#night";
  auto it = images_.find(key);
  if (it != images_.end()) return hit(it->second);
  const Image* day = get(name);
  if (!day) return nullptr;
  auto img = std::make_unique<Image>(*day);
  darkenForNight(*img);
  return keep(key, std::move(img));
}

const Image* ImageCache::getSick(const char* name, bool night) {
  const std::string key = std::string(name) + (night ? "#sicknight" : "#sick");
  auto it = images_.find(key);
  if (it != images_.end()) return hit(it->second);
  const Image* well = get(name);
  if (!well) return nullptr;
  auto img = std::make_unique<Image>(*well);
  for (uint16_t& c : img->pixels) c = sickColour(c, sickLook_);
  if (night) darkenForNight(*img);
  return keep(key, std::move(img));
}

void ImageCache::setSickLook(const tuning::SickLook& look) {
  sickLook_ = look;
  const auto endsWith = [](const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
  };
  for (auto it = images_.begin(); it != images_.end();) {
    if (endsWith(it->first, "#sick") || endsWith(it->first, "#sicknight")) {
      bytes_ -= sizeOf(*it->second.image);
      it = images_.erase(it);
    } else {
      ++it;
    }
  }
}

const Image* ImageCache::getGlow(const char* name, int level) {
  if (level <= 0) return get(name);
  if (level > kGlowSteps) level = kGlowSteps;
  const std::string key = std::string(name) + "#glow" + static_cast<char>('0' + level);
  auto it = images_.find(key);
  if (it != images_.end()) return hit(it->second);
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
  return keep(key, std::move(img));
}

void ImageCache::dropGlows() {
  for (auto it = images_.begin(); it != images_.end();) {
    if (it->first.find("#glow") != std::string::npos) {
      bytes_ -= sizeOf(*it->second.image);
      it = images_.erase(it);
    } else {
      ++it;
    }
  }
}

void ImageCache::trim() {
  if (budget_ == 0 || bytes_ <= budget_) return;
  // Oldest first. A few hundred entries at most, and only when over budget.
  std::vector<std::pair<uint32_t, const std::string*>> byAge;
  byAge.reserve(images_.size());
  for (const auto& kv : images_) byAge.emplace_back(kv.second.used, &kv.first);
  std::sort(byAge.begin(), byAge.end());
  const size_t target = budget_ - budget_ / 4;  // a quarter under, so it isn't trimming every frame
  std::vector<std::string> drop;
  size_t bytes = bytes_;
  for (const auto& old : byAge) {
    if (bytes <= target) break;
    bytes -= sizeOf(*images_.at(*old.second).image);
    drop.push_back(*old.second);
  }
  for (const std::string& key : drop) images_.erase(key);
  bytes_ = bytes;
}

void ImageCache::clear() {
  images_.clear();
  bytes_ = 0;
}

}  // namespace petcore
