#pragma once
// The sick pet's hints (docs/design.md, "Sick and medicine"; decided from a true-size mockup,
// art/sick/): what to do to make it better, in the egg's style, a speech bubble only when
// something needs doing and a hand that shows how. Undosed: "I feel poorly...", then "Medicine
// please!" with the hand pointing down at the buttons. Dosed and up: "Sleepy... bed please". As it
// gets up: "Still poorly... / Let me sleep" if woken before its cure, "I feel better!" (and a hop)
// once cured. Nothing while it sleeps. Presentation only: it reads the pet and changes nothing;
// real frames, so it keeps its pace whatever the game-clock speed.

#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Simulation.h"

namespace petcore {

class SickGuide {
 public:
  SickGuide(Display& display, HomeView& home) : display_(display), home_(home) {}

  void woke() { problemT_ = 0.0f; }  // the screen came on: a hint waits its few seconds again

  // Once a frame while the pet is on screen. `free`: up and not busy (no meal, bath, panel...);
  // `head`: its head box on screen, for the bubble.
  void update(float dt, const PetState& s, bool free, const Rect& head);
  // Cured just now, as it got up: the caller makes it hop (BabyView::excite). Clears itself.
  bool takeCheer();
  // A hint is showing or due: the need thought bubbles keep quiet while it's sick.
  bool active() const { return sick_ || say_ != nullptr; }

  void addDirty(DirtyRects& d);  // after update, before render
  void render();

  const char* saying() const { return say_; }  // for tests and the recorder
  bool handShown() const { return handShown_; }

 private:
  Rect bubbleRect() const;
  Rect handRect() const;

  Display& display_;
  HomeView& home_;

  bool sick_ = false;
  bool wasSleeping_ = false, sickInBed_ = false, dosedInBed_ = false;
  float problemT_ = 0.0f;   // how long the current request has waited, while free
  int problem_ = 0;         // 0 none, 1 medicine, 2 bed
  float onceT_ = -1.0f;     // a one-off as it got up (< 0: none)
  bool onceCured_ = false;  // ...which one: cured, or woken too soon
  bool onceDosed_ = false;  // woken too soon from the sleep that cures: "Let me sleep" (bed takes it)
  bool cheer_ = false;

  // This frame's picture.
  const char* say_ = nullptr;
  bool handShown_ = false;
  float handT_ = 0.0f;
  Rect head_{};
  Rect prev_[2];
  int prevN_ = 0;
};

}  // namespace petcore
