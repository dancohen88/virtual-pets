#include "petcore/CareStats.h"

#include <cstring>

#include "petcore/Simulation.h"
#include "petcore/Tuning.h"

namespace petcore {

using namespace tuning;

namespace {
uint32_t rounded(float level) { return static_cast<uint32_t>(level + 0.5f); }  // levels are 0..100
}  // namespace

void CareStats::countMinute(Mode mode, const Needs& needs, float plumpness, float health, bool sick, bool sulking) {
  if (sick) ++sickMinutes;
  if (sulking) ++sulkMinutes;
  ++minutes[static_cast<int>(mode)];
  const bool plump = plumpness >= kSpoiledPlumpness;
  bool balanced = !plump;
  for (int i = 0; i < kNeedCount; ++i) {
    needLevelSum[i] += rounded(needs.level[i]);
    if (needs.level[i] < kCriticalLevel) ++criticalMinutes[i];
    if (needs.level[i] < kBalancedLevel) balanced = false;
  }
  if (balanced) ++balancedMinutes;
  if (plump) ++plumpMinutes;
  healthSum += rounded(health);
}

void CareStats::save(SaveWriter& w) const {
  for (uint32_t m : minutes) w.u32(m);
  for (uint32_t s : needLevelSum) w.u32(s);
  for (uint32_t c : criticalMinutes) w.u32(c);
  w.u32(balancedMinutes);
  w.u32(plumpMinutes);
  w.u32(healthSum);
  w.f32(foodEaten);
  w.f32(affectionGiven);
  w.f32(hygieneScrubbed);
  w.u32(treatsGiven);
  w.u32(sleepsCompleted);
  w.u32(nightsSlept);
  w.u32(sickMinutes);
  w.u32(medicineGiven);
  w.u32(sulkMinutes);
  w.u32(coinsEarned);
  w.f32(mealFood);
  w.u32(fetches);
}

void CareStats::load(SaveReader& r) {
  for (uint32_t& m : minutes) r.u32(m);
  for (uint32_t& s : needLevelSum) r.u32(s);
  for (uint32_t& c : criticalMinutes) r.u32(c);
  r.u32(balancedMinutes);
  r.u32(plumpMinutes);
  r.u32(healthSum);
  r.f32(foodEaten);
  r.f32(affectionGiven);
  r.f32(hygieneScrubbed);
  r.u32(treatsGiven);
  r.u32(sleepsCompleted);
  r.u32(nightsSlept);
  r.u32(sickMinutes);
  r.u32(medicineGiven);
  r.u32(sulkMinutes);
  r.u32(coinsEarned);
  r.f32(mealFood);
  r.u32(fetches);
}

bool operator==(const CareStats& a, const CareStats& b) {
  // Plain data with no padding-sensitive members to worry about field by field; compare exactly.
  return std::memcmp(a.minutes, b.minutes, sizeof a.minutes) == 0 &&
         std::memcmp(a.needLevelSum, b.needLevelSum, sizeof a.needLevelSum) == 0 &&
         std::memcmp(a.criticalMinutes, b.criticalMinutes, sizeof a.criticalMinutes) == 0 &&
         a.balancedMinutes == b.balancedMinutes && a.plumpMinutes == b.plumpMinutes &&
         a.healthSum == b.healthSum && a.foodEaten == b.foodEaten &&
         a.affectionGiven == b.affectionGiven && a.hygieneScrubbed == b.hygieneScrubbed &&
         a.treatsGiven == b.treatsGiven && a.sleepsCompleted == b.sleepsCompleted &&
         a.nightsSlept == b.nightsSlept && a.sickMinutes == b.sickMinutes &&
         a.medicineGiven == b.medicineGiven && a.sulkMinutes == b.sulkMinutes &&
         a.coinsEarned == b.coinsEarned && a.mealFood == b.mealFood &&
         a.fetches == b.fetches;
}

}  // namespace petcore
