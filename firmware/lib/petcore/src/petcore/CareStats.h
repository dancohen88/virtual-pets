#pragma once
// How the pet has been raised, counted from the hatch (docs/design.md, "Evolution tree" and
// "Growth after hatching"). Nothing reads these yet: growth points and the adult a pet becomes
// will be worked out FROM them later, so they record facts (minutes, amounts, counts), never a
// score. A formula tuned in a later stage then still applies to the whole life, which a stored
// score couldn't.
//
// Time counters are whole minutes and level sums are whole numbers, not floats: a month of
// adding one minute at a time stays exact, and catch-up stays bit-for-bit deterministic.

#include <cstdint>

#include "petcore/Needs.h"
#include "petcore/Save.h"

namespace petcore {

enum class Mode;

struct CareStats {
  // Time, one count per simulated minute.
  uint32_t minutes[4] = {};                    // by Mode: Around, Away, Napping, Asleep
  uint32_t needLevelSum[kNeedCount] = {};      // each need's level (0..100, rounded) per minute: sum / total minutes = average
  uint32_t criticalMinutes[kNeedCount] = {};   // minutes each need spent below kCriticalLevel (neglect)
  uint32_t balancedMinutes = 0;                // every need at kBalancedLevel or more and not plump (best self)
  uint32_t plumpMinutes = 0;                   // plumpness at kSpoiledPlumpness or more (spoiled)
  uint32_t healthSum = 0;                      // hidden health (0..100, rounded) per minute
  // What the owner did.
  float foodEaten = 0.0f;        // hunger points swallowed, past full included (a full bowl is kMealAmount)
  float affectionGiven = 0.0f;   // from stroking, boops and treats
  float hygieneScrubbed = 0.0f;  // from bath scrubbing
  uint32_t treatsGiven = 0;
  uint32_t sleepsCompleted = 0;  // slept until rested (it then dozes, waiting to be woken)
  uint32_t nightsSlept = 0;      // in bed when the night ended at the schedule's wake time
  uint32_t sickMinutes = 0;      // minutes spent sick
  uint32_t medicineGiven = 0;
  uint32_t sulkMinutes = 0;      // minutes spent sulking
  uint32_t coinsEarned = 0;      // allowance (and later bones) over the whole life
  float mealFood = 0.0f;         // hunger points from meals only (foodEaten includes treats)
  uint32_t fetches = 0;          // balls brought back (Stage 7)

  uint32_t totalMinutes() const { return minutes[0] + minutes[1] + minutes[2] + minutes[3]; }

  // One simulated minute in this state, after its needs have changed.
  void countMinute(Mode mode, const Needs& needs, float plumpness, float health, bool sick, bool sulking);

  // The Stats section of a save: fields in this order forever, new ones appended (Save.h).
  void save(SaveWriter& w) const;
  void load(SaveReader& r);
};

bool operator==(const CareStats& a, const CareStats& b);

}  // namespace petcore
