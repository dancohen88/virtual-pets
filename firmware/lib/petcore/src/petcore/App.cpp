#include "petcore/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "petcore/TimeUtil.h"

namespace petcore {

namespace {
constexpr int kTopStripH = 24;  // a tap up here peeks at the needs meters
constexpr int kPetCx = 160;
constexpr int kPetCy = 128;
constexpr int kBatteryCueX = 286, kBatteryCueY = 5;  // the low-battery cue, top right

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
static_assert(static_cast<int>(Action::Count) == kCareCount, "the care panel's slots are App's actions");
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
         Sound& sound, ImageCache& images, const PetTraits& traits, SaveStore* saves,
         ClockSetter* clockSetter, Power* power)
    : life_(life), clock_(clock), display_(display), input_(input), motion_(motion),
      sound_(sound), home_(display, images), sfx_(images.pack(), sound),
      eggView_(display, sfx_, images, home_), guide_(display, home_), sickGuide_(display, home_),
      babyView_(display, images, home_),
      feed_(display, images, home_, babyView_, sfx_, traits),
      strokes_(display, home_, babyView_, sfx_, traits),
      sleep_(display, home_, babyView_, sfx_, traits), bath_(display, home_, babyView_, sfx_, traits),
      fetch_(display, images, home_, babyView_, sfx_, traits),
      needs_(display, home_, babyView_, sfx_), panel_(display, home_, sfx_), moment_(display, home_, sfx_),
      grow_(display, home_, babyView_, sfx_, traits.growing), poof_(display, sfx_), more_(display, home_, sfx_), tin_(display, home_, sfx_),
      clockSetter_(clockSetter), powerCtl_(power), saves_(saves),
      savedStage_(life.stage()) {
  images.setSickLook(traits.sick);  // this pet's unwell colour on every pose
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

// Alerts (AlertPolicy.h): with the screen dark, a pet that needs something calls (a bark and a
// buzz) while the owner is around, as often as the parent's alert level allows.
void App::callIfDue(bool screenDark) {
  if (!screenDark || life_.stage() != LifeStage::Baby) return;
  const int64_t now = life_.localTimeMs();
  if (!alertDue(life_.pet().state(), life_.schedule(), life_.settings().alerts, now)) return;
  sfx_.play("alert", kChVoice, 1.0f, true, 880, 180);  // until a bark is packed: a beep
  if (powerCtl_) powerCtl_->buzz(tuning::kAlertBuzzMs);
  life_.pet().alerted(now);
  unsaved_ = true;  // saved before it sleeps, so a timer wake doesn't call again straight away
}

// Battery life (PowerPolicy.h): deep sleep once it has been dark a while, a clean switch-off when
// nearly flat. Either way the pet is saved first; it carries on from the save when woken.
void App::managePower() {
  if (!powerCtl_) return;
  if (frame_ % tuning::kBatteryPollFrames == 0) {
    battery_.batteryPercent = powerCtl_->batteryPercent();
    battery_.externalPower = powerCtl_->externalPower();
  }
  battery_.darkFrames = power_.darkFrames();
  battery_.busy = life_.stage() == LifeStage::Hatching || menu_.isOpen() || credits_.isOpen();
  const PowerAction action = decidePower(battery_);
  if (action == PowerAction::Stay) return;
  saveNow();
  if (action == PowerAction::DeepSleep) {
    // Wake on a timer too if the pet may want to call before anyone taps (AlertPolicy.h).
    int64_t wakeAfterMs = 0;
    if (life_.stage() == LifeStage::Baby) {
      const int64_t now = life_.localTimeMs();
      const int64_t at = nextAlertCheckMs(life_.pet().state(), life_.schedule(), life_.settings().alerts, now);
      // Game time to real time, which the device's timer counts: they differ in a SPEED build. At
      // least 1, as 0 means no timer.
      const double speed = clock_.speed() > 0.0 ? clock_.speed() : 1.0;
      if (at > now) wakeAfterMs = std::max<int64_t>(1, static_cast<int64_t>(static_cast<double>(at - now) / speed));
    }
    powerCtl_->deepSleep(wakeAfterMs);
  } else {
    powerCtl_->powerOff();
  }
}

void App::applyScreenLevel() {
  const ScreenLevel level = power_.level();
  display_.setBrightness(level == ScreenLevel::On    ? tuning::kBrightnessStep[life_.settings().brightness]
                         : level == ScreenLevel::Dim ? tuning::kBrightnessDim
                                                     : 0);
  life_.setScreenOn(level != ScreenLevel::Off);  // attention minutes need a lit screen
}

void App::tick() {
  home_.trimImages();  // first, while no picture from the last frame is held
  InputFrame in = input_.poll();
  const MotionFrame motion = motion_.read();
  life_.setFaceDown(motion.faceDown);
  // Face-down, the touch screen lies on the table, which it can read as a finger: not a touch.
  if (motion.faceDown) in = InputFrame{};
  if (frame_ == 0) {
    // Woken by its own timer to see whether the pet wants to call, or by the table it lies
    // face-down on: stay dark, sleep again soon.
    if (powerCtl_ && (powerCtl_->wokeByTimer() || motion.faceDown)) {
      power_.startDark(tuning::kTimerWakeAwakeFrames);
      leanAtDark_ = leanDegrees(motion);  // however it's lying, that isn't a pick-up
    }
    applyOptions();
  }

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
  sinceTouched_ = activity ? 0.0f : std::fmin(sinceTouched_ + kFrameDt, 1e6f);
  lastLean_ = lean;
  const ScreenLevel before = power_.level();
  // The parent menu keeps the screen lit however long it sits (its own 30 s timeout closes it).
  const bool wakeOnly = power_.update(activity || menu_.isOpen());
  if (power_.level() != before) {
    applyScreenLevel();
    if (power_.level() == ScreenLevel::Off) leanAtDark_ = lean;
    if (before == ScreenLevel::Off) greet_ = true;  // woken: the welcome card, if it's still due
  }
  const bool screenDark = power_.level() == ScreenLevel::Off;

  // While dark the egg ignores the world (a jostled bag shouldn't topple it), and the
  // input that wakes the screen is swallowed.
  if (!screenDark && !wakeOnly) {
    // The hidden knock opens the credits from anywhere; it's checked every frame so its 3 s
    // window runs on real time. Open, the credits take all input (a tap or B closes them).
    if (menu_.isOpen()) {
      menu_.update(in, clock_.nowMs());
      applyMenuCommits();
    } else if (credits_.isOpen()) {
      credits_.input(in);
    } else if (more_.isOpen()) {
      handleMore(in);
    } else if (tin_.isOpen()) {
      handleTin(in);
    } else if (knocked(in)) {
      // a knock completed: its screen is open, and the tap that finished it is spent
    } else if (life_.stage() == LifeStage::Egg) {
      handleEggInput(in, motion);
    } else if (life_.stage() == LifeStage::Baby && eggView_.hatchDone()) {
      handleBabyInput(in, motion);
    }
  }

  life_.advanceTo(clock_.nowMs());
  if (activity || motion.faceDown != lastFaceDown_ || feed_.active()) unsaved_ = true;
  lastFaceDown_ = motion.faceDown;  // face-down naps change the pet even with the screen dark
  saveIfDue(power_.level() == ScreenLevel::Off && before != ScreenLevel::Off);
  callIfDue(screenDark);
  managePower();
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

  if (menu_.isOpen()) {  // the parent menu covers everything too; time keeps passing behind it
    renderMenu();
    ++frame_;
    return;
  }

  if (credits_.isOpen()) {  // the credits cover everything; the scenes wait behind them
    renderCredits();
    ++frame_;
    return;
  }

  if (more_.isOpen()) {  // so do the shop, the book and options; time keeps passing behind them
    if (!more_.update(kFrameDt)) {
      renderMore();
      ++frame_;
      return;
    }
  }
  if (tin_.isOpen()) {  // the treat tin over the room, held still behind it
    if (!tin_.update(kFrameDt)) {
      renderTin();
      ++frame_;
      return;
    }
  }

  if (life_.stage() == LifeStage::Egg) {
    const EggState& es = life_.egg().state();
    if (greet_) guide_.woke(es, life_.egg().phase());
    greet_ = false;
    life_.eggScreenTime(frame_ % 3 == 2 ? 34 : 33);  // real time on screen: 100 ms every 3 frames
    eggView_.update(es, kFrameDt);
    const bool handled = frame_ - lastEggTouchFrame_ < static_cast<unsigned>(tuning::kHatchQuietS * 30.0f);
    guide_.update(kFrameDt, es, life_.egg().phase(), handled,
                  {eggView_.eggX(), eggView_.eggCentreY(), eggView_.eggTopY()});
    popIfNew(guide_.saying());
    renderEgg();
  } else if (!eggView_.hatchDone() || life_.stage() != LifeStage::Baby) {
    // The hatch just happened: play the moment (holding its last frame if the game clock is
    // paused before the baby exists, as pet() is only valid once it does).
    greet_ = false;
    eggView_.updateHatch(kFrameDt);
    poofDue_ = true;  // seen live: it ends in the poof
    renderHatch();
  } else {
    if (greet_) sickGuide_.woke();
    greet_ = false;
    syncGrowth();
    if (poofDue_) {  // the hatch just ended: the shell bursts, and the puppy drops out of the puff
      poofDue_ = false;
      poof_.start(home_.homeX(), static_cast<float>(home_.floorY()), eggView_.shellColour());
      babyView_.dropIn();
      barkOnLanding_ = true;
    }
    poof_.update(kFrameDt);
    if (barkOnLanding_ && !babyView_.dropping()) {
      barkOnLanding_ = false;
      sfx_.play("alert", kChVoice, 1.0f, true, 880, 120);  // its happy bark: hello!
    }
    const Mode mode = life_.pet().mode();
    const bool asleep = mode == Mode::Asleep || mode == Mode::Napping;
    if (asleep && strokes_.active()) strokes_.reset();  // dropped off mid-cuddle: back in its bed
    feed_.update(kFrameDt, life_.pet());
    strokes_.update(kFrameDt);
    sleep_.update(kFrameDt, mode == Mode::Asleep);  // Zs and snores (not for a face-down nap: screen's dark)
    bath_.update(kFrameDt, life_.pet());
    // The ball lies about only while the pet's up and about (not at a meal, in the tub or in bed).
    fetch_.setShown(!asleep && !feed_.active() && !bath_.inTub() && !sleep_.settling() && !tin_.isOpen());
    fetch_.update(kFrameDt, life_.pet());
    const bool free = (mode == Mode::Around || mode == Mode::Away) && !feed_.active() && !bath_.inTub() &&
                      !bath_.wet() && !sleep_.settling() && !strokes_.active() && !fetch_.busy() && !poof_.active();
    // A sticker waiting (earned just now, or while nobody watched): its moment, once the pet is free.
    const int shown = moment_.update(kFrameDt);
    if (shown >= 0) {
      life_.pet().stickerShown(static_cast<Sticker>(shown));
      unsaved_ = true;
    }
    if (!moment_.active() && free && !panel_.isOpen() && !grow_.busy() && life_.pet().nextStickerMoment() >= 0) {
      moment_.start(life_.pet().nextStickerMoment());
    }
    // Growing up (GrowUp.h): a sign now and then the day before; once it's ready, the "!" and the
    // moment, which makes it a teen at the flash.
    const PetState& growing = life_.pet().state();
    if (grow_.update(kFrameDt, growing.growthSigns, growing.readyToGrow, free && !panel_.isOpen() && !moment_.active(),
                     sinceTouched_ < tuning::kGrowWatchedS)) {
      life_.pet().grow();
      syncGrowth();
      unsaved_ = true;
    }
    // A sick pet says what would make it better, and the need bubbles keep quiet meanwhile.
    const bool canHint = free && !moment_.active() && !grow_.busy() && !grow_.prompting();
    sickGuide_.update(kFrameDt, life_.pet().state(), canHint && !panel_.isOpen(), babyView_.headBox());
    popIfNew(sickGuide_.saying());
    if (sickGuide_.takeCheer()) {  // well again: a hop, its happy bark, the chime and hearts
      babyView_.excite();
      sfx_.play("alert", kChVoice, 1.0f, true, 880, 120);
      sfx_.play("sparkle", kChChime);
      const Rect head = babyView_.headBox();
      strokes_.cheer(head.x + head.w * 0.5f, static_cast<float>(head.y));
    }
    needs_.update(kFrameDt, life_.pet(), canHint && !sickGuide_.active());
    panel_.setSick(life_.pet().state().sick, life_.pet().state().medicated);
    panel_.update(kFrameDt, life_.pet().state().needs);
    if (refusalS_ > 0.0f) refusalS_ -= kFrameDt;
    // How it is in itself (BabyView's mood): wet beats sick beats sulking beats plump.
    const PetState& ps = life_.pet().state();
    babyView_.setMood(bath_.wet() ? BabyMood::Wet
                      : ps.sick   ? BabyMood::Sick
                      : ps.sulking ? BabyMood::Sulk
                      : ps.plumpness >= tuning::kSpoiledPlumpness ? BabyMood::Plump
                                                                  : BabyMood::Normal);
    babyView_.setSick(ps.sick);
    babyView_.update(kFrameDt, asleep);
    renderBaby();
  }
  ++frame_;
}

// The credits redraw whole when they open and on each page turn, and nothing in between. Marking
// the scene as "credits" makes whichever scene comes back after them redraw whole too: on the
// device only dirty regions are sent, so without that the old frame's leftovers would show.
void App::renderCredits() {
  dirty_.clear();
  if (sceneChanged(4) || credits_.takeRedraw()) dirty_.addFull();
  drawDirty(display_, dirty_, rgb565(24, 22, 34), [&] { credits_.render(display_); });
}

// The More slot's screens (MoreScreens.h). What they change is saved at once: coins spent, a skin
// worn, an option.
void App::handleMore(const InputFrame& in) {
  switch (more_.input(in, life_.pet(), life_.settings())) {
    case MoreScreens::Result::SettingsChanged:
      applyOptions();
      saveAtOnce();
      break;
    case MoreScreens::Result::PetChanged: saveAtOnce(); break;
    case MoreScreens::Result::OpenCredits: credits_.open(); break;
    case MoreScreens::Result::Closed:
    case MoreScreens::Result::None: break;
  }
}

void App::applyOptions() {
  sound_.setVolume(tuning::kVolumeLevel[static_cast<int>(life_.settings().volume)]);
  applyScreenLevel();
}

// Whole frames, but only when something on them moved (like the credits); the room redraws
// whole when it comes back.
void App::renderMore() {
  dirty_.clear();
  if (sceneChanged(6) || more_.takeRedraw()) dirty_.addFull();
  drawDirty(display_, dirty_, rgb565(29, 27, 43), [&] { more_.render(life_.pet(), life_.settings()); });
}

// The treat tin (TreatTin.h): a pick throws that treat; Back, a tap off it or leaving it puts it away.
void App::handleTin(const InputFrame& in) {
  if (tin_.input(in) == TreatTin::Result::Picked) feed_.startTreat(tin_.picked());
}

// Whole frames when the tin changes, the room drawn as it is beneath and dimmed by the tin.
void App::renderTin() {
  dirty_.clear();
  if (sceneChanged(7) || tin_.takeRedraw()) dirty_.addFull();
  drawDirty(display_, dirty_, kBg, [&] {
    if (babyView_.available()) babyView_.render([] {});
    tin_.render();
  });
}

// Both knocks see every frame, so each one's 3 s window runs on real time. True if one completed
// (and opened its screen). The taps, A, A, A or C, C, C, A, opened the care panel on the way.
bool App::knocked(const InputFrame& in) {
  const int pressed = buttonIndex(in);
  const bool credits = creditsKnock_.update(pressed);
  const bool menu = menuKnock_.update(pressed);
  if (menu) {
    panel_.close();
    menu_.open(life_.settings(), life_.schedule(), clock_.nowMs());
  } else if (credits) {
    panel_.close();
    credits_.open();
  }
  return menu || credits;
}

// The parent menu redraws whole when it opens, on each change and when it closes (the scene that
// comes back redraws whole through the same scene-changed trick as the credits).
void App::renderMenu() {
  dirty_.clear();
  if (sceneChanged(5) || menu_.takeRedraw()) dirty_.addFull();
  drawDirty(display_, dirty_, rgb565(24, 22, 34), [&] { menu_.render(display_); });
}

void App::saveAtOnce() {  // a parent's change is worth keeping now, not within the play-save gap
  unsaved_ = true;
  if (saves_ && saves_->save(life_)) unsaved_ = false;
  lastSaveFrame_ = frame_;
  savedStage_ = life_.stage();
}

void App::applyMenuCommits() {
  ParentMenu::Commit c;
  while (menu_.takeCommit(c)) {
    switch (c.kind) {
      case ParentMenu::Commit::Kind::TimeSet:
        // A correction isn't time passing: bring the life up to the old reading, then move the
        // whole life with the clock (Life::setClock). The real clock goes first, so the game
        // clock re-anchors to its new reading.
        life_.advanceTo(clock_.nowMs());
        if (clockSetter_) clockSetter_->setLocalMs(c.timeMs);
        clock_.setNowMs(c.timeMs);
        life_.setClock(c.timeMs);
        break;
      case ParentMenu::Commit::Kind::ScheduleSet:
        life_.advanceTo(clock_.nowMs());  // what has happened so far happened under the old routine
        life_.setSchedule(c.schedule);
        break;
      case ParentMenu::Commit::Kind::SettingsSet: life_.settings() = c.settings; break;
      case ParentMenu::Commit::Kind::NewEgg: startOver(); break;
      case ParentMenu::Commit::Kind::None: break;
    }
    saveAtOnce();
  }
}

// Starting over replaces the Life with a fresh egg built from the old one's schedule and
// settings (the PIN and alert level survive), then resets what the views remember.
void App::startOver() {
  const Schedule schedule = life_.schedule();
  const Settings settings = life_.settings();
  life_ = Life(schedule, clock_.nowMs());
  life_.settings() = settings;
  panel_.close();
  strokes_.reset();
  sleep_.cancel();
  bath_.cancel();
  feed_.cancel();
  fetch_.restart();
  eggView_.restartHatch();  // the new egg's hatch hasn't been seen yet
  guide_.reset();
  greet_ = true;  // a new egg: welcome it
  lastScene_ = -1;
}

// ---------------------------------------------------------------- egg
void App::handleEggInput(const InputFrame& in, const MotionFrame& motion) {
  // Low-pass filter the tilt (exponential smoothing): hand tremor and IMU noise don't rock
  // the egg; a deliberate tilt still arrives within a few frames.
  smoothLean_ += (leanDegrees(motion) - smoothLean_) * tuning::kTiltSmoothing;
  life_.tiltEgg(smoothLean_);
  if (motion.shake) life_.shakeEgg();
  // The welcome card covers the egg: a tap anywhere puts it away (and is spent on that).
  if (guide_.cardOpen()) {
    if (in.tapped) guide_.dismiss();
    lastTouchX_ = lastTouchY_ = -1;
    return;
  }
  if ((in.touching && eggView_.hit(in.touchX, in.touchY)) || (in.tapped && eggView_.hit(in.tapX, in.tapY))) {
    lastEggTouchFrame_ = frame_;
  }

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

// The clock in a small pill, top left (the time only: the day is in the parent menu). A
// developer's sped-up or paused clock says so beside it, small.
void App::renderHeader() {
  const int clockW = drawClockPill(display_, timeutil::minuteOfDay(life_.localTimeMs()));
  const double speed = clock_.speed();
  if (speed == 1.0) return;
  char dev[16];
  if (speed == 0.0) {
    std::snprintf(dev, sizeof dev, "PAUSED");
  } else {
    std::snprintf(dev, sizeof dev, "x%.0f", speed);
  }
  display_.drawText(2 + clockW + 4, 10, dev, kInk);
}

void App::syncGrowth() {
  const Growth growth = life_.pet().state().growth;
  if (static_cast<int>(growth) == shownGrowth_) return;
  shownGrowth_ = static_cast<int>(growth);
  babyView_.setGrowth(growth);
  feed_.refit();
  if (!fetch_.busy()) fetch_.restart();  // re-measured from the new art (the ball goes back to its corner)
  sfx_.setVoicePitch(growth == Growth::Teen ? tuning::kTeenVoicePitch : tuning::kBabyVoicePitch);
  lastScene_ = -1;  // the old art's box: redraw everything
}

bool App::sceneChanged(int scene) {
  const bool changed = scene != lastScene_;
  lastScene_ = scene;
  return changed;
}

void App::renderStatus() {
  renderHeader();
#ifdef DEV_HUD
  const Egg& egg = life_.egg();
  const EggState& s = egg.state();
  // Status line: what the egg is waiting for (developers only: the players get EggGuide's hints).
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
#endif
}

void App::renderEgg() {
  const EggState& s = life_.egg().state();
  dirty_.clear();
  if (sceneChanged(0) | guide_.takeRedraw()) dirty_.addFull();  // both: takeRedraw clears its flag
  home_.addDirty(dirty_);
  eggView_.addDirty(&s, dirty_);
  guide_.addDirty(dirty_);
  if (frame_ % 30 == 0) dirty_.add({0, 0, display_.width(), 28});  // the clock (and the dev status line)
  drawDirty(display_, dirty_, kBg, [&] {
    eggView_.render(s);
    if (!guide_.cardOpen()) renderStatus();
    guide_.render();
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
  if (moment_.active() || grow_.active()) {  // a moment takes the hands; a press hurries a sticker's along
    if (in.a || in.b || in.c || in.tapped) moment_.hurry();
    const InputFrame hands;  // whole-device motion still reaches the scenes, as with the panel
    sleep_.input(hands, motion, life_.pet(), false);
    bath_.input(hands, motion, life_.pet(), false);
    return;
  }
  if (feed_.active()) {  // a meal or a treat is up: its own controls
    feed_.input(in, kFrameDt, life_.pet());
    return;
  }
  if (fetch_.busy()) {  // the ball's in play: the pet may be across the room, or out of it
    fetch_.input(in, kFrameDt, life_.pet());
    return;
  }
  // Ready to grow up, with the "!" over its head: a tap on the pet starts the moment.
  if (grow_.tapStarts() && !panel_.isOpen() && in.tapped && hitPet(in.tapX, in.tapY)) {
    grow_.begin();
    return;
  }
  const Mode mode = life_.pet().mode();
  // A shake that means something to the pet (wet: shake dry; asleep or dozing: woken, grumpily)
  // is never the panel's to swallow. Thumbs gripping the Core2 to shake it brush the A/B touch
  // buttons, which open the panel, and an open panel takes all input.
  if (motion.shake && (bath_.wet() || mode == Mode::Asleep)) {
    panel_.close();
    const bool onPet = hitPet(in.tapX, in.tapY);
    sleep_.input(in, motion, life_.pet(), onPet);
    bath_.input(in, motion, life_.pet(), onPet);
    return;
  }
  const bool opening = in.a || in.b || (in.tapped && in.tapY < kTopStripH);
  if (panel_.isOpen() || opening) {
    // Only touch belongs to the panel. Whole-device motion (rocking in bed) and the scenes' own
    // clocks (a wet pet shaking itself dry, rinsing, the bed's idle timeout) run inside the
    // scenes' input(), so keep calling it, with the hands taken off.
    const InputFrame hands;
    sleep_.input(hands, motion, life_.pet(), false);
    bath_.input(hands, motion, life_.pet(), false);
  }
  // The care panel (docs/design.md, "Needs you can see"): A, B or a tap on the clock opens it;
  // open, A/C move, B or a tap on a slot chooses, a tap anywhere else closes it.
  if (panel_.isOpen()) {
    if (in.a) panel_.move(-1);
    if (in.c) panel_.move(1);
    if (in.b) choose(panel_.selected());
    if (in.tapped) {
      const int hit = panel_.hit(in.tapX, in.tapY);
      if (hit >= 0) {
        choose(hit);
      } else {
        panel_.close();
      }
    }
    return;
  }
  if (opening) {
    fetch_.reset();  // the pet back on its spot for whatever's chosen
    panel_.open(life_.pet().state().needs);
    return;
  }
  // In bed being rocked, or asleep: the sleep scene's (docs/design.md, "Sleep").
  if (sleep_.input(in, motion, life_.pet(), hitPet(in.tapX, in.tapY))) return;
  // In the bath, or wet and shaken: the bath scene's (docs/design.md, "Bath").
  if (bath_.input(in, motion, life_.pet(), hitPet(in.touchX, in.touchY))) return;
  // A finger on the ball picks it up (FetchScene); anywhere else on the pet strokes it. The ball
  // hears every frame, even while a stroke's pose lingers, so a new touch on it always takes it
  // (only a new touch does: a stroke sliding onto the ball leaves it be).
  if (mode != Mode::Asleep && mode != Mode::Napping && fetch_.input(in, kFrameDt, life_.pet())) {
    if (strokes_.active()) strokes_.reset();  // a stroke's pose ends at once: it stands for the throw
    return;
  }
  // A finger on the pet strokes it (a quick tap is a boop); see StrokeScene. Not while it sleeps.
  if (mode != Mode::Asleep && mode != Mode::Napping) {
    strokes_.input(in, kFrameDt, life_.pet(), hitPet(in.touchX, in.touchY), hitHead(in.touchX, in.touchY));
  }
}

void App::choose(int slot) {
  panel_.choose(slot);
  if (slot == kTreatSlot && panel_.medicineShown()) {  // sick: the Treat slot is Medicine
    giveMedicine();
    return;
  }
  if (static_cast<Action>(slot) == Action::Stroke) babyView_.squash(-0.08f);  // perks up: stroke me!
  perform(static_cast<Action>(slot));
}

// Medicine (docs/design.md, "Sick and medicine"): a spoonful for a sick pet, once per illness. It
// doesn't cure on the spot; the next sleep until rested does. A gulp and a sparkle, and the
// spoonful's frames when the pack has them.
void App::giveMedicine() {
  Simulation& sim = life_.pet();
  const bool asleep = sim.mode() == Mode::Asleep || sim.mode() == Mode::Napping;
  sleep_.cancel();
  bath_.cancel();
  strokes_.reset();
  if (asleep) return refuse("Shh... it's asleep");
  if (!sim.giveMedicine()) return refuse("Had its medicine");
  sfx_.play("snap", kChEffect, 0.8f, true, 700, 60);
  sfx_.play("sparkle", kChChime);
  babyView_.squash(-0.08f);
  babyView_.takeMedicine();  // the spoonful and its "yuck", when the pack has the frames
  unsaved_ = true;
}

// A speech bubble with a new line pops in with the needs bubble's sound; the same line coming
// back every 20 s stays quiet, so a waiting hint doesn't nag.
void App::popIfNew(const char* line) {
  if (!line || line == lastLine_) return;
  sfx_.play("bubble", kChChime, 0.7f);
  lastLine_ = line;
}

// "Not now": a soft "bu-bup" (the shop's nope) and the reason in the hint pill for a moment,
// rather than a bare beep that explains nothing (#44).
void App::refuse(const char* why) {
  sfx_.play("cant_afford", kChEffect, 1.0f, true, 330, 120);
  refusal_ = why;
  refusalS_ = tuning::kRefusalS;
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
        refuse("Shh... it's asleep");
        break;
      }
      feed_.startMeal();
      break;
    case Action::Treat:
      strokes_.reset();
      if (asleep || feed_.active()) {
        refuse(asleep ? "Shh... it's asleep" : "Still eating!");
        break;
      }
      if (TreatTin::worthOpening(sim.state().inventory.treats)) {  // bought treats: choose from the tin
        tin_.open(sim.state().treats, sim.state().inventory.treats);
        break;
      }
      if (sim.state().treats <= 0) {
        refuse("No treats till morning");
        break;
      }
      feed_.startTreat();
      break;
    case Action::Stroke:  // from the panel: a boop on the nose (stroking itself is by touch)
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
        refuse(asleep ? "Shh... it's asleep" : "Already in the bath");
        break;
      }
      bath_.start();
      break;
    case Action::More:  // the shop, the sticker book and options (MoreScreens)
      strokes_.reset();
      more_.open();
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
  fetch_.addDirty(dirty_);
  needs_.addDirty(dirty_);
  sickGuide_.addDirty(dirty_);
  panel_.addDirty(dirty_);
  moment_.addDirty(dirty_);
  grow_.addDirty(dirty_);
  poof_.addDirty(dirty_);
  if (batteryLow(battery_) != shownLow_) {  // the cue comes or goes
    shownLow_ = !shownLow_;
    dirty_.add({kBatteryCueX - 2, kBatteryCueY - 2, 32, 18});
  }
  const Hint hint = this->hint();
#ifdef DEV_HUD
  constexpr int kHudH = 50;  // clock, status line, needs bars
#else
  constexpr int kHudH = 32;  // the clock pill and the hint pill
#endif
  if (frame_ % 30 == 0 || hint.text != shownHint_.text) dirty_.add({0, 0, w, kHudH});
  if (hint.key != shownHint_.key || hint.keyWord != shownHint_.keyWord) {  // the bottom bar comes, goes or changes
    dirty_.add(hintBarRect(shownHint_, w));
    dirty_.add(hintBarRect(hint, w));
  }
  shownHint_ = hint;
  drawDirty(display_, dirty_, kBg, [&] {
    babyView_.render([&] {
      feed_.renderBehind();
      bath_.renderBehind();
      fetch_.renderBehind();
    });
    feed_.render();
    fetch_.render();
    strokes_.render();
    sleep_.render();
    bath_.render();
    poof_.render();  // over the puppy as it drops out
    renderBabyHud();
    if (shownLow_) renderBatteryCue();
    needs_.render();
    sickGuide_.render();
    panel_.render(life_.pet().state().needs, life_.pet().state().treats);  // over the HUD
    grow_.render();    // the "!", the bowl thought, or the moment over everything
    moment_.render();  // over everything
  });
}


// Low battery (PowerPolicy.h, at kBatteryLowPercent on battery): a small battery with one red bar
// in the corner, from the art when the pack has it. It goes when the charger goes in.
void App::renderBatteryCue() {
  if (const Image* img = home_.plain("ui/battery_low")) {
    display_.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(kBatteryCueX), static_cast<float>(kBatteryCueY),
                       0.0f, 0.0f);
    return;
  }
  display_.fillRect(kBatteryCueX, kBatteryCueY, 18, 11, kInk);
  display_.fillRect(kBatteryCueX + 18, kBatteryCueY + 3, 3, 5, kInk);
  display_.fillRect(kBatteryCueX + 2, kBatteryCueY + 2, 14, 7, kWhite);
  display_.fillRect(kBatteryCueX + 3, kBatteryCueY + 3, 4, 5, rgb565(220, 60, 50));
}

// The clock, the hint, and the B strip of action icons; the needs meters are NeedsView. Build with
// HUD=1 for the developer's status line and needs bars as well.
void App::renderBabyHud() {
  if (!hint().text) renderHeader();  // the hint pill takes the top while it's up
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
  drawHint(display_, hint());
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
  if (panel_.isOpen()) {
    const int count = static_cast<int>(Action::Count);
    const int w = display_.width() / count;
    for (int i = 0; i < count; ++i) {
      display_.fillRect(i * w + 2, kPanelY, w - 4, kPanelH, i == panel_.selected() ? kHighlight : kWhite);
      display_.drawRect(i * w + 2, kPanelY, w - 4, kPanelH, kInk);
      display_.drawText(i * w + 12, kPanelY + 14, careLabel(i), kInk);
    }
  }
  shownLow_ = batteryLow(battery_);
  if (shownLow_) renderBatteryCue();
  grow_.render();
  moment_.render();

  display_.endFrame();
}

}  // namespace petcore
