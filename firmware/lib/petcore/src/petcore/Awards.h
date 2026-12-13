#pragma once
// The awards book (docs/design.md, "Awards book"): 24 stickers on four pages of six. This is the
// game side: which are earned, which still need their on-screen moment, and the counters behind
// the streaks. Simulation earns them (checkAwards); scenes report what only they see through
// Simulation::note(PetEvent). Saved in its own section.
//
// Sticker order is part of the save format (bits of a mask): append new ones, never reorder.

#include <cstdint>

#include "petcore/Save.h"

namespace petcore {

enum class Sticker : uint8_t {
  // Page 1: Firsts
  Hello, FirstBreakfast, RubADub, SweetDreams, NiceCatch, FoundTheSpot,
  // Page 2: Good habits
  BreakfastClub, SqueakyClean, EarlyToBed, BestFriends, PerfectBalance, OldPals,
  // Page 3: Toy box
  BallChaser, FirstSqueak, SqueakAThon, TugOfWar, TugChampion, Collector,
  // Page 4: Funny moments
  Bonk, SnackNinja, RolyPoly, SplashZone, GrumpyPants, FeelingBetter,
  Count
};
constexpr int kStickerCount = static_cast<int>(Sticker::Count);
constexpr int kStickersPerPage = 6;

struct StickerInfo {
  const char* name;
  const char* hint;  // how to earn it, short enough for one size-2 line (26 letters)
  bool secret;       // a "?" and no name until earned
};
constexpr StickerInfo kStickers[kStickerCount] = {
    {"Hello, world", "Hatch from the egg", false},
    {"First breakfast", "Its first meal", false},
    {"Rub-a-dub", "Its first bath", false},
    {"Sweet dreams", "First night in bed", false},
    {"Nice catch", "Catch a flicked treat", false},
    {"Found the spot", "Stroke its best spot", true},
    {"Breakfast club", "Breakfast by 10, 7 days", false},
    {"Squeaky clean", "Never smelly for a week", false},
    {"Early to bed", "7 nights in bed in a row", false},
    {"Best friends", "Loved for 3 days running", false},
    {"Perfect balance", "A day with every need met", false},
    {"Old pals", "30 days together", false},
    {"Ball chaser", "Chase the ball", false},
    {"First squeak", "Squeak the squeaky toy", false},
    {"Squeak-a-thon", "Squeak it 50 times", false},
    {"Tug of war", "Win a tug-of-war", false},
    {"Tug champion", "Win 10 tug-of-wars", false},
    {"Collector", "Own both toys", false},
    {"Bonk!", "A treat bonks its head", true},
    {"Snack ninja", "5 catches in a row", true},
    {"Roly-poly", "Get plump", true},
    {"Splash zone", "Shake it dry yourself", true},
    {"Grumpy pants", "Shaken awake", true},
    {"Feeling better", "Nursed back to health", true},
};
inline const StickerInfo& stickerInfo(Sticker s) { return kStickers[static_cast<int>(s)]; }

// What scenes report that the simulation can't see for itself.
enum class PetEvent : uint8_t {
  TreatCaught, TreatBonked, TreatMissed,  // a flicked biscuit: snapped up, off its head, on the floor
  FavouriteSpot,                          // stroked where it loves it most
  ShookDry,                               // the owner shook it dry (before it shook itself)
  ShakenAwake,                            // woken early by a shake: grumpy
  BallChased, Squeak, TugWon,             // toys (when play exists)
};

struct AwardsBook {
  uint32_t earned = 0;  // bit per Sticker
  uint32_t unseen = 0;  // earned but its moment not shown yet (it may be earned during catch-up)
  // Counters behind the stickers.
  int catchStreak = 0;            // biscuits caught in a row (a bonk or a miss starts again)
  uint32_t squeaks = 0, tugWins = 0;
  bool ballChased = false;
  int breakfastStreak = 0;        // days running with a meal before kBreakfastByMin
  int32_t lastBreakfastDay = -1;  // local day number of the last breakfast
  int bedStreak = 0;              // nights running that ended with it in bed
  uint32_t freshMinutes = 0;      // minutes running not smelly
  uint32_t lovedMinutes = 0;      // minutes running with affection at kBalancedLevel or more
  uint32_t balancedRun = 0;       // minutes running balanced (every need met, not plump)

  static uint32_t maskOf(Sticker s) { return 1u << static_cast<int>(s); }
  bool has(Sticker s) const { return earned & maskOf(s); }
  // Earn it (true if new): it joins the queue of moments to show.
  bool earn(Sticker s) {
    if (has(s)) return false;
    earned |= maskOf(s);
    unseen |= maskOf(s);
    return true;
  }
  int count() const { return __builtin_popcount(earned); }
  // The next sticker waiting for its moment (-1: none), and marking it shown.
  int nextUnseen() const { return unseen ? __builtin_ctz(unseen) : -1; }
  void seen(Sticker s) { unseen &= ~maskOf(s); }

  // The Awards section (SaveTag::Awards): fields in this order forever, new ones appended.
  void save(SaveWriter& w) const {
    w.u32(earned);
    w.u32(unseen);
    w.i32(catchStreak);
    w.u32(squeaks);
    w.u32(tugWins);
    w.flag(ballChased);
    w.i32(breakfastStreak);
    w.i32(lastBreakfastDay);
    w.i32(bedStreak);
    w.u32(freshMinutes);
    w.u32(lovedMinutes);
    w.u32(balancedRun);
  }
  void load(SaveReader& r) {
    r.u32(earned);
    r.u32(unseen);
    const uint32_t valid = (1u << kStickerCount) - 1;
    earned &= valid;
    unseen &= earned;
    r.i32(catchStreak, 0, 1000000);
    r.u32(squeaks);
    r.u32(tugWins);
    r.flag(ballChased);
    r.i32(breakfastStreak, 0, 1000000);
    r.i32(lastBreakfastDay);
    r.i32(bedStreak, 0, 1000000);
    r.u32(freshMinutes);
    r.u32(lovedMinutes);
    r.u32(balancedRun);
  }
};

}  // namespace petcore
