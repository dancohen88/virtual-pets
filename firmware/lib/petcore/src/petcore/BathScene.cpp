#include "petcore/BathScene.h"

#include <cmath>
#include <cstdio>

namespace petcore {

namespace {
// Placeholder props: a little steel washtub and a jug, inked like the art.
const uint16_t kInk = rgb565(48, 52, 74);
const uint16_t kTub = rgb565(160, 178, 198);
const uint16_t kTubShade = rgb565(124, 142, 166);
const uint16_t kTubRim = rgb565(196, 210, 224);
const uint16_t kTubHi = rgb565(222, 232, 242);
const uint16_t kWater = rgb565(138, 198, 234);
const uint16_t kWaterHi = rgb565(206, 236, 250);
const uint16_t kFoam = rgb565(252, 252, 255);
const uint16_t kFoamShade = rgb565(196, 218, 240);
const uint16_t kJug = rgb565(226, 234, 246);
const uint16_t kSmell = rgb565(138, 178, 76);
constexpr float kTubSlideS = 0.45f;
constexpr float kJugGap = 38.0f;     // the jug stands this far right of the pet's edge
constexpr int kTubDepth = 24;        // water line above its feet
constexpr float kBubbleEveryS = 0.07f;
constexpr float kScrubSoundEveryS = 0.5f;
constexpr float kDripEveryS = 0.16f;
constexpr float kSplashLifeS = 1.6f;
constexpr float kSmellCycleS = 2.0f;
constexpr float kJugLiftS = 0.4f;   // from the tub's side up over its head, tipping on the way
constexpr float kJugBackS = 0.45f;  // and back, dripping
constexpr float kMinPourS = 0.7f;   // the stream shows at least this long
constexpr float kJugArcPx = 18.0f;  // it travels in an arc, not a straight line
}  // namespace

BathScene::BathScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const PetTraits& traits)
    : display_(display), home_(home), baby_(baby), sfx_(sfx), style_(traits.bathing) {
  loadArt();
}

void BathScene::loadArt() {
  Sprite s, f;
  if (home_.info("tub/back", s) && home_.info("tub/front", f)) {
    art_.tub = true;
    art_.back = {s.ox, s.oy, s.w, s.h};
    art_.front = {f.ox, f.oy, f.w, f.h};
    if (home_.info("tub/@water", s)) art_.waterY = s.oy;
    art_.jugX = art_.back.right() + 20;
    if (home_.info("tub/@jug", s)) art_.jugX = s.ox, art_.jugY = s.oy;
  }
  if (art_.tub && home_.info("props/jug0", s)) {
    art_.jug = true;
    art_.jug0 = {s.ox, s.oy, s.w, s.h};
    art_.jugBox = art_.jug0;
    char name[16];
    for (int i = 1; i <= 5; ++i) {
      std::snprintf(name, sizeof name, "props/jug%d", i);
      if (home_.info(name, s)) art_.jugBox = unite(art_.jugBox, {s.ox, s.oy, s.w, s.h});
    }
    if (home_.info("props/@jugspout", s)) art_.spoutX = s.ox, art_.spoutY = s.oy;
    if (home_.info("props/@jugsplash", s)) art_.splashX = s.ox, art_.splashY = s.oy;
    // A jug standing level with the tub's far end would cover its handle: step it clear.
    if (art_.jugY <= art_.back.bottom() + 10) {
      const int clear = art_.back.right() - 2 - art_.jug0.x;
      if (art_.jugX < clear) art_.jugX = clear;
    }
  }
  art_.foam = home_.info("props/foam0", s);
}

int BathScene::waterLine() const {
  return static_cast<int>(baby_.anchorY()) + (art_.tub ? art_.waterY : -kTubDepth);
}

