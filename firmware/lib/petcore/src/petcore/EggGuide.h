#pragma once
// The egg's guide for new players (docs/design.md, "The first switch-on"; #41): the welcome card,
// the hand that shows how to stroke, the egg's hints when something needs doing, and the banners
// at the crack and on hatch day. Presentation only, like EggView: it reads the egg's state and
// never changes it. Runs on real frames, so it keeps its pace whatever the game-clock speed.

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
  // within its first kWelcomeScreenOnMs of screen-on time, else a banner if one is due.
  void woke(const EggState& s, EggPhase phase);
  void reset();  // a new egg: nothing showing, nothing seen

  bool cardOpen() const { return card_; }
  void dismiss();  // the card was tapped: it goes, and the hand shows how to warm the egg

  // Once a frame while the egg is on screen. `handled`: stroked or touched in the last moment.
  void update(float dt, const EggState& s, EggPhase phase, bool handled, const EggSpot& spot);
  bool takeRedraw();                // the card opened or closed: redraw the whole screen
  void addDirty(DirtyRects& d);     // after update, before render
  void render();                    // over the egg scene

  // What's showing, for tests and the recorder.
  const char* saying() const { return say_; }   // the bubble's words, or nullptr
  const char* banner() const { return bannerText_; }
  bool handShown() const { return handShown_; }

 private:
  enum class Problem { None, Toppled, Cold, Quiet };
  void startBanner(const char* text);
  Rect bubbleRect() const;
  Rect handRect() const;
  Rect bannerRect() const;
  void drawCard();

  Display& display_;
  HomeView& home_;

  bool card_ = false;
  bool redraw_ = false;
  float cardT_ = 0.0f;     // for the blinking "Tap to begin"
  float demoT_ = -1.0f;    // seconds since the card was tapped; < 0: no demonstration
  Problem problem_ = Problem::None;
  float problemT_ = 0.0f;  // how long the current problem has lasted
  const char* bannerText_ = nullptr;
  float bannerT_ = 0.0f;
  EggPhase seenPhase_ = EggPhase::Incubating;
  bool seen_ = false;

  // This frame's picture.
  const char* say_ = nullptr;
  float sayT_ = 0.0f;      // how long this bubble has been up (it pops in)
  bool handShown_ = false;
  bool handPress_ = false;  // a tap rather than a rub
  float handT_ = 0.0f;
  EggSpot spot_;
  Rect prev_[3];  // last frame's bubble, hand and banner, to erase what moved or went
  int prevN_ = 0;
};

}  // namespace petcore
