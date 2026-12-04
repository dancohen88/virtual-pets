#pragma once
// Alerts (docs/design.md, "Time"): the pet calls for you (a bark and a buzz) when it needs
// something, only while you're around by the schedule (not at school, not at night) and only as
// often as the parent's alert level allows. Ignoring one costs nothing: needs just keep draining.
// Pure decisions, tested on the host; App plays the call and the device's deep sleep wakes on a
// timer at nextAlertCheckMs() so it can call while asleep.

#include <cstdint>

#include "petcore/Schedule.h"
#include "petcore/Settings.h"
#include "petcore/Simulation.h"
#include "petcore/TimeUtil.h"
#include "petcore/Tuning.h"

namespace petcore {

// The least time between two calls at this level (0: never calls).
inline int64_t alertGapMs(AlertLevel level) {
  switch (level) {
    case AlertLevel::Rare: return tuning::kAlertGapRareMin * timeutil::kMsPerMinute;
    case AlertLevel::Normal: return tuning::kAlertGapNormalMin * timeutil::kMsPerMinute;
    case AlertLevel::Persistent: return tuning::kAlertGapPersistentMin * timeutil::kMsPerMinute;
    case AlertLevel::Off: break;
  }
  return 0;
}

// Something worth calling about: sick, or a need low (Rare waits until one is critical).
inline bool wantsAttention(const PetState& pet, AlertLevel level) {
  if (pet.sick) return true;
  const float below = level == AlertLevel::Rare ? tuning::kCriticalLevel : tuning::kHintLevel;
  for (float l : pet.needs.level) {
    if (l < below) return true;
  }
  return false;
}

inline bool alertDue(const PetState& pet, const Schedule& schedule, AlertLevel level, int64_t nowMs) {
  const int64_t gap = alertGapMs(level);
  if (gap == 0 || pet.sleeping) return false;
  if (schedule.activityAt(nowMs) != Activity::Around) return false;
  if (nowMs - pet.lastAlertMs < gap) return false;
  return wantsAttention(pet, level);
}

// When a sleeping device should next wake to check: a gap from now (or from the last call, if
// that's later), moved on to the next time the owner is around. -1: never (alerts off).
inline int64_t nextAlertCheckMs(const PetState& pet, const Schedule& schedule, AlertLevel level,
                                int64_t nowMs) {
  const int64_t gap = alertGapMs(level);
  if (gap == 0) return -1;
  const int64_t check = tuning::kAlertCheckMin * timeutil::kMsPerMinute;
  int64_t t = nowMs + check;
  if (pet.lastAlertMs + gap > t) t = pet.lastAlertMs + gap;
  // Skip nights and school, in quarter hours on the clock (the menu sets times in 15-minute
  // steps, so this lands right on wake-up or the end of school), at most two days ahead.
  const int64_t step = 15 * timeutil::kMsPerMinute;
  if (schedule.activityAt(t) != Activity::Around) t = (t + step - 1) / step * step;
  for (int i = 0; i < 2 * 24 * 4 && schedule.activityAt(t) != Activity::Around; ++i) t += step;
  return t;
}

}  // namespace petcore
