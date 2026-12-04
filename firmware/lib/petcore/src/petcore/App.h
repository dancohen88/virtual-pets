#pragma once
// The app: routes input to the pet's Life and draws each stage. The egg and its hatch are
// drawn by EggView (sprites + juice); the baby is still a placeholder (needs bars, pet blob,
// action strip) until its art lands. Pure C++ on top of the Platform interfaces, so the same
// code runs in the simulator and on the Core2.

#include "petcore/BabyView.h"
#include "petcore/Clock.h"
#include "petcore/Dirty.h"
#include "petcore/EggView.h"
#include "petcore/FeedScene.h"
#include "petcore/HomeView.h"
#include "petcore/Life.h"
#include "petcore/PetTraits.h"
#include "petcore/Platform.h"
#include "petcore/Save.h"
#include "petcore/Sounds.h"
#include "petcore/Sprites.h"
#include "petcore/BathScene.h"
#include "petcore/NeedsView.h"
#include "petcore/SleepScene.h"
#include "petcore/StrokeScene.h"
#include "petcore/ScreenPower.h"

namespace petcore {

enum class Action { Feed, Treat, Stroke, Sleep, Bath, Count };

class App {
 public:
  // `saves`: where the pet is kept across power-offs (nullptr: never saved). Load the saved
  // Life before making the App.
  App(Life& life, AcceleratedClock& clock, Display& display, Input& input, Motion& motion,
      Sound& sound, ImageCache& images, const PetTraits& traits, SaveStore* saves = nullptr);

  // Call every frame (~30 fps): read input and motion, advance the game, draw.
  void tick();
  // Save now if anything's unsaved (the simulator calls it as its window closes).
  void saveNow();

  bool stripOpen() const { return stripOpen_; }
  int selected() const { return selected_; }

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
  void renderBaby();
  void renderBabyPlaceholder();  // no baby art in the pack
  void renderBabyHud();
  bool hitPet(int x, int y) const;
  bool hitHead(int x, int y) const;
  void applyScreenLevel();
  int hitStrip(int x, int y) const;  // action index or -1
  void saveIfDue(bool screenWentOff);

  Life& life_;
  AcceleratedClock& clock_;
  Display& display_;
  Input& input_;
  Motion& motion_;
  Sound& sound_;
  bool stripOpen_ = false;
  int selected_ = 0;

  HomeView home_;
  SoundBank sfx_;
  EggView eggView_;
  BabyView babyView_;
  FeedScene feed_;  // a meal or a treat; after babyView_, which it's placed from
  StrokeScene strokes_;  // stroking: head pats, belly rubs, boops
  SleepScene sleep_;     // into bed, rocked to sleep, Zs and snores
  BathScene bath_;       // the tub, foam, rinse and the shake-off; the smelly cloud
  NeedsView needs_;      // the meters (tap the top strip or A) and thought bubbles
  void renderStrip();    // the B strip of action icons
  const char* hint() const {
    if (const char* h = feed_.hint()) return h;
    if (const char* h = bath_.hint()) return h;
    if (const char* h = needs_.hint()) return h;
    return sleep_.hint();
  }
  const char* shownHint_ = nullptr;
  bool shownActivity_ = false;
  DirtyRects dirty_;
  int lastScene_ = -1;  // 0 egg, 1 hatch, 2 baby, 3 dark: a change redraws everything
  unsigned frame_ = 0;
  int lastTouchX_ = -1, lastTouchY_ = -1;
  unsigned lastStrokeFrame_ = 0;
  ScreenPower power_;
  float lastLean_ = 0.0f;  // previous frame's lean, to notice being handled
  float smoothLean_ = 0.0f;  // low-passed lean for the egg (raw lean still drives screen wake)
  float leanAtDark_ = 0.0f;  // lean when the screen went dark, to notice being picked up
  bool blanked_ = false;   // screen-off frame already drawn
  bool shownStrip_ = false;  // the action strip as last drawn, to redraw it on a change
  int shownSelected_ = -1;

  SaveStore* saves_;
  bool unsaved_ = true;  // saved soon after boot too, so even an untouched new egg is kept
  unsigned lastSaveFrame_ = 0;
  LifeStage savedStage_;
  bool lastFaceDown_ = false;
};

}  // namespace petcore