void BathScene::jugPos(float& x, float& y) const {
  // Standing: at the art's spot by the tub (sliding with it). Pouring: the stream's foot on the
  // top of its head. In between it travels in an eased arc.
  const float sx = baby_.anchorX() + static_cast<float>(art_.jugX) + tubOffset();
  const float sy = baby_.anchorY() + static_cast<float>(art_.jugY);
  const Rect& head = baby_.headBox();
  const float px = static_cast<float>(head.x) + static_cast<float>(head.w) * 0.5f - static_cast<float>(art_.splashX);
  const float py = static_cast<float>(head.y) + static_cast<float>(head.h) * 0.25f - static_cast<float>(art_.splashY);
  const float e = fx::easeInOutSine(jugMove_);
  x = std::floor(fx::lerp(sx, px, e));
  y = std::floor(fx::lerp(sy, py, e) - kJugArcPx * std::sin(3.14159265f * jugMove_));
}

const char* BathScene::jugFrame() const {
  if (pouring_) {  // lift (leaning back), tip, then the stream
    if (jugMove_ < 0.45f) return "props/jug1";
    if (jugMove_ < 1.0f) return "props/jug2";
    return static_cast<int>(t_ * 8.0f) % 2 ? "props/jug4" : "props/jug3";
  }
  if (jugMove_ > 0.6f) return "props/jug5";  // tipping back, the last drips
  if (jugMove_ > 0.0f) return "props/jug1";
  return "props/jug0";
}

void BathScene::start() {
  bathing_.start();
  bubbleCount_ = 0;
}

void BathScene::cancel() { bathing_.cancel(); }

float BathScene::tubOffset() const {
  // Whole pixels, so the tub is drawn exactly where its dirty box says (the device's redraws).
  const float left = art_.tub ? static_cast<float>(art_.back.x) - 3.0f : -(baby_.halfWidth() + 10.0f);
  const float away = static_cast<float>(display_.width()) - (std::floor(baby_.anchorX()) + left) + 4.0f;
  const float u = 1.0f - tubT_;
  return std::floor(away * u * u * u);
}

bool BathScene::jugHit(int x, int y) const {
  if (art_.jug) {  // the standing jug's box, with room for a fingertip
    float jx, jy;
    jugPos(jx, jy);
    const Rect& b = art_.jug0;
    const int x0 = static_cast<int>(jx) + b.x - 10, y0 = static_cast<int>(jy) + b.y - 10;
    return x >= x0 && x < x0 + b.w + 20 && y >= y0 && y < y0 + b.h + 20;
  }
  const int jx = static_cast<int>(baby_.anchorX() + baby_.halfWidth() + kJugGap + tubOffset());
  const int jy = static_cast<int>(baby_.anchorY());
  return x >= jx - 26 && x < jx + 26 && y >= jy - 42 && y < jy + 10;  // generous: a fingertip
}

void BathScene::addBubble(float x, float y) {
  if (bubbleCount_ >= kBubbles) return;
  const Rect& b = baby_.bounds();
  const float floor = baby_.anchorY();
  // On the pet, above the water line (a little wobble around the finger).
  x += rng_.range(-10.0f, 10.0f);
  y += rng_.range(-8.0f, 8.0f);
  const float waterY = static_cast<float>(waterLine()) + 2.0f;
  if (y > waterY) y = waterY - rng_.range(0.0f, 6.0f);
  if (x < b.x + 14) x = static_cast<float>(b.x + 14);
  if (x > b.right() - 14) x = static_cast<float>(b.right() - 14);
  Bubble& bb = bubbles_[bubbleCount_++];
  bb.dx = x - baby_.anchorX();
  bb.dy = y - floor;
  bb.r = static_cast<int>(rng_.range(3.0f, 7.5f));
  bb.phase = rng_.range(0.0f, 6.28f);
}

