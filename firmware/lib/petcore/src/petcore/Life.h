#pragma once
// The pet's whole life on one time line: Egg -> Hatching -> Baby.
// Owns the clock bookkeeping, so catch-up across the hatch is still deterministic:
// the egg advances in fixed kEggStepMs steps, and once the baby exists the needs
// simulation takes over with its own fixed steps and any leftover time.

#include <cstdint>
#include <optional>

#include "petcore/Clock.h"
#include "petcore/Egg.h"
#include "petcore/Save.h"
#include "petcore/Schedule.h"
#include "petcore/Settings.h"
#include "petcore/Simulation.h"

namespace petcore {

enum class LifeStage { Egg, Hatching, Baby };

class Life {
 public:
  Life(const Schedule& schedule, int64_t startLocalMs);

  // Advance to a clock reading (a reading earlier than the last counts as no time).
  void advanceTo(int64_t localNowMs);
  // Advance by game time. advanceBy(a); advanceBy(b) == advanceBy(a + b).
  void advanceBy(int64_t ms);

  LifeStage stage() const { return stage_; }
  int64_t localTimeMs() const;
  const Schedule& schedule() const { return schedule_; }
  const Egg& egg() const { return egg_; }
  int64_t hatchingStartedMs() const { return hatchingStartMs_; }

  // The baby's needs simulation; only valid once stage() == Baby.
  Simulation& pet() { return *pet_; }
  const Simulation& pet() const { return *pet_; }

  // Egg actions, at the current game time (ignored after hatching).
  void strokeEgg();
  void tapEgg();
  void shakeEgg();
  void tiltEgg(float leanDeg);
  void eggScreenTime(int64_t realMs);  // the screen was on this long with the egg (real time)

  void setFaceDown(bool faceDown);
  void setScreenOn(bool on);

  // Parent menu (docs/design.md, "Time"). A clock correction isn't time passing: the whole life
  // moves with the clock, so setting it 3 h forward doesn't make the pet 3 h hungrier, and
  // bedtimes, the treat top-up and hatch day follow the corrected clock. Call after
  // advanceTo(the old reading); later readings continue from newNowMs.
  void setClock(int64_t newNowMs);
  // The parent changed the routine: deadlines still ahead follow the new one.
  void setSchedule(const Schedule& schedule);

  // The parent menu's PIN and alert level; saved with the life (SaveTag::Settings).
  Settings& settings() { return settings_; }
  const Settings& settings() const { return settings_; }

  // Development builds only (START=baby/signs/ready/teen, see scripts/dev_flags.py): skip
  // incubation and hatch day, so the hatch starts now and the baby follows kHatchingMs later,
  // as it is (Baby), already showing the signs of growing up, ready to grow, or a teen at once.
  // No effect after the egg.
  enum class DevStart { Baby, Signs, Ready, Teen };
  void devHatchNow(DevStart as = DevStart::Baby);

  // The whole life as save sections (see Save.h; SaveStore does the slots). load() replaces
  // this life with the saved one and is false if the record isn't a usable pet, in which case
  // this life may be half-loaded: load into a copy (SaveStore does).
  void save(SaveWriter& w) const;
  bool load(const SaveRecord& record);

 private:
  Schedule schedule_;
  Settings settings_;
  Egg egg_;
  std::optional<Simulation> pet_;
  LifeStage stage_ = LifeStage::Egg;
  int64_t timeMs_;      // start of the next egg step
  int64_t carryMs_ = 0;  // game time not yet stepped
  int64_t hatchingStartMs_ = -1;
  bool faceDown_ = false;
  DevStart devStart_ = DevStart::Baby;  // START=...: how the new pet starts (never saved)
  ElapsedTracker tracker_;
};

}  // namespace petcore
