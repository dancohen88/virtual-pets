#pragma once
#include <cstdint>

#include "petcore/Awards.h"
#include "petcore/CareStats.h"
#include "petcore/Growth.h"
#include "petcore/Clock.h"
#include "petcore/Needs.h"
#include "petcore/Save.h"
#include "petcore/Schedule.h"
#include "petcore/Shop.h"

namespace petcore {

// What the pet is doing right now, which decides how fast needs change.
enum class Mode { Around, Away, Napping, Asleep };

struct PetState {
  Needs needs;
  float health = tuning::kLevelMax;  // hidden; derived from how long needs stay critical
  float plumpness = 0.0f;            // 0..1, from overfeeding
  bool sleeping = false;             // in bed: put there by the owner, or by bedtime
  bool dozing = false;               // asleep but ready to wake (morning, or rested): waits for the owner
  bool faceDown = false;             // device lying face-down -> nap
  int treats = tuning::kTreatsPerDay;  // today's stash
  int64_t treatsTopUpMs = 0;           // the next morning's top-up (the next wake time)
  int64_t bedtimeMs = 0;               // the next bedtime, when it goes to bed by itself
  bool sick = false;                   // health fell under kSickHealth; cured by medicine, then a sleep
  bool medicated = false;              // sick and has had its medicine: the next sleep cures it
  uint32_t sleptMinutes = 0;           // in bed this sleep: the cure needs kCureSleepMinutes of it
  int64_t lastAlertMs = -(int64_t{1} << 50);  // when it last called for you (AlertPolicy.h)
  bool sulking = false;                // affection ran out: back turned until a few affectionate visits
  int sulkVisitsLeft = 0;
  int64_t lastSulkVisitMs = -(int64_t{1} << 50);
  float visitAffection = 0.0f;         // stroking so far towards the visit being counted
  int coins = 0;                       // the shop's currency (Stage 7); the allowance arrives each morning
  uint32_t luck = 0;                   // xorshift32 state for the allowance's luck (saved: deterministic)
  uint32_t paidBalancedMinutes = 0;    // stats at the last allowance, so each pays for its own day
  uint32_t paidTotalMinutes = 0;
  Inventory inventory;                 // what's been bought (saved in its own section)
  AwardsBook awards;                   // stickers earned and their counters (its own section)
  CareStats stats;                     // how it's been raised since the hatch (saved in its own section)
  Growth growth = Growth::Baby;        // Stage 8 (Growth.h): baby, then teen
  bool readyToGrow = false;            // due to become a teen: waits for the owner to see it (grow())
  bool growthSigns = false;            // the day before (and until it grows): restless, hungrier
  uint32_t teenAtMinute = 0;           // its age (stats.totalMinutes()) when it became a teen
};

class Simulation {
 public:
  Simulation(const Schedule& schedule, int64_t startLocalMs);

  // Advance to a clock reading. A reading earlier than the last one counts as no time.
  void advanceTo(int64_t localNowMs);
  // Advance by an amount of game time. Runs in fixed steps; leftovers carry over,
  // so advanceBy(a); advanceBy(b) gives exactly the same result as advanceBy(a + b).
  void advanceBy(int64_t ms);

  Mode mode() const;
  const PetState& state() const { return pet_; }
  int64_t localTimeMs() const { return simTimeMs_ + carryMs_; }
  Schedule& schedule() { return schedule_; }