bool BathScene::input(const InputFrame& in, const MotionFrame& motion, Simulation& sim, bool onPet) {
  if (!bathing_.active()) return false;
  const bool jug = in.tapped && bathing_.phase() == Bathing::Phase::InTub && jugHit(in.tapX, in.tapY);
  const float x = static_cast<float>(in.touchX), y = static_cast<float>(in.touchY);
  sim.wash(bathing_.update(1.0f / 30.0f, in.touching, x, y, onPet && bathing_.inTub(), jug, motion.shake));

  if (bathing_.scrubbing()) {
    if ((bubbleIn_ -= 1.0f / 30.0f) <= 0.0f) {
      addBubble(x, y);
      bubbleIn_ = kBubbleEveryS;
    }
    if ((scrubSoundIn_ -= 1.0f / 30.0f) <= 0.0f) {
      sfx_.play("scrub", kChEffect, 1.0f, false, 0, 0);  // silent until it's picked
      scrubSoundIn_ = kScrubSoundEveryS;
    }
  } else {
    scrubSoundIn_ = 0.0f;
  }
  if (bathing_.justRinsed()) sfx_.play("rinse", kChEffect, 1.0f, true, 700, 150);
  if (bathing_.justShook()) {
    if (bathing_.shookByOwner()) sim.note(PetEvent::ShookDry);
    sfx_.play("shake_off", kChEffect, 1.0f, true, 400, 200);
    // Where it is now: a wet pet can trot off after the ball (travel), so the spray goes with it.
    const float cx = baby_.anchorX() + baby_.travel(), cy = baby_.anchorY() - static_cast<float>(baby_.bounds().h) * 0.3f;
    fx::Emit drop;
    drop.life = 0.7f;
    drop.gravity = 420.0f;
    drop.drag = 0.6f;
    drop.size = 2.5f;
    drop.color = kWater;
    drops_.burst(cx, cy, 28, 280.0f, drop);
    for (int i = 0; i < 4; ++i) {  // some land on the glass
      for (Splash& s : splashes_) {
        if (s.alive) continue;
        s = Splash{};
        s.alive = true;
        Rect head = baby_.headBox();
        head.x += static_cast<int>(baby_.travel());
        for (int tries = 0; tries < 8; ++tries) {  // anywhere on the glass but over its face
          s.x = rng_.range(30.0f, static_cast<float>(display_.width() - 30));
          s.y = rng_.range(60.0f, 200.0f);
          if (s.x < head.x - 12 || s.x > head.right() + 12 || s.y < head.y - 12 || s.y > head.bottom() + 12) break;
        }
        s.r = static_cast<int>(rng_.range(5.0f, 9.5f));
        s.life = kSplashLifeS * rng_.range(0.8f, 1.2f);
        break;
      }
    }
  }
  return bathing_.inTub() || (bathing_.wet() && motion.shake);
}

