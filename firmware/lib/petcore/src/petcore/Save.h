#pragma once
// Saving the pet (docs/design.md, "Saving"): the whole Life as a small binary record, written
// to two alternating slots so a power cut mid-write never loses the pet.
//
// Record: header | sections | CRC-32.
//   header   "VPSV", format u16, sequence u32, payload length u16
//   section  tag u8, length u16, then that section's fields in a fixed order
//   CRC-32   over everything before it (a torn or corrupted slot fails this and is skipped)
//
// Staying readable as the game grows: fields are only ever APPENDED to a section, never
// reordered or removed. A reader that runs out of bytes in a section keeps the defaults for the
// rest (an older save in newer firmware), and skips a section's extra bytes or a whole unknown
// section (a newer save in older firmware). kSaveFormat only goes up for a change that can't
// work that way; a save with a newer format is refused, not misread.
//
// Section tags are permanent: never reuse a number, even for a section that's gone.

#include <cstddef>
#include <cstdint>

#include "petcore/Platform.h"

namespace petcore {

constexpr uint16_t kSaveFormat = 1;
constexpr size_t kSaveCapacity = 1024;  // a whole record; today's is ~420 bytes

enum class SaveTag : uint8_t { Life = 1, Schedule = 2, Egg = 3, Pet = 4, Stats = 5, Settings = 6, Shop = 7, Awards = 8 };

uint32_t crc32(const uint8_t* data, size_t length);

// Writes little-endian fixed-width fields into a fixed buffer (no heap). Floats are stored as
// their exact bits, so a loaded pet steps on bit for bit like the one that was saved.
class SaveWriter {
 public:
  void beginSection(SaveTag tag);
  void endSection();

  void u8(uint8_t v);
  void u16(uint16_t v);
  void u32(uint32_t v);
  void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
  void i64(int64_t v);
  void f32(float v);
  void flag(bool v) { u8(v ? 1 : 0); }

  bool ok() const { return ok_; }
  const uint8_t* data() const { return buf_; }
  size_t size() const { return size_; }

 private:
  uint8_t buf_[kSaveCapacity];
  size_t size_ = 0;
  size_t sectionStart_ = 0;  // where the open section's length goes
  bool ok_ = true;
};

// Reads one section's fields back. A read past the section's end leaves the value untouched
// (keeps its default) and returns false; see "Staying readable" above.
class SaveReader {
 public:
  SaveReader(const uint8_t* data, size_t length) : p_(data), end_(data + length) {}

  bool u8(uint8_t& v);
  bool u16(uint16_t& v);
  bool u32(uint32_t& v);
  bool i32(int32_t& v);
  bool i64(int64_t& v);
  bool f32(float& v);
  bool flag(bool& v);
  bool i32(int& v, int lo, int hi);  // also range-checked: false (and untouched) outside it

  bool atEnd() const { return p_ >= end_; }

 private:
  const uint8_t* p_;
  const uint8_t* end_;
};

// Walks a record's sections. open() checks the header and CRC.
class SaveRecord {
 public:
  // False for anything that isn't a whole, intact record of a format this firmware reads.
  bool open(const uint8_t* data, size_t length);
  uint32_t sequence() const { return sequence_; }
  // Finds a section by tag (the first, if there are several). False if it isn't there.
  bool section(SaveTag tag, SaveReader& out) const;

 private:
  const uint8_t* payload_ = nullptr;
  size_t payloadLength_ = 0;
  uint32_t sequence_ = 0;
};

// Wraps finished sections in a header and CRC. Returns the record's length (0 if too big).
size_t sealRecord(const SaveWriter& sections, uint32_t sequence, uint8_t* out, size_t capacity);

class Life;

// The two save slots ("pet_a", "pet_b") on a Storage. Each save goes to the slot not holding
// the newest good record, with the next sequence number, so the newest good one is always
// intact whatever happens to the write in progress.
class SaveStore {
 public:
  explicit SaveStore(Storage& storage) : storage_(storage) {}

  // Loads the newest good save into `life` (which is replaced only on success).
  bool load(Life& life);
  bool save(const Life& life);

  static constexpr const char* kSlotKeys[2] = {"pet_a", "pet_b"};

 private:
  Storage& storage_;
  int newestSlot_ = -1;  // the slot holding the newest good record (-1: none yet)
  uint32_t sequence_ = 0;
  bool scanned_ = false;
  void scan();
};

}  // namespace petcore
