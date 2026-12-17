#include "petcore/FeedScene.h"

#include "petcore/FetchScene.h"

namespace petcore {

namespace {
constexpr float kCaughtHoldS = 0.9f;  // the catch pose holds this long, then back to idle
constexpr float kLandedHoldS = 1.6f;  // a landed biscuit: it pounces after 0.6 s, eats for 1 s
constexpr float kPounceAtS = 1.0f;    // ...when this much of the hold is left
}  // namespace

FeedScene::FeedScene(Display& display, ImageCache& images, HomeView& home, BabyView& baby,
                     SoundBank& sfx, const PetTraits& traits)
    : view_(display, images, home, baby.anchorX(), baby.anchorY(), baby.bounds()), images_(images), baby_(baby), sfx_(sfx),
      traits_(traits) {}

void FeedScene::startMeal() {
  if (active()) return;
  meal_.emplace(traits_.eating);
  mealShown_ = Meal::Phase::BowlIn;
}

void FeedScene::startTreat(int kind) {
  if (active()) return;
  treatKind_ = kind;
  view_.setTreat(kind);
  toss_.emplace(view_.tossTarget(), view_.treatRestX(), view_.treatRestY());
  tossShown_ = TreatToss::Phase::Waiting;
  tossEaten_ = false;
  linger_ = 0.0f;
}

void FeedScene::input(const InputFrame& in, float dt, Simulation& sim) {
  if (meal_) {
    if (in.a) meal_->leave();  // walk away: the bowl goes, leftovers and all
    if (in.tapped && view_.hitBowl(in.tapX, in.tapY) && meal_->phase() == Meal::Phase::Waiting) {
      meal_->tapBowl();
      sfx_.play("pour", kChEffect, 1.0f, true, 520, 120);
    }
  }
  if (toss_) {
    if (in.a && !toss_->thrown()) {  // put the biscuit away again, unused
      toss_.reset();
      return;
    }
    if (toss_->touch(in.touching, static_cast<float>(in.touchX), static_cast<float>(in.touchY), dt)) {
      // Thrown: whatever happens next, it gets eaten. A bought one is its favourite or not.
      if (treatKind_ == kBiscuitChoice) {
        sim.giveTreat();
      } else {
        sim.giveShopTreat(treatKind_, treatKind_ == traits_.favouriteTreat);
      }
    }
  }
}

void FeedScene::update(float dt, Simulation& sim) {
  if (meal_) updateMeal(dt, sim);
  if (toss_) updateToss(dt, sim);
  view_.update(dt, meal_ ? &*meal_ : nullptr, shownToss());
}

void FeedScene::updateMeal(float dt, Simulation& sim) {
  sim.eat(meal_->update(dt));  // food arrives as it's swallowed
  const Meal::Phase phase = meal_->phase();
  if (meal_->justGulped()) {
    const tuning::EatStyle& style = meal_->style();
    // A slightly different pitch each bite, so eight crunches in a row don't grate.
    sfx_.play(style.gulpSound, kChEffect, rng_.range(0.9f, 1.1f), true, 300, 60);
    view_.gulped(style.spillsPerGulp);
    baby_.squash(0.08f);
  }
  if (phase != mealShown_) {
    if (phase == Meal::Phase::Waiting) sfx_.play("sniff", kChVoice);
    if (phase == Meal::Phase::Empty) sfx_.play("lick", kChVoice);
  }
  mealShown_ = phase;
  baby_.setPose(phase == Meal::Phase::Eating ? BabyPose::Eat : BabyPose::Idle);
  if (phase == Meal::Phase::Done) meal_.reset();
}

void FeedScene::updateToss(float dt, Simulation& sim) {
  toss_->update(dt);
  const TreatToss::Phase phase = toss_->phase();
  if (phase != tossShown_) {
    switch (phase) {
      case TreatToss::Phase::Caught:
        sfx_.play("snap", kChEffect, 1.0f, true, 900, 40);
        sim.note(PetEvent::TreatCaught);
        view_.caught(toss_->x(), toss_->y());
        baby_.setPose(BabyPose::Catch);
        baby_.squash(-0.12f);  // stretches up for it
        linger_ = kCaughtHoldS;
        catchPoseS_ = kCaughtHoldS;
        eaten(sim);
        break;
      case TreatToss::Phase::Bonked:
        sfx_.play("bonk", kChEffect, 1.0f, true, 200, 80);
        sim.note(PetEvent::TreatBonked);
        view_.bonked(toss_->x(), toss_->y());
        baby_.setPose(BabyPose::Bonk);
        baby_.squash(0.16f);
        break;
      case TreatToss::Phase::Landed:
        if (tossShown_ != TreatToss::Phase::Bonked) sim.note(PetEvent::TreatMissed);  // short or wide
        baby_.setPose(BabyPose::Idle);
        linger_ = kLandedHoldS;
        // Out of reach it goes and gets it, like the ball (it used to vanish off the floor while
        // the pet ate on its spot). Within reach it pounces on it where it lies, below.
        if (trot_.start(toss_->x(), FetchScene::bodyFrom(images_, baby_), traits_.fetching.runSpeed,
                        traits_.fetching.backSpeed * 0.6f)) {
          patterIn_ = 0.0f;
        }
        break;
      default: break;
    }
  }
  tossShown_ = phase;
  if (updateTrot(dt, sim)) return;
  if (!toss_->done()) return;
  const float before = linger_;
  linger_ -= dt;
  if (catchPoseS_ > 0.0f && (catchPoseS_ -= dt) <= 0.0f && phase == TreatToss::Phase::Caught) {
    baby_.setPose(BabyPose::Idle);  // the catch pose holds its moment; a treat's "Mmm" goes on after
  }
  // Once only: a bought treat's moment stretches linger_ back past kPounceAtS, which would
  // otherwise pounce (and re-start the moment) again every time it runs down.
  if (phase == TreatToss::Phase::Landed && !tossEaten_ && before > kPounceAtS && linger_ <= kPounceAtS) {
    sfx_.play("crunch", kChEffect, 1.0f, true, 300, 60);  // gobbled off the floor
    tossEaten_ = true;
    baby_.setPose(BabyPose::Eat);
    baby_.squash(0.08f);
    eaten(sim);
  }
  if (linger_ <= 0.0f) {
    toss_.reset();
    baby_.setPose(BabyPose::Idle);
  }
}

bool FeedScene::updateTrot(float dt, Simulation& sim) {
  if (!trot_.active()) return false;
  if (trot_.update(dt)) {  // bitten up off the floor
    sfx_.play("crunch", kChEffect, 1.0f, true, 300, 60);
    tossEaten_ = true;
    baby_.squash(0.08f);
  }
  baby_.setTravel(trot_.offsetX(), trot_.facing());
  // The run there and back (a shuffle back stands); the bite and the chew are its eating pose (the
  // fetch pick-up's art has the ball in its jaws).
  baby_.setPose(trot_.running() ? BabyPose::Run
                : trot_.backing() ? BabyPose::Idle
                : trot_.active() ? BabyPose::Eat
                                 : BabyPose::Idle);
  if (trot_.running()) {
    if ((patterIn_ -= dt) <= 0.0f) {
      sfx_.play(traits_.fetching.patterSound, kChEffect, 1.0f, false);
      patterIn_ = tuning::kFetchPatterEveryS;
    }
  }
  if (trot_.active()) return true;
  // Home: a bought treat's moment now, on its spot, then the scene winds down as for a catch.
  baby_.setPose(BabyPose::Idle);
  linger_ = kCaughtHoldS;
  eaten(sim);
  return false;
}

void FeedScene::stopTrot() {
  if (!trot_.active()) return;
  trot_.reset();
  baby_.setTravel(0.0f, 1);
  baby_.setPose(BabyPose::Idle);
}

void FeedScene::eaten(Simulation& sim) {
  (void)sim;
  if (treatKind_ == kBiscuitChoice) return;  // the daily biscuit: a plain nom
  const bool favourite = treatKind_ == traits_.favouriteTreat;
  view_.celebrate(treatKind_, favourite);
  sfx_.play("sparkle", kChChime, 1.0f, true);
  if (favourite) {  // its secret favourite: a bark and its excited wiggle
    sfx_.play("alert", kChVoice, 1.0f, true, 880, 120);
    baby_.excite();
  }
  // The scene holds until the moment is over (the pet can't be fed again mid-"Mmm").
  if (linger_ < view_.momentLeft()) linger_ = view_.momentLeft();
}

Hint FeedScene::hint() const {
  // Feeding says what to do in the top pill only. No bottom key bar: it covered the bowl
  // and the eating pet, and A (back / walk away) needs no label.
  if (meal_) {
    switch (meal_->phase()) {
      case Meal::Phase::BowlIn:
      case Meal::Phase::Waiting: return {"Tap the bowl"};
      default: return {};
    }
  }
  if (toss_ && !toss_->thrown()) return {"Flick it up!"};
  return {};
}

}  // namespace petcore
