// Saving the pet: a loaded pet must carry on exactly as if the device had never been off, a
// power cut mid-save must never lose it, and the format must stay readable as later stages add
// fields (older saves in newer firmware and the other way round).
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "petcore/Life.h"
#include "petcore/Save.h"
#include "petcore/TimeUtil.h"

using namespace petcore;
using timeutil::kMsPerHour;
using timeutil::kMsPerMinute;
using timeutil::kMsPerSecond;
using timeutil::localMsFromCivil;

void setUp() {}
void tearDown() {}

namespace {
const int64_t kMondayNight = localMsFromCivil(2026, 11, 23, 21, 30);
const int64_t kTuesdayHatchDay = localMsFromCivil(2026, 11, 24, 7, 0, 1);

// Flash or a file, in memory. `tearNext` makes the next save write only half its bytes (the
// power going mid-write); `failNext` makes it fail outright.
class MemoryStorage : public Storage {
 public:
  bool tearNext = false;
  bool failNext = false;
  int writes = 0;
  std::map<std::string, std::vector<uint8_t>> blobs;

  bool save(const char* key, const uint8_t* data, size_t length) override {
    ++writes;
    if (failNext) {
      failNext = false;
      return false;
    }
    if (tearNext) {
      tearNext = false;
      blobs[key].assign(data, data + length / 2);
      return true;  // the device thinks it worked; the power went before it finished
    }
    blobs[key].assign(data, data + length);
    return true;
  }
  size_t load(const char* key, uint8_t* data, size_t capacity) override {
    auto it = blobs.find(key);
    if (it == blobs.end() || it->second.size() > capacity) return 0;
    std::copy(it->second.begin(), it->second.end(), data);
    return it->second.size();
  }
};

std::vector<uint8_t> bytesOf(const Life& life) {
  SaveWriter w;
  life.save(w);
  return std::vector<uint8_t>(w.data(), w.data() + w.size());
}

void advanceUntil(Life& life, int64_t localMs) { life.advanceBy(localMs - life.localTimeMs()); }

// A new egg is cold, and only a warm one incubates: stroke it to 80, as if just played with.
void warmUp(Life& life) {
  while (life.egg().state().warmth < 80.0f) life.strokeEgg();
}

// A hatched baby that has been fed and given a treat, at the clock reading `clock`.
Life babyAt(int64_t& clock) {
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  clock = kMondayNight;
  auto play = [&](int64_t ms) {
    clock += ms;
    life.advanceTo(clock);
  };
  play(kTuesdayHatchDay - kMondayNight);
  for (int s = 0; s < 20 * 60 && life.stage() == LifeStage::Egg; s += 5) {
    life.strokeEgg();
    play(5 * kMsPerSecond);
  }
  play(10 * kMsPerMinute);  // through the hatch
  TEST_ASSERT_EQUAL(LifeStage::Baby, life.stage());
  life.pet().giveTreat();
  life.pet().eat(20.0f);
  play(37 * kMsPerMinute + 123);  // leave some carried-over time in the pet's steps
  return life;
}

// The record's sections as (tag, bytes), and back, for building saves from other firmware.
struct Section {
  uint8_t tag;
  std::vector<uint8_t> bytes;
};
std::vector<Section> sectionsOf(const Life& life) {
  const std::vector<uint8_t> b = bytesOf(life);
  std::vector<Section> out;
  for (size_t i = 0; i + 3 <= b.size();) {
    const size_t n = b[i + 1] | b[i + 2] << 8;
    out.push_back({b[i], std::vector<uint8_t>(b.begin() + i + 3, b.begin() + i + 3 + n)});
    i += 3 + n;
  }
  return out;
}
std::vector<uint8_t> recordOf(const std::vector<Section>& sections, uint32_t sequence = 1) {
  SaveWriter w;
  for (const Section& s : sections) {
    w.beginSection(static_cast<SaveTag>(s.tag));
    for (uint8_t v : s.bytes) w.u8(v);
    w.endSection();
  }
  std::vector<uint8_t> out(kSaveCapacity);
  out.resize(sealRecord(w, sequence, out.data(), out.size()));
  return out;
}
Section* find(std::vector<Section>& sections, SaveTag tag) {
  for (Section& s : sections) {
    if (s.tag == static_cast<uint8_t>(tag)) return &s;
  }
  return nullptr;
}
}  // namespace

