#include "petcore/SleepScene.h"

#include <cmath>

namespace petcore {

namespace {
const uint16_t kZFill = rgb565(238, 240, 255);  // pale, so it reads on the night room
const uint16_t kZInk = rgb565(44, 48, 88);       // inked, so it reads on the day room
constexpr float kFirstSnoreS = 1.2f;  // after drifting off, the first snore comes soon
constexpr float kZGapS = 0.85f;       // between the Zs of one snore: a Z's height apart as they rise
constexpr float kZLifeS = 2.4f;
constexpr float kZRise = 18.0f;       // px/s up...
constexpr float kZDrift = 17.0f;      // ...and as much to the right: a diagonal trail, swaying a little
constexpr int kZSize = 5;             // half-height at mid-rise: small at the head, bigger as it goes
constexpr float kFlickerFrom = 0.75f;
}  // namespace

SleepScene::SleepScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx,
                       const PetTraits& traits)
    : display_(display), home_(home), baby_(baby), sfx_(sfx), style_(traits.sleeping) {}

void SleepScene::sleepAction(Simulation& sim) {
  if (sim.state().sleeping) {
    sfx_.play("shh", kChEffect, 1.0f, true, 220, 120);  // already asleep
  } else if (settling_.active()) {
    settling_.cancel();  // changed your mind: out of bed again
    sfx_.play("rustle", kChEffect, 1.0f, true, 300, 80);
  } else {
    settling_.start(sim.readyForBed());
    sfx_.play("rustle", kChEffect, 1.0f, true, 330, 120);
  }
}

void SleepScene::cancel() { settling_.cancel(); }

bool SleepScene::input(const InputFrame& in, const MotionFrame& motion, Simulation& sim, bool tapOnPet) {
  if (settling_.active()) {
    switch (settling_.update(1.0f / 30.0f, leanDegrees(motion), motion.shake)) {
      case Settling::Outcome::FellAsleep:
        sim.putToBed();
        sfx_.play("sigh", kChVoice, 1.0f, true, 392, 200);  // a contented sigh as it drifts off
        break;
      case Settling::Outcome::WriggledOut:
        baby_.squash(0.12f);
        sfx_.play("grumble", kChVoice, 1.0f, true, 300, 80);
        if (!settling_.sleepy()) hintS_ = 3.0f;  // say why, or it just looks broken
        break;
      case Settling::Outcome::None: break;
    }
    return true;
  }
  if (sim.mode() != Mode::Asleep) return false;
  if (motion.shake) {  // woken early: grumpy
    sim.wake();
    sim.note(PetEvent::ShakenAwake);
    baby_.squash(0.15f);
    sfx_.play("grumble", kChVoice, 1.0f, true, 180, 220);
  } else if (in.tapped && tapOnPet) {
    if (sim.state().dozing) {  // morning: up it gets, with a stretch and a yawn
      sim.wake();
      baby_.wakeUp();  // a stretch and a yawn in bed, then out it hops
      sfx_.play("yawn", kChVoice, 1.0f, true, 660, 120);
    } else {  // stirs, and settles again
      baby_.squash(0.05f);
      baby_.stir();
      sfx_.play("mumble", kChVoice, 1.0f, true, 260, 80);
    }
  }
  return true;
}

void SleepScene::update(float dt, bool asleep) {
  if (hintS_ > 0.0f) hintS_ -= dt;
  baby_.setSettling(settling_.active(), settling_.droop());
  if (asleep && settling_.active()) settling_.cancel();  // bedtime (or a nap) beat the lullaby

  if (asleep && !wasAsleep_) {
    snoreIn_ = kFirstSnoreS;
    zsToCome_ = 0;
  }
  wasAsleep_ = asleep;
  if (asleep) {
    if ((snoreIn_ -= dt) <= 0.0f) {
      sfx_.play(style_.snore, kChVoice, 1.0f, false, 0, 0);  // no beep stand-in: silence until it's picked
      snoreIn_ = style_.snoreEveryS;
      zsToCome_ = 3;
      zIn_ = 0.0f;
    }
    if (zsToCome_ > 0 && (zIn_ -= dt) <= 0.0f) {
      spawnZ(kZSize);
      --zsToCome_;
      zIn_ = kZGapS;
    }
  } else {
    zsToCome_ = 0;
  }
  for (Z& z : zs_) {
    if (!z.alive) continue;
    if (!asleep && z.age < z.life * kFlickerFrom) z.age = z.life * kFlickerFrom;  // awake: they flicker out
    z.age += dt;
    if (z.age >= z.life) z.alive = false;
  }
}

