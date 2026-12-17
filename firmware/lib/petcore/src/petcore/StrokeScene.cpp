#include "petcore/StrokeScene.h"

namespace petcore {

namespace {
const uint16_t kRose = rgb565(255, 128, 150);
const uint16_t kHeartInk = rgb565(120, 30, 50);
constexpr float kHeartEveryS = 0.35f;           // while stroking...
constexpr float kHeartEveryFavouriteS = 0.22f;  // ...and more often at its favourite spot
constexpr float kHeartLifeS = 1.2f;
constexpr float kFlickerFrom = 0.7f;            // the last part of a heart's life: flickering out
constexpr int kHeartReach = 18;                 // half a big heart, plus its drift wobble
}  // namespace

StrokeScene::StrokeScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx,
                         const PetTraits& traits)
    : display_(display), home_(home), baby_(baby), sfx_(sfx), stroking_(traits.stroking) {}

void StrokeScene::input(const InputFrame& in, float dt, Simulation& sim, bool onPet, bool onHead) {
  const float x = static_cast<float>(in.touchX), y = static_cast<float>(in.touchY);
  const float affection = stroking_.update(dt, in.touching, x, y, onPet, onHead);
  sim.stroke(affection);
  if (affection > 0.0f && stroking_.favourite()) sim.note(PetEvent::FavouriteSpot);
  if (in.touching) {
    fingerX_ = x;
    fingerY_ = y;
  }
  const tuning::StrokeStyle& style = stroking_.style();

  if (stroking_.justBooped()) {
    sfx_.play("boop", kChEffect, 1.0f, true, 1200, 30);
    baby_.squash(0.1f);
    for (int i = 0; i < 3; ++i) spawnHeart(fingerX_, fingerY_, false);
  }
  if (stroking_.justRolledOver()) sfx_.play("flop", kChEffect, 1.0f, true, 180, 60);

  // The happy noise: when a stroke starts (or moves to the other spot), then every few seconds.
  if (stroking_.stroking()) {
    const tuning::StrokeSpot spot = stroking_.spot();
    soundIn_ -= dt;
    if (!wasStroking_ || spot != soundSpot_ || soundIn_ <= 0.0f) {
      sfx_.play(spot == tuning::StrokeSpot::Head ? style.patSound : style.bellySound, kChVoice, 1.0f,
                false, 0, 0);
      soundIn_ = tuning::kStrokeSoundEveryS;
      soundSpot_ = spot;
    }
    // Hearts float out past the finger (a fingertip hides whatever is under it).
    heartIn_ -= dt;
    if (heartIn_ <= 0.0f) {
      const bool fav = stroking_.favourite();
      spawnHeart(fingerX_, fingerY_, fav);
      heartIn_ = fav ? kHeartEveryFavouriteS : kHeartEveryS;
    }
    if (!wasStroking_ && stroking_.favourite() && spot == tuning::StrokeSpot::Head) {
      baby_.squash(-0.06f);  // pushes up into the hand
    }
  } else {
    heartIn_ = 0.0f;  // the first heart of the next stroke comes at once
  }
  wasStroking_ = stroking_.stroking();
}

void StrokeScene::boop(Simulation& sim, float x, float y) {
  sim.stroke(tuning::kBoopAffection);
  sfx_.play("boop", kChEffect, 1.0f, true, 1200, 30);
  baby_.squash(0.1f);
  for (int i = 0; i < 3; ++i) spawnHeart(x, y, false);
}

void StrokeScene::cheer(float x, float y) {
  for (int i = 0; i < 6; ++i) spawnHeart(x, y, i % 3 == 0);
}

void StrokeScene::reset() {
  stroking_ = Stroking(stroking_.style());
  wasStroking_ = false;
  if (shownPose_ != Stroking::Pose::None) baby_.setPose(BabyPose::Idle);
  shownPose_ = Stroking::Pose::None;
}

