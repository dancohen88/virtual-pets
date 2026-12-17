#pragma once
// Sleep on screen (docs/design.md, "Sleep (slice 4)"): B -> Sleep slides the bed in and the pet
// hops into it; rocking the device (Settling) droops its eyes until it drifts off. Asleep, it
// snores gently every few seconds and three Zs drift up with each snore. A tap makes it stir
// (or, once it's dozing, wakes it); a shake wakes it early, grumpy; out of bed it hops as the bed
// slides away (BabyView and HomeView draw the bed and the hop).
// Shared by the App and the preview recorder, so the recorded tour plays what the device does.

#include "petcore/Pill.h"
#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Settling.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"

namespace petcore {

class SleepScene {
 public:
  SleepScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const PetTraits& traits);

  // B -> Sleep: into bed to be rocked (or, if it's in bed being rocked, out again). Already
  // asleep: a "shh" (only a tap once it's dozing, or a shake, wakes it).
  void sleepAction(Simulation& sim);
  void cancel();  // another action took over: out of bed at once
  bool settling() const { return settling_.active(); }
  // For the HUD: why it just climbed out of bed (a few seconds), else nullptr.
  Hint hint() const { return hintS_ > 0.0f ? Hint{"Not sleepy yet!"} : Hint{}; }

  // Every frame the baby is up and nothing else (a meal) is going on. Returns true when the
  // input was the scene's (it's in bed or asleep), so the caller shouldn't stroke with it.
  bool input(const InputFrame& in, const MotionFrame& motion, Simulation& sim, bool tapOnPet);
  // Before BabyView::update: hands it the settling state; runs the Zs and snores.
  void update(float dt, bool asleep);

  void addDirty(DirtyRects& d);
  void render();  // the Zs, over everything

 private:
  struct Z {
    float x0 = 0, y0 = 0, age = 0, life = 0, phase = 0;
    int size = 4;  // half-height when grown, px
    bool alive = false;
  };
  void spawnZ(int size);
  bool zBox(Rect& out) const;
  void drawZ(int cx, int cy, int s, int thick, uint16_t color);

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  tuning::SleepStyle style_;
  Settling settling_;
  bool wasAsleep_ = false;
  float hintS_ = 0.0f;     // "not sleepy yet" showing
  float snoreIn_ = 0.0f;   // seconds to the next snore
  int zsToCome_ = 0;       // the rest of this snore's "z Z Z"
  float zIn_ = 0.0f;
  static constexpr int kZs = 9;
  Z zs_[kZs];
  Rect shown_{};
  fx::Rng rng_{0x5EE9u};   // Z drift (seeded: the preview recorder stays repeatable)
};

}  // namespace petcore
