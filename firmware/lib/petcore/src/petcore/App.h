#pragma once
// The app: routes input to the pet's Life and draws each stage. The egg and its hatch are
// drawn by EggView (sprites + juice); the baby is still a placeholder (needs bars, pet blob,
// action strip) until its art lands. Pure C++ on top of the Platform interfaces, so the same
// code runs in the simulator and on the Core2.

#include "petcore/HatchPoof.h"
#include "petcore/Pill.h"
#include "petcore/BabyView.h"
#include "petcore/Clock.h"
#include "petcore/Credits.h"
#include "petcore/Dirty.h"
#include "petcore/EggGuide.h"
#include "petcore/SickGuide.h"
#include "petcore/EggView.h"
#include "petcore/FeedScene.h"
#include "petcore/FetchScene.h"
#include "petcore/HomeView.h"
#include "petcore/Knock.h"
#include "petcore/Life.h"
#include "petcore/MoreScreens.h"
#include "petcore/TreatTin.h"
#include "petcore/PetTraits.h"
#include "petcore/Platform.h"
#include "petcore/AlertPolicy.h"
#include "petcore/PowerPolicy.h"
#include "petcore/Save.h"
#include "petcore/Sounds.h"
#include "petcore/Sprites.h"
#include "petcore/BathScene.h"
#include "petcore/CarePanel.h"
#include "petcore/NeedsView.h"
#include "petcore/ParentMenu.h"
#include "petcore/SleepScene.h"
#include "petcore/GrowUp.h"
#include "petcore/StickerMoment.h"
#include "petcore/StrokeScene.h"
#include "petcore/ScreenPower.h"

namespace petcore {

enum class Action { Feed, Treat, Stroke, Sleep, Bath, More, Count };

class App {
 public:
  // `saves`: where the pet is kept across power-offs (nullptr: never saved). Load the saved
  // Life before making the App. `clockSetter`: how the parent menu sets the real clock
  // (nullptr: the menu corrects the game's clock only). `power`: battery and sleep (nullptr:
  // always awake, as in the simulator).
  App(Life& life, AcceleratedClock& clock, Display& display, Input& input, Motion& motion,
      Sound& sound, ImageCache& images, const PetTraits& traits, SaveStore* saves = nullptr,
      ClockSetter* clockSetter = nullptr, Power* power = nullptr);

  // Call every frame (~30 fps): read input and motion, advance the game, draw.
  void tick();
  // Save now if anything's unsaved (the simulator calls it as its window closes).
  void saveNow();

  bool panelOpen() const { return panel_.isOpen(); }
  bool stickerMoment() const { return moment_.active(); }  // for tests
  bool growPrompting() const { return grow_.prompting(); }  // for tests: the "!" is up
  bool poofing() const { return poof_.active(); }            // for tests: the hatch's poof is playing
  bool growingUp() const { return grow_.active(); }          // for tests: the moment is playing
  GrowSign growSign() const { return grow_.sign(); }         // for tests
  bool batteryCueShown() const { return shownLow_; }       // for tests
  bool petWet() const { return bath_.wet(); }  // for tests
  bool creditsOpen() const { return credits_.isOpen(); }
  bool menuOpen() const { return menu_.isOpen(); }
  const MoreScreens& more() const { return more_; }  // for tests
  const TreatTin& tin() const { return tin_; }        // for tests
  const FeedScene& feed() const { return feed_; }     // for tests
  const FetchScene& fetchScene() const { return fetch_; }  // for tests
  bool stroking() const { return strokes_.active(); }      // for tests
  const ParentMenu& menu() const { return menu_; }  // for tests
  const EggGuide& guide() const { return guide_; }  // for tests

  // The hidden credits knock: taps C, C, C, A within 3 s (the hardware self-test's is A, C, A, C).
  static constexpr int kCreditsKnock[4] = {2, 2, 2, 0};
  static constexpr int kCreditsWindowFrames = 90;
  // The hidden parent-menu knock: A, A, A, C within 3 s (not the credits' C, C, C, A nor the
  // self-test's A, C, A, C). The PIN is what actually guards it: the repo is public.
  static constexpr int kMenuKnock[4] = {0, 0, 0, 2};
  static constexpr int kMenuWindowFrames = 90;

 private:
  void handleEggInput(const InputFrame& in, const MotionFrame& motion);
  void handleBabyInput(const InputFrame& in, const MotionFrame& motion);
  const char* statusLabel(const Simulation& sim) const;  // the dev HUD's line under the clock
  void perform(Action action);
  void renderHeader();
  void renderEgg();
  void renderHatch();
  void renderStatus();
  bool sceneChanged(int scene);
  // The pet's growth stage as drawn: a new stage (grown, or a teen loaded) switches the art, the
  // bowl and ball placement and the voice, and redraws everything.
  void syncGrowth();
  void renderBaby();
  void renderBabyPlaceholder();  // no baby art in the pack
  void renderBabyHud();
  bool hitPet(int x, int y) const;
  bool hitHead(int x, int y) const;
  void applyScreenLevel();
  void saveIfDue(bool screenWentOff);

