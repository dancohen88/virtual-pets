#include "petcore/Weather.h"

#include "petcore/TimeUtil.h"
#include "petcore/Tuning.h"

namespace petcore {

namespace {
// A hash that scrambles neighbouring day numbers into unrelated values ("finaliser" of the
// MurmurHash3 family), so weather doesn't follow a visible pattern from day to day.
uint32_t mix(uint32_t h) {
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}
}  // namespace

bool isDaylight(int64_t localMs) {
  const int minute = timeutil::minuteOfDay(localMs);
  return minute >= tuning::kDaylightStartMinute && minute < tuning::kDaylightEndMinute;
}

Weather weatherOn(int64_t localMs, uint32_t seed) {
  const int64_t ms = timeutil::kMsPerDay;
  const int64_t day = localMs >= 0 ? localMs / ms : (localMs - ms + 1) / ms;  // floor division
  const uint32_t roll = mix(static_cast<uint32_t>(day) * 0x9E3779B9u + seed) % 100u;
  if (roll < static_cast<uint32_t>(tuning::kRainChancePercent)) return Weather::Rain;
  if (roll < static_cast<uint32_t>(tuning::kRainChancePercent + tuning::kSnowChancePercent)) {
    return Weather::Snow;
  }
  return Weather::Clear;
}

}  // namespace petcore
