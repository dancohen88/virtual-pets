#pragma once
// Every gameplay number lives here, so balancing never means hunting through logic.
// Units: need levels are 0..100 (100 = fully met); rates are per hour of game time.

#include <cstdint>

namespace petcore::tuning {

constexpr float kLevelMax = 100.0f;

// --- Drain while the pet is "around" (awake and the owner is nearby) ---
constexpr float kHungerDrainPerHour = 10.0f;    // full -> starving in ~10 h
constexpr float kAffectionDrainPerHour = 8.0f;
constexpr float kEnergyDrainPerHour = 6.0f;
constexpr float kHygieneDrainPerHour = 4.0f;

// --- Asymmetric decay: needs fall much more slowly when the owner can't help ---
constexpr float kAwayMultiplier = 0.25f;   // owner at school
constexpr float kSleepMultiplier = 0.15f;  // night-time / put to bed
constexpr float kNapMultiplier = 0.30f;    // device left face-down

// --- Rest ---
constexpr float kEnergyRegenAsleepPerHour = 14.0f;
constexpr float kEnergyRegenNapPerHour = 6.0f;
constexpr float kAutoWakeEnergy = 95.0f;  // rested enough to doze, waiting to be woken (outside bedtime)

// --- Hidden health: derived from how long needs stay critical ---
constexpr float kCriticalLevel = 20.0f;
constexpr float kHealthLossPerCriticalNeedPerHour = 4.0f;
constexpr float kHealthRecoveryPerHour = 2.0f;

// --- Sick and medicine (Stage 6): docs/design.md, "Stakes" and "Recovery takes effort" ---
// Health under kSickHealth makes it sick, and it stays sick until it's had medicine AND then
// slept until rested: never one tap. Medicine speeds health's recovery meanwhile.
constexpr float kSickHealth = 40.0f;            // at one critical need (-4/h) that's ~15 h of neglect
// The sick look on every pose (ImageCache::getSick, and the art's own sick and medicine loops,
// graded in Blender with the same numbers: art/models/looks_common.py sickly): the ink kept, the
// rest moved ~42% of the way to the pet's unwell colour. The sausage dog's pale blue-grey was
// measured from its art; on the husky's own blue-grey coat it barely showed, so the husky turns a
// sickly green instead (#44, decided 2026-12-17 from the true-size mockup). PetTraits picks one.
struct SickLook {
  int tint[3];  // the unwell colour, 8-bit RGB
  int mix;      // out of 256: how far towards it
};
constexpr SickLook kSausageDogSick{{166, 186, 196}, 108};
constexpr SickLook kHuskySick{{178, 196, 110}, 108};
constexpr int kSickInkLight = 50;              // lightness (0-255) at or under this: ink, kept
constexpr int kSickFullLight = 77;             // ...ramping to the full mix by this
constexpr float kMedicineRecoveryMultiplier = 3.0f;
constexpr float kCuredHealth = 60.0f;           // a cure lifts health at least this far
// Dosed, it's always ready for bed (a well-tended sick pet wasn't tired enough in the day, so it
// couldn't take its cure until night), and it must sleep this long, so the cure is never one tap.
constexpr uint32_t kCureSleepMinutes = 120;
// Its hints (SickGuide.h), real seconds, the egg's rhythm: after a wait, then again every so often.
constexpr float kSickHintDelayS = 3.0f;
constexpr float kSickHintEveryS = 20.0f;
// "Not now" (an action it can't do yet): its reason shows in the hint pill this long.
constexpr float kRefusalS = 2.5f;
constexpr float kSickEnergyMultiplier = 1.5f;   // a sick pet tires faster (sleepy, under the weather)

// --- Sulking (Stage 6): docs/design.md, "Stakes" and "Recovery takes effort" ---
// Affection under kSulkAffection and it sulks (back turned) until a few affectionate VISITS:
// stroking worth kSulkVisitAffection, at least kSulkVisitGapMin after the last visit that counted,
// so one long session can't fix it. Treats don't count: it won't be bribed.
constexpr float kSulkAffection = 20.0f;
constexpr int kSulkVisits = 3;
constexpr float kSulkVisitAffection = 10.0f;
constexpr int kSulkVisitGapMin = 20;

// --- Coins (Stage 7 groundwork): a daily allowance at each morning's wake time ---
// Never taken away. Base + a bonus for the share of the day spent balanced (kBalancedLevel) +
// a little luck, from a saved pseudo-random generator so catch-up stays deterministic.
constexpr int kAllowanceBase = 5;
constexpr int kAllowanceCareBonus = 10;  // the whole day balanced
constexpr int kAllowanceLuck = 3;        // plus 0..this

// --- Shop (Stage 7, Shop.h). A balanced day earns ~15-18 coins: treats are a few a day's care,
// toys a few days, skins about a week of good care ("the big goal").
constexpr int kPriceTreatCheap = 3;
constexpr int kPriceTreatMid = 4;
constexpr int kPriceTreatDear = 6;
constexpr int kPriceSqueakyToy = 40;
constexpr int kPriceRope = 50;
constexpr int kPriceSkin1 = 100;
constexpr int kPriceSkin2 = 120;
constexpr int kShopTreatMax = 9;               // a full tin of each treat
// On sale yet? Toys and skins show "Soon" in the launch build: their play and art come with the
// reflash (docs/design.md, "What buying does"), which flips these.
constexpr bool kToysOnSale = false;
constexpr bool kSkinsOnSale = false;
constexpr float kFavouriteTreatMultiplier = 2.0f;  // the secret favourite: twice the happiness

// --- Awards book (Stage 7, Awards.h): what each sticker takes ---
constexpr int kBreakfastByMin = 10 * 60;  // a meal before 10:00 is breakfast
constexpr int kBreakfastClubDays = 7;
constexpr int kSqueakyCleanDays = 7;      // never under kSmellyLevel
constexpr int kEarlyToBedNights = 7;
constexpr int kBestFriendsDays = 3;       // affection never under kBalancedLevel
constexpr int kPerfectBalanceHours = 24;  // balanced (every need at kBalancedLevel+, not plump) throughout
constexpr int kOldPalsDays = 30;
constexpr int kSnackNinjaCatches = 5;
constexpr int kSqueakAThonSqueaks = 50;
constexpr int kTugChampionWins = 10;

// --- Care stats (CareStats.h): how the pet is being raised, counted from the hatch ---
// Facts only; growth points and the adult it becomes are worked out from them later.
constexpr float kBalancedLevel = 40.0f;     // a minute counts as balanced with every need at least this...
constexpr float kSpoiledPlumpness = 0.5f;   // ...and plumpness under this (at or over it counts as spoiled)

// --- Growing up (Stage 8, Growth.h; docs/design.md, "Growth after hatching") ---
// Baby -> teen between 3 and 4 days after the hatch: sooner with good care, never later than 4 days.
// Points are worked out from the care stats above, so they cover the whole life since the hatch.
// A well-looked-after day earns about 18-22; a bare-minimum one about 5.
constexpr uint32_t kTeenEarliestHours = 72;
constexpr uint32_t kTeenLatestHours = 96;
constexpr float kTeenPoints = 45.0f;
constexpr float kGrowthPerMeal = 1.0f;          // a full bowl's worth (kMealAmount) of meals
constexpr float kGrowthPerBath = 2.0f;          // a whole bath's scrubbing (kLevelMax of hygiene)
constexpr float kGrowthPerNight = 4.0f;         // a night slept in bed
constexpr float kGrowthPerFetch = 0.25f;        // a ball brought back
constexpr float kGrowthPerBalancedHour = 0.5f;  // an hour with every need at kBalancedLevel+, not plump
constexpr float kGrowthPerAffection = 1.0f;     // a whole heart (kLevelMax) of stroking and treats
// The day before: restless, and hungrier (its hunger drains this much faster until it grows).
constexpr uint32_t kGrowthSignsHours = 24;
constexpr float kGrowthSignsPoints = 16.0f;  // about a day of ordinary care: signs 18-24 h ahead (measured)
constexpr float kGrowthAppetite = 1.2f;
// The voice by stage, played faster or slower (no pitched copies stored).
constexpr float kBabyVoicePitch = 1.15f;  // the puppy: higher (chosen 2026-12-13, middle of the three offered)
constexpr float kTeenVoicePitch = 1.0f;   // the teen: as recorded
// On screen (#34, GrowUp.h): now and then a sign while the signs show; once it's ready, a "!" over
// its head until the owner taps it, or it starts by itself; then the moment.
constexpr float kGrowFirstSignS = 8.0f;   // on-screen seconds to the first sign after you look
constexpr float kGrowSignEveryS = 40.0f;  // then one every so often: pacing, a tummy rumble, a stretch in turn
constexpr float kGrowAutoStartS = 30.0f;  // the "!" unanswered this long on screen: the moment starts anyway
constexpr float kGrowWatchedS = 60.0f;    // ...counting only if touched within this: since the screen lit
                                          // (it goes dark a minute untouched), not lit by a restart
// Each pet's own sounds for the signs (the rest are shared).
struct GrowStyle {
  float pacePx;              // how far it trots off before coming back (its run art must stay on screen)
  const char* paceSound;     // "snd/<name>": trotting off and back
  const char* stretchSound;  // a big stretch with a groan
};
constexpr GrowStyle kSausageDogGrowing{28.0f, "pace_sausage", "stretch_sausage"};  // long: a short trot
constexpr GrowStyle kHuskyGrowing{56.0f, "pace_husky", "stretch_husky"};

// --- Actions ---
// Food beyond "full" turns into plumpness (0..1), which slowly wears off.
constexpr float kPlumpnessPerOverflowPoint = 0.001f;  // a whole meal over full = +0.035, under a treat
constexpr float kPlumpnessLossPerHour = 0.005f;

// --- Meals (Stage 5): B -> Feed -> bowl slides in -> tap it -> kibble pours -> the pet eats ---
// A meal is the same food for both pets; only the way it's eaten differs.
constexpr float kMealAmount = 35.0f;  // hunger points in a full bowl
constexpr float kBowlSlideSeconds = 0.4f;   // the bowl sliding in (and out again)
constexpr float kPourSeconds = 0.8f;        // kibble pouring after the tap
constexpr float kBowlEmptySeconds = 1.0f;   // the licked-clean bowl lingers before leaving

// How a pet eats a meal: hunger fills one gulp at a time.
struct EatStyle {
  int gulps;              // a full bowl takes this many gulps
  float secondsPerGulp;
  int spillsPerGulp;      // kibble bouncing out of the bowl each gulp (presentation)
  const char* gulpSound;  // "snd/<name>" played on each gulp
};
constexpr EatStyle kSausageDogEating{3, 0.75f, 0, "gulp"};  // inhales it: a few big greedy gulps
constexpr EatStyle kHuskyEating{8, 0.5f, 2, "crunch"};     // messy, boisterous, many small bites
// (a gulp takes as long as one bite of its eat loop in the art: 6 frames / 4 frames at 8 fps)

// --- Treats (Stage 5): flicked up the screen; caught, bonked or eaten off the floor ---
// Until the shop exists, a daily stash topped back up (never added to) at wake time.
constexpr int kTreatsPerDay = 3;
constexpr float kTreatAffection = 12.0f;  // treats give happiness...
constexpr float kTreatHunger = 3.0f;      // ...barely feed it...
constexpr float kTreatPlumpness = 0.05f;  // ...and are the main source of plumpness
// The flick (presentation, but it decides caught or bonked). Screen px and seconds, y down.
constexpr float kTreatGrabRadius = 36.0f;    // a fingertip this close to the biscuit picks it up
constexpr float kTreatFlickWindowS = 0.08f;  // release speed = finger motion over the last 80 ms
constexpr float kTreatMinFlickSpeed = 120.0f;  // slower than this on release: it's just dropped
constexpr float kTreatMaxSpeed = 1400.0f;    // a wild flick is capped, so it stays on screen-ish
constexpr float kTreatGravity = 1100.0f;     // px/s^2
constexpr float kTreatCatchRadius = 26.0f;   // through the mouth this close: caught
constexpr float kTreatBonkRadius = 34.0f;    // into the head this close: bonk
constexpr float kTreatBounce = 0.35f;        // speed kept bouncing off the floor or the walls
constexpr float kTreatReachPx = 22.0f;       // a missed treat this close to its jaws: eaten where it lies
constexpr float kTreatBackUpRate = 0.3f;     // a treat under its body: it shuffles back this much slower
constexpr float kTreatChewS = 0.6f;          // ...else it trots over (TreatTrot), bites it up, chews this long, trots home

// --- Stroking (Stage 5): a moving finger on the head pats it; on the body it rolls over ---
// Affection fills while the finger keeps moving; each pet has a favourite spot.
enum class StrokeSpot { Head, Belly };
constexpr float kStrokeFavouritePerSecond = 6.0f;  // ~17 s from empty to full at its favourite
constexpr float kStrokeOtherPerSecond = 3.5f;      // the other spot: polite, slower
constexpr float kBoopAffection = 2.0f;             // a single tap
// The gesture (presentation, but it decides what counts). Screen px and seconds.
constexpr float kStrokeMinSpeed = 40.0f;     // a finger slower than this is resting, not stroking
constexpr float kStrokeGraceS = 0.25f;       // still "stroking" this long after it last moved
constexpr float kBoopMaxTravel = 12.0f;      // a touch that moved less than this...
constexpr float kBoopMaxS = 0.35f;           // ...and lifted within this is a tap: a boop
constexpr float kPatLingerS = 0.4f;          // finger lifted: the head pat pose holds this long
constexpr float kRollBackAfterS = 1.2f;      // finger lifted: on its back this long, then it gets up
constexpr float kRollSeconds = 0.33f;        // rolling over (or back up): 4 frames at 12 fps
constexpr float kStrokeSoundEveryS = 2.5f;   // the happy noise repeats while you keep going

// How a pet takes being stroked.
struct StrokeStyle {
  StrokeSpot favourite;
  float rollDelayS;        // seconds of body rub before it rolls over for a belly rub
  const char* patSound;    // "snd/<name>" while its head is stroked
  const char* bellySound;  // while its belly is rubbed
};
// The lazy, smug sausage dog melts for belly rubs: over at once. A head pat gets a polite sigh.
constexpr StrokeStyle kSausageDogStroking{StrokeSpot::Belly, 0.25f, "sigh", "grunt"};
// The boisterous husky loves head scratches; belly rubs are fine, if you insist.
constexpr StrokeStyle kHuskyStroking{StrokeSpot::Head, 1.0f, "awoo", "pant"};

// --- Sleep (Stage 5): B -> Sleep -> into bed -> rock the device gently -> it drifts off ---
// A swing: the (smoothed) lean reverses by at least the hysteresis; it counts as rocking when it
// spans kRockMinDeg..kRockMaxDeg in kRockMinSwingS..kRockMaxSwingS (faster is rattling it about).
constexpr float kRockSmoothing = 0.35f;         // low-pass on the lean, as for the egg's tilt
constexpr float kRockHysteresisDeg = 5.0f;      // tremor below this never makes a swing
constexpr float kRockMinDeg = 10.0f;
constexpr float kRockMaxDeg = 90.0f;
constexpr float kRockMinSwingS = 0.3f;
constexpr float kRockMaxSwingS = 2.5f;
constexpr float kRockToSleepS = 4.0f;           // seconds of rocking from eyes open to asleep
constexpr float kDroopRecoverS = 6.0f;          // stop rocking: drooped eyes open again this slowly
constexpr float kWriggleAtDroop = 0.35f;        // a wide-awake pet puts up with this much, then out
constexpr float kSettleGiveUpS = 12.0f;         // in bed and never rocked: it climbs back out
constexpr float kSettleMaxEnergy = 75.0f;       // tired enough to settle (or it's bedtime)
// Asleep on screen: a snore every few seconds, and with each one three Zs drift up ("z Z Z").
struct SleepStyle {
  const char* snore;    // its snore ("snd/<name>"), one breath
  float snoreEveryS;    // a slow sleeper's breathing
};
constexpr SleepStyle kSausageDogSleeping{"snore_sausage", 3.2f};
constexpr SleepStyle kHuskySleeping{"snore_husky", 3.8f};

// --- Bath (Stage 5): B -> Bath -> tub -> scrub (foam) -> tap the jug (rinse) -> wet -> shake dry ---
// Scrubbing is a moving finger on the pet, as for stroking (kStrokeMinSpeed, kStrokeGraceS,
// past kBoopMaxTravel so a tap isn't a scrub).
constexpr float kScrubPerSecond = 10.0f;        // hygiene while scrubbing: ~10 s from filthy to clean
constexpr float kFoamFullS = 6.0f;              // seconds of scrubbing to a full head of foam
constexpr float kRinseMinFoam = 0.25f;          // the jug rinses once there's this much foam
constexpr float kRinseS = 1.2f;                 // the rinse, then out it hops
constexpr float kShakeOffS = 1.0f;              // the shake-off
constexpr float kSelfShakeS = 25.0f;            // left wet this long, it shakes itself dry
constexpr float kSmellyLevel = 30.0f;           // hygiene below this: the smelly cloud
// How each takes its bath: the husky splashes about; the sausage dog sulks (a sigh as it settles).
struct BathStyle {
  bool splashy;
};
constexpr BathStyle kSausageDogBathing{false};
constexpr BathStyle kHuskyBathing{true};

// --- The ball and fetch (Stage 7, Ball.h / Fetch.h; docs/design.md, "The free ball and fetch") ---
// Screen pixels and seconds. The room is a 3/4 view: the ball has a spot on the floor (x, and y
// for how far back) and a height above it.
constexpr float kBallRadius = 12.0f;          // 24 px across (picked at true size)
constexpr float kBallGrabRadius = 30.0f;      // a fingertip this close to the ball picks it up
constexpr float kBallFloorBack = 142.0f;      // the floor's far edge, where the back wall stands
constexpr float kBallFloorFront = 232.0f;     // the nearest the ball comes to the player
constexpr float kBallGravity = 700.0f;        // px/s/s, on its height
constexpr float kBallMinFlickSpeed = 120.0f;  // slower than this on release: a tap, a gentle toss
constexpr float kBallMaxSpeed = 800.0f;       // a flick's speed is capped here
constexpr float kBallDepthFromFlick = 0.6f;   // up-the-screen finger speed -> speed away across the floor
constexpr float kBallLiftFromFlick = 0.4f;    // flick speed -> upward speed, so a harder throw flies higher
constexpr float kBallMinLift = 80.0f, kBallMaxLift = 300.0f;
constexpr float kBallTossX = 130.0f, kBallTossDepth = -90.0f;   // a tap: a gentle toss away from the pet
constexpr float kBallTossRoom = 110.0f;      // ...unless there's less room than this that way
constexpr float kBallBounce = 0.42f;          // height speed kept by a bounce
constexpr float kBallBounceKeepX = 0.72f, kBallBounceKeepDepth = 0.55f;  // ...and across the floor
constexpr float kBallSettleSpeed = 70.0f;     // landing slower than this: it stops bouncing and rolls
constexpr float kBallWallBounce = 0.45f;      // off the back wall, or a screen edge it can't leave by
constexpr float kBallRollKeepX = 0.15f, kBallRollKeepDepth = 0.05f;  // speed kept after a second of rolling
constexpr float kBallStopSpeed = 10.0f;       // rolling slower than this: it's resting
constexpr float kFetchDropAhead = 14.0f;      // a dropped ball lands this far in front of its feet
constexpr float kFetchGrabS = 0.25f;          // the pick-up, the drop (the art's own length when it has one)
constexpr float kFetchDropS = 0.3f;
constexpr float kFetchAwayS = 1.6f;           // out of the room after it: heard landing, then picked up
constexpr float kFetchAwayLandS = 0.35f, kFetchAwayGrabS = 0.95f;
constexpr float kFetchSkidS = 0.45f;
constexpr float kFetchAgainS = 1.1f;
constexpr float kFetchSighS = 1.5f;           // won't fetch: watches it go, sighs
constexpr float kFetchTrotPx = 75.0f;         // the sausage dog's snatch: how far it trots off with it
constexpr float kFetchSayS = 1.2f;            // a speech bubble ("Mine!", "Again!")
constexpr float kFetchTiredSayS = 2.0f;       // a longer one when it's too tired or played out
constexpr float kFetchAffection = 4.0f;       // each ball brought back: about a short stroke's worth
constexpr float kFetchEnergy = 2.0f;          // ...and it tires a little
constexpr float kFetchMinEnergy = kCriticalLevel;  // more tired than this: it won't fetch
constexpr int kFetchesBeforePuffed = 5;       // in a row: then it flops down, played out
constexpr float kFetchRowGapS = 60.0f;        // a longer gap between fetches starts a new row
constexpr float kFetchPuffedS = 180.0f;       // played out this long, and won't fetch meanwhile
constexpr float kFetchFlopS = 6.0f;           // ...lying flopped, panting, this long (and again if you throw it)
constexpr float kFetchHomeAfterS = 3.0f;      // left off its spot (after a snatch): it trots back after this
constexpr float kFetchPatterEveryS = 0.3f;    // paws pattering while it runs
constexpr float kFetchPuffEveryS = 2.5f;      // played out: a pant this often

// How a pet plays fetch.
struct FetchStyle {
  float runSpeed;     // px/s after the ball
  float backSpeed;    // px/s bringing it back
  float overshootPx;  // runs this far past its spot, skids and comes back (0: stops neatly)
  int teaseEvery;     // every n-th ball it snatches back as you reach for it (0: never)
  bool asksAgain;     // bounces and asks for another ("Again!") after each one
  const char* patterSound;  // "snd/<name>": paws on the floor while it runs
  const char* puffSound;    // played out, panting
  const char* puffedSay;    // played out: its speech bubble as it flops
};
// The cheeky sausage dog scurries, and every other time won't quite give it up.
constexpr FetchStyle kSausageDogFetching{220.0f, 170.0f, 0.0f, 2, false, "patter_sausage", "puff_sausage",
                                              "Puff puff"};
// The boisterous husky bounds there and back so fast it skids past, then begs for another.
constexpr FetchStyle kHuskyFetching{300.0f, 300.0f, 55.0f, 0, true, "patter_husky", "pant", "Phew!"};

// --- Needs you can see (Stage 5): peek at the meters; thought bubbles when a need is low ---
constexpr float kCareIdleS = 6.0f;              // the care panel tucks itself away after this long untouched
constexpr float kMeterLowLevel = 30.0f;         // a meter flashes below this
constexpr float kHintLevel = 35.0f;             // a thought bubble for a need below this...
constexpr float kHintEveryS = 10.0f;            // ...now and then...
constexpr float kHintShowS = 3.0f;              // ...for a few seconds

// --- Simulation step ---
// Catch-up runs in fixed chunks of this size, so 3 days off and back on gives exactly
// the same result as 3 days of continuous play (deterministic fixed-step simulation).
constexpr int64_t kStepMs = 60 * 1000;

// --- Egg on screen (presentation; tuned on hardware) ---
constexpr float kTiltSmoothing = 0.25f;     // low-pass on the IMU lean: 0..1, lower = calmer
constexpr float kEggLeanDeadZoneDeg = 3.0f; // small wobbles of the hand don't move the egg
constexpr float kEggLeanGain = 0.75f;       // the egg leans this much of the device's tilt

// --- Home: daylight and window weather (Stage 3; presentation only) ---
// Winter daylight: the room shows its day scene 08:00-16:00 and its night scene otherwise.
constexpr int kDaylightStartMinute = 8 * 60;
constexpr int kDaylightEndMinute = 16 * 60;
// Each day rolls its window weather; chances in percent (the rest is clear).
constexpr int kRainChancePercent = 30;
constexpr int kSnowChancePercent = 30;

// --- Egg (Stage 2) ---
// Warmth is 0..100 like the needs. It drains with the same asymmetric multipliers
// (school, night, face-down), so being away doesn't freeze the egg.
constexpr float kEggWarmthStart = 0.0f;           // a new egg is cold: incubation waits for the first strokes
constexpr float kEggWarmthDecayPerHour = 12.0f;   // with the owner around: 100 -> 50 in ~4 h
constexpr float kEggToppledCoolingFactor = 2.0f;  // lying on its side it cools twice as fast
constexpr float kEggStrokeWarmth = 2.0f;          // per stroke event (~5 a second while rubbing)
constexpr float kEggWarmThreshold = 50.0f;        // incubation only counts while this warm
constexpr int64_t kEggWarmMsToCrack = 8LL * 60 * 60 * 1000;  // 8 h of warm time -> first crack
// The egg steps once a second (not once a minute like the pet), so a crack or the hatch
// lands while someone is still there to see it.
constexpr int64_t kEggStepMs = 1000;

// Balance. Lean is the angle of gravity away from the screen's vertical axis.
constexpr float kEggToppleDeg = 35.0f;      // lean further than this and it falls over (30 felt twitchy on hardware)
constexpr float kEggRightingDeg = 15.0f;    // tilt this far the other way and it rolls back up
constexpr float kEggHandledTiltDeg = 5.0f;  // a tilt change this big counts as handling it
constexpr int64_t kShakeWobbleMs = 2000;    // a shake makes it wobble dizzily, nothing more

// Hatch day: attention minutes = time with the screen on and the egg touched in the last
// kAttentionWindowMs. Cracks at 5 and 10, hatch at 15, so it hatches in front of the player.
constexpr int64_t kAttentionWindowMs = 10 * 1000;
constexpr int64_t kAttentionSecondCrackMs = 5LL * 60 * 1000;
constexpr int64_t kAttentionThirdCrackMs = 10LL * 60 * 1000;
constexpr int64_t kAttentionHatchMs = 15LL * 60 * 1000;
constexpr int64_t kHatchingMs = 5000;  // the hatching moment, before the baby's needs start

// --- The egg's guide: the welcome card and the hints (EggGuide.h; #41). Real time. ---
constexpr int64_t kWelcomeScreenOnMs = 2LL * 60 * 60 * 1000;  // the card greets each wake for this much screen-on time
constexpr float kEggHintDelayS = 3.0f;     // a problem this long before the egg says so
constexpr float kEggHintShowS = 3.0f;   // a hint stays up this long
constexpr float kEggHintEveryS = 20.0f; // and comes back this often until it's fixed
constexpr float kHatchQuietS = 5.0f;    // on hatch day, untouched this long: "Stay with me!"

// --- Screen power-saving (frames at ~30 fps, so independent of game speed) ---
constexpr int kScreenDimAfterFrames = 20 * 30;  // 20 s idle -> dim
constexpr int kScreenOffAfterFrames = 60 * 30;  // 60 s idle -> off
// Battery (PowerPolicy.h). Dark this long (on battery) -> deep sleep until a tap: a quick return
// within it wakes instantly, a later one takes a boot (~1-2 s, to confirm on the device).
constexpr int kDeepSleepAfterDarkFrames = 2 * 60 * 30;
constexpr int kBatteryLowPercent = 15;   // a battery cue in the room's corner
constexpr int kBatteryOffPercent = 3;    // saved and switched off cleanly
constexpr int kBatteryPollFrames = 30;   // the gauge is read over I2C: once a second is plenty

// --- Alerts (Stage 6, AlertPolicy.h): the pet calls when it needs you, only while you're around ---
constexpr int kAlertGapRareMin = 180;       // Rare: critical needs (or sick) only, at most every 3 h
constexpr int kAlertGapNormalMin = 90;      // Normal: a low need, at most every 90 min
constexpr int kAlertGapPersistentMin = 30;  // Persistent: every 30 min while a need is low
constexpr int kAlertCheckMin = 30;          // a sleeping device wakes this often (while you're around) to check
constexpr int kAlertBuzzMs = 150;           // the vibration motor's pulse with the bark
constexpr int kTimerWakeAwakeFrames = 4 * 30;  // woken by its timer: dark, back to sleep after ~4 s unless tapped
constexpr float kWakeTiltDegPerFrame = 5.0f;    // screen on: a lean change this fast = handled
constexpr float kWakeTiltFromRestDeg = 15.0f;   // screen dark: orientation must really change
                                                // (desk bumps jolt, but leave it lying the same way)

// --- Saving (frames at ~30 fps; docs/design.md, "Saving") ---
// After play, the pet is saved within this long: what a power cut can lose at most. Time alone
// never needs a save (catch-up replays it exactly), so an untouched pet isn't written at all.
constexpr int kSaveMinGapFrames = 10 * 30;
constexpr uint8_t kBrightnessOn = 128;          // 0..255 backlight
// The players' brightness option (Settings::brightness): dim, normal (kBrightnessOn), bright.
constexpr uint8_t kBrightnessStep[3] = {72, kBrightnessOn, 210};
constexpr float kVolumeLevel[3] = {1.0f, 0.35f, 0.0f};  // Settings::volume: loud, quiet, off
constexpr uint8_t kBrightnessDim = 24;

}  // namespace petcore::tuning
