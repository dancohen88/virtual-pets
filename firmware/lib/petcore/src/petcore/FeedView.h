#pragma once
// How a meal and a treat look: the bowl sliding in and out, kibble pouring into it and bouncing
// out of it, and the biscuit waiting, held, tumbling through the air and lying on the floor.
// The bowl is drawn behind the baby, then its front rim over it, so the snout dips into it.
// Presentation only: it reads a Meal and a TreatToss and never changes them or the simulation.
// Sprites "bowl/full|half|empty|front" and "props/biscuit" come from the asset pack; without them
// it draws placeholder shapes.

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
  // Place the bowl and the biscuit for the pet as drawn now: its anchor, its box and its art's
  // points ("<group>/@mouth", "@head", "@bowl"; group "baby" or "teen"). Again when it grows.
  void place(float petX, float petY, const Rect& petBounds, const char* group);

  // Once per frame, with whatever is on screen (nullptr = none).
  void update(float dt, const Meal* meal, const TreatToss* toss);
  void gulped(int spills);         // a gulp just landed: kibble bounces out of the bowl
  void bonked(float x, float y);   // the biscuit just bounced off its head: stars
  void caught(float x, float y);   // snapped out of the air: crumbs
  // Which treat is up: kBiscuitChoice (-1, the daily biscuit) or a shop treat's slot, drawn from
  // "props/treat_<cheese|jerky|cookie>" (the biscuit's stand-in without it).
  void setTreat(int kind) { treatKind_ = kind; }
  // A bought treat eaten (docs/design.md, "Giving a bought treat"): a sparkle, a few hearts and a
  // thought bubble with the treat and "Mmm!"; the favourite's says "Yum yum!" and lasts longer.
  void celebrate(int kind, bool favourite);
  bool celebrating() const { return momentS_ > 0.0f; }
  float momentLeft() const { return momentS_; }
  void renderBehind(const Meal* meal);                  // the bowl, before the baby
  void render(const Meal* meal, const TreatToss* toss);  // its front rim, kibble, the biscuit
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
  void drawBowl(float x, const char* layer, float foodLeft);
  void drawTreat(float x, float y, float spin);
  void drawMoment();
  Rect momentRect() const;

  Display& display_;
  ImageCache& images_;
  HomeView& home_;
  float bowlX_, bowlY_;       // the bowl's spot: bottom centre, on the floor
  float bowlHalfW_ = 24.0f, bowlH_ = 18.0f;
  Rect bowlBox_{};            // every bowl layer, relative to its anchor
  float restX_, restY_;       // the biscuit's waiting spot
  TossTarget target_{};
  fx::Particles particles_{0xFEEDu};
  float pourT_ = 0.0f;        // emits kibble while pouring

  // What update() saw this frame, for addDirty().
  bool bowlVisible_ = false, bowlSliding_ = false;
  bool treatVisible_ = false;
  float treatX_ = 0.0f, treatY_ = 0.0f;

  int treatKind_ = -1;        // kBiscuitChoice
  int momentKind_ = -1;       // the treat in the thought bubble
  bool momentFav_ = false;
  float momentS_ = 0.0f, momentLen_ = 0.0f;  // seconds left of the moment, and its length

  // What was drawn last frame, to redraw (and so erase) it.
  Rect shown_[4];
  int shownN_ = 0;
};

}  // namespace petcore
