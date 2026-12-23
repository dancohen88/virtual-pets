#include "petcore/BabyView.h"

#include "petcore/Tuning.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace petcore {

namespace {
// The idle loop's frame rate, from the art (the frames JSON's "fps"): limited animation, 8-12 fps.
constexpr float kIdleFps = 8.0f;
constexpr float kSleepSpeed = 0.5f;  // asleep: breathing slows to half
// Awake, the bed isn't in the room at all (the home's awake background), and the baby stands on
// the bare floor a little below the egg's spot (22 px, then 13, sat too low on the device).
// Asleep, the bed is back and the baby is in it, sunk a few px like the egg, the rim in front.
constexpr float kAwakePx = 7.0f;
constexpr float kInBedPx = 3.0f;
constexpr float kBlinkS = 0.15f;     // a blink is over in a few frames
constexpr float kBlinkGapMin = 2.0f, kBlinkGapMax = 5.0f;  // seconds between blinks
constexpr float kDroopShut = 0.85f;  // being rocked: eyes stay shut from here on
constexpr int kMaxFrames = 16;
constexpr float kEatFps = 8.0f;  // the pose loops (eat, pat, belly) all run at the art's 8 fps
constexpr float kSleepLoopFps = 3.0f;  // asleep: a slow breath through the sleep loop
constexpr float kSickFps = 5.0f;       // the art's own rates (its frames JSONs' "loops")
constexpr float kSulkFps = 6.0f;
constexpr int kSulkBreathe = 4;        // sulk0-3: back turned, breathing; 4-7 the peek and huff
constexpr float kSulkPeekGapS = 7.0f;  // about this long between peeks
constexpr float kOnceFps = 8.0f;       // a stir
constexpr float kExcitedFps = 10.0f;   // the favourite treat's happy wiggle (the art's pace)
constexpr float kWakeFps = 6.0f;       // the morning stretch and yawn, unhurried
constexpr float kSquashPad = 0.12f;  // bounds grow this much each way for squash and stretch
constexpr float kHopS = 0.5f;        // a hop into or out of bed
constexpr float kHopPx = 26.0f;      // how high it hops
constexpr float kTubSinkPx = 4.0f;   // in the tub: settled a little into the water, feet hidden by the tub
constexpr float kShakeOffSeconds = tuning::kShakeOffS;
constexpr float kShakeHz = 7.0f;     // shaking itself dry: wiggles per second...
constexpr float kShakePx = 5.0f;     // ...this far each way, dying down
}  // namespace

int BabyView::countFrames(const char* pattern) const {
  char name[24];
  int n = 0;
  while (n < kMaxFrames) {
    std::snprintf(name, sizeof name, pattern, group_, n);
    Sprite s;
    if (!images_.info(name, s)) break;
    ++n;
  }
  return n;
}

void BabyView::addBounds(const char* name, float y) {
  Sprite s;
  if (!images_.info(name, s)) return;
  const Rect r{static_cast<int>(x_) + s.ox, static_cast<int>(y) + s.oy, s.w, s.h};
  bounds_ = bounds_.empty() ? r : unite(bounds_, r);
}

BabyView::BabyView(Display& display, ImageCache& images, HomeView& home)
    : display_(display), images_(images), home_(home) {
  x_ = home_.homeX();
  yAwake_ = static_cast<float>(home_.floorY()) + kAwakePx;
  yInBed_ = static_cast<float>(home_.floorY()) + kInBedPx;
  load();
}

bool BabyView::artInfo(const char* name, Sprite& out) const {
  char full[24];
  const int len = std::snprintf(full, sizeof full, "%s/%s", group_, name);
  return len > 0 && static_cast<size_t>(len) < sizeof full && images_.info(full, out);
}

void BabyView::setGrowth(Growth growth) {
  // The teen's art if the pack has it; a pack without it keeps the baby's (an older pack, or the
  // launch build's): the pet still grows, it just looks the same.
  Sprite probe;
  const char* group = growth == Growth::Teen && images_.info("teen/idle0", probe) ? "teen" : "baby";
  if (std::strcmp(group, group_) == 0) return;
  group_ = group;
  load();
}

