#pragma once
// What the window shows: day or night by the clock, and a weather that each day rolls at
// random. Pure functions of local time, so a day keeps its weather however often you look,
// and tests can pin it down.

#include <cstdint>

namespace petcore {

enum class Weather { Clear, Rain, Snow };

// True between kDaylightStartMinute and kDaylightEndMinute (local time).
bool isDaylight(int64_t localMs);

// The weather for the local calendar day containing localMs. `seed` varies it per device.
Weather weatherOn(int64_t localMs, uint32_t seed = 0);

}  // namespace petcore
