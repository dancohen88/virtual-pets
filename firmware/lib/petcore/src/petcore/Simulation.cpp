#include "petcore/Simulation.h"

#include "petcore/TimeUtil.h"

namespace petcore {

using namespace tuning;

Simulation::Simulation(const Schedule& schedule, int64_t startLocalMs)
    : schedule_(schedule), simTimeMs_(startLocalMs), tracker_(startLocalMs) {
  pet_.treatsTopUpMs = schedule_.nextWakeAfter(startLocalMs);
  pet_.bedtimeMs = schedule_.nextBedtimeAfter(startLocalMs);
  pet_.sleeping = schedule_.activityAt(startLocalMs) == Activity::Asleep;  // born into the night: in bed
  // Each pet its own luck: the hatch time's bits mixed by a golden-ratio multiply (as in splitmix).
  pet_.luck = static_cast<uint32_t>((static_cast<uint64_t>(startLocalMs) * 0x9E3779B97F4A7C15ull) >> 32);
  if (pet_.luck == 0) pet_.luck = 0x9E3779B9u;  // xorshift's one stuck state
}

void Simulation::advanceTo(int64_t localNowMs) { advanceBy(tracker_.elapsedSince(localNowMs)); }

void Simulation::advanceBy(int64_t ms) {
  if (ms <= 0) return;
  carryMs_ += ms;
  while (carryMs_ >= kStepMs) {
    step(kStepMs);
    carryMs_ -= kStepMs;
  }
}

Mode Simulation::mode() const {
  const Activity activity = schedule_.activityAt(simTimeMs_);
  if (pet_.sleeping) return Mode::Asleep;
  if (pet_.faceDown) return Mode::Napping;
  if (activity == Activity::AtSchool) return Mode::Away;
  return Mode::Around;
}

void Simulation::step(int64_t ms) {
  const float hours = static_cast<float>(ms) / static_cast<float>(timeutil::kMsPerHour);
  const Mode m = mode();
  const Activity activityBefore = schedule_.activityAt(simTimeMs_);
  Needs& n = pet_.needs;

  float drain = 1.0f;
  switch (m) {
    case Mode::Around: drain = 1.0f; break;
    case Mode::Away: drain = kAwayMultiplier; break;
    case Mode::Napping: drain = kNapMultiplier; break;
    case Mode::Asleep: drain = kSleepMultiplier; break;
  }

  n[Need::Hunger] -= kHungerDrainPerHour * drain * (pet_.growthSigns ? kGrowthAppetite : 1.0f) * hours;
  n[Need::Affection] -= kAffectionDrainPerHour * drain * hours;
  n[Need::Hygiene] -= kHygieneDrainPerHour * drain * hours;
  if (m == Mode::Asleep) {
    ++pet_.sleptMinutes;  // steps are always one minute
    n[Need::Energy] += kEnergyRegenAsleepPerHour * hours;
  } else if (m == Mode::Napping) {
    n[Need::Energy] += kEnergyRegenNapPerHour * hours;
  } else {
    n[Need::Energy] -= kEnergyDrainPerHour * drain * (pet_.sick ? kSickEnergyMultiplier : 1.0f) * hours;
  }
  n.clampAll();

  pet_.plumpness -= kPlumpnessLossPerHour * hours;
  if (pet_.plumpness < 0.0f) pet_.plumpness = 0.0f;

  int critical = 0;
  for (float level : n.level) {
    if (level < kCriticalLevel) ++critical;
  }
  if (critical > 0) {
    pet_.health -= kHealthLossPerCriticalNeedPerHour * static_cast<float>(critical) * hours;
  } else {
    pet_.health += kHealthRecoveryPerHour * (pet_.medicated ? kMedicineRecoveryMultiplier : 1.0f) * hours;
  }
  if (pet_.health < 0.0f) pet_.health = 0.0f;
  if (pet_.health > kLevelMax) pet_.health = kLevelMax;
  if (!pet_.sick && pet_.health < kSickHealth) pet_.sick = true;
  if (!pet_.sulking && n[Need::Affection] < kSulkAffection) {
    pet_.sulking = true;
    pet_.sulkVisitsLeft = kSulkVisits;
    pet_.visitAffection = 0.0f;
  }

  pet_.stats.countMinute(m, n, pet_.plumpness, pet_.health, pet_.sick, pet_.sulking);  // ms is always one kStepMs minute
  {  // runs of minutes behind the habit stickers (Awards.h)
    AwardsBook& a = pet_.awards;
    a.freshMinutes = n[Need::Hygiene] >= kSmellyLevel ? a.freshMinutes + 1 : 0;
    a.lovedMinutes = n[Need::Affection] >= kBalancedLevel ? a.lovedMinutes + 1 : 0;
    bool balanced = pet_.plumpness < kSpoiledPlumpness;
    for (float l : n.level) balanced = balanced && l >= kBalancedLevel;
    a.balancedRun = balanced ? a.balancedRun + 1 : 0;
  }
  simTimeMs_ += ms;

  // A night slept: still in bed when the schedule's night ends (before bedtime below can reset it).
  if (pet_.sleeping && activityBefore == Activity::Asleep &&
      schedule_.activityAt(simTimeMs_) != Activity::Asleep) {
    ++pet_.stats.nightsSlept;
  }
  if (activityBefore == Activity::Asleep && schedule_.activityAt(simTimeMs_) != Activity::Asleep) {
    pet_.awards.bedStreak = pet_.sleeping ? pet_.awards.bedStreak + 1 : 0;  // a night out of bed breaks it
  }

  // Bedtime: off to bed by itself (the owner is asleep too).
  if (simTimeMs_ >= pet_.bedtimeMs) {
    if (!pet_.sleeping) pet_.sleptMinutes = 0;
    pet_.sleeping = true;
    pet_.dozing = false;
    pet_.bedtimeMs = schedule_.nextBedtimeAfter(simTimeMs_);
  }
  // Night over (or rested, after a daytime sleep): it dozes on until the owner wakes it.
  // Dosed, it sleeps on until it has had the sleep that cures it, however rested it is.
  const bool cureSleepDue = pet_.medicated && pet_.sleptMinutes < kCureSleepMinutes;
  if (pet_.sleeping && !pet_.dozing && n[Need::Energy] >= kAutoWakeEnergy && !cureSleepDue &&
      schedule_.activityAt(simTimeMs_) != Activity::Asleep) {
    pet_.dozing = true;
    ++pet_.stats.sleepsCompleted;
    if (pet_.medicated) {  // medicine, then rest: better
      pet_.awards.earn(Sticker::FeelingBetter);
      pet_.sick = false;
      pet_.medicated = false;
      if (pet_.health < kCuredHealth) pet_.health = kCuredHealth;
    }
  }

  // Morning top-up of the treat stash: back up to a day's worth, never more, however many
  // mornings went by unvisited.
  if (simTimeMs_ >= pet_.treatsTopUpMs) {
    pet_.treats = kTreatsPerDay;
    pet_.treatsTopUpMs = schedule_.nextWakeAfter(simTimeMs_);
    payAllowance();
  }
  // Growing up: due once old enough and grown enough (Growth.h); it then waits to be seen.
  if (pet_.growth == Growth::Baby) {
    if (!pet_.readyToGrow && growth::ready(pet_.stats)) pet_.readyToGrow = true;
    if (!pet_.growthSigns && (pet_.readyToGrow || growth::signs(pet_.stats))) pet_.growthSigns = true;
  }
  checkAwards();
}

bool Simulation::grow() {
  if (!pet_.readyToGrow || pet_.growth != Growth::Baby) return false;
  pet_.growth = Growth::Teen;
  pet_.readyToGrow = false;
  pet_.growthSigns = false;
  pet_.teenAtMinute = pet_.stats.totalMinutes();
  return true;
}

// The morning allowance: base + care bonus for the day since the last one + a little luck.
void Simulation::payAllowance() {
  const CareStats& s = pet_.stats;
  const uint32_t minutes = s.totalMinutes() - pet_.paidTotalMinutes;
  const uint32_t balanced = s.balancedMinutes - pet_.paidBalancedMinutes;
  pet_.paidTotalMinutes = s.totalMinutes();
  pet_.paidBalancedMinutes = s.balancedMinutes;
  int bonus = 0;
  if (minutes > 0) bonus = static_cast<int>(kAllowanceCareBonus * balanced / minutes);
  // xorshift32 (Marsaglia): tiny, and the same sequence every time from the same saved state.
  uint32_t x = pet_.luck ? pet_.luck : 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  pet_.luck = x;
  const int luck = static_cast<int>(x % (kAllowanceLuck + 1));
  const int paid = kAllowanceBase + bonus + luck;
  pet_.coins += paid;
  pet_.stats.coinsEarned += static_cast<uint32_t>(paid);
}

void Simulation::eat(float points) {
  if (points <= 0.0f) return;
  pet_.stats.mealFood += points;
  // Breakfast: a meal before kBreakfastByMin; days running make a streak.
  const int64_t day = simTimeMs_ / timeutil::kMsPerDay;
  if ((simTimeMs_ % timeutil::kMsPerDay) < kBreakfastByMin * timeutil::kMsPerMinute &&
      day != pet_.awards.lastBreakfastDay) {
    pet_.awards.breakfastStreak = day == pet_.awards.lastBreakfastDay + 1 ? pet_.awards.breakfastStreak + 1 : 1;
    pet_.awards.lastBreakfastDay = static_cast<int32_t>(day);
  }
  feed(points);
  checkAwards();
}

void Simulation::feed(float points) {
  if (points <= 0.0f) return;
  pet_.stats.foodEaten += points;
  float& hunger = pet_.needs[Need::Hunger];
  hunger += points;
  if (hunger > kLevelMax) {
    addPlumpness((hunger - kLevelMax) * kPlumpnessPerOverflowPoint);
    hunger = kLevelMax;
  }
}

bool Simulation::giveTreat() {
  if (pet_.treats <= 0) return false;
  --pet_.treats;
  ++pet_.stats.treatsGiven;
  pet_.stats.affectionGiven += kTreatAffection;
  pet_.needs[Need::Affection] += kTreatAffection;
  pet_.needs.clampAll();
  feed(kTreatHunger);
  addPlumpness(kTreatPlumpness);
  checkAwards();
  return true;
}

void Simulation::addPlumpness(float amount) {
  pet_.plumpness += amount;
  if (pet_.plumpness > 1.0f) pet_.plumpness = 1.0f;
}

void Simulation::stroke(float affection) {
  if (affection <= 0.0f) return;
  pet_.stats.affectionGiven += affection;
  // Sulking: enough stroking in one visit, long enough after the last, counts towards forgiving.
  if (pet_.sulking && simTimeMs_ - pet_.lastSulkVisitMs >= kSulkVisitGapMin * timeutil::kMsPerMinute) {
    pet_.visitAffection += affection;
    if (pet_.visitAffection >= kSulkVisitAffection) {
      pet_.visitAffection = 0.0f;
      pet_.lastSulkVisitMs = simTimeMs_;
      if (--pet_.sulkVisitsLeft <= 0) pet_.sulking = false;
    }
  }
  pet_.needs[Need::Affection] += affection;
  pet_.needs.clampAll();
}

void Simulation::putToBed() {
  if (!pet_.sleeping) pet_.sleptMinutes = 0;
  pet_.sleeping = true;
  pet_.dozing = false;
}
bool Simulation::readyForBed() const {
  if (pet_.sick && pet_.medicated) return true;  // dosed: off to bed for its cure, however rested
  return pet_.needs[Need::Energy] < kSettleMaxEnergy || schedule_.activityAt(simTimeMs_) == Activity::Asleep;
}

void Simulation::wake() {
  pet_.sleeping = false;
  pet_.dozing = false;
}
void Simulation::wash(float points) {
  if (points <= 0.0f) return;
  pet_.stats.hygieneScrubbed += points;
  checkAwards();
  pet_.needs[Need::Hygiene] += points;
  pet_.needs.clampAll();
}
bool Simulation::buy(ShopItem item) {
  const ItemInfo& info = itemInfo(item);
  if (pet_.coins < info.price || !pet_.inventory.canAdd(item)) return false;
  pet_.coins -= info.price;
  pet_.inventory.add(item);
  checkAwards();
  return true;
}

bool Simulation::giveShopTreat(int slot, bool favourite) {
  if (slot < 0 || slot >= kShopTreatCount || pet_.inventory.treats[slot] <= 0) return false;
  --pet_.inventory.treats[slot];
  ++pet_.stats.treatsGiven;
  const float affection = kTreatAffection * (favourite ? kFavouriteTreatMultiplier : 1.0f);
  pet_.stats.affectionGiven += affection;
  pet_.needs[Need::Affection] += affection;
  pet_.needs.clampAll();
  feed(kTreatHunger);
  addPlumpness(kTreatPlumpness);
  checkAwards();
  return true;
}

bool Simulation::wearSkin(int slot) {
  if (slot >= kShopSkinCount || (slot >= 0 && !pet_.inventory.skins[slot])) return false;
  pet_.inventory.skinWorn = slot < 0 ? -1 : slot;
  return true;
}

bool Simulation::canFetch() const {
  return !pet_.sick && !pet_.sulking && !pet_.sleeping && pet_.needs[Need::Energy] >= kFetchMinEnergy;
}

bool Simulation::tooTiredToFetch() const {
  return !pet_.sick && !pet_.sulking && !pet_.sleeping && pet_.needs[Need::Energy] < kFetchMinEnergy;
}

void Simulation::fetched() {
  pet_.stats.affectionGiven += kFetchAffection;
  ++pet_.stats.fetches;
  pet_.needs[Need::Affection] += kFetchAffection;
  pet_.needs[Need::Energy] -= kFetchEnergy;
  pet_.needs.clampAll();
  note(PetEvent::BallChased);
}

bool Simulation::giveMedicine() {
  if (!pet_.sick || pet_.medicated) return false;
  pet_.medicated = true;
  ++pet_.stats.medicineGiven;
  return true;
}

void Simulation::setFaceDown(bool faceDown) { pet_.faceDown = faceDown; }

void Simulation::note(PetEvent event) {
  AwardsBook& a = pet_.awards;
  switch (event) {
    case PetEvent::TreatCaught:
      ++a.catchStreak;
      a.earn(Sticker::NiceCatch);
      if (a.catchStreak >= kSnackNinjaCatches) a.earn(Sticker::SnackNinja);
      break;
    case PetEvent::TreatBonked:
      a.catchStreak = 0;
      a.earn(Sticker::Bonk);
      break;
    case PetEvent::TreatMissed: a.catchStreak = 0; break;
    case PetEvent::FavouriteSpot: a.earn(Sticker::FoundTheSpot); break;
    case PetEvent::ShookDry: a.earn(Sticker::SplashZone); break;
    case PetEvent::ShakenAwake: a.earn(Sticker::GrumpyPants); break;
    case PetEvent::BallChased: a.ballChased = true; break;
    case PetEvent::Squeak: ++a.squeaks; break;
    case PetEvent::TugWon: ++a.tugWins; break;
  }
  checkAwards();
}

// Everything the simulation can see for itself (scene events are earned in note()).
void Simulation::checkAwards() {
  AwardsBook& a = pet_.awards;
  const CareStats& s = pet_.stats;
  constexpr uint32_t kDayMin = 24 * 60;
  a.earn(Sticker::Hello);  // it exists: it hatched
  if (s.mealFood > 0.0f) a.earn(Sticker::FirstBreakfast);
  if (s.hygieneScrubbed > 0.0f) a.earn(Sticker::RubADub);
  if (s.nightsSlept > 0) a.earn(Sticker::SweetDreams);
  if (a.breakfastStreak >= kBreakfastClubDays) a.earn(Sticker::BreakfastClub);
  if (a.freshMinutes >= kSqueakyCleanDays * kDayMin) a.earn(Sticker::SqueakyClean);
  if (a.bedStreak >= kEarlyToBedNights) a.earn(Sticker::EarlyToBed);
  if (a.lovedMinutes >= kBestFriendsDays * kDayMin) a.earn(Sticker::BestFriends);
  if (a.balancedRun >= static_cast<uint32_t>(kPerfectBalanceHours) * 60) a.earn(Sticker::PerfectBalance);
  if (s.totalMinutes() >= kOldPalsDays * kDayMin) a.earn(Sticker::OldPals);
  if (a.ballChased) a.earn(Sticker::BallChaser);
  if (a.squeaks >= 1) a.earn(Sticker::FirstSqueak);
  if (a.squeaks >= static_cast<uint32_t>(kSqueakAThonSqueaks)) a.earn(Sticker::SqueakAThon);
  if (a.tugWins >= 1) a.earn(Sticker::TugOfWar);
  if (a.tugWins >= static_cast<uint32_t>(kTugChampionWins)) a.earn(Sticker::TugChampion);
  if (pet_.inventory.toys[0] && pet_.inventory.toys[1]) a.earn(Sticker::Collector);
  if (pet_.plumpness >= kSpoiledPlumpness) a.earn(Sticker::RolyPoly);
}

void Simulation::retime(int64_t deltaMs) {
  simTimeMs_ += deltaMs;
  pet_.lastAlertMs += deltaMs;
  pet_.lastSulkVisitMs += deltaMs;
  tracker_ = ElapsedTracker(tracker_.last() + deltaMs);
  setSchedule(schedule_);
}

void Simulation::setSchedule(const Schedule& schedule) {
  schedule_ = schedule;
  pet_.bedtimeMs = schedule_.nextBedtimeAfter(simTimeMs_);
  pet_.treatsTopUpMs = schedule_.nextWakeAfter(simTimeMs_);
}

// Save fields, in this order forever: append new ones at the end (see Save.h). The schedule
// isn't here: Life saves it once and hands it back on load.
void Simulation::save(SaveWriter& w) const {
  for (float level : pet_.needs.level) w.f32(level);
  w.f32(pet_.health);
  w.f32(pet_.plumpness);
  w.flag(pet_.sleeping);
  w.flag(pet_.faceDown);
  w.i32(pet_.treats);
  w.i64(pet_.treatsTopUpMs);
  w.i64(simTimeMs_);
  w.i64(carryMs_);
  w.i64(tracker_.last());
  w.flag(pet_.dozing);
  w.i64(pet_.bedtimeMs);
  w.flag(pet_.sick);
  w.flag(pet_.medicated);
  w.i64(pet_.lastAlertMs);
  w.flag(pet_.sulking);
  w.i32(pet_.sulkVisitsLeft);
  w.i64(pet_.lastSulkVisitMs);
  w.f32(pet_.visitAffection);
  w.i32(pet_.coins);
  w.u32(pet_.luck);
  w.u32(pet_.paidBalancedMinutes);
  w.u32(pet_.paidTotalMinutes);
  w.i32(static_cast<int32_t>(pet_.growth));  // Stage 8
  w.flag(pet_.readyToGrow);
  w.flag(pet_.growthSigns);
  w.u32(pet_.teenAtMinute);
  w.u32(pet_.sleptMinutes);  // Stage 9
}

void Simulation::load(SaveReader& r) {
  for (float& level : pet_.needs.level) r.f32(level);
  r.f32(pet_.health);
  r.f32(pet_.plumpness);
  r.flag(pet_.sleeping);
  r.flag(pet_.faceDown);
  r.i32(pet_.treats, 0, 1000);
  r.i64(pet_.treatsTopUpMs);
  r.i64(simTimeMs_);
  r.i64(carryMs_);
  int64_t clock = simTimeMs_ + carryMs_;
  r.i64(clock);
  tracker_ = ElapsedTracker(clock);
  r.flag(pet_.dozing);
  pet_.bedtimeMs = schedule_.nextBedtimeAfter(simTimeMs_);  // for a save from before bedtimes
  r.i64(pet_.bedtimeMs);
  r.flag(pet_.sick);
  r.flag(pet_.medicated);
  r.i64(pet_.lastAlertMs);
  r.flag(pet_.sulking);
  r.i32(pet_.sulkVisitsLeft, 0, kSulkVisits);
  r.i64(pet_.lastSulkVisitMs);
  r.f32(pet_.visitAffection);
  r.i32(pet_.coins, 0, 1000000);
  r.u32(pet_.luck);
  r.u32(pet_.paidBalancedMinutes);
  r.u32(pet_.paidTotalMinutes);
  int growthStage = static_cast<int>(Growth::Baby);  // a save from before growth: a baby, worked out again next step
  r.i32(growthStage, static_cast<int>(Growth::Baby), static_cast<int>(Growth::Teen));
  pet_.growth = static_cast<Growth>(growthStage);
  r.flag(pet_.readyToGrow);
  r.flag(pet_.growthSigns);
  r.u32(pet_.teenAtMinute);
  r.u32(pet_.sleptMinutes);  // a save from before it: 0, so a dosed pet asleep now sleeps its 2 hours
}

}  // namespace petcore