void BathScene::update(float dt, const Simulation& sim) {
  t_ += dt;
  const bool inTub = bathing_.inTub();
  tubTarget_ = inTub ? 1.0f : 0.0f;
  if (tubT_ < tubTarget_) tubT_ = tubT_ + dt / kTubSlideS > 1.0f ? 1.0f : tubT_ + dt / kTubSlideS;
  if (tubT_ > tubTarget_) tubT_ = tubT_ - dt / kTubSlideS < 0.0f ? 0.0f : tubT_ - dt / kTubSlideS;
  baby_.setInTub(inTub);
  baby_.setShake(bathing_.phase() == Bathing::Phase::Shaking ? bathing_.phaseT() / tuning::kShakeOffS : -1.0f);

  // The jug: lifted over its head for the rinse (held long enough to see the stream), then back.
  const bool rinsing = bathing_.phase() == Bathing::Phase::Rinsing;
  if (rinsing) pouring_ = true;
  if (pouring_) {
    jugMove_ = jugMove_ + dt / kJugLiftS > 1.0f ? 1.0f : jugMove_ + dt / kJugLiftS;
    if (jugMove_ >= 1.0f) pourS_ += dt;
    if (!rinsing && pourS_ >= kMinPourS) pouring_ = false;
  } else {
    pourS_ = 0.0f;
    jugMove_ = jugMove_ - dt / kJugBackS < 0.0f ? 0.0f : jugMove_ - dt / kJugBackS;
  }

  const float cx = baby_.anchorX(), floor = baby_.anchorY();
  const float waterY = static_cast<float>(waterLine());
  if (inTub && !wasInTub_) {  // in it hops: the husky with a splash, the sausage dog with a sigh
    if (style_.splashy) {
      sfx_.play("bath_splash", kChEffect, 1.0f, true, 500, 60);
      splashIn_ = 0.0f;
    } else {
      sfx_.play("sigh", kChVoice, 0.95f, true, 0, 0);
    }
  }
  if (!inTub && wasInTub_) bubbleCount_ = 0;
  wasInTub_ = inTub;

  fx::Emit drop;
  drop.color = kWater;
  drop.size = 2.0f;
  if (bathing_.phase() == Bathing::Phase::InTub && style_.splashy && (splashIn_ -= dt) <= 0.0f) {
    drop.life = 0.55f;
    drop.gravity = 520.0f;
    drops_.burst(cx + rng_.range(-0.5f, 0.5f) * baby_.halfWidth(), waterY, 8, 190.0f, drop, 110.0f, -90.0f);
    sfx_.play("bath_splash", kChEffect, 0.9f + rng_.range(0.0f, 0.2f), false, 0, 0);
    splashIn_ = rng_.range(1.6f, 2.6f);
  }
  const bool streaming = art_.jug ? pouring_ && jugMove_ >= 1.0f : rinsing;
  if (streaming) {  // the jug's stream splashing on its head
    const Rect& head = baby_.headBox();
    float sx = static_cast<float>(head.x + head.w / 2), sy = static_cast<float>(head.y);
    if (art_.jug) {
      float jx, jy;
      jugPos(jx, jy);
      sx = jx + static_cast<float>(art_.splashX), sy = jy + static_cast<float>(art_.splashY);
    }
    drop.life = 0.35f;
    drop.gravity = 500.0f;
    for (int i = 0; i < 2; ++i) drops_.burst(sx + rng_.range(-4.0f, 4.0f), sy, 1, 120.0f, drop, 160.0f, -90.0f);
  } else if (art_.jug && !pouring_ && jugMove_ > 0.6f && static_cast<int>(t_ * 30.0f) % 6 == 0) {
    float jx, jy;  // the last drips from the spout as it tips back
    jugPos(jx, jy);
    drop.life = 0.4f;
    drop.gravity = 500.0f;
    drop.vx = 0.0f;
    drop.vy = 10.0f;
    drop.x = jx + static_cast<float>(art_.spoutX);
    drop.y = jy + static_cast<float>(art_.spoutY);
    drops_.emit(drop);
  }
  if (bathing_.phase() == Bathing::Phase::Wet && (dripIn_ -= dt) <= 0.0f) {  // dripping
    const Rect& b = baby_.bounds();
    drop.life = 0.5f;
    drop.gravity = 500.0f;
    drop.vx = 0.0f;
    drop.vy = 20.0f;
    drop.x = cx + baby_.travel() + rng_.range(-0.8f, 0.8f) * baby_.halfWidth();  // under it, wherever it trotted
    drop.y = floor - rng_.range(4.0f, static_cast<float>(b.h) * 0.35f);
    drops_.emit(drop);
    dripIn_ = kDripEveryS;
  }
  drops_.update(dt);
  for (Splash& s : splashes_) {
    if (s.alive && (s.age += dt) >= s.life) s.alive = false;
  }
  smelly_ = sim.state().needs[Need::Hygiene] < tuning::kSmellyLevel && !bathing_.active();
}