// ---------------------------------------------------------------- carrying on

void test_nothing_saved_loads_nothing() {
  MemoryStorage storage;
  SaveStore store(storage);
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  const std::vector<uint8_t> before = bytesOf(life);
  TEST_ASSERT_FALSE(store.load(life));
  TEST_ASSERT_TRUE(before == bytesOf(life));
}

void test_an_egg_carries_on_exactly_as_if_never_off() {
  MemoryStorage storage;
  Life original(Schedule{}, kMondayNight);
  warmUp(original);
  int64_t clock = kMondayNight + 3 * kMsPerHour + 777;
  original.advanceTo(clock);
  original.strokeEgg();
  original.tiltEgg(12.5f);
  SaveStore(storage).save(original);

  Life loaded(Schedule{}, clock + 5 * kMsPerHour);  // booted hours later: a fresh egg at first
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  clock += 9 * kMsPerHour + 4321;  // past the crack and into hatch day
  original.advanceTo(clock);
  loaded.advanceTo(clock);
  TEST_ASSERT_TRUE(bytesOf(original) == bytesOf(loaded));
  TEST_ASSERT_GREATER_THAN(0, loaded.egg().state().cracks);
}

void test_a_baby_carries_on_exactly_as_if_never_off() {
  MemoryStorage storage;
  int64_t clock = 0;
  Life original = babyAt(clock);
  SaveStore(storage).save(original);

  Life loaded(Schedule{}, clock);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL(LifeStage::Baby, loaded.stage());
  TEST_ASSERT_TRUE(bytesOf(original) == bytesOf(loaded));
  clock += 30 * kMsPerHour + 59999;  // over a night: sleep, the treat top-up, a wake-up
  original.advanceTo(clock);
  loaded.advanceTo(clock);
  TEST_ASSERT_TRUE(bytesOf(original) == bytesOf(loaded));
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay, loaded.pet().state().treats);
}

void test_saved_while_it_dozes_it_still_waits_to_be_woken() {
  MemoryStorage storage;
  int64_t clock = 0;
  Life original = babyAt(clock);
  advanceUntil(original, localMsFromCivil(2026, 11, 25, 9, 0));  // the morning after
  TEST_ASSERT_TRUE(original.pet().state().dozing);
  SaveStore(storage).save(original);

  Life loaded(Schedule{}, clock);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(loaded.pet().state().sleeping);
  TEST_ASSERT_TRUE(loaded.pet().state().dozing);
}

void test_saved_mid_hatch_it_still_hatches() {
  MemoryStorage storage;
  Life original(Schedule{}, kMondayNight);
  warmUp(original);
  original.devHatchNow();
  original.advanceBy(kMsPerSecond);
  TEST_ASSERT_EQUAL(LifeStage::Hatching, original.stage());
  SaveStore(storage).save(original);
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL(LifeStage::Hatching, loaded.stage());
  advanceUntil(loaded, kMondayNight + 10 * kMsPerMinute);
  TEST_ASSERT_EQUAL(LifeStage::Baby, loaded.stage());
}

void test_saved_mid_play_on_hatch_day_the_attention_carries_on() {
  // Saved in the middle of a play session: the session (not just the total) must survive, or
  // the loaded egg would count the next few seconds of handling differently.
  MemoryStorage storage;
  Life original(Schedule{}, kMondayNight);
  warmUp(original);
  int64_t clock = kTuesdayHatchDay;
  original.advanceTo(clock);
  for (int i = 0; i < 6; ++i) {
    original.strokeEgg();
    clock += 3 * kMsPerSecond;
    original.advanceTo(clock);
  }
  SaveStore(storage).save(original);
  Life loaded(Schedule{}, clock);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  for (int i = 0; i < 6; ++i) {
    original.strokeEgg();
    loaded.strokeEgg();
    clock += 3 * kMsPerSecond;
    original.advanceTo(clock);
    loaded.advanceTo(clock);
  }
  TEST_ASSERT_GREATER_THAN(0, original.egg().state().attentionMs);
  TEST_ASSERT_EQUAL_INT64(original.egg().state().attentionMs, loaded.egg().state().attentionMs);
  TEST_ASSERT_TRUE(bytesOf(original) == bytesOf(loaded));
}