  Life& life_;
  AcceleratedClock& clock_;
  Display& display_;
  Input& input_;
  Motion& motion_;
  Sound& sound_;

  HomeView home_;
  SoundBank sfx_;
  EggView eggView_;
  EggGuide guide_;  // the welcome card and the egg's hints
  SickGuide sickGuide_;  // what to do for a sick pet (after the needs view, which it quiets)
  BabyView babyView_;
  FeedScene feed_;  // a meal or a treat; after babyView_, which it's placed from
  StrokeScene strokes_;  // stroking: head pats, belly rubs, boops
  SleepScene sleep_;     // into bed, rocked to sleep, Zs and snores
  BathScene bath_;       // the tub, foam, rinse and the shake-off; the smelly cloud
  FetchScene fetch_;     // the free ball, and fetching it
  NeedsView needs_;      // thought bubbles over the pet
  CarePanel panel_;      // the meters and the care actions (A, B or a tap on the clock)
  StickerMoment moment_;  // a sticker earned: its moment over the room
  GrowUp grow_;           // growing up: the signs, the "!" and the moment
  HatchPoof poof_;        // the hatch's ending: the shell bursts in a puff and the puppy drops out
  bool poofDue_ = false;  // a hatch was seen: poof on the puppy's first frame
  bool barkOnLanding_ = false;
  CreditsScreen credits_;  // takes the whole screen and all input while open
  MoreScreens more_;       // the More slot: shop, sticker book, options (whole screen too)
  void handleMore(const InputFrame& in);
  void renderMore();
  TreatTin tin_;           // Treat with bought treats in the tin: choose one (over the dimmed room)
  void handleTin(const InputFrame& in);
  void renderTin();
  void applyOptions();  // the players' volume and brightness
  Knock creditsKnock_{kCreditsKnock, 4, kCreditsWindowFrames};
  void renderCredits();
  ParentMenu menu_;  // takes the whole screen and all input while open (PIN first)
  Knock menuKnock_{kMenuKnock, 4, kMenuWindowFrames};
  ClockSetter* clockSetter_;
  Power* powerCtl_;          // battery and sleep (nullptr: always awake)
  PowerReading battery_;     // the last battery reading, polled once a second
  void managePower();
  void callIfDue(bool screenDark);
  bool knocked(const InputFrame& in);
  void renderMenu();
  void applyMenuCommits();
  void startOver();  // a new egg: the schedule and settings carry over
  void saveAtOnce();
  void choose(int slot);  // a care panel slot chosen
  void giveMedicine();    // the Treat slot while it's sick
  Hint hint() const {
    if (refusalS_ > 0.0f) return {refusal_};
    if (Hint h = feed_.hint(); h.any()) return h;
    if (Hint h = bath_.hint(); h.any()) return h;
    if (Hint h = panel_.hint(); h.any()) return h;
    return sleep_.hint();
  }
  Hint shownHint_;
  const char* refusal_ = nullptr;  // why the last action can't happen now, while refusalS_ runs
  float refusalS_ = 0.0f;
  void refuse(const char* why);
  const char* lastLine_ = nullptr;  // the speech bubble line last popped in
  void popIfNew(const char* line);
  DirtyRects dirty_;
  int shownGrowth_ = -1;  // the Growth the views were last set to (-1: not yet)
  int lastScene_ = -1;  // 0 egg, 1 hatch, 2 baby, 3 dark: a change redraws everything
  unsigned frame_ = 0;
  int lastTouchX_ = -1, lastTouchY_ = -1;
  unsigned lastStrokeFrame_ = 0;
  unsigned lastEggTouchFrame_ = 0;  // the egg was last stroked, tapped or touched (hatch-day hints)
  bool greet_ = true;  // the screen came on (or booted): the guide greets the egg when it's next shown
  ScreenPower power_;
  float lastLean_ = 0.0f;  // previous frame's lean, to notice being handled
  float sinceTouched_ = 1e6f;  // seconds since the last touch, button or handling (not since boot)
  float smoothLean_ = 0.0f;  // low-passed lean for the egg (raw lean still drives screen wake)
  float leanAtDark_ = 0.0f;  // lean when the screen went dark, to notice being picked up
  bool blanked_ = false;   // screen-off frame already drawn

  SaveStore* saves_;
  bool unsaved_ = true;  // saved soon after boot too, so even an untouched new egg is kept
  unsigned lastSaveFrame_ = 0;
  LifeStage savedStage_;
  bool lastFaceDown_ = false;
  bool shownLow_ = false;  // the low-battery cue is in the corner
  void renderBatteryCue();
};

}  // namespace petcore