Rect BathScene::sceneBox() const {
  Rect r{};
  auto add = [&](const Rect& a) {
    if (a.empty()) return;
    r = r.empty() ? a : unite(r, a);
  };
  const int cx = static_cast<int>(baby_.anchorX()), floor = static_cast<int>(baby_.anchorY());
  const int hw = static_cast<int>(baby_.halfWidth()) + 10;
  if (art_.tub) {
    if (tubT_ > 0.0f) {  // both layers and the shadow under them
      const int off = static_cast<int>(tubOffset());
      const Rect t = unite(art_.back, art_.front);
      add({cx + off + t.x - 3, floor + t.y, t.w + 6, t.h + 6});  // the shadow reaches 4 px below
    }
    if (art_.jug && (tubT_ > 0.0f || jugMove_ > 0.0f)) {
      float jx, jy;
      jugPos(jx, jy);
      add({static_cast<int>(jx) + art_.jugBox.x, static_cast<int>(jy) + art_.jugBox.y, art_.jugBox.w, art_.jugBox.h});
    }
  } else if (tubT_ > 0.0f) {
    const int off = static_cast<int>(tubOffset());
    add({cx - hw - 8 + off, floor - kTubDepth - 14, 2 * hw + static_cast<int>(kJugGap) + 34, kTubDepth + 30});  // tub and jug
  }
  // The pet's whole box only while the tub and its foam are over it: the drips, the shake-off and
  // the smell lines each mark their own small boxes (a smelly pet's box every frame ran a sick,
  // unwashed husky at its frame budget on the soak).
  if (bubbleCount_ > 0 || bathing_.inTub()) add(baby_.bounds());
  if (smelly_) add(smellBox());
  if (!art_.jug && bathing_.phase() == Bathing::Phase::Rinsing) {  // the jug held up over its head
    const Rect& head = baby_.headBox();
    add({head.x + head.w / 2 - 26, head.y - 70, 64, 74});
  }
  int x0, y0, x1, y1;
  if (drops_.bounds(x0, y0, x1, y1)) add({x0, y0, x1 - x0 + 1, y1 - y0 + 1});
  for (const Splash& s : splashes_) {
    if (s.alive) add({static_cast<int>(s.x) - s.r - 2, static_cast<int>(s.y) - s.r - 2, 2 * s.r + 5, 2 * s.r + 5});
  }
  return r;
}

void BathScene::addDirty(DirtyRects& d) {
  const Rect now = sceneBox();
  if (!shown_.empty()) d.add(shown_);
  if (!now.empty()) d.add(now);
  shown_ = now;
}

void BathScene::drawTubBack(int cx) {
  const int hw = static_cast<int>(baby_.halfWidth()) + 10;
  const int rimY = static_cast<int>(baby_.anchorY()) - kTubDepth;
  display_.fillEllipse(cx, rimY, hw + 2, 10, kInk);
  display_.fillEllipse(cx, rimY, hw, 8, kTubRim);
  display_.fillEllipse(cx, rimY + 1, hw - 5, 5, kWater);
  display_.fillEllipse(cx - hw / 3, rimY, hw / 4, 2, kWaterHi);
}

void BathScene::drawTubFront(int cx) {
  const int hw = static_cast<int>(baby_.halfWidth()) + 10;
  const int floor = static_cast<int>(baby_.anchorY());
  const int rimY = floor - kTubDepth, bottom = floor + 8;  // deep enough to hide its paws
  const int bw = hw * 85 / 100;
  // Only the near half: the water's front and the tub's body hide what's sunk in it.
  display_.setClip(0, rimY + 1, display_.width(), display_.height() - rimY - 1);
  display_.fillTriangle(cx - hw - 2, rimY, cx + hw + 2, rimY, cx + bw + 2, bottom + 2, kInk);
  display_.fillTriangle(cx - hw - 2, rimY, cx + bw + 2, bottom + 2, cx - bw - 2, bottom + 2, kInk);
  display_.fillEllipse(cx, bottom, bw + 2, 6, kInk);
  display_.fillTriangle(cx - hw, rimY, cx + hw, rimY, cx + bw, bottom, kTub);
  display_.fillTriangle(cx - hw, rimY, cx + bw, bottom, cx - bw, bottom, kTub);
  display_.fillEllipse(cx, bottom, bw, 4, kTubShade);
  display_.fillEllipse(cx, rimY, hw + 2, 10, kInk);
  display_.fillEllipse(cx, rimY, hw, 8, kTubRim);
  display_.fillEllipse(cx, rimY + 1, hw - 5, 5, kWater);
  display_.clearClip();
  display_.fillRect(cx - hw + 6, rimY + 11, 2 * hw - 12, 2, kTubShade);   // under the rim
  display_.fillRect(cx - hw * 6 / 10, rimY + 15, 5, 9, kTubHi);           // a shine
  for (int side : {-1, 1}) {                                              // handles
    display_.fillEllipse(cx + side * (hw + 2), rimY + 12, 4, 3, kInk);
    display_.fillEllipse(cx + side * (hw + 2), rimY + 12, 2, 1, kTubShade);
  }
}

