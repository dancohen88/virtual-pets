#include "petcore/App.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "petcore/TimeUtil.h"

namespace petcore {

namespace {
constexpr int kStripY = 196;
constexpr int kStripH = 40;
constexpr int kTopStripH = 24;  // a tap up here peeks at the needs meters
constexpr int kPetCx = 160;
constexpr int kPetCy = 128;

const char* const kActionLabels[] = {"Feed", "Treat", "Pet", "Sleep", "Bath"};
const char* const kNeedLabels[] = {"Food", "Love", "Energy", "Clean"};
const char* const kDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

const uint16_t kBg = rgb565(250, 230, 214);
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kBarBack = rgb565(225, 200, 180);
const uint16_t kBarGood = rgb565(110, 170, 90);
const uint16_t kBarLow = rgb565(220, 90, 70);
const uint16_t kFur = rgb565(214, 140, 84);
const uint16_t kFurSick = rgb565(170, 150, 130);
const uint16_t kHighlight = rgb565(255, 205, 120);
const uint16_t kWhite = rgb565(255, 255, 255);
constexpr float kFrameDt = 1.0f / 30.0f;  // presentation runs on real frames, ~30 fps

const char* modeLabel(Mode m) {
  switch (m) {
    case Mode::Around: return "around";
    case Mode::Away: return "owner at school";
    case Mode::Napping: return "napping (face-down)";
    case Mode::Asleep: return "asleep";
  }
  return "";
}
}  // namespace

const char* App::statusLabel(const Simulation& sim) const {
  if (sleep_.settling()) return "in bed - rock it gently";
  if (sim.state().dozing) return "dozing - tap to wake";
  return modeLabel(sim.mode());
}

App::App(Life& life, AcceleratedClock& clock, Display& display, Input& input, Motion& motion,
         Sound& sound, ImageCache& images, const PetTraits& traits, SaveStore* saves)
    : life_(life), clock_(clock), display_(display), input_(input), motion_(motion),
      sound_(sound), home_(display, images), sfx_(images.pack(), sound),
      eggView_(display, sfx_, images, home_), babyView_(display, images, home_),
      feed_(display, images, home_, babyView_, sfx_, traits),
      strokes_(display, home_, babyView_, sfx_, traits),
      sleep_(display, home_, babyView_, sfx_, traits), bath_(display, home_, babyView_, sfx_, traits),
      needs_(display, home_, babyView_),
      saves_(saves),
      savedStage_(life.stage()) {
  if (life.stage() == LifeStage::Baby) eggView_.skipHatch();  // loaded from a save
}

// Saving policy (docs/design.md, "Saving"): catch-up replays time exactly, so only what the
// player did needs keeping. Play marks the pet unsaved; it's written within kSaveMinGapFrames,
// and at once when the screen goes dark (the likeliest moment before a power-off) or the pet
// reaches a new stage (the hatch can happen with nobody watching).
void App::saveNow() {
  if (saves_ && unsaved_ && saves_->save(life_)) unsaved_ = false;
}

void App::saveIfDue(bool screenWentOff) {
  if (!saves_) return;
  const bool newStage = life_.stage() != savedStage_;
  const bool due = frame_ - lastSaveFrame_ >= static_cast<unsigned>(tuning::kSaveMinGapFrames);
  if (!newStage && !(unsaved_ && (screenWentOff || due))) return;
  if (saves_->save(life_)) unsaved_ = false;  // a failed write stays unsaved: tried again later
  lastSaveFrame_ = frame_;
  savedStage_ = life_.stage();
}

void App::applyScreenLevel() {
  const ScreenLevel level = power_.level();
  display_.setBrightness(level == ScreenLevel::On    ? tuning::kBrightnessOn
                         : level == ScreenLevel::Dim ? tuning::kBrightnessDim
                                                     : 0);
  life_.setScreenOn(level != ScreenLevel::Off);  // attention minutes need a lit screen
}

void App::tick() {
  if (frame_ == 0) applyScreenLevel();
  const InputFrame in = input_.poll();
  const MotionFrame motion = motion_.read();
  life_.setFaceDown(motion.faceDown);

  // Screen power: any touch, button, shake or pick-up counts as activity.
  const float lean = leanDegrees(motion);
  // Tilt counts differently by screen state: while lit, any brisk handling keeps it awake;
  // while dark, only a lasting change of orientation (being picked up) wakes it, so a bump
  // on the desk doesn't. Tuned on hardware: a 3°/frame rule woke too easily.
  const bool tiltWake = power_.level() == ScreenLevel::Off
                            ? std::fabs(lean - leanAtDark_) > tuning::kWakeTiltFromRestDeg
                            : std::fabs(lean - lastLean_) > tuning::kWakeTiltDegPerFrame;
  // Rocking it to sleep is too gentle to read as a pick-up, so being settled keeps the screen on.
  const bool activity = in.a || in.b || in.c || in.tapped || in.touching || motion.shake || tiltWake ||
                        sleep_.settling();
  lastLean_ = lean;
  const ScreenLevel before = power_.level();
  const bool wakeOnly = power_.update(activity);
  if (power_.level() != before) {
    applyScreenLevel();
    if (power_.level() == ScreenLevel::Off) leanAtDark_ = lean;
  }
  const bool screenDark = power_.level() == ScreenLevel::Off;

  // While dark the egg ignores the world (a jostled bag shouldn't topple it), and the
  // input that wakes the screen is swallowed.
  if (!screenDark && !wakeOnly) {
    if (life_.stage() == LifeStage::Egg) {
      handleEggInput(in, motion);
    } else if (life_.stage() == LifeStage::Baby && eggView_.hatchDone()) {
      handleBabyInput(in, motion);
    }
  }

  life_.advanceTo(clock_.nowMs());
  if (activity || motion.faceDown != lastFaceDown_ || feed_.active()) unsaved_ = true;
  lastFaceDown_ = motion.faceDown;  // face-down naps change the pet even with the screen dark
  saveIfDue(power_.level() == ScreenLevel::Off && before != ScreenLevel::Off);
  home_.update(life_.localTimeMs(), kFrameDt);  // day/night and the window's weather

  if (screenDark) {  // draw one black frame, then nothing until woken
    if (!blanked_) {
      display_.beginFrame(0x0000);
      display_.endFrame();
      blanked_ = true;
      lastScene_ = 3;  // waking redraws everything
    }
    ++frame_;
    return;
  }
  blanked_ = false;

  if (life_.stage() == LifeStage::Egg) {
    eggView_.update(life_.egg().state(), kFrameDt);
    renderEgg();
  } else if (!eggView_.hatchDone() || life_.stage() != LifeStage::Baby) {
    // The hatch just happened: play the moment (holding its last frame if the game clock is
    // paused before the baby exists, as pet() is only valid once it does).
    eggView_.updateHatch(kFrameDt);
    renderHatch();
  } else {
    const Mode mode = life_.pet().mode();
    const bool asleep = mode == Mode::Asleep || mode == Mode::Napping;
    if (asleep && strokes_.active()) strokes_.reset();  // dropped off mid-cuddle: back in its bed
    feed_.update(kFrameDt, life_.pet());
    strokes_.update(kFrameDt);
    sleep_.update(kFrameDt, mode == Mode::Asleep);  // Zs and snores (not for a face-down nap: screen's dark)
    bath_.update(kFrameDt, life_.pet());
    const bool free = (mode == Mode::Around || mode == Mode::Away) && !feed_.active() && !bath_.inTub() &&
                      !bath_.wet() && !sleep_.settling() && !strokes_.active();
    needs_.update(kFrameDt, life_.pet(), free);
    babyView_.update(kFrameDt, asleep);
    renderBaby();
  }
  ++frame_;
}

// ---------------------------------------------------------------- egg
void App::handleEggInput(const InputFrame& in, const MotionFrame& motion) {
  // Low-pass filter the tilt (exponential smoothing): hand tremor and IMU noise don't rock
  // the egg; a deliberate tilt still arrives within a few frames.
  smoothLean_ += (leanDegrees(motion) - smoothLean_) * tuning::kTiltSmoothing;
  life_.tiltEgg(smoothLean_);
  if (motion.shake) life_.shakeEgg();

  // Rubbing the egg (moving a finger across it) warms it: at most one stroke every 5 frames.
  if (in.touching && eggView_.hit(in.touchX, in.touchY)) {
    if (lastTouchX_ >= 0) {
      const int dx = in.touchX - lastTouchX_, dy = in.touchY - lastTouchY_;
      if (dx * dx + dy * dy >= 9 && frame_ - lastStrokeFrame_ >= 5) {
        life_.strokeEgg();
        eggView_.stroked(in.touchX, in.touchY, life_.egg().state());
        lastStrokeFrame_ = frame_;
      }
    }
    lastTouchX_ = in.touchX;
    lastTouchY_ = in.touchY;
  } else {
    lastTouchX_ = lastTouchY_ = -1;
  }

  if (in.tapped && eggView_.hit(in.tapX, in.tapY)) life_.tapEgg();
}

void App::renderHeader() {
  char line[64];
  const int64_t t = life_.localTimeMs();
  const int minute = timeutil::minuteOfDay(t);
  const double speed = clock_.speed();
  if (speed == 0.0) {
    std::snprintf(line, sizeof line, "%s %02d:%02d  PAUSED", kDays[timeutil::weekday(t)],
                  minute / 60, minute % 60);
  } else if (speed == 1.0) {  // real time: just the clock
    std::snprintf(line, sizeof line, "%s %02d:%02d", kDays[timeutil::weekday(t)], minute / 60, minute % 60);
  } else {
    std::snprintf(line, sizeof line, "%s %02d:%02d  x%.0f", kDays[timeutil::weekday(t)],
                  minute / 60, minute % 60, speed);
  }
  display_.drawText(4, 4, line, kInk);
}

bool App::sceneChanged(int scene) {
  const bool changed = scene != lastScene_;
  lastScene_ = scene;
  return changed;
}

void App::renderStatus() {
  const Egg& egg = life_.egg();
  const EggState& s = egg.state();
  renderHeader();
  // Status line: what the egg is waiting for.
  char status[80];
  switch (egg.phase()) {
    case EggPhase::Incubating: {
      const int64_t m = s.warmMs / timeutil::kMsPerMinute;
      std::snprintf(status, sizeof status, "egg  warm time %lldh%02lldm / 8h",
                    static_cast<long long>(m / 60), static_cast<long long>(m % 60));
      break;
    }
    case EggPhase::Cracked: {
      const int mod = timeutil::minuteOfDay(s.hatchDayOpensMs);
      std::snprintf(status, sizeof status, "cracked! hatch day starts %s %02d:%02d",
                    kDays[timeutil::weekday(s.hatchDayOpensMs)], mod / 60, mod % 60);
      break;
    }
    case EggPhase::HatchDay:
    case EggPhase::Hatched: {
      const int64_t sec = s.attentionMs / timeutil::kMsPerSecond;
      std::snprintf(status, sizeof status, "hatch day  attention %lldm%02llds / 15m",
                    static_cast<long long>(sec / 60), static_cast<long long>(sec % 60));
      break;
    }
  }
  display_.drawText(4, 16, status, kInk);
}

void App::renderEgg() {
  const EggState& s = life_.egg().state();
  dirty_.clear();
  if (sceneChanged(0)) dirty_.addFull();
  home_.addDirty(dirty_);
  eggView_.addDirty(&s, dirty_);
  if (frame_ % 30 == 0) dirty_.add({0, 0, display_.width(), 28});  // the dev header text
  drawDirty(display_, dirty_, kBg, [&] {
    eggView_.render(s);
    renderStatus();
  });
}

void App::renderHatch() {
  dirty_.clear();
  if (sceneChanged(1)) dirty_.addFull();
  home_.addDirty(dirty_);
  eggView_.addDirty(nullptr, dirty_);
  if (frame_ % 30 == 0) dirty_.add({0, 0, display_.width(), 28});
  drawDirty(display_, dirty_, kBg, [&] {
    eggView_.renderHatch();
    renderHeader();
  });
}

// ---------------------------------------------------------------- baby
void App::handleBabyInput(const InputFrame& in, const MotionFrame& motion) {
  if (feed_.active()) {  // a meal or a treat is up: its own controls
    feed_.input(in, kFrameDt, life_.pet());
    return;
  }
  constexpr int count = static_cast<int>(Action::Count);
  if (stripOpen_) {
    if (in.a) selected_ = (selected_ + count - 1) % count;
    if (in.c) selected_ = (selected_ + 1) % count;
    if (in.b) {
      perform(static_cast<Action>(selected_));
      stripOpen_ = false;
    }
  } else if (in.b) {
    stripOpen_ = true;
  } else if (in.a) {
    needs_.peek();  // A on its own: how is it doing?
  }

  if (in.tapped && stripOpen_) {
    const int hit = hitStrip(in.tapX, in.tapY);
    if (hit >= 0) perform(static_cast<Action>(hit));
    stripOpen_ = false;  // a tap anywhere else just closes it
    return;
  }
  // The meters are down: a tap on one goes straight to that need's care (docs/design.md,
  // "Needs you can see"); anywhere else on the card is just the card's.
  if (in.tapped && !stripOpen_ && needs_.overCard(in.tapX, in.tapY)) {
    switch (needs_.tap(in.tapX, in.tapY)) {
      case Need::Hunger: perform(Action::Feed); break;
      case Need::Energy: perform(Action::Sleep); break;
      case Need::Hygiene: perform(Action::Bath); break;
      case Need::Affection: babyView_.squash(-0.08f); break;  // perks up: stroke me! (the hint)
      default: break;
    }
    return;
  }
  if (in.tapped && !stripOpen_ && in.tapY < kTopStripH) {  // the top strip: peek at the needs
    needs_.peek();
    return;
  }
  const Mode mode = life_.pet().mode();
  // In bed being rocked, or asleep: the sleep scene's (docs/design.md, "Sleep").
  if (sleep_.input(in, motion, life_.pet(), !stripOpen_ && hitPet(in.tapX, in.tapY))) return;
  // In the bath, or wet and shaken: the bath scene's (docs/design.md, "Bath").
  if (!stripOpen_ && bath_.input(in, motion, life_.pet(), hitPet(in.touchX, in.touchY))) return;
  // A finger on the pet strokes it (a quick tap is a boop); see StrokeScene. Not while it sleeps.
  if (!stripOpen_ && mode != Mode::Asleep && mode != Mode::Napping) {
    strokes_.input(in, kFrameDt, life_.pet(), hitPet(in.touchX, in.touchY), hitHead(in.touchX, in.touchY));
  }
}

void App::perform(Action action) {
  Simulation& sim = life_.pet();
  const bool asleep = sim.mode() == Mode::Asleep || sim.mode() == Mode::Napping;
  if (action != Action::Sleep) sleep_.cancel();  // anything else gets it out of bed...
  if (action != Action::Bath) bath_.cancel();    // ...or out of the tub
  switch (action) {
    case Action::Feed:
      strokes_.reset();
      if (asleep) {
        sound_.tone(220, 120);  // not now: it's asleep
        break;
      }
      feed_.startMeal();
      break;
    case Action::Treat:
      strokes_.reset();
      if (asleep || sim.state().treats <= 0) {
        sound_.tone(220, 120);  // asleep, or the stash is empty until the morning
        break;
      }
      feed_.startTreat();
      break;
    case Action::Stroke:  // from the strip: a boop on the nose (stroking itself is by touch)
      if (!asleep) strokes_.boop(sim, babyView_.headBox().x + babyView_.headBox().w * 0.5f,
                                 static_cast<float>(babyView_.headBox().y));
      break;
    case Action::Sleep:  // into bed, to be rocked to sleep (SleepScene)
      strokes_.reset();
      sleep_.sleepAction(sim);
      break;
    case Action::Bath:  // the tub slides in (BathScene)
      strokes_.reset();
      if (asleep || bath_.inTub()) {
        sound_.tone(220, 120);  // asleep, or already in it
        break;
      }
      bath_.start();
      break;
    case Action::Count: break;
  }
}

bool App::hitPet(int x, int y) const {
  if (babyView_.available()) return babyView_.hit(x, y);
  const int dx = x - kPetCx, dy = y - kPetCy;
  return dx * dx + dy * dy < 60 * 60;
}

bool App::hitHead(int x, int y) const {
  if (babyView_.available()) return babyView_.hitHead(x, y);
  return hitPet(x, y) && y < kPetCy - 10;  // the placeholder blob: its top part, where the eyes are
}

int App::hitStrip(int x, int y) const {
  if (y < kStripY || y >= kStripY + kStripH) return -1;
  const int w = display_.width() / static_cast<int>(Action::Count);
  const int i = x / w;
  return (i >= 0 && i < static_cast<int>(Action::Count)) ? i : -1;
}

void App::renderBaby() {
  if (!babyView_.available()) {
    renderBabyPlaceholder();
    return;
  }
  const int w = display_.width();
  dirty_.clear();
  if (sceneChanged(2)) dirty_.addFull();
  home_.addDirty(dirty_);
  babyView_.addDirty(dirty_);
  feed_.addDirty(dirty_);
  strokes_.addDirty(dirty_);
  sleep_.addDirty(dirty_);
  bath_.addDirty(dirty_);
  needs_.addDirty(dirty_);
  const char* hint = this->hint();
#ifdef DEV_HUD
  constexpr int kHudH = 50;  // clock, status line, needs bars
#else
  constexpr int kHudH = 28;  // clock and the hint
#endif
  if (frame_ % 30 == 0 || hint != shownHint_) dirty_.add({0, 0, w, kHudH});
  shownHint_ = hint;
  if (stripOpen_ != shownStrip_ || selected_ != shownSelected_ || feed_.active() != shownActivity_) {
    shownActivity_ = feed_.active();
    dirty_.add({0, kStripY, w, display_.height() - kStripY});
    shownStrip_ = stripOpen_;
    shownSelected_ = selected_;
  }
  drawDirty(display_, dirty_, kBg, [&] {
    babyView_.render([&] {
      feed_.renderBehind();
      bath_.renderBehind();
    });
    feed_.render();
    strokes_.render();
    sleep_.render();
    bath_.render();
    renderBabyHud();
    needs_.render(life_.pet());  // over the HUD: the meters drop down over the clock
  });
}

void App::renderStrip() {
  // The B strip: a row of action icons; the selected one sits up on a highlighted pad, bigger,
  // with its name underneath, so it works for a player who can't read yet.
  static const Icon kActionIcons[] = {Icon::Bowl, Icon::Biscuit, Icon::Hand, Icon::Moon, Icon::Tub};
  const int count = static_cast<int>(Action::Count);
  const int w = display_.width(), sw = w / count;
  display_.fillRect(0, kStripY, w, kStripH, kInk);
  display_.fillRect(0, kStripY + 2, w, kStripH - 2, kWhite);
  for (int i = 0; i < count; ++i) {
    const bool sel = i == selected_;
    const int cx = i * sw + sw / 2;
    if (sel) {
      display_.fillEllipse(cx, kStripY + 15, sw / 2 - 3, 14, kInk);
      display_.fillEllipse(cx, kStripY + 15, sw / 2 - 4, 13, kHighlight);
    }
    drawIcon(display_, home_, kActionIcons[i], cx, kStripY + (sel ? 13 : 16), sel ? 12 : 9, false,
             sel ? kHighlight : kWhite);
    if (sel) {
      const int len = static_cast<int>(std::strlen(kActionLabels[i]));
      display_.drawText(cx - len * 3, kStripY + 29, kActionLabels[i], kInk);
    }
    if (static_cast<Action>(i) == Action::Treat) {
      char left[8];
      std::snprintf(left, sizeof left, "x%d", life_.pet().state().treats);  // today's stash
      display_.drawText(cx + 10, kStripY + 4, left, kInk);
    }
  }
}

// The clock, the hint, and the B strip of action icons; the needs meters are NeedsView. Build with
// HUD=1 for the developer's status line and needs bars as well.
void App::renderBabyHud() {
  renderHeader();
#ifdef DEV_HUD
  const Simulation& sim = life_.pet();
  const PetState& pet = sim.state();
  display_.drawText(4, 16, statusLabel(sim), kInk);
  for (int i = 0; i < kNeedCount; ++i) {
    const int x = 4 + i * 79;
    const float level = pet.needs.level[i];
    display_.drawText(x, 30, kNeedLabels[i], kInk);
    display_.fillRect(x, 40, 72, 8, kBarBack);
    display_.fillRect(x, 40, static_cast<int>(72 * level / tuning::kLevelMax), 8,
                      level < tuning::kCriticalLevel ? kBarLow : kBarGood);
  }
#endif
  if (stripOpen_) {
    renderStrip();
  } else if (!feed_.active()) {
    display_.drawText(4, 226, "B: actions   A: how am I?", kInk);
  }
  if (const char* hint = this->hint()) display_.drawText(130, 16, hint, kInk);
}

void App::renderBabyPlaceholder() {
  lastScene_ = 2;  // placeholder screen: whole frames
  const Simulation& sim = life_.pet();
  const PetState& pet = sim.state();
  display_.beginFrame(kBg);
  renderHeader();
  display_.drawText(4, 16, statusLabel(sim), kInk);

  // Needs bars (placeholder for the tap-to-show icon strip).
  for (int i = 0; i < kNeedCount; ++i) {
    const int x = 4 + i * 79;
    const float level = pet.needs.level[i];
    display_.drawText(x, 30, kNeedLabels[i], kInk);
    display_.fillRect(x, 40, 72, 8, kBarBack);
    display_.fillRect(x, 40, static_cast<int>(72 * level / tuning::kLevelMax), 8,
                      level < tuning::kCriticalLevel ? kBarLow : kBarGood);
  }

  // Placeholder pet: a blob that gets wider when plump and greyer when unwell.
  const uint16_t fur = pet.health < 50.0f ? kFurSick : kFur;
  const int rx = 50 + static_cast<int>(30 * pet.plumpness);
  display_.fillEllipse(kPetCx, kPetCy, rx, 38, fur);
  if (sim.mode() == Mode::Asleep) {
    display_.fillRect(kPetCx - 22, kPetCy - 8, 12, 3, kInk);
    display_.fillRect(kPetCx + 10, kPetCy - 8, 12, 3, kInk);
    display_.drawText(kPetCx + rx - 10, kPetCy - 50, "z z", kInk, 2);
  } else {
    display_.fillEllipse(kPetCx - 16, kPetCy - 8, 5, 6, kInk);
    display_.fillEllipse(kPetCx + 16, kPetCy - 8, 5, 6, kInk);
  }
  feed_.renderBehind();  // the bowl or the biscuit, with placeholder shapes
  bath_.renderBehind();
  feed_.render();
  strokes_.render();
  sleep_.render();
  bath_.render();

  // Action strip, opened with button B.
  if (stripOpen_) {
    const int count = static_cast<int>(Action::Count);
    const int w = display_.width() / count;
    for (int i = 0; i < count; ++i) {
      display_.fillRect(i * w + 2, kStripY, w - 4, kStripH, i == selected_ ? kHighlight : kWhite);
      display_.drawRect(i * w + 2, kStripY, w - 4, kStripH, kInk);
      display_.drawText(i * w + 12, kStripY + 14, kActionLabels[i], kInk);
    }
  } else {
    display_.drawText(4, 226, "B: actions   stroke the pet", kInk);
  }

  display_.endFrame();
}

}  // namespace petcore
