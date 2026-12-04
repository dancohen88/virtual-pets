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
#include "petcore/Sounds.h"

namespace petcore {

class NeedsView {
 public:
  NeedsView(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx);

  void peek();  // drop the meters down (or keep them down a while longer)
  bool shown() const { return slide_ > 0.0f; }
  // A tap while the card is down: the need whose meter it hit (Need::Count: none). A hit
  // bounces that icon and tucks the card away; the caller starts that need's care.
  Need tap(int x, int y);
  bool overCard(int x, int y) const;  // on the card at all (so the tap isn't the pet's)
  // For the HUD after a tap on the heart: "stroke me!" for a few seconds, else nullptr.
  const char* hint() const { return strokeHintS_ > 0.0f ? "stroke me!" : nullptr; }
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
  SoundBank& sfx_;
  float slide_ = 0.0f;   // 0 tucked away .. 1 down
  float holdS_ = 0.0f;   // seconds left down
  float t_ = 0.0f;       // for the low flash and the bubble's bob
  bool flashOn_ = false, shownFlash_ = false;
  float hintIn_ = 3.0f;  // seconds to the next thought bubble
  float hintS_ = 0.0f;   // seconds left on the current one
  Icon hint_ = Icon::Bone;
  int pressed_ = -1;          // the meter just tapped, bouncing
  float pressS_ = 0.0f;
  float strokeHintS_ = 0.0f;
  Rect shown_{};         // what was drawn last frame (card and bubble), to erase
  bool wasActive_ = false;
};

}  // namespace petcore
