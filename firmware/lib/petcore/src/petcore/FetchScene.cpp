#include "petcore/FetchScene.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace petcore {

using namespace tuning;

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kFelt = rgb565(212, 230, 74);
const uint16_t kFeltShade = rgb565(170, 191, 42);
const uint16_t kSeam = rgb565(251, 251, 240);
const uint16_t kBubble = rgb565(255, 255, 255);
constexpr float kStartX = 36.0f, kStartY = 224.0f;  // where the ball first lies: the front corner
constexpr float kArtFps = 12.0f;                    // BabyView's fetch poses (kFetchFps there)
constexpr int kSaySize = 2;                         // speech bubble text: 12 x 16 px a letter
}  // namespace

FetchBody FetchScene::bodyFrom(ImageCache& images, const BabyView& baby) {
  FetchBody b;
  b.homeX = baby.anchorX();
  b.homeY = baby.anchorY();
  Sprite pt;
  // The art's own points win (offsets from the anchor, like "baby/@mouth"); else from its mouth.
  if (images.info("baby/@mouth", pt)) {
    b.grabX = b.dropX = static_cast<float>(pt.ox);
    b.dropY = static_cast<float>(pt.oy);
    b.grabY = kFetchDropAhead - kBallRadius;
  }
  if (images.info("baby/@grab", pt)) b.grabX = static_cast<float>(pt.ox), b.grabY = static_cast<float>(pt.oy);
  if (images.info("baby/@drop", pt)) b.dropX = static_cast<float>(pt.ox), b.dropY = static_cast<float>(pt.oy);
  const Rect& r = baby.bounds();
  if (!r.empty()) {
    const float left = b.homeX - static_cast<float>(r.x), right = static_cast<float>(r.right()) - b.homeX;
    b.halfWidth = left > right ? left : right;
  }
  if (baby.hasArt(BabyPose::Grab)) {
    int n = 0;
    char name[24];
    Sprite s;
    while (n < 16 && (std::snprintf(name, sizeof name, "baby/grab%d", n), images.info(name, s))) ++n;
    b.grabS = static_cast<float>(n) / kArtFps;
  }
  if (baby.hasArt(BabyPose::Drop)) {
    int n = 0;
    char name[24];
    Sprite s;
    while (n < 16 && (std::snprintf(name, sizeof name, "baby/drop%d", n), images.info(name, s))) ++n;
    b.dropS = static_cast<float>(n) / kArtFps;
  }
  return b;
}

FetchScene::FetchScene(Display& display, ImageCache& images, HomeView& home, BabyView& baby, SoundBank& sfx,
                       const PetTraits& traits)
    : display_(display),
      images_(images),
      home_(home),
      baby_(baby),
      sfx_(sfx),
      traits_(traits),
      ball_(kStartX, kStartY),
      fetch_(traits.fetching, bodyFrom(images, baby)) {
  char name[24];
  Sprite s;
  while (ballFrames_ < 16 && (std::snprintf(name, sizeof name, "props/ball%d", ballFrames_), images.info(name, s))) {
    ++ballFrames_;
  }
  // The grab art closes on the ball partway through: from then the floor ball is hidden.
  grabHideS_ = bodyFrom(images, baby).grabS * 0.5f;
}

void FetchScene::restart() {
  ball_.place(kStartX, kStartY);
  fetch_ = Fetch(traits_.fetching, bodyFrom(images_, baby_));
  owned_ = false;
}

bool FetchScene::busy() const {
  return !fetch_.free() || ball_.moving() || ball_.phase() == Ball::Phase::Held ||
         ball_.phase() == Ball::Phase::Carried || ball_.phase() == Ball::Phase::Out;
}

void FetchScene::setShown(bool shown) {
  if (busy()) shown = true;  // never hidden mid-fetch
  shown_ = shown;
}

bool FetchScene::input(const InputFrame& in, float dt, Simulation& sim) {
  if (!shown_) return false;
  // The sausage dog's tease: reach for the ball and it gets there first.
  if (fetch_.teasing() && in.touching && ball_.resting() && ball_.hit(static_cast<float>(in.touchX), static_cast<float>(in.touchY))) {
    fetch_.snatch(ball_);
    return true;
  }
  const bool held = ball_.phase() == Ball::Phase::Held;
  const bool mayTouch = held || (fetch_.free() && !fetch_.teasing());
  const bool thrown = ball_.touch(mayTouch && in.touching, static_cast<float>(in.touchX), static_cast<float>(in.touchY),
                                  dt, baby_.anchorX() + baby_.travel());
  if (thrown) {
    const bool willing = fetch_.willing(sim.canFetch());
    ball_.setCanLeave(willing);
    fetch_.thrown(willing);
    sfx_.play("ball_throw", kChEffect, 1.0f, true);
  }
  fetch_.setHeld(ball_.phase() == Ball::Phase::Held);
  return held || thrown || ball_.phase() == Ball::Phase::Held || busy();
}

