#pragma once
// How a meal and a treat look: the bowl sliding in and out, kibble pouring into it and bouncing
// out of it, and the biscuit waiting, held, tumbling through the air and lying on the floor.
// Drawn over the baby (the bowl's front hides the snout dipping into it).
// Presentation only: it reads a Meal and a TreatToss and never changes them or the simulation.
// Sprites "props/bowl_empty", "props/bowl_full", "props/kibble" and "props/treat" come from the
// asset pack; without them it draws placeholder shapes.

#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/Meal.h"
#include "petcore/Platform.h"
#include "petcore/Sprites.h"
#include "petcore/TreatToss.h"

namespace petcore {

class FeedView {
 public:
  // (petX, petY): the baby's anchor (its feet, on the floor); petBounds: the box its frames cover.
  FeedView(Display& display, ImageCache& images, HomeView& home, float petX, float petY,
           const Rect& petBounds);

  // Once per frame, with whatever is on screen (nullptr = none).
  void update(float dt, const Meal* meal, const TreatToss* toss);
  void gulped(int spills);         // a gulp just landed: kibble bounces out of the bowl
  void bonked(float x, float y);   // the biscuit just bounced off its head: stars
  void caught(float x, float y);   // snapped out of the air: crumbs
  void render(const Meal* meal, const TreatToss* toss);
  void addDirty(DirtyRects& d);

  bool hitBowl(int x, int y) const;  // generous, for a fingertip
  float bowlX() const { return bowlX_; }
  // Where the biscuit waits, and what it can hit: the baby's mouth and head.
  float treatRestX() const { return restX_; }
  float treatRestY() const { return restY_; }
  TossTarget tossTarget() const { return target_; }

 private:
  Rect bowlRect(float x) const;
  float bowlSlideX(const Meal& meal) const;
  void drawBowl(float x, bool full, float foodLeft);
  void drawTreat(float x, float y, float spin);

  Display& display_;
  ImageCache& images_;
  HomeView& home_;
  float bowlX_, bowlY_;       // the bowl's spot: bottom centre, on the floor
  float bowlHalfW_ = 24.0f, bowlH_ = 18.0f;
  float restX_, restY_;       // the biscuit's waiting spot
  TossTarget target_{};
  fx::Particles particles_{0xFEEDu};
  float pourT_ = 0.0f;        // emits kibble while pouring

  // What update() saw this frame, for addDirty().
  bool bowlVisible_ = false, bowlSliding_ = false;
  bool treatVisible_ = false;
  float treatX_ = 0.0f, treatY_ = 0.0f;

  // What was drawn last frame, to redraw (and so erase) it.
  Rect shown_[3];
  int shownN_ = 0;
};

}  // namespace petcore
