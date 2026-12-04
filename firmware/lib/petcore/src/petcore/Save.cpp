#include "petcore/Save.h"

#include <cstring>

#include "petcore/Life.h"

namespace petcore {

namespace {
constexpr uint8_t kMagic[4] = {'V', 'P', 'S', 'V'};
constexpr size_t kHeaderSize = 4 + 2 + 4 + 2;  // magic, format, sequence, payload length
constexpr size_t kCrcSize = 4;

uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
         static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}
uint16_t readU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
void putU32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
void putU16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v);
  p[1] = static_cast<uint8_t>(v >> 8);
}
}  // namespace

// The standard CRC-32 (as in zip and PNG), bit by bit: a save is a few hundred bytes, written
// every few seconds at most, so a lookup table isn't worth its 1 KB.
uint32_t crc32(const uint8_t* data, size_t length) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

// ---------------------------------------------------------------- writer
void SaveWriter::beginSection(SaveTag tag) {
  u8(static_cast<uint8_t>(tag));
  sectionStart_ = size_;
  u16(0);  // the length, filled in by endSection()
}

void SaveWriter::endSection() {
  if (!ok_) return;
  const size_t length = size_ - sectionStart_ - 2;
  if (length > 0xFFFF) {
    ok_ = false;
    return;
  }
  putU16(buf_ + sectionStart_, static_cast<uint16_t>(length));
}

void SaveWriter::u8(uint8_t v) {
  if (size_ + 1 > sizeof buf_) {
    ok_ = false;
    return;
  }
  buf_[size_++] = v;
}
void SaveWriter::u16(uint16_t v) {
  u8(static_cast<uint8_t>(v));
  u8(static_cast<uint8_t>(v >> 8));
}
void SaveWriter::u32(uint32_t v) {
  for (int i = 0; i < 4; ++i) u8(static_cast<uint8_t>(v >> (8 * i)));
}
void SaveWriter::i64(int64_t v) {
  const uint64_t u = static_cast<uint64_t>(v);
  u32(static_cast<uint32_t>(u));
  u32(static_cast<uint32_t>(u >> 32));
}
void SaveWriter::f32(float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof bits);
  u32(bits);
}

// ---------------------------------------------------------------- reader
bool SaveReader::u8(uint8_t& v) {
  if (end_ - p_ < 1) return false;
  v = *p_++;
  return true;
}
bool SaveReader::u16(uint16_t& v) {
  if (end_ - p_ < 2) return false;
  v = readU16(p_);
  p_ += 2;
  return true;
}
bool SaveReader::u32(uint32_t& v) {
  if (end_ - p_ < 4) return false;
  v = readU32(p_);
  p_ += 4;
  return true;
}
bool SaveReader::i32(int32_t& v) {
  uint32_t u;
  if (!u32(u)) return false;
  v = static_cast<int32_t>(u);
  return true;
}
bool SaveReader::i64(int64_t& v) {
  if (end_ - p_ < 8) return false;
  const uint64_t u = readU32(p_) | static_cast<uint64_t>(readU32(p_ + 4)) << 32;
  p_ += 8;
  v = static_cast<int64_t>(u);
  return true;
}
bool SaveReader::f32(float& v) {
  uint32_t bits;
  if (!u32(bits)) return false;
  std::memcpy(&v, &bits, sizeof v);
  return true;
}
bool SaveReader::flag(bool& v) {
  uint8_t b;
  if (!u8(b)) return false;
  v = b != 0;
  return true;
}
bool SaveReader::i32(int& v, int lo, int hi) {
  int32_t x;
  const uint8_t* before = p_;
  if (!i32(x)) return false;
  if (x < lo || x > hi) {
    p_ = before + 4;  // consumed, but rejected
    return false;
  }
  v = x;
  return true;
}

// ---------------------------------------------------------------- record
bool SaveRecord::open(const uint8_t* data, size_t length) {
  if (length < kHeaderSize + kCrcSize) return false;
  if (std::memcmp(data, kMagic, sizeof kMagic) != 0) return false;
  const uint16_t format = readU16(data + 4);
  if (format == 0 || format > kSaveFormat) return false;  // newer firmware wrote it: don't guess
  const uint16_t payload = readU16(data + 10);
  if (kHeaderSize + payload + kCrcSize != length) return false;
  if (crc32(data, kHeaderSize + payload) != readU32(data + kHeaderSize + payload)) return false;
  sequence_ = readU32(data + 6);
  payload_ = data + kHeaderSize;
  payloadLength_ = payload;
  return true;
}

bool SaveRecord::section(SaveTag tag, SaveReader& out) const {
  size_t i = 0;
  while (i + 3 <= payloadLength_) {
    const uint8_t t = payload_[i];
    const uint16_t length = readU16(payload_ + i + 1);
    if (i + 3 + length > payloadLength_) return false;  // can't happen past the CRC, but be safe
    if (t == static_cast<uint8_t>(tag)) {
      out = SaveReader(payload_ + i + 3, length);
      return true;
    }
    i += 3 + length;  // a section this firmware doesn't know (or not this one): skip it
  }
  return false;
}

size_t sealRecord(const SaveWriter& sections, uint32_t sequence, uint8_t* out, size_t capacity) {
  if (!sections.ok() || sections.size() > 0xFFFF) return 0;
  const size_t total = kHeaderSize + sections.size() + kCrcSize;
  if (total > capacity) return 0;
  std::memcpy(out, kMagic, sizeof kMagic);
  putU16(out + 4, kSaveFormat);
  putU32(out + 6, sequence);
  putU16(out + 10, static_cast<uint16_t>(sections.size()));
  std::memcpy(out + kHeaderSize, sections.data(), sections.size());
  putU32(out + kHeaderSize + sections.size(), crc32(out, kHeaderSize + sections.size()));
  return total;
}

// ---------------------------------------------------------------- slots
void SaveStore::scan() {
  scanned_ = true;
  uint8_t buf[kSaveCapacity];
  for (int slot = 0; slot < 2; ++slot) {
    const size_t n = storage_.load(kSlotKeys[slot], buf, sizeof buf);
    SaveRecord record;
    if (n == 0 || !record.open(buf, n)) continue;
    if (newestSlot_ < 0 || record.sequence() > sequence_) {
      newestSlot_ = slot;
      sequence_ = record.sequence();
    }
  }
}

bool SaveStore::load(Life& life) {
  scan();
  // Newest first; if it opens but doesn't make sense as a pet, fall back to the other slot.
  uint8_t buf[kSaveCapacity];
  const int order[2] = {newestSlot_ < 0 ? 0 : newestSlot_, newestSlot_ == 1 ? 0 : 1};
  for (int slot : order) {
    const size_t n = storage_.load(kSlotKeys[slot], buf, sizeof buf);
    SaveRecord record;
    if (n == 0 || !record.open(buf, n)) continue;
    Life candidate = life;
    if (candidate.load(record)) {
      life = candidate;
      return true;
    }
  }
  return false;
}

bool SaveStore::save(const Life& life) {
  if (!scanned_) scan();
  SaveWriter sections;
  life.save(sections);
  uint8_t buf[kSaveCapacity];
  const uint32_t sequence = sequence_ + 1;
  const size_t n = sealRecord(sections, sequence, buf, sizeof buf);
  if (n == 0) return false;
  const int slot = newestSlot_ == 0 ? 1 : 0;  // never overwrite the newest good record
  if (!storage_.save(kSlotKeys[slot], buf, n)) return false;
  newestSlot_ = slot;
  sequence_ = sequence;
  return true;
}

}  // namespace petcore
