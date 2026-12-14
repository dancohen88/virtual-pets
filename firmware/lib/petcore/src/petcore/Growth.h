#pragma once
// Growing up (docs/design.md, "Growth after hatching"): when the baby is ready to become a teen,
// and when the signs show the day before.
//
// Worked out from the care stats (CareStats.h) every time, never kept as a running score: the
// stats are facts counted since the hatch, so these rules cover the whole life, including the
// days before this firmware existed, and retuning them later still applies to all of it.
//
// The pet's age is stats.totalMinutes(): one count for every simulated minute since the hatch.
// A teen stays a teen (the "lazy teen phase") until adults arrive with the first update.

#include <cstdint>

#include "petcore/CareStats.h"

namespace petcore {

enum class Growth : int32_t { Baby = 0, Teen = 1 };  // saved as its number: never renumber

namespace growth {

// Points from good care: meals, baths, nights slept, play, time balanced and affection.
float points(const CareStats& stats);

// Ready to become a teen: at least kTeenEarliestHours old with kTeenPoints, or kTeenLatestHours
// old whatever the care (slower with less care, never held back for good).
bool ready(const CareStats& stats);

// About a day to go: within kGrowthSignsHours of the latest age, or of the earliest age and
// within kGrowthSignsPoints (a day's ordinary care) of the points.
bool signs(const CareStats& stats);

}  // namespace growth
}  // namespace petcore
