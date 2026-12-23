#pragma once
// Stroking on screen (docs/design.md, "Stroking"): routes the finger to Stroking, hands the
// affection to the Simulation, and shows it: the baby's pat / roll / belly poses, hearts floating
// out past the finger (bigger and more of them at its favourite spot), and its happy noises.
// Shared by the App and the preview recorder, so the recorded tour plays what the device does.

#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"
#include "petcore/Stroking.h"

namespace petcore {

class StrokeScene {
 public:
  StrokeScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const PetTraits& traits);

  // A finger on the pet, every frame the baby is awake and nothing else (a meal) is up.
  // `onPet` / `onHead`: the caller's hit tests for where the finger is.
  void input(const InputFrame& in, float dt, Simulation& sim, bool onPet, bool onHead);
  void boop(Simulation& sim, float x, float y);  // the action strip's "Pet": a boop
  void cheer(float x, float y);  // a burst of hearts, big and small (well again)
  void update(float dt);
  void reset();  // back to standing at once (it fell asleep, or a meal arrived)

  bool active() const { return stroking_.active(); }
  const Stroking& stroking() const { return stroking_; }

  void addDirty(DirtyRects& d);
  void render();  // the hearts, over the baby

 private:
  struct Heart {
    float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 0;
    bool big = false, alive = false;
  };
  void spawnHeart(float x, float y, bool big);
  void showPose();
  bool heartBox(Rect& out) const;

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  Stroking stroking_;
  Stroking::Pose shownPose_ = Stroking::Pose::None;
  bool wasStroking_ = false;
  tuning::StrokeSpot soundSpot_ = tuning::StrokeSpot::Head;
  float soundIn_ = 0.0f;   // seconds until the happy noise repeats
  float heartIn_ = 0.0f;   // seconds until the next heart
  float fingerX_ = 0, fingerY_ = 0;
  static constexpr int kHearts = 12;
  Heart hearts_[kHearts];
  Rect shown_{};           // last frame's heart box, to erase what moved away
  fx::Rng rng_{0x4EA27u};  // heart drift (seeded: the preview recorder stays repeatable)
};

}  // namespace petcore