void test_catch_up_counts_from_when_it_was_saved_not_from_boot() {
  MemoryStorage storage;
  int64_t clock = 0;
  Life original = babyAt(clock);
  const int64_t savedAt = original.localTimeMs();
  SaveStore(storage).save(original);

  // Switched back on 6 hours later: the Life built at boot starts "now", the save says when.
  Life loaded(Schedule{}, clock + 6 * kMsPerHour);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL_INT64(savedAt, loaded.localTimeMs());
  loaded.advanceTo(clock + 6 * kMsPerHour);
  TEST_ASSERT_EQUAL_INT64(savedAt + 6 * kMsPerHour, loaded.localTimeMs());
}

// ---------------------------------------------------------------- never losing it

void test_saves_alternate_between_the_two_slots() {
  MemoryStorage storage;
  SaveStore store(storage);
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  store.save(life);
  store.save(life);
  TEST_ASSERT_EQUAL(1u, storage.blobs.count("pet_a"));
  TEST_ASSERT_EQUAL(1u, storage.blobs.count("pet_b"));
}

void test_a_power_cut_mid_save_keeps_the_save_before() {
  MemoryStorage storage;
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  life.advanceBy(kMsPerHour);
  SaveStore(storage).save(life);
  const std::vector<uint8_t> good = bytesOf(life);

  life.advanceBy(kMsPerHour);
  life.strokeEgg();
  storage.tearNext = true;
  SaveStore(storage).save(life);  // a fresh store, as after a reboot: it finds the newest slot

  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(good == bytesOf(loaded));
}

void test_a_torn_save_is_overwritten_next_not_the_good_one() {
  MemoryStorage storage;
  SaveStore store(storage);
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  store.save(life);  // good, in pet_a
  storage.tearNext = true;
  store.save(life);  // torn, in pet_b
  // A new boot: the torn slot is skipped, so the next save goes there, keeping pet_a.
  const std::vector<uint8_t> a = storage.blobs["pet_a"];
  life.advanceBy(kMsPerHour);
  SaveStore(storage).save(life);
  TEST_ASSERT_TRUE(a == storage.blobs["pet_a"]);
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(bytesOf(life) == bytesOf(loaded));
}

void test_a_failed_write_reports_it_and_keeps_the_last_save() {
  MemoryStorage storage;
  SaveStore store(storage);
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  TEST_ASSERT_TRUE(store.save(life));
  const std::vector<uint8_t> good = bytesOf(life);
  life.advanceBy(kMsPerHour);
  storage.failNext = true;
  TEST_ASSERT_FALSE(store.save(life));
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(good == bytesOf(loaded));
}

void test_a_flipped_bit_is_caught() {
  MemoryStorage storage;
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  SaveStore(storage).save(life);
  storage.blobs["pet_a"][20] ^= 0x04;
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_FALSE(SaveStore(storage).load(loaded));
}

void test_a_failed_load_leaves_the_life_untouched() {
  MemoryStorage storage;
  int64_t clock = 0;
  Life baby = babyAt(clock);
  std::vector<Section> s = sectionsOf(baby);
  s.erase(s.begin() + (find(s, SaveTag::Pet) - s.data()));  // a baby with no pet data
  storage.blobs["pet_a"] = recordOf(s);

  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  life.advanceBy(kMsPerHour);
  const std::vector<uint8_t> before = bytesOf(life);
  TEST_ASSERT_FALSE(SaveStore(storage).load(life));
  TEST_ASSERT_TRUE(before == bytesOf(life));
}

// ---------------------------------------------------------------- growing the format