void BabyView::load() {
  bounds_ = {};
  head_ = {};
  shadowHalfW_ = 0.0f;
  char name[24];
  frames_ = countFrames("%s/idle%d");
  eatFrames_ = countFrames("%s/eat%d");
  patFrames_ = countFrames("%s/pat%d");
  rollFrames_ = countFrames("%s/roll%d");
  bellyFrames_ = countFrames("%s/belly%d");
  sleepFrames_ = countFrames("%s/sleep%d");
  stirFrames_ = countFrames("%s/stir%d");
  wakeFrames_ = countFrames("%s/wake%d");
  medicineFrames_ = countFrames("%s/medicine%d");
  excitedFrames_ = countFrames("%s/excited%d");
  sickFrames_ = countFrames("%s/sick%d");
  sulkFrames_ = countFrames("%s/sulk%d");
  plumpFrames_ = countFrames("%s/plump%d");
  wetFrames_ = countFrames("%s/wet%d");
  runFrames_ = countFrames("%s/run%d");
  carryFrames_ = countFrames("%s/carry%d");
  grabFrames_ = countFrames("%s/grab%d");
  dropFrames_ = countFrames("%s/drop%d");
  readyFrames_ = countFrames("%s/ready%d");
  skidFrames_ = countFrames("%s/skid%d");
  puffedFrames_ = countFrames("%s/puffed%d");
  turnFrames_ = countFrames("%s/turn%d");
  carryTurnFrames_ = countFrames("%s/carryturn%d");
  {
    Sprite zz;
    hasZz_ = sleepFrames_ > 0 && artInfo("@zz", zz);
    zzX_ = zz.ox, zzY_ = zz.oy;
  }
  Sprite probe;
  hasCatch_ = artInfo("catch", probe);
  hasBonk_ = artInfo("bonk", probe);
  // One box covering every frame and blink layer, in bed and out: the loop's pictures differ
  // only a little, so redrawing the whole box on each change is simpler than tracking each
  // frame's own box.
  for (float y : {yAwake_, yInBed_}) {
    for (int i = 0; i < frames_; ++i) {
      for (bool blink : {false, true}) {
        Sprite s;
        if (!frameName(name, sizeof name, i, blink) || !images_.info(name, s)) continue;
        const Rect r{static_cast<int>(x_) + s.ox, static_cast<int>(y) + s.oy, s.w, s.h};
        bounds_ = bounds_.empty() ? r : unite(bounds_, r);
        if (i == 0 && !blink) shadowHalfW_ = static_cast<float>(s.w) * 0.42f;
      }
    }
    const struct { const char* pattern; int n; } loops[] = {
        {"%s/eat%d", eatFrames_}, {"%s/pat%d", patFrames_}, {"%s/roll%d", rollFrames_},
        {"%s/belly%d", bellyFrames_}, {"%s/sleep%d", sleepFrames_}, {"%s/stir%d", stirFrames_},
        {"%s/wake%d", wakeFrames_}, {"%s/medicine%d", medicineFrames_}, {"%s/excited%d", excitedFrames_}, {"%s/sick%d", sickFrames_},
        {"%s/sulk%d", sulkFrames_}, {"%s/plump%d", plumpFrames_}, {"%s/wet%d", wetFrames_},
        {"%s/plump%d_blink", plumpFrames_}, {"%s/wet%d_blink", wetFrames_},
        {"%s/run%d", runFrames_}, {"%s/carry%d", carryFrames_}, {"%s/grab%d", grabFrames_},
        {"%s/drop%d", dropFrames_}, {"%s/ready%d", readyFrames_}, {"%s/skid%d", skidFrames_},
        {"%s/puffed%d", puffedFrames_}, {"%s/turn%d", turnFrames_}, {"%s/carryturn%d", carryTurnFrames_},
        {"%s/ready%d_blink", readyFrames_}, {"%s/puffed%d_blink", puffedFrames_}};
    for (const auto& loop : loops) {
      for (int i = 0; i < loop.n; ++i) {
        std::snprintf(name, sizeof name, loop.pattern, group_, i);
        addBounds(name, y);
      }
    }
    for (const char* still : {"catch", "bonk"}) {
      std::snprintf(name, sizeof name, "%s/%s", group_, still);
      addBounds(name, y);
    }
    if (!bounds_.empty()) {  // room for the shadow under the feet
      const int halfW = static_cast<int>(shadowHalfW_ * 1.05f) + 2;
      bounds_ = unite(bounds_, {static_cast<int>(x_) - halfW, static_cast<int>(y) - 12, 2 * halfW, 20});
    }
  }
  if (!bounds_.empty()) {  // squash and stretch, around the feet
    const int padX = static_cast<int>(bounds_.w * kSquashPad) + 1;
    const int padY = static_cast<int>(bounds_.h * kSquashPad) + 1;
    bounds_ = {bounds_.x - padX, bounds_.y - padY, bounds_.w + 2 * padX, bounds_.h + padY};
    const int hop = static_cast<int>(kHopPx) + 1;  // room for the hop into and out of bed
    const int sink = static_cast<int>(kTubSinkPx) + 1;  // and sitting in the tub
    const int wig = static_cast<int>(kShakePx) + 2;     // and the shake-off's wiggle
    bounds_ = {bounds_.x - wig, bounds_.y - hop, bounds_.w + 2 * wig, bounds_.h + hop + sink};
  }
  // The head: the art's box if the pack has it (offsets from the anchor, like "baby/@mouth"),
  // else the top of the front end (both pets face right).
  Sprite a, b;
  if (artInfo("@headbox0", a) && artInfo("@headbox1", b)) {
    head_ = {static_cast<int>(x_) + a.ox, static_cast<int>(yAwake_) + a.oy, b.ox - a.ox, b.oy - a.oy};
  } else if (frames_ > 0 && artInfo("idle0", a)) {
    const int top = static_cast<int>(yAwake_) + a.oy;
    head_ = {static_cast<int>(x_) + a.ox + a.w * 6 / 10, top, a.w * 4 / 10, a.h * 6 / 10};
  }
}