void FetchScene::update(float dt, Simulation& sim) {
  ball_.update(dt);
  const uint8_t be = ball_.takeEvents();
  if (be & Ball::kBounced) sfx_.play("ball_bounce", kChEffect, rng_.range(0.92f, 1.08f), true, 700, 25);
  if (be & Ball::kHitWall) sfx_.play("ball_wall", kChEffect, 1.0f, true, 330, 60);

  fetch_.update(dt, ball_);
  const uint16_t fe = fetch_.takeEvents();
  if (fe & Fetch::kPickedUp) sfx_.play("ball_grab", kChEffect, 1.0f, true);
  if (fe & Fetch::kAwayLanded) sfx_.play("ball_bounce_far", kChEffect, 1.0f, true);
  if (fe & Fetch::kAwayGrabbed) sfx_.play("ball_grab_far", kChEffect, 1.0f, true);
  if (fe & Fetch::kSkid) sfx_.play("skid_husky", kChEffect, 1.0f, true);
  if (fe & Fetch::kSnatched) sfx_.play("grunt", kChVoice, 1.0f, true);
  if (fe & Fetch::kSighed) sfx_.play("sigh", kChVoice, 1.0f, true);
  if (fe & Fetch::kAgain) {
    sfx_.play("alert", kChVoice, 1.0f, true, 880, 120);  // its bark, as for its favourite treat
    baby_.excite();
  }
  if (fe & Fetch::kPuffed) puffIn_ = 0.0f;
  if (fe & Fetch::kBroughtBack) sim.fetched();

  const FetchPose pose = fetch_.pose();
  if ((pose == FetchPose::Run || pose == FetchPose::Carry) && !fetch_.away()) {
    if ((patterIn_ -= dt) <= 0.0f) {
      sfx_.play(traits_.fetching.patterSound, kChEffect, 1.0f, false);
      patterIn_ = kFetchPatterEveryS;
    }
  } else {
    patterIn_ = 0.0f;
  }
  if (pose == FetchPose::Puffed && (puffIn_ -= dt) <= 0.0f) {
    sfx_.play(traits_.fetching.puffSound, kChVoice, 1.0f, false);
    puffIn_ = kFetchPuffEveryS;
  }
  showPose();
}

void FetchScene::showPose() {
  const FetchPose fp = fetch_.pose();
  baby_.setTravel(fetch_.offsetX(), fetch_.facing());
  const bool owning = fp != FetchPose::Idle || fetch_.offsetX() != 0.0f;
  if (!owning && !owned_) return;  // the pet's its own (or another scene's): leave its pose alone
  owned_ = owning;
  BabyPose bp = BabyPose::Idle;
  switch (fp) {
    case FetchPose::Ready: bp = BabyPose::Ready; break;
    case FetchPose::Run: bp = BabyPose::Run; break;
    // Carrying without its own art: the run, with the ball drawn at its mouth.
    case FetchPose::Carry: bp = baby_.hasArt(BabyPose::Carry) ? BabyPose::Carry : BabyPose::Run; break;
    case FetchPose::Grab: bp = BabyPose::Grab; break;
    case FetchPose::Drop: bp = BabyPose::Drop; break;
    case FetchPose::Skid: bp = BabyPose::Skid; break;
    case FetchPose::Puffed: bp = BabyPose::Puffed; break;
    default: bp = BabyPose::Idle; break;  // watching, sighing, asking again: the idle (and its excite)
  }
  baby_.setPose(bp);
  shownPose_ = fp;
}

bool FetchScene::ballLoose() const {
  if (!shown_) return false;
  if (ball_.phase() == Ball::Phase::Carried || ball_.phase() == Ball::Phase::Out) return false;
  // The grab art takes it into the mouth partway through.
  if (fetch_.pose() == FetchPose::Grab && baby_.hasArt(BabyPose::Grab) && fetch_.poseS() >= grabHideS_) return false;
  return true;
}

bool FetchScene::carriedByScene() const {
  if (ball_.phase() != Ball::Phase::Carried || fetch_.away()) return false;
  const FetchPose fp = fetch_.pose();
  if (fp == FetchPose::Carry && baby_.hasArt(BabyPose::Carry)) return false;
  if (fp == FetchPose::Drop && baby_.hasArt(BabyPose::Drop)) return false;
  if (fp == FetchPose::Grab && baby_.hasArt(BabyPose::Grab)) return false;
  return true;
}

Rect FetchScene::ballBox() const {
  if (!ballLoose()) return {};
  const int r = static_cast<int>(kBallRadius) + 3;
  const int cx = static_cast<int>(ball_.x()), cy = static_cast<int>(ball_.y() - ball_.z() - kBallRadius);
  const int floorY = static_cast<int>(ball_.y());
  const int top = cy - r, bottom = floorY + 6;  // down to its shadow
  return {cx - r, top, 2 * r + 1, bottom - top + 1};
}

Rect FetchScene::carriedBox() const {
  if (!carriedByScene()) return {};
  const int r = static_cast<int>(kBallRadius) + 3;
  return {static_cast<int>(fetch_.mouthX()) - r, static_cast<int>(fetch_.mouthY()) - r, 2 * r + 1, 2 * r + 1};
}