void StrokeScene::spawnHeart(float x, float y, bool big) {
  Heart* slot = &hearts_[0];
  for (Heart& h : hearts_) {  // a free slot, else the oldest heart
    if (!h.alive) {
      slot = &h;
      break;
    }
    if (h.age > slot->age) slot = &h;
  }
  *slot = Heart{};
  slot->alive = true;
  slot->big = big;
  slot->x = x + rng_.range(-8.0f, 8.0f);
  slot->y = y - 14.0f;  // just above the fingertip
  slot->vx = rng_.range(-45.0f, 45.0f);
  slot->vy = -rng_.range(55.0f, 85.0f);
  slot->life = kHeartLifeS * rng_.range(0.85f, 1.15f);
}

void StrokeScene::showPose() {
  const Stroking::Pose pose = stroking_.pose();
  switch (pose) {
    case Stroking::Pose::Pat: baby_.setPose(BabyPose::Pat); break;
    case Stroking::Pose::Belly: baby_.setPose(BabyPose::Belly); break;
    case Stroking::Pose::RollOver:
    case Stroking::Pose::RollBack: baby_.setRoll(stroking_.rollProgress()); break;
    case Stroking::Pose::None:
      if (shownPose_ != Stroking::Pose::None) baby_.setPose(BabyPose::Idle);  // only undo our own
      break;
  }
  shownPose_ = pose;
}

void StrokeScene::update(float dt) {
  showPose();
  for (Heart& h : hearts_) {
    if (!h.alive) continue;
    h.age += dt;
    if (h.age >= h.life) {
      h.alive = false;
      continue;
    }
    h.x += h.vx * dt;
    h.y += h.vy * dt;
    h.vx *= 1.0f - 1.5f * dt;  // drifts out, then mostly up
  }
}

bool StrokeScene::heartBox(Rect& out) const {
  bool any = false;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  for (const Heart& h : hearts_) {
    if (!h.alive) continue;
    const int hx = static_cast<int>(h.x), hy = static_cast<int>(h.y);
    if (!any) {
      x0 = hx, y0 = hy, x1 = hx, y1 = hy;
      any = true;
    }
    if (hx < x0) x0 = hx;
    if (hy < y0) y0 = hy;
    if (hx > x1) x1 = hx;
    if (hy > y1) y1 = hy;
  }
  if (!any) return false;
  out = {x0 - kHeartReach, y0 - kHeartReach, x1 - x0 + 2 * kHeartReach, y1 - y0 + 2 * kHeartReach};
  return true;
}

void StrokeScene::addDirty(DirtyRects& d) {
  Rect now{};
  const bool any = heartBox(now);
  if (!shown_.empty()) d.add(shown_);
  if (any) d.add(now);
  shown_ = any ? now : Rect{};
}

void StrokeScene::render() {
  for (const Heart& h : hearts_) {
    if (!h.alive) continue;
    const float f = h.age / h.life;
    if (f > kFlickerFrom && static_cast<int>(h.age * 30.0f) % 2) continue;  // flickering out
    if (const Image* img = home_.lit(h.big ? "props/heart" : "props/heart_small")) {
      display_.drawImage(img->pixels.data(), img->w, img->h, h.x, h.y, img->w * 0.5f, img->h * 0.5f);
      continue;
    }
    // Placeholder heart: two circles and a point, inked.
    const int r = h.big ? 7 : 5, cx = static_cast<int>(h.x), cy = static_cast<int>(h.y);
    for (int pass = 0; pass < 2; ++pass) {
      const int g = pass == 0 ? 1 : 0;
      const uint16_t c = pass == 0 ? kHeartInk : kRose;
      display_.fillEllipse(cx - r + 1, cy - r / 2, r + g, r + g, c);
      display_.fillEllipse(cx + r - 1, cy - r / 2, r + g, r + g, c);
      display_.fillTriangle(cx - 2 * r - g, cy - r / 4, cx + 2 * r + g, cy - r / 4, cx, cy + 2 * r + g, c);
    }
  }
}

}  // namespace petcore