void BathScene::drawJug(int x, int y, bool tipped) {
  // A little jug, spout towards the tub (left). Tipped: held up, pouring a stream down.
  display_.fillRect(x - 12, y - 29, 24, 30, kInk);
  display_.fillRect(x - 10, y - 27, 20, 26, kJug);
  display_.fillRect(x - 10, y - 27, 20, 6, kWater);
  display_.fillRect(x + 4, y - 19, 3, 14, kTubHi);                            // a shine
  display_.fillTriangle(x - 12, y - 29, x - 20, y - 35, x - 12, y - 21, kInk);  // spout
  display_.fillEllipse(x + 13, y - 15, 7, 8, kInk);                           // handle
  display_.fillEllipse(x + 13, y - 15, 3, 4, kJug);
  if (tipped) {
    display_.fillRect(x - 22, y - 33, 6, 40, kWater);  // the stream
    display_.fillRect(x - 21, y - 33, 2, 40, kWaterHi);
  }
}

// The smell lines rise from over its head, wherever it is (it may have trotted off: travel).
float BathScene::smellX() const { return baby_.anchorX() + baby_.travel(); }

Rect BathScene::smellBox() const {
  const Rect& head = baby_.headBox();
  const int spread = static_cast<int>(baby_.halfWidth() * 0.45f) + 4 + 1 + 3;  // the lines, their wave, width and a margin
  const int baseY = head.y + 8;
  const int cx = static_cast<int>(smellX());
  return {cx - spread, baseY - 28 - 25 - 3, 2 * spread + 1, 28 + 25 + 7};
}

void BathScene::drawSmell() {
  const Rect& head = baby_.headBox();
  const float cx = smellX();
  const float baseY = static_cast<float>(head.y) + 8.0f;
  for (int i = 0; i < 3; ++i) {
    const float p = std::fmod(t_ / kSmellCycleS + static_cast<float>(i) / 3.0f, 1.0f);
    if (p > 0.8f && static_cast<int>(t_ * 20.0f) % 2) continue;  // flickering out
    const float x0 = cx + (static_cast<float>(i) - 1.0f) * baby_.halfWidth() * 0.45f;
    const float y0 = baseY - p * 28.0f;
    int px = 0, py = 0;
    for (int k = 0; k <= 7; ++k) {  // a wavy line, rising, 3 px thick so it reads at 1x
      const float yy = y0 - static_cast<float>(k) * 3.5f;
      const int x = static_cast<int>(x0 + 4.0f * std::sin(yy * 0.4f + t_ * 3.0f));
      const int y = static_cast<int>(yy);
      if (k > 0) {
        for (int w = -1; w <= 1; ++w) display_.drawLine(px + w, py, x + w, y, kSmell);
      }
      px = x;
      py = y;
    }
  }
}

void BathScene::renderBehind() {
  if (tubT_ <= 0.0f) return;
  const int x = static_cast<int>(baby_.anchorX()) + static_cast<int>(tubOffset());
  const Image* back = art_.tub ? home_.lit("tub/back") : nullptr;
  if (!back) {
    drawTubBack(x);
    return;
  }
  const int y = static_cast<int>(baby_.anchorY());
  const int scx = x + art_.back.x + art_.back.w / 2, sy = y + art_.back.bottom() - 4;  // its contact shadow
  display_.shadeEllipse(scx, sy, art_.back.w / 2 + 2, 8, 0.80f);
  display_.shadeEllipse(scx, sy, art_.back.w * 3 / 8, 4, 0.70f);
  display_.drawImage(back->pixels.data(), back->w, back->h, static_cast<float>(x), static_cast<float>(y),
                     static_cast<float>(-back->ox), static_cast<float>(-back->oy));
}