void BabyView::setPose(BabyPose pose) {
  if (pose == pose_) return;
  pose_ = pose;
  poseT_ = 0.0f;
}

void BabyView::setRoll(float progress) {
  setPose(BabyPose::Roll);
  roll_ = progress < 0.0f ? 0.0f : progress > 1.0f ? 1.0f : progress;
}

int BabyView::loopFrames() const {
  switch (pose_) {
    case BabyPose::Eat: return eatFrames_;
    case BabyPose::Pat: return patFrames_;
    case BabyPose::Belly: return bellyFrames_;
    default: return 0;
  }
}

bool BabyView::sideOn(BabyPose pose) {
  return pose == BabyPose::Run || pose == BabyPose::Carry || pose == BabyPose::Grab || pose == BabyPose::Skid;
}

bool BabyView::mirroredNow() const {
  return turning() ? turn_[static_cast<int>(turnT_)].mirrored : mirrors(pose_) && face_ < 0;
}

bool BabyView::mirrors(BabyPose pose) {
  return sideOn(pose) || pose == BabyPose::Eat;  // a 3/4 pose, mirrored, still reads as the pet facing left
}

float BabyView::poseFps(BabyPose pose) {
  using namespace babyart;
  switch (pose) {
    case BabyPose::Grab: return kGrabFps;
    case BabyPose::Drop:
    case BabyPose::Snatch: return kDropFps;
    case BabyPose::Ready: return kReadyFps;
    case BabyPose::Puffed: return kPuffedFps;
    case BabyPose::Skid: return kSkidFps;
    default: return kRunFps;
  }
}

// Between its 3/4 facing and a side-on run, and back, through the turn art: turn0 is halfway to
// side-on, turn1 faces the player (the same either way round). The same way round it's one step
// (turn0); changing which way it faces goes the long way round, through the front: 3/4 -> turn1 ->
// turn0 mirrored -> run mirrored. The 3/4 is facing right except when eating to its left (mirrors()).
void BabyView::queueTurn(bool fromSide, int fromFace, bool toSide, int toFace, bool carry) {
  turnLen_ = 0;
  turnT_ = 0.0f;
  turnCarry_ = carry && carryTurnFrames_ >= 2;
  auto add = [&](int frame, int face) { turn_[turnLen_++] = {frame, face < 0}; };
  if (fromSide == toSide && fromFace == toFace) return;
  if (fromFace == toFace) {
    add(0, toFace);  // into or out of side-on, the same way round
  } else if (fromSide && toSide) {
    add(0, fromFace);  // a side-on about-turn, past the front
    add(1, 1);
    add(0, toFace);
  } else if (fromSide) {
    add(0, fromFace);  // side-on one way to 3/4 the other
    add(1, 1);
  } else if (toSide) {
    add(1, 1);  // 3/4 one way to side-on the other
    add(0, toFace);
  } else {
    add(1, 1);  // 3/4 right to 3/4 left, or back: past the front
  }
}

