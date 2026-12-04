#include "petcore/Schedule.h"

#include "petcore/TimeUtil.h"

namespace petcore {

const DayProfile& Schedule::profileFor(int weekdayIndex) const {
  const bool isWeekend = (weekdayIndex == 0 || weekdayIndex == 6);
  return isWeekend ? weekend : weekday;
}

Activity Schedule::activityAt(int64_t localMs) const {
  const int wd = timeutil::weekday(localMs);
  const int minute = timeutil::minuteOfDay(localMs);
  const DayProfile& today = profileFor(wd);
  // An evening's bedtime belongs to the *next* day: Sunday night is a school night,
  // Friday night is not.
  const DayProfile& tomorrow = profileFor((wd + 1) % 7);

  if (minute < today.wakeMin || minute >= tomorrow.bedtimeMin) return Activity::Asleep;
  if (today.school && !holiday && minute >= today.schoolStartMin && minute < today.schoolEndMin) {
    return Activity::AtSchool;
  }
  return Activity::Around;
}

int64_t Schedule::nextWakeAfter(int64_t localMs) const {
  const int64_t dayStart = localMs - static_cast<int64_t>(timeutil::minuteOfDay(localMs)) *
                                         timeutil::kMsPerMinute -
                           localMs % timeutil::kMsPerMinute;
  const int wd = timeutil::weekday(localMs);
  const int64_t todayWake = dayStart + profileFor(wd).wakeMin * timeutil::kMsPerMinute;
  if (todayWake > localMs) return todayWake;
  return dayStart + timeutil::kMsPerDay + profileFor((wd + 1) % 7).wakeMin * timeutil::kMsPerMinute;
}

int64_t Schedule::nextBedtimeAfter(int64_t localMs) const {
  const int64_t dayStart = localMs - static_cast<int64_t>(timeutil::minuteOfDay(localMs)) *
                                         timeutil::kMsPerMinute -
                           localMs % timeutil::kMsPerMinute;
  const int wd = timeutil::weekday(localMs);
  const int64_t tonight = dayStart + profileFor((wd + 1) % 7).bedtimeMin * timeutil::kMsPerMinute;
  if (tonight > localMs) return tonight;
  return dayStart + timeutil::kMsPerDay + profileFor((wd + 2) % 7).bedtimeMin * timeutil::kMsPerMinute;
}

}  // namespace petcore