void BathScene::render() {
  const int cx = static_cast<int>(baby_.anchorX()), floor = static_cast<int>(baby_.anchorY());
  const Image* front = art_.tub && tubT_ > 0.0f ? home_.lit("tub/front") : nullptr;
  if (front) {
    const int x = cx + static_cast<int>(tubOffset());
    display_.drawImage(front->pixels.data(), front->w, front->h, static_cast<float>(x), static_cast<float>(floor),
                       static_cast<float>(-front->ox), static_cast<float>(-front->oy));
  } else if (tubT_ > 0.0f) {
    const int off = static_cast<int>(tubOffset());
    drawTubFront(cx + off);
    if (bathing_.phase() != Bathing::Phase::Rinsing) {
      drawJug(cx + static_cast<int>(baby_.halfWidth() + kJugGap) + off, floor, false);
    }
  }
  // Foam: as much of it as Bathing says there is (the newest bubbles go first in the rinse).
  int shown = static_cast<int>(bathing_.foam() * kBubbles + 0.999f);
  if (shown > bubbleCount_) shown = bubbleCount_;
  for (int i = 0; i < shown; ++i) {
    const Bubble& b = bubbles_[i];
    const int x = static_cast<int>(baby_.anchorX() + b.dx), y = static_cast<int>(baby_.anchorY() + b.dy);
    if (art_.foam) {  // the art's puffs: big, middling, small
      const Image* img = home_.lit(b.r >= 6 ? "props/foam0" : b.r >= 4 ? "props/foam1" : "props/foam2");
      if (img) {
        display_.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(x), static_cast<float>(y),
                           static_cast<float>(-img->ox), static_cast<float>(-img->oy));
        continue;
      }
    }
    const int r = b.r + (std::sin(t_ * 3.0f + b.phase) > 0.6f ? 1 : 0);
    display_.fillEllipse(x, y, r + 1, r + 1, kInk);
    display_.fillEllipse(x, y, r, r, kFoamShade);
    display_.fillEllipse(x - 1, y - 1, r - 1, r - 1, kFoam);
    display_.fillRect(x - r / 2, y - r / 2, 2, 2, kWaterHi);
  }
  if (art_.jug && (tubT_ > 0.0f || jugMove_ > 0.0f)) {  // in front of the foam: it's poured over it
    if (const Image* img = home_.lit(jugFrame())) {
      float jx, jy;
      jugPos(jx, jy);
      display_.drawImage(img->pixels.data(), img->w, img->h, jx, jy, static_cast<float>(-img->ox),
                         static_cast<float>(-img->oy));
    }
  } else if (bathing_.phase() == Bathing::Phase::Rinsing) {  // the jug held up over its head, pouring
    const Rect& head = baby_.headBox();
    drawJug(head.x + head.w / 2 + 19, head.y - 30, true);
  }
  drops_.render(display_);
  for (const Splash& s : splashes_) {  // drops on the glass, flickering out
    if (!s.alive) continue;
    if (s.age / s.life > 0.7f && static_cast<int>(s.age * 20.0f) % 2) continue;
    const int x = static_cast<int>(s.x), y = static_cast<int>(s.y);
    display_.fillEllipse(x, y, s.r + 1, s.r + 2, kInk);
    display_.fillEllipse(x, y, s.r, s.r + 1, kWater);
    display_.fillEllipse(x - s.r / 3, y - s.r / 3, s.r / 3 + 1, s.r / 3 + 1, kWaterHi);
  }
  if (smelly_) drawSmell();
}

void BathScene::jugCentre(int& x, int& y) const {
  if (art_.jug) {
    float jx, jy;
    jugPos(jx, jy);
    x = static_cast<int>(jx) + art_.jug0.x + art_.jug0.w / 2;
    y = static_cast<int>(jy) + art_.jug0.y + art_.jug0.h / 2;
    return;
  }
  x = static_cast<int>(baby_.anchorX() + baby_.halfWidth() + kJugGap + tubOffset());
  y = static_cast<int>(baby_.anchorY()) - 16;
}

Hint BathScene::hint() const {
  switch (bathing_.phase()) {
    case Bathing::Phase::InTub:
      return {bathing_.foam() < tuning::kRinseMinFoam ? "Scrub the pet" : "Tap the jug to rinse"};
    case Bathing::Phase::Wet: return {"Shake to dry off"};
    default: return {};
  }
}

}  // namespace petcore