int BabyView::poseFrames(BabyPose pose) const {
  switch (pose) {
    case BabyPose::Snatch: return dropFrames_ > babyart::kDropRelease ? babyart::kDropRelease + 1 : 0;
    case BabyPose::Run: return runFrames_;
    case BabyPose::Carry: return carryFrames_;
    case BabyPose::Grab: return grabFrames_;
    case BabyPose::Drop: return dropFrames_;
    case BabyPose::Ready: return readyFrames_;
    case BabyPose::Skid: return skidFrames_;
    case BabyPose::Puffed: return puffedFrames_;
    default: return 0;
  }
}

bool BabyView::poseLoops(BabyPose pose) {
  return pose == BabyPose::Run || pose == BabyPose::Carry || pose == BabyPose::Ready || pose == BabyPose::Puffed;
}

bool BabyView::blinkLayer(char* out, size_t n) const {
  if (turning() || (pose_ != BabyPose::Ready && pose_ != BabyPose::Puffed)) return false;
  const int fn = poseFrames(pose_);
  if (fn <= 0) return false;
  const int len = std::snprintf(out, n, pose_ == BabyPose::Ready ? "%s/ready%d_blink" : "%s/puffed%d_blink", group_,
                                static_cast<int>(poseT_) % fn);
  return len > 0 && static_cast<size_t>(len) < n;
}

bool BabyView::hasArt(BabyPose pose) const {
  switch (pose) {
    case BabyPose::Idle: return frames_ > 0;
    case BabyPose::Eat: return eatFrames_ > 0;
    case BabyPose::Pat: return patFrames_ > 0;
    case BabyPose::Belly: return bellyFrames_ > 0;
    case BabyPose::Roll: return rollFrames_ > 0;
    case BabyPose::Catch: return hasCatch_;
    case BabyPose::Bonk: return hasBonk_;
    case BabyPose::Excited: return excitedFrames_ > 0;
    default: return poseFrames(pose) > 0;
  }
}

void BabyView::setTravel(float dx, int facing) {
  dx_ = dx;
  face_ = facing < 0 ? -1 : 1;
}

Rect BabyView::placed() const {
  if (bounds_.empty()) return bounds_;
  if (dx_ == 0.0f && face_ > 0 && !turning()) return bounds_;
  // Away from its spot, or facing (or turning) either way: the moved box and its mirror about its
  // feet (x_ + dx_), so any frame, mirrored or not, is inside.
  const Rect moved{static_cast<int>(std::floor(static_cast<float>(bounds_.x) + dx_)), bounds_.y, bounds_.w + 1, bounds_.h};
  const float axis = x_ + dx_;
  const int left = static_cast<int>(std::floor(2.0f * axis - static_cast<float>(moved.right()))) - 1;
  return unite(moved, {left, moved.y, moved.w + 2, moved.h});
}

int BabyView::rollFrame() const {
  return static_cast<int>(roll_ * static_cast<float>(rollFrames_ - 1) + 0.5f);
}

void BabyView::stir() {
  if (stirFrames_ > 0 && once_ != BabyPose::Wake) once_ = BabyPose::Stir, onceT_ = 0.0f;
}

bool BabyView::snoutTop(float& x, float& y) const {
  if (!hasZz_) return false;
  x = x_ + static_cast<float>(zzX_);
  y = yInBed_ + static_cast<float>(zzY_);
  return true;
}

void BabyView::excite() {
  if (excitedFrames_ > 0) {
    once_ = BabyPose::Excited, onceT_ = 0.0f;
  } else {
    squash(-0.18f);  // no art yet: a happy stretch and bounce
  }
}

void BabyView::takeMedicine() {
  if (medicineFrames_ > 0) once_ = BabyPose::Medicine, onceT_ = 0.0f;
}