void test_an_older_save_without_newer_fields_loads_with_defaults() {
  // As if saved before the treat stash existed: the Pet section stops after plumpness,
  // sleeping and faceDown (4 needs + health + plumpness = 24 bytes, + 2 flags).
  MemoryStorage storage;
  int64_t clock = 0;
  Life baby = babyAt(clock);
  std::vector<Section> s = sectionsOf(baby);
  find(s, SaveTag::Pet)->bytes.resize(26);
  storage.blobs["pet_a"] = recordOf(s);

  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL_FLOAT(baby.pet().state().plumpness, loaded.pet().state().plumpness);
  TEST_ASSERT_EQUAL_INT(tuning::kTreatsPerDay, loaded.pet().state().treats);  // the default
}

void test_the_welcome_cards_screen_on_time_is_kept_and_an_older_save_starts_it_at_zero() {
  // #41: the welcome card greets the egg's first 2 h of screen-on time, so that time is saved,
  // added at the end of the Egg section. A save from before it loads with none counted.
  MemoryStorage storage;
  Life egg(Schedule{}, kMondayNight);
  egg.eggScreenTime(12345);
  TEST_ASSERT_TRUE(SaveStore(storage).save(egg));
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL_INT64(12345, loaded.egg().state().screenOnMs);

  std::vector<Section> s = sectionsOf(egg);
  std::vector<uint8_t>& bytes = find(s, SaveTag::Egg)->bytes;
  bytes.resize(bytes.size() - 8);  // as saved before the field existed
  storage.blobs["pet_a"] = recordOf(s, 5);
  Life older(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(older));
  TEST_ASSERT_EQUAL_INT64(0, older.egg().state().screenOnMs);
  TEST_ASSERT_EQUAL_FLOAT(egg.egg().state().warmth, older.egg().state().warmth);
}

void test_a_save_from_before_the_sleep_rules_still_goes_to_bed_on_time() {
  // Saved before bedtimes put the pet to bed (no dozing flag, no next bedtime: the Pet section
  // stopped after the clock reading, 62 bytes). The next bedtime is worked out from the schedule.
  MemoryStorage storage;
  int64_t clock = 0;
  Life baby = babyAt(clock);  // Tuesday morning
  std::vector<Section> s = sectionsOf(baby);
  find(s, SaveTag::Pet)->bytes.resize(62);
  storage.blobs["pet_a"] = recordOf(s);

  Life loaded(Schedule{}, clock);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  advanceUntil(loaded, localMsFromCivil(2026, 11, 24, 20, 0));
  TEST_ASSERT_FALSE(loaded.pet().state().sleeping);  // not sent to bed by a missing (zero) bedtime
  advanceUntil(loaded, localMsFromCivil(2026, 11, 24, 21, 30));
  TEST_ASSERT_TRUE(loaded.pet().state().sleeping);
}

void test_a_newer_save_with_fields_and_sections_this_firmware_lacks_loads() {
  MemoryStorage storage;
  int64_t clock = 0;
  Life baby = babyAt(clock);
  std::vector<Section> s = sectionsOf(baby);
  for (int i = 0; i < 9; ++i) find(s, SaveTag::Pet)->bytes.push_back(0xAB);  // fields from later
  s.insert(s.begin() + 1, Section{200, {1, 2, 3, 4, 5}});                     // a section from later
  storage.blobs["pet_a"] = recordOf(s);

  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(bytesOf(baby) == bytesOf(loaded));
}

void test_a_save_in_a_newer_format_is_refused_not_misread() {
  MemoryStorage storage;
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  SaveStore(storage).save(life);
  std::vector<uint8_t>& b = storage.blobs["pet_a"];
  b[4] = kSaveFormat + 1;  // the format number, then re-seal so only the format is wrong
  const uint32_t crc = crc32(b.data(), b.size() - 4);
  for (int i = 0; i < 4; ++i) b[b.size() - 4 + i] = static_cast<uint8_t>(crc >> (8 * i));
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_FALSE(SaveStore(storage).load(loaded));
}