  // Owner actions.
  // A meal the pet has just swallowed (it arrives gulp by gulp, see Meal.h); anything past full
  // turns into plumpness. Meals count for breakfast (Awards.h); treats feed through feed().
  void eat(float points);
  // One treat from the stash: happiness and plumpness. False (and no effect) when it's empty.
  bool giveTreat();
  // Affection from being stroked or booped (see Stroking.h: it arrives while the finger moves).
  void stroke(float affection);
  // The ball (Fetch.h): is it up for fetch (not sick, sulking, in bed or worn out)? A ball
  // brought back fills the heart a little, tires it a little and counts towards Ball chaser.
  bool canFetch() const;
  // Why not, when it's only tiredness (not sick, sulking or asleep): it says so.
  bool tooTiredToFetch() const;
  void fetched();
  // Sleep (docs/design.md, "Sleep (slice 4)"). In bed it sleeps until it's wake time (or it's
  // rested, after a daytime sleep), then dozes on until wake(): the owner's tap. A pet woken in the
  // night stays up until put back to bed.
  void putToBed();
  void wake();
  // Tired enough to settle when put to bed: low on energy, or it's bedtime.
  bool readyForBed() const;
  // Hygiene from being scrubbed in the bath (see Bathing.h: it arrives while the finger scrubs).
  void wash(float points);
  // Medicine (docs/design.md, "Stakes"): only a sick pet takes it (false otherwise, no effect).
  // It doesn't cure on the spot: health recovers faster, and the next sleep until rested cures it.
  bool giveMedicine();
  void alerted(int64_t atMs) { pet_.lastAlertMs = atMs; }  // it just called for you
  // The shop (Shop.h). False, and nothing spent, if it can't be afforded or is already owned
  // (or the tin's full).
  bool buy(ShopItem item);
  void devAddCoins(int n) { pet_.coins += n; }  // tests and the simulator, never gameplay
  // A development build (TEST=kit) only, never gameplay: well, over any sulk, and every need
  // full (else low affection would start a new sulk at the next step).
  void devCure() {
    pet_.sick = false;
    pet_.medicated = false;
    pet_.health = tuning::kLevelMax;
    pet_.sulking = false;
    pet_.sulkVisitsLeft = 0;
    for (float& v : pet_.needs.level) v = tuning::kLevelMax;
  }
  // A bought treat from the tin (slot 0..2). The secret favourite (the caller knows it, from
  // PetTraits) gives twice the happiness. False if none left. Like biscuits, it won't end a sulk.
  bool giveShopTreat(int slot, bool favourite);
  // Dress the home in a skin it owns (-1: as it came). False if not owned.
  bool wearSkin(int slot);
  // The Shop section (Shop.h). A save from before the shop keeps an empty inventory.
  void loadInventory(SaveReader& r) { pet_.inventory.load(r); }
  // Something a scene saw that the simulation can't (Awards.h): catches, the favourite spot...
  void note(PetEvent event);
  // The awards book's moments: the next sticker to celebrate on screen, and marking it shown.
  int nextStickerMoment() const { return pet_.awards.nextUnseen(); }
  void stickerShown(Sticker s) { pet_.awards.seen(s); }
  void loadAwards(SaveReader& r) {
    pet_.awards.load(r);
    checkAwards();  // anything already true (an older save) is earned straight away
  }
  void setFaceDown(bool faceDown);
  // Growing up (Growth.h): the baby becomes a teen, in front of the owner. Call it at the moment
  // the screen shows the change; false (and nothing happens) unless readyToGrow.
  bool grow();
  // Development builds only (START=teen), never gameplay: a teen now, whatever its age.
  void devGrowUp() {
    pet_.readyToGrow = true;
    grow();
  }
  // Development and tests only (START=signs, START=ready): the day before, or due to grow now.
  void devGrowthSigns() { pet_.growthSigns = true; }
  void devReadyToGrow() { pet_.readyToGrow = pet_.growthSigns = true; }

  // Parent menu: the clock was corrected by deltaMs (no time passes for the pet; its next bedtime
  // and treat top-up follow the corrected clock), or the routine changed.
  void retime(int64_t deltaMs);
  void setSchedule(const Schedule& schedule);

  // The Pet section of a save (Save.h). Fields missing from an older save keep their defaults.
  void save(SaveWriter& w) const;
  void load(SaveReader& r);
  // The Stats section (CareStats.h). A save from before stats keeps them at zero.
  void loadStats(SaveReader& r) { pet_.stats.load(r); }

 private:
  void step(int64_t ms);
  void addPlumpness(float amount);
  void payAllowance();
  void feed(float points);  // food from any source; eat() is meals
  void checkAwards();

  Schedule schedule_;
  PetState pet_;
  int64_t simTimeMs_;
  int64_t carryMs_ = 0;
  ElapsedTracker tracker_;
};

}  // namespace petcore