int BabyView::moodFrames() const {
  if (asleep_ || inBed_ || inTub_ || pose_ != BabyPose::Idle || once_ != BabyPose::Idle) return 0;
  switch (mood_) {
    case BabyMood::Sick: return sickFrames_;
    case BabyMood::Sulk: return sulkFrames_;
    case BabyMood::Plump: return plumpFrames_;
    case BabyMood::Wet: return wetFrames_;
    case BabyMood::Normal: return 0;
  }
  return 0;
}

bool BabyView::moodLoop(char* out, size_t n, bool blink) const {
  const int frames = moodFrames();
  if (frames <= 0) return false;
  const char* name = mood_ == BabyMood::Sick ? "sick" : mood_ == BabyMood::Sulk ? "sulk" : mood_ == BabyMood::Plump ? "plump" : "wet";
  // Plump and wet are the idle with a difference, so they keep its step; sick and sulk have their own.
  const bool idleLike = mood_ == BabyMood::Plump || mood_ == BabyMood::Wet;
  const int i = (idleLike ? frame_ : static_cast<int>(moodT_)) % frames;
  const int len = std::snprintf(out, n, blink ? "%s/%s%d_blink" : "%s/%s%d", group_, name, i);
  return len > 0 && static_cast<size_t>(len) < n;
}

void BabyView::wakeUp() {
  if (wakeFrames_ > 0) once_ = BabyPose::Wake, onceT_ = 0.0f;
}

bool BabyView::poseFrameName(char* out, size_t n) const {
  int len = 0;
  if (once_ == BabyPose::Stir) {
    len = std::snprintf(out, n, "%s/stir%d", group_, static_cast<int>(onceT_));
  } else if (once_ == BabyPose::Wake) {
    len = std::snprintf(out, n, "%s/wake%d", group_, static_cast<int>(onceT_));
  } else if (once_ == BabyPose::Medicine) {
    len = std::snprintf(out, n, "%s/medicine%d", group_, static_cast<int>(onceT_));
  } else if (once_ == BabyPose::Excited) {
    len = std::snprintf(out, n, "%s/excited%d", group_, static_cast<int>(onceT_));
  } else if (moodLoop(out, n, false)) {
    return true;
  } else if (asleep_ && sleepFrames_ > 0 && pose_ == BabyPose::Idle) {
    len = std::snprintf(out, n, "%s/sleep%d", group_, static_cast<int>(sleepT_) % sleepFrames_);
  } else if (pose_ == BabyPose::Eat && eatFrames_ > 0) {
    len = std::snprintf(out, n, "%s/eat%d", group_, static_cast<int>(poseT_) % eatFrames_);
  } else if (pose_ == BabyPose::Pat && patFrames_ > 0) {
    len = std::snprintf(out, n, "%s/pat%d", group_, static_cast<int>(poseT_) % patFrames_);
  } else if (pose_ == BabyPose::Belly && bellyFrames_ > 0) {
    len = std::snprintf(out, n, "%s/belly%d", group_, static_cast<int>(poseT_) % bellyFrames_);
  } else if (pose_ == BabyPose::Roll && rollFrames_ > 0) {
    len = std::snprintf(out, n, "%s/roll%d", group_, rollFrame());
  } else if (turning()) {
    len = std::snprintf(out, n, turnCarry_ ? "%s/carryturn%d" : "%s/turn%d", group_, turn_[static_cast<int>(turnT_)].frame);
  } else if (pose_ == BabyPose::Snatch && poseFrames(pose_) > 0) {  // the drop, backwards
    const int back = babyart::kDropRelease - static_cast<int>(poseT_);
    len = std::snprintf(out, n, "%s/drop%d", group_, back < 0 ? 0 : back);
  } else if (const int fn = poseFrames(pose_)) {
    const int i = poseLoops(pose_) ? static_cast<int>(poseT_) % fn : (poseT_ >= fn ? fn - 1 : static_cast<int>(poseT_));
    static const char* const kNames[] = {"run", "carry", "grab", "drop", "ready", "skid", "puffed"};
    const int k = static_cast<int>(pose_) - static_cast<int>(BabyPose::Run);
    len = std::snprintf(out, n, "%s/%s%d", group_, kNames[k], i);
  } else if (pose_ == BabyPose::Catch && hasCatch_) {
    len = std::snprintf(out, n, "%s/catch", group_);
  } else if (pose_ == BabyPose::Bonk && hasBonk_) {
    len = std::snprintf(out, n, "%s/bonk", group_);
  } else {
    return false;  // no art for this pose: the idle loop
  }
  return len > 0 && static_cast<size_t>(len) < n;
}

