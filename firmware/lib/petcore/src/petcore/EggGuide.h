#pragma once
// The egg's guide for new players (docs/design.md, "The first switch-on"; #41): the welcome card,
// the hand that shows how to stroke, and the egg's hints when something needs doing. Nothing
// announces the crack or hatch day: when it hatches stays a surprise. Presentation only, like
// EggView: it reads the egg's state and never changes it. Runs on real frames, so it keeps its
// pace whatever the game-clock speed.

#include "petcore/Dirty.h"
#include "petcore/Egg.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"

namespace petcore {

// Where the egg is on screen this frame (EggView::eggX and friends).
struct EggSpot {
  int x = 160, centreY = 140, topY = 72;
};

class EggGuide {
 public:
  EggGuide(Display& display, HomeView& home) : display_(display), home_(home) {}

  // The screen came on (or the device booted) showing this egg: the card while the egg is still
  // within its first kWelcomeScreenOnMs of screen-on time.
  void woke(const EggState& s, EggPhase phase);
  void reset();  // a new egg: nothing showing, nothing seen

  bool cardOpen() const { return card_; }
  void dismiss();  // the card was tapped: it goes, and the hand shows how to warm the egg

  // Once a frame while the egg is on screen. `handled`: stroked or touched in the last moment.
  void update(float dt, const EggState& s, EggPhase phase, bool handled, const EggSpot& spot);
  bool takeRedraw();                // the card opened or closed: redraw the whole screen
  void addDirty(DirtyRects& d);     // after update and the egg scene's own boxes, before render
  void render();                    // over the egg scene

  // What's showing, for tests and the recorder.
  const char* saying() const { return say_; }   // the bubble's words, or nullptr
  bool handShown() const { return handShown_; }

 private:
  enum class Problem { None, Toppled, Cold, Quiet };
  Rect bubbleRect() const;
  Rect handRect() const;
  void drawCard();

  Display& display_;
  HomeView& home_;

  bool card_ = false;
  bool redraw_ = false;
  float cardT_ = 0.0f;     // for the blinking "Tap to begin"
  float demoT_ = -1.0f;    // seconds since the card was tapped; < 0: no demonstration
  Problem problem_ = Problem::None;
  float problemT_ = 0.0f;  // how long the current problem has lasted

  // This frame's picture.
  const char* say_ = nullptr;
  bool handShown_ = false;
  bool handPress_ = false;  // a tap rather than a rub
  float handT_ = 0.0f;
  EggSpot spot_;
  Rect prev_[2];  // last frame's bubble and hand, to erase what moved or went
  int prevN_ = 0;
};

}  // namespace petcore