void SleepScene::spawnZ(int size) {
  Z* slot = &zs_[0];
  for (Z& z : zs_) {  // a free slot, else the oldest
    if (!z.alive) {
      slot = &z;
      break;
    }
    if (z.age > slot->age) slot = &z;
  }
  const Rect& head = baby_.headBox();  // from just above its head, at the back of it
  *slot = Z{};
  slot->alive = true;
  slot->size = size;
  slot->x0 = static_cast<float>(head.x + head.w * 6 / 10) + rng_.range(-3.0f, 3.0f);
  slot->y0 = static_cast<float>(head.y) - 2.0f;
  float zx, zy;
  if (baby_.snoutTop(zx, zy)) {  // the sleep pose's own head, wherever the art put it
    slot->x0 = zx + rng_.range(-3.0f, 3.0f);
    slot->y0 = zy - 2.0f;
  }
  slot->life = kZLifeS * rng_.range(0.9f, 1.1f);
  slot->phase = rng_.range(0.0f, 6.28f);
}

bool SleepScene::zBox(Rect& out) const {
  bool any = false;
  Rect r{};
  for (const Z& z : zs_) {
    if (!z.alive) continue;
    const int reach = z.size * 3 / 2 + 8;  // its full size, its sway, the ink
    const int x = static_cast<int>(z.x0 + kZDrift * z.age), y = static_cast<int>(z.y0 - kZRise * z.age);
    const Rect zr{x - reach, y - reach, 2 * reach, 2 * reach};
    r = any ? unite(r, zr) : zr;
    any = true;
  }
  if (any) out = r;
  return any;
}

void SleepScene::addDirty(DirtyRects& d) {
  Rect now{};
  const bool any = zBox(now);
  if (!shown_.empty()) d.add(shown_);
  if (any) d.add(now);
  shown_ = any ? now : Rect{};
}

void SleepScene::drawZ(int cx, int cy, int s, int t, uint16_t c) {
  display_.fillRect(cx - s, cy - s, 2 * s + 1, t, c);          // top bar
  display_.fillRect(cx - s, cy + s - t + 1, 2 * s + 1, t, c);  // bottom bar
  // The diagonal: a parallelogram from the top bar's right end down to the bottom bar's left.
  const int x0 = cx + s, y0 = cy - s + t - 1, x1 = cx - s, y1 = cy + s - t + 1;
  display_.fillTriangle(x0 - t, y0, x0, y0, x1, y1, c);
  display_.fillTriangle(x0, y0, x1 + t, y1, x1, y1, c);
}

void SleepScene::render() {
  for (const Z& z : zs_) {
    if (!z.alive) continue;
    const float f = z.age / z.life;
    if (f > kFlickerFrom && static_cast<int>(z.age * 30.0f) % 2) continue;  // flickering out
    const float grow = 0.5f + 0.9f * f;   // small at the head, growing as it drifts off: "z Z Z"
    const int s = static_cast<int>(static_cast<float>(z.size) * grow + 0.5f);
    const int t = s >= 7 ? 3 : 2;
    const int x = static_cast<int>(z.x0 + kZDrift * z.age + 2.0f * std::sin(z.phase + 2.4f * z.age));
    const int y = static_cast<int>(z.y0 - kZRise * z.age);
    // Ink first, one px bigger all round, then the pale fill.
    drawZ(x, y, s + 1, t + 2, kZInk);
    drawZ(x, y, s, t, kZFill);
  }
}

}  // namespace petcore