bool BabyView::frameName(char* out, size_t n, int frame, bool blink) const {
  const int len = std::snprintf(out, n, blink ? "%s/idle%d_blink" : "%s/idle%d", group_, frame);
  return len > 0 && static_cast<size_t>(len) < n;
}

void BabyView::update(float dt, bool asleep) {
  if (!available()) return;
  asleep_ = asleep;
  if (once_ != BabyPose::Idle) {  // a stir or the morning stretch, played through once
    onceT_ += dt * (once_ == BabyPose::Wake ? kWakeFps : once_ == BabyPose::Excited ? kExcitedFps : kOnceFps);
    const int n = once_ == BabyPose::Stir       ? stirFrames_
                  : once_ == BabyPose::Wake     ? wakeFrames_
                  : once_ == BabyPose::Excited  ? excitedFrames_
                                                : medicineFrames_;
    if (onceT_ >= static_cast<float>(n)) once_ = BabyPose::Idle;
  }
  if (mood_ == BabyMood::Sick && sickFrames_ > 0) {
    moodT_ += dt * kSickFps;
    if (moodT_ >= static_cast<float>(sickFrames_)) moodT_ -= static_cast<float>(sickFrames_);
  } else if (mood_ == BabyMood::Sulk && sulkFrames_ > 0) {
    // Breathing with its back turned, and now and then a peek over its shoulder and a huff.
    moodT_ += dt * kSulkFps;
    const int loop = sulkFrames_ > kSulkBreathe ? kSulkBreathe : sulkFrames_;
    if (moodT_ >= static_cast<float>(sulkFrames_)) {
      moodT_ = 0.0f;  // the peek is over
    } else if (moodT_ >= static_cast<float>(loop) && moodT_ - dt * kSulkFps < static_cast<float>(loop)) {
      sulkPeekIn_ -= static_cast<float>(loop) / kSulkFps;  // one breath gone by
      if (sulkPeekIn_ > 0.0f) {
        moodT_ -= static_cast<float>(loop);  // not yet: breathe again
      } else {
        sulkPeekIn_ = rng_.range(kSulkPeekGapS * 0.6f, kSulkPeekGapS * 1.4f);  // peek, then wait again
      }
    }
  }
  sleepT_ += dt * kSleepLoopFps;
  if (sleepFrames_ > 0 && sleepT_ >= static_cast<float>(sleepFrames_)) sleepT_ -= static_cast<float>(sleepFrames_);
  inBed_ = asleep || settling_ || once_ == BabyPose::Wake;  // it stretches in bed, then hops out
  home_.setBed(inBed_, started_);  // the bed is only in the room at bedtime (or being put to bed)
  const float target = inBed_ ? yInBed_ : inTub_ ? yAwake_ + kTubSinkPx : yAwake_;
  if (!started_ || target != hopTarget_) {  // into or out of bed or the tub: a hop
    hopFrom_ = started_ ? groundY() - hopLift() : target;
    hopTo_ = target;
    hopT_ = started_ ? 0.0f : 1.0f;
    hopTarget_ = target;
    started_ = true;
  }
  if (hopT_ < 1.0f) {
    hopT_ = hopT_ + dt / kHopS > 1.0f ? 1.0f : hopT_ + dt / kHopS;
    if (hopT_ >= 1.0f) squash(0.1f);  // landing: a little squash
  }
  if (dropT_ < kDropS) {
    dropT_ += dt;
    if (dropT_ >= kDropS) squash(0.16f);  // landing from the hatch: a bigger squash
  }
  t_ += dt * kIdleFps * (asleep ? kSleepSpeed : 1.0f + (kSleepSpeed - 1.0f) * droop_);
  if (t_ >= static_cast<float>(frames_)) t_ -= static_cast<float>(frames_);
  frame_ = static_cast<int>(t_) % frames_;
  if (const int n = loopFrames()) {
    poseT_ += dt * kEatFps;
    if (poseT_ >= static_cast<float>(n)) poseT_ -= static_cast<float>(n);
  } else if (const int fn = poseFrames(pose_)) {
    poseT_ += dt * poseFps(pose_);
    if (poseLoops(pose_) && poseT_ >= static_cast<float>(fn)) poseT_ -= static_cast<float>(fn);
  }
  // Turning between side-on and its 3/4 facing (or round to face the other way).
  const bool side = sideOn(pose_);
  const int facing = mirrors(pose_) ? face_ : 1;
  if (turnFrames_ >= 2 && (side != lastSide_ || facing != lastFace_)) {
    const bool carry = pose_ == BabyPose::Carry || pose_ == BabyPose::Drop || lastCarry_;
    queueTurn(lastSide_, lastFace_, side, facing, carry);
  }
  lastSide_ = side;
  lastFace_ = facing;
  lastCarry_ = pose_ == BabyPose::Carry;
  if (turning()) turnT_ += dt * babyart::kTurnFps;
  squash_.step(dt);
  if (blinkLeft_ > 0.0f) {
    blinkLeft_ -= dt;
  } else if ((blinkIn_ -= dt) <= 0.0f) {
    blinkLeft_ = kBlinkS * (1.0f + 6.0f * droop_);  // drowsy: slow, heavy blinks...
    blinkIn_ = rng_.range(kBlinkGapMin, kBlinkGapMax) * (1.0f - 0.75f * droop_);  // ...more often
  }
  blink_ = asleep_ || droop_ >= kDroopShut || blinkLeft_ > 0.0f;
}

