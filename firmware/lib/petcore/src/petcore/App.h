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
#include "petcore/Sounds.h"
#include "petcore/Sprites.h"
#include "petcore/ScreenPower.h"

namespace petcore {

enum class Action { Feed, Treat, Stroke, Sleep, Bath, Count };

class App {
 public:
  App(Life& life, AcceleratedClock& clock, Display& display, Input& input, Motion& motion,
      Sound& sound, ImageCache& images, const PetTraits& traits);

  // Call every frame (~30 fps): read input and motion, advance the game, draw.
  void tick();

  bool stripOpen() const { return stripOpen_; }
  int selected() const { return selected_; }

 private:
  void handleEggInput(const InputFrame& in, const MotionFrame& motion);
  void handleBabyInput(const InputFrame& in);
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
  void applyScreenLevel();
  int hitStrip(int x, int y) const;  // action index or -1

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
};

}  // namespace petcore
