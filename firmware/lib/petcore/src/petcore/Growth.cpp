#include "petcore/Growth.h"

#include "petcore/Tuning.h"

namespace petcore {
namespace growth {

using namespace tuning;

namespace {
constexpr uint32_t kHour = 60;  // minutes
}

float points(const CareStats& s) {
  return s.mealFood / kMealAmount * kGrowthPerMeal + s.hygieneScrubbed / kLevelMax * kGrowthPerBath +
         static_cast<float>(s.nightsSlept) * kGrowthPerNight + static_cast<float>(s.fetches) * kGrowthPerFetch +
         static_cast<float>(s.balancedMinutes) / kHour * kGrowthPerBalancedHour +
         s.affectionGiven / kLevelMax * kGrowthPerAffection;
}

bool ready(const CareStats& s) {
  const uint32_t age = s.totalMinutes();
  if (age >= kTeenLatestHours * kHour) return true;
  return age >= kTeenEarliestHours * kHour && points(s) >= kTeenPoints;
}

bool signs(const CareStats& s) {
  const uint32_t age = s.totalMinutes();
  const uint32_t window = kGrowthSignsHours * kHour;
  if (age + window >= kTeenLatestHours * kHour) return true;  // a day before the latest it can be
  // Otherwise once it's within a day's care of the points (and of the earliest age). Not a forecast
  // from its pace so far: a newborn starts with every need full, so its first day is balanced
  // whatever the owner does, and a forecast from it ran up to two days early.
  return age + window >= kTeenEarliestHours * kHour && points(s) + kGrowthSignsPoints >= kTeenPoints;
}

}  // namespace growth
}  // namespace petcore