float BabyView::groundY() const {
  const float e = hopT_ * hopT_ * (3.0f - 2.0f * hopT_);  // smoothstep
  return hopFrom_ + (hopTo_ - hopFrom_) * e;
}

float BabyView::hopLift() const {
  if (dropT_ < kDropS) {  // falling from the top of the hop's height, faster and faster
    const float k = dropT_ / kDropS;
    return (1.0f - k * k) * kHopPx;
  }
  return hopT_ < 1.0f ? std::sin(3.14159265f * hopT_) * kHopPx : 0.0f;
}

void BabyView::render(const std::function<void()>& behind) {
  home_.render(0, 0);
  if (!available()) {
    if (behind) behind();
    return;
  }
  const float ground = groundY();
  // Two-layer shadow, as under the egg: a soft wide one and a dark contact patch. It stays on
  // the ground through a hop, shrinking as the pet rises.
  const float shrink = 1.0f - 0.45f * hopLift() / kHopPx;
  const int cx = static_cast<int>(x_ + dx_), cy = static_cast<int>(ground) - 2;  // under its feet
  display_.shadeEllipse(cx, cy, static_cast<int>(shadowHalfW_ * 1.05f * shrink), static_cast<int>(9 * shrink), 0.80f);
  display_.shadeEllipse(cx, cy - 1, static_cast<int>(shadowHalfW_ * 0.55f * shrink), 4, 0.62f);
  if (behind) behind();
  drawPet();
  home_.renderFront(0, 0);  // tucked into its bed: the rim in front (none when there's no bed)
}

void BabyView::drawPet() {
  if (!available()) return;
  const float y = groundY() - hopLift();
  char name[24];
  fx::Scale sc = fx::squash(squash_.value());
  sc.sx *= scaleX_;
  sc.sy *= scaleY_;
  // Facing left: mirrored about its feet (the poses that mirror; a turn frame says for itself).
  if (mirroredNow()) sc.sx = -sc.sx;
  float x = x_ + dx_;
  if (shake_ >= 0.0f) {  // shaking itself dry: side to side, squashing on each swing
    const float w = std::sin(shake_ * kShakeHz * kShakeOffSeconds * 6.2832f) * (1.0f - shake_);
    x += w * kShakePx;
    sc.sx *= 1.0f + 0.05f * std::fabs(w);
    sc.sy *= 1.0f - 0.04f * std::fabs(w);
  }
  if (poseFrameName(name, sizeof name)) {
    if (const Image* img = art(name)) {
      display_.drawImage(img->pixels.data(), img->w, img->h, x, y, static_cast<float>(-img->ox),
                         static_cast<float>(-img->oy), 0.0f, sc.sx, sc.sy);
    }
    const Image* lids = nullptr;  // a plump, wet, ready or puffed loop's blink layer, when the art has one
    if (blink_ && (moodLoop(name, sizeof name, true) || blinkLayer(name, sizeof name)) && (lids = art(name))) {
      display_.drawImage(lids->pixels.data(), lids->w, lids->h, x, y, static_cast<float>(-lids->ox),
                         static_cast<float>(-lids->oy), 0.0f, sc.sx, sc.sy);
    }
  } else {
    for (bool layer : {false, true}) {
      if (layer && !blink_) break;
      if (!frameName(name, sizeof name, frame_, layer)) continue;
      const Image* img = art(name);  // darker and bluer at night
      if (!img) continue;
      display_.drawImage(img->pixels.data(), img->w, img->h, x, y, static_cast<float>(-img->ox),
                         static_cast<float>(-img->oy), 0.0f, sc.sx, sc.sy);
    }
  }
}

