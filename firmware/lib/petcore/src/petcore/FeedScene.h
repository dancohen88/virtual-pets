#pragma once
// A meal or a treat on screen, start to finish: routes the player's touches to the bowl or the
// biscuit, steps the Meal / TreatToss, hands the food to the Simulation as it's swallowed, and
// cues the baby's poses, the props and the sounds. Shared by the App and the preview recorder,
// so the recorded tour plays exactly what the device does.
//
// One at a time: while a meal or a treat is up, the App sends it the input (A walks away).

#include <optional>

#include "petcore/Pill.h"
#include "petcore/BabyView.h"
#include "petcore/TreatTrot.h"
#include "petcore/FeedView.h"
#include "petcore/Meal.h"
#include "petcore/PetTraits.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"
#include "petcore/TreatToss.h"
#include "petcore/TreatTin.h"

namespace petcore {

class FeedScene {
 public:
  FeedScene(Display& display, ImageCache& images, HomeView& home, BabyView& baby, SoundBank& sfx,
            const PetTraits& traits);

  bool active() const { return meal_.has_value() || toss_.has_value(); }
  void startMeal();
  // The daily biscuit (kBiscuitChoice) or a bought treat (its Shop.h slot, from the tin); the
  // caller checks there's one to give.
  void startTreat(int kind = kBiscuitChoice);
  int treatKind() const { return treatKind_; }
  // Gone at once, nothing eaten (the parent menu's new egg; walking away is A, through input()).
  void cancel() {
    meal_.reset();
    toss_.reset();
    tossEaten_ = false;
    stopTrot();
  }

  void input(const InputFrame& in, float dt, Simulation& sim);
  void update(float dt, Simulation& sim);
  void addDirty(DirtyRects& d) { view_.addDirty(d); }
  void renderBehind() { view_.renderBehind(meal_ ? &*meal_ : nullptr); }  // pass to BabyView::render
  void render() { view_.render(meal_ ? &*meal_ : nullptr, shownToss()); }

  Hint hint() const;  // what to do now, for the hint pill and bar (empty: nothing to say)
  const FeedView& view() const { return view_; }
  // The pet grew (BabyView::setGrowth): place the bowl and biscuit for its new art.
  void refit() { view_.place(baby_.anchorX(), baby_.anchorY(), baby_.bounds(), baby_.artGroup()); }
  const Meal* meal() const { return meal_ ? &*meal_ : nullptr; }
  const TreatToss* toss() const { return toss_ ? &*toss_ : nullptr; }

 private:
  const TreatToss* shownToss() const { return toss_ && !tossEaten_ ? &*toss_ : nullptr; }
  void updateMeal(float dt, Simulation& sim);
  void updateToss(float dt, Simulation& sim);
  void eaten(Simulation& sim);  // a bought treat's moment, once it's in its mouth
  bool updateTrot(float dt, Simulation& sim);  // a missed treat being fetched: true while it is
  void stopTrot();              // back on its spot at once

  FeedView view_;
  ImageCache& images_;
  BabyView& baby_;
  SoundBank& sfx_;
  PetTraits traits_;
  std::optional<Meal> meal_;
  std::optional<TreatToss> toss_;
  Meal::Phase mealShown_ = Meal::Phase::Done;
  TreatToss::Phase tossShown_ = TreatToss::Phase::Waiting;
  float linger_ = 0.0f;  // seconds the treat scene still holds once it's caught or landed
  bool tossEaten_ = false;  // gobbled off the floor: the biscuit's gone
  int treatKind_ = kBiscuitChoice;
  float catchPoseS_ = 0.0f;  // how long the catch pose still holds
  TreatTrot trot_;           // a missed treat out of reach: it trots over for it and back
  float patterIn_ = 0.0f;    // paws pattering while it trots
  fx::Rng rng_{0xC0C0u};    // bite pitches (seeded: the preview recorder stays repeatable)
};

}  // namespace petcore
