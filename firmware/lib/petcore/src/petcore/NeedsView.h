#pragma once
// The pet hints at what it needs (docs/design.md, "Needs you can see (slice 6)"): when a need
// gets low, a little thought bubble with that need's icon pops up over it now and then. The
// meters themselves are in the care panel (CarePanel). Presentation only: it reads the Simulation.

#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Icons.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"

namespace petcore {

// A thought bubble over a pet's head (its head box on screen) with an icon in it, two little puffs
// leading up to it; `pop` (0..1) grows it in, `bob` lifts it in px. Also used by GrowUp.
Rect thoughtBubbleRect(const Rect& head);
void drawThoughtBubble(Display& display, HomeView& home, const Rect& head, Icon icon, float pop, int bob);

class NeedsView {
 public:
  NeedsView(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx);

  // `canHint`: the pet is up and free (not asleep, in the bath or eating) for a thought bubble.
  void update(float dt, const Simulation& sim, bool canHint);
  void addDirty(DirtyRects& d);
  void render();

 private:
  Rect bubbleRect() const;

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  float t_ = 0.0f;       // for the bubble's bob
  float hintIn_ = 3.0f;  // seconds to the next thought bubble
  float hintS_ = 0.0f;   // seconds left on the current one
  Icon hint_ = Icon::Bone;
  Rect shown_{};         // what was drawn last frame, to erase
};

}  // namespace petcore