int BabyView::glowLevel() const {
  return static_cast<int>(glow_ * ImageCache::kGlowSteps + 0.5f);
}

const Image* BabyView::art(const char* name) {
  const int level = glowLevel();
  if (level > 0) return home_.glowing(name, level);
  const bool drawnSick = std::strstr(name, "/sick") || std::strstr(name, "/medicine");
  return sick_ && !drawnSick ? home_.litSick(name) : home_.lit(name);
}

void BabyView::addDirty(DirtyRects& d) {
  if (!available()) return;
  // Glowing or stretched (growing up): its box, grown by the stretch, while that lasts and once after.
  Rect stretch{};
  if (scaleX_ != 1.0f || scaleY_ != 1.0f) {
    const Rect p = placed();
    const int dw = static_cast<int>(p.w * std::fabs(scaleX_ - 1.0f) / 2.0f) + 3;
    const int dh = static_cast<int>(p.h * std::fabs(scaleY_ - 1.0f)) + 3;
    stretch = {p.x - dw, p.y - dh, p.w + 2 * dw, p.h + dh + 2};
  }
  if (!shownStretch_.empty()) d.add(shownStretch_);
  if (!stretch.empty()) d.add(stretch);
  shownStretch_ = stretch;
  if (glowLevel() != shownGlow_) {
    shownGlow_ = glowLevel();
    d.add(placed());
  }
  // What's shown, folded into one number to compare: a pose's picture by its name (FNV-1a), the
  // idle loop by its frame.
  char name[24];
  const bool posed = poseFrameName(name, sizeof name);
  uint32_t shown = 2166136261u;
  if (posed) {
    for (const char* c = name; *c; ++c) shown = (shown ^ static_cast<uint8_t>(*c)) * 16777619u;
  } else {
    shown = static_cast<uint32_t>(frame_) + 1u;
  }
  // The same picture flipped is a change too: eating turns to face a treat on its left (#44).
  if (mirroredNow()) shown = (shown ^ 0x5Au) * 16777619u;
  const bool squashing = !squash_.settled(0.002f);
  const bool hopping = hopT_ < 1.0f || dropT_ < kDropS || shake_ >= 0.0f;  // (a shake or a drop moves it too)
  Sprite lidsInfo;
  const bool lids = (moodLoop(name, sizeof name, true) || blinkLayer(name, sizeof name)) && images_.info(name, lidsInfo);
  const Rect where = placed();
  const bool moved = where.x != shownPlaced_.x || where.w != shownPlaced_.w;
  if (moved) {
    d.add(shownPlaced_);  // where it was
    d.add(where);
  } else if (shown != shownFrame_ || ((!posed || lids) && blink_ != shownBlink_) || squashing || squashing_ ||
             hopping || hopping_) {
    d.add(where);
  }
  shownPlaced_ = where;
  shownFrame_ = shown;
  shownBlink_ = blink_;
  squashing_ = squashing;
  hopping_ = hopping;
}

bool BabyView::hitHead(int x, int y) const {
  constexpr int kSlop = 10;
  x -= static_cast<int>(dx_);
  return !head_.empty() && x >= head_.x - kSlop && x < head_.right() + kSlop && y >= head_.y - kSlop &&
         y < head_.bottom() + kSlop;
}

bool BabyView::hit(int x, int y) const {
  constexpr int kSlop = 12;
  x -= static_cast<int>(dx_);
  return x >= bounds_.x - kSlop && x < bounds_.right() + kSlop && y >= bounds_.y - kSlop &&
         y < bounds_.bottom() + kSlop;
}

}  // namespace petcore