void test_out_of_range_values_fall_back_to_defaults() {
  MemoryStorage storage;
  Life life(Schedule{}, kMondayNight);
  warmUp(life);
  std::vector<Section> s = sectionsOf(life);
  // Egg field 3 (cracks, an int after warmth f32 and warmMs i64) set to 99.
  std::vector<uint8_t>& egg = find(s, SaveTag::Egg)->bytes;
  egg[12] = 99;
  storage.blobs["pet_a"] = recordOf(s);
  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_EQUAL_INT(0, loaded.egg().state().cracks);
}

void test_the_crc_matches_the_standard_check_value() {
  const char* text = "123456789";  // every CRC-32 implementation gives 0xCBF43926 for this
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32(reinterpret_cast<const uint8_t*>(text), 9));
}

void test_a_save_from_before_care_stats_loads_with_them_at_zero_and_counts_on() {
  // A baby saved by Stage 5 firmware has no Stats section: it loads, starts counting from now.
  MemoryStorage storage;
  int64_t clock = 0;
  Life baby = babyAt(clock);
  TEST_ASSERT_TRUE(baby.pet().state().stats.totalMinutes() > 0);
  std::vector<Section> s = sectionsOf(baby);
  std::vector<Section> without;
  for (const Section& sec : s) {
    if (sec.tag != static_cast<uint8_t>(SaveTag::Stats)) without.push_back(sec);
  }
  TEST_ASSERT_EQUAL(s.size() - 1, without.size());
  storage.blobs["pet_a"] = recordOf(without);

  Life loaded(Schedule{}, kMondayNight);
  TEST_ASSERT_TRUE(SaveStore(storage).load(loaded));
  TEST_ASSERT_TRUE(CareStats{} == loaded.pet().state().stats);
  TEST_ASSERT_EQUAL_FLOAT(baby.pet().state().plumpness, loaded.pet().state().plumpness);
  loaded.advanceTo(clock + kMsPerHour);
  TEST_ASSERT_EQUAL_UINT32(60, loaded.pet().state().stats.totalMinutes());
}

void test_a_whole_save_is_small() {
  int64_t clock = 0;
  Life baby = babyAt(clock);
  TEST_ASSERT_LESS_THAN(600, static_cast<int>(bytesOf(baby).size()));  // the buffer holds 1024
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_saved_loads_nothing);
  RUN_TEST(test_an_egg_carries_on_exactly_as_if_never_off);
  RUN_TEST(test_a_baby_carries_on_exactly_as_if_never_off);
  RUN_TEST(test_saved_while_it_dozes_it_still_waits_to_be_woken);
  RUN_TEST(test_saved_mid_hatch_it_still_hatches);
  RUN_TEST(test_saved_mid_play_on_hatch_day_the_attention_carries_on);
  RUN_TEST(test_catch_up_counts_from_when_it_was_saved_not_from_boot);
  RUN_TEST(test_saves_alternate_between_the_two_slots);
  RUN_TEST(test_a_power_cut_mid_save_keeps_the_save_before);
  RUN_TEST(test_a_torn_save_is_overwritten_next_not_the_good_one);
  RUN_TEST(test_a_failed_write_reports_it_and_keeps_the_last_save);
  RUN_TEST(test_a_flipped_bit_is_caught);
  RUN_TEST(test_a_failed_load_leaves_the_life_untouched);
  RUN_TEST(test_an_older_save_without_newer_fields_loads_with_defaults);
  RUN_TEST(test_the_welcome_cards_screen_on_time_is_kept_and_an_older_save_starts_it_at_zero);
  RUN_TEST(test_a_save_from_before_the_sleep_rules_still_goes_to_bed_on_time);
  RUN_TEST(test_a_newer_save_with_fields_and_sections_this_firmware_lacks_loads);
  RUN_TEST(test_a_save_in_a_newer_format_is_refused_not_misread);
  RUN_TEST(test_out_of_range_values_fall_back_to_defaults);
  RUN_TEST(test_the_crc_matches_the_standard_check_value);
  RUN_TEST(test_a_save_from_before_care_stats_loads_with_them_at_zero_and_counts_on);
  RUN_TEST(test_a_whole_save_is_small);
  return UNITY_END();
}
