#pragma once
// Needs you can see (docs/design.md, "Needs you can see (slice 6)"): a tap on the top strip (or
// button A) drops a card of four icon meters down from the top for a few seconds; each fills with
// colour as its need is met and flashes when low. When a need gets low a thought bubble with its
// icon pops up over the pet now and then. Presentation only: it reads the Simulation.

#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Icons.h"
#include "petcore/Simulation.h"

namespace petcore {

class NeedsView {
 public:
  NeedsView(Display& display, HomeView& home, BabyView& baby);

  void peek();  // drop the meters down (or keep them down a while longer)
  bool shown() const { return slide_ > 0.0f; }
  // `canHint`: the pet is up and free (not asleep, in the bath or eating) for a thought bubble.
  void update(float dt, const Simulation& sim, bool canHint);
  void addDirty(DirtyRects& d);
  void render(const Simulation& sim);

 private:
  Rect cardRect() const;
  Rect bubbleRect() const;

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  float slide_ = 0.0f;   // 0 tucked away .. 1 down
  float holdS_ = 0.0f;   // seconds left down
  float t_ = 0.0f;       // for the low flash and the bubble's bob
  bool flashOn_ = false, shownFlash_ = false;
  float hintIn_ = 3.0f;  // seconds to the next thought bubble
  float hintS_ = 0.0f;   // seconds left on the current one
  Icon hint_ = Icon::Bone;
  Rect shown_{};         // what was drawn last frame (card and bubble), to erase
  bool wasActive_ = false;
};

}  // namespace petcore