Rect FetchScene::bubbleBox() const {
  const char* s = fetch_.saying();
  if (!s || !shown_) return {};
  const int w = static_cast<int>(std::strlen(s)) * 6 * kSaySize + 14, h = 8 * kSaySize + 10;
  const Rect head = baby_.headBox();
  int cx = head.empty() ? static_cast<int>(baby_.anchorX()) : head.x + head.w / 2;
  cx += static_cast<int>(baby_.travel());
  int x = cx - w / 2, y = (head.empty() ? 90 : head.y) - h - 6;
  if (x < 2) x = 2;
  if (x + w > 318) x = 318 - w;
  if (y < 30) y = 30;  // under the clock strip
  return {x, y, w, h};
}

void FetchScene::addDirty(DirtyRects& d) {
  const Rect ball = ballBox(), carried = carriedBox(), bubble = bubbleBox();
  const bool ballChanged = ball.x != shownBall_.x || ball.y != shownBall_.y || ball.w != shownBall_.w ||
                           ball.h != shownBall_.h || ball_.moving();
  if (ballChanged) {
    d.add(shownBall_);
    d.add(ball);
  }
  if (carried.x != shownCarried_.x || carried.y != shownCarried_.y || carried.w != shownCarried_.w) {
    d.add(shownCarried_);
    d.add(carried);
  }
  if (fetch_.saying() != shownSay_ || bubble.x != shownBubble_.x) {
    d.add(shownBubble_);
    d.add(bubble);
  }
  shownBall_ = ball;
  shownCarried_ = carried;
  shownBubble_ = bubble;
  shownSay_ = fetch_.saying();
}

void FetchScene::drawBall(float cx, float cy, float spin) {
  if (ballFrames_ > 0) {
    float turn = std::fmod(spin, 6.2831853f);
    if (turn < 0.0f) turn += 6.2831853f;
    const int i = static_cast<int>(turn / 6.2831853f * static_cast<float>(ballFrames_)) % ballFrames_;
    char name[24];
    std::snprintf(name, sizeof name, "props/ball%d", i);
    if (const Image* img = home_.lit(name)) {
      // The prop's anchor is its middle.
      display_.drawImage(img->pixels.data(), img->w, img->h, cx, cy, static_cast<float>(-img->ox),
                         static_cast<float>(-img->oy));
      return;
    }
  }
  // No art yet: a drawn tennis ball (ink edge, lime felt, a darker side, a white seam).
  const int x = static_cast<int>(cx), y = static_cast<int>(cy), r = static_cast<int>(kBallRadius);
  display_.fillEllipse(x, y, r, r, kInk);
  display_.fillEllipse(x, y, r - 1, r - 1, kFeltShade);
  display_.fillEllipse(x - 2, y - 2, r - 3, r - 3, kFelt);
  const float c = std::cos(spin), s = std::sin(spin);
  for (int k = -6; k <= 6; ++k) {  // the seam: a curve across the ball, turning as it rolls
    const float t = static_cast<float>(k) / 6.0f;
    const float u = t * static_cast<float>(r - 3), v = 0.35f * static_cast<float>(r) * (1.0f - 2.0f * t * t);
    display_.fillRect(x + static_cast<int>(u * c - v * s), y + static_cast<int>(u * s + v * c), 2, 2, kSeam);
  }
}

void FetchScene::renderBehind() {
  if (!ballLoose() || !ballBehind()) return;
  const float z = ball_.z(), k = z > 100.0f ? 0.4f : 1.0f - 0.006f * z;
  display_.shadeEllipse(static_cast<int>(ball_.x()), static_cast<int>(ball_.y()), static_cast<int>(kBallRadius * k),
                        static_cast<int>(4.0f * k) + 1, 0.72f);
  drawBall(ball_.x(), ball_.y() - z - kBallRadius, ball_.spin());
}

void FetchScene::render() {
  if (ballLoose() && !ballBehind()) {
    const float z = ball_.z(), k = z > 100.0f ? 0.4f : 1.0f - 0.006f * z;
    display_.shadeEllipse(static_cast<int>(ball_.x()), static_cast<int>(ball_.y()), static_cast<int>(kBallRadius * k),
                          static_cast<int>(4.0f * k) + 1, 0.72f);
    drawBall(ball_.x(), ball_.y() - z - kBallRadius, ball_.spin());
  }
  if (carriedByScene()) drawBall(fetch_.mouthX(), fetch_.mouthY(), 0.0f);
  const Rect b = bubbleBox();
  if (!b.empty()) {
    display_.fillRect(b.x + 2, b.y, b.w - 4, b.h, kInk);
    display_.fillRect(b.x, b.y + 2, b.w, b.h - 4, kInk);
    display_.fillRect(b.x + 2, b.y + 2, b.w - 4, b.h - 4, kBubble);
    display_.drawText(b.x + 7, b.y + 5, fetch_.saying(), kInk, kSaySize);
  }
}

}  // namespace petcore
