#pragma once
// A whole App on fakes, for tests that drive it frame by frame like the device does: a display
// that remembers the text it was asked to draw, scripted input and motion, a manual clock, and no
// asset pack (so the pet is the placeholder blob and sounds are beeps). Shared by the suites that
// test App-level routing (test_bath, test_care, test_credits).

#include <memory>
#include <string>
#include <vector>

#include "petcore/App.h"
#include "petcore/Life.h"
#include "petcore/TimeUtil.h"

namespace harness {

using namespace petcore;

class FakeDisplay : public Display {
 public:
  int width() const override { return 320; }
  int height() const override { return 240; }
  void beginFrame(uint16_t) override {
    text.clear();
    images.clear();
    minTextSize = 99;
    small.clear();
  }
  void fillRect(int, int, int, int, uint16_t) override {}
  void drawRect(int, int, int, int, uint16_t) override {}
  void fillEllipse(int, int, int, int, uint16_t) override {}
  void fillTriangle(int, int, int, int, int, int, uint16_t) override {}
  void drawLine(int, int, int, int, uint16_t) override {}
  void drawText(int, int, const char* t, uint16_t, int size) override {
    text.push_back(t);
    if (size < minTextSize) minTextSize = size;
    if (size < 2) small.push_back(t);
  }
  void drawImage(const uint16_t* pixels, int, int, float, float, float, float, float, float, float) override {
    images.push_back(pixels);
  }
  void shadeEllipse(int, int, int, int, float) override {}
  void shadeRect(int, int, int, int, float) override {}
  void setClip(int, int, int, int) override {}
  void clearClip() override {}
  void endFrame() override { ++frames; }
  void setBrightness(uint8_t level) override { brightness = level; }

  bool drew(const std::string& line) const {
    for (const std::string& t : text) {
      if (t == line) return true;
    }
    return false;
  }
  std::vector<std::string> text;  // what the latest whole frame drew
  std::vector<const uint16_t*> images;  // the pictures it drew since beginFrame, by their pixels
  int minTextSize = 99;
  std::vector<std::string> small;  // lines drawn in the size-1 font since beginFrame
  int frames = 0;
  int brightness = 255;  // the backlight level last set
};

class ScriptedInput : public Input {
 public:
  InputFrame next;  // returned by the next poll, then cleared
  InputFrame poll() override {
    const InputFrame f = next;
    next = InputFrame{};
    return f;
  }
};

class ScriptedMotion : public Motion {
 public:
  MotionFrame next;  // the pose (gravity) to report; the shake flag is set by shakeOnce
  bool shakeOnce = false;
  MotionFrame read() override {
    MotionFrame m = next;
    m.shake = shakeOnce;
    shakeOnce = false;
    return m;
  }
};

class QuietSound : public Sound {
 public:
  void tone(int, int) override {}
  void play(const int16_t*, size_t, int, int, bool) override {}
};

class ManualClock : public Clock {
 public:
  int64_t now = 0;
  int64_t nowMs() override { return now; }
};

// The real clock the parent menu sets: here, the manual clock.
class ManualClockSetter : public ClockSetter {
 public:
  explicit ManualClockSetter(ManualClock& c) : clock_(c) {}
  void setLocalMs(int64_t ms) override { clock_.now = ms; }

 private:
  ManualClock& clock_;
};

// A battery the test controls; counts the sleeps and switch-offs asked for (they return here).
class FakePower : public Power {
 public:
  int percent = -1;
  bool usb = false;
  int deepSleeps = 0;
  int64_t lastWakeAfterMs = -1;
  bool timerWake = false;
  int buzzes = 0;
  int powerOffs = 0;
  int batteryPercent() override { return percent; }
  bool externalPower() override { return usb; }
  void deepSleep(int64_t wakeAfterMs) override {
    ++deepSleeps;
    lastWakeAfterMs = wakeAfterMs;
  }
  bool wokeByTimer() override { return timerWake; }
  void buzz(int) override { ++buzzes; }
  void powerOff() override { ++powerOffs; }
};

// A baby on a Saturday at noon (a holiday schedule: no school). With `tired`, it has had six
// hours of play first, so it can settle in bed.
struct Rig {
  static constexpr float kDt = 1.0f / 30.0f;

  // `egg`: a new egg instead (as a fresh device first switched on). `pack`: art to draw the real
  // room with (without one the App draws its placeholder screen).
  explicit Rig(bool tired = false, bool timerWake = false, bool egg = false, const SpritePack* pack = nullptr)
      : start(timeutil::localMsFromCivil(2026, 12, 5) + 12 * timeutil::kMsPerHour),
        life(holidays(), start),
        images(pack) {
    base.now = start;
    clock = std::make_unique<AcceleratedClock>(base);
    if (egg) {
      power.timerWake = timerWake;
      app = std::make_unique<App>(life, *clock, display, input, motion, sound, images, petTraits("husky"), nullptr, &setter, &power);
      tick(2);
      return;
    }
    life.devHatchNow();
    life.advanceBy(tuning::kHatchingMs + 1000);
    if (tired) life.advanceBy(6 * timeutil::kMsPerHour);  // energy down; the clock stays put
    // The hatch earned "Hello, world": start with its moment already seen, so tests begin in a
    // quiet room (test_more covers the moment).
    {  // reload the awards, which checks them (earning "Hello, world") without passing time
      SaveWriter w;
      life.pet().state().awards.save(w);
      SaveReader rd(w.data(), w.size());
      life.pet().loadAwards(rd);
    }
    for (int i; (i = life.pet().nextStickerMoment()) >= 0;) life.pet().stickerShown(static_cast<Sticker>(i));
    power.timerWake = timerWake;  // this boot came from deep sleep's alert timer
    app = std::make_unique<App>(life, *clock, display, input, motion, sound, images, petTraits("husky"), nullptr, &setter, &power);
    tick(2);
  }

  static Schedule holidays() {
    Schedule s;
    s.holiday = true;
    return s;
  }

  void tick(int frames = 1) {
    for (int i = 0; i < frames; ++i) {
      base.now += 33;
      app->tick();
    }
  }
  void pressA() {
    input.next.a = true;
    tick();
  }
  void pressC() {
    input.next.c = true;
    tick();
  }
  void tapAt(int x, int y) {
    input.next.tapped = true;
    input.next.tapX = x;
    input.next.tapY = y;
    tick();
  }
  void shake() {
    motion.shakeOnce = true;
    tick();
  }
  // Open the care panel with a tap on the clock, wait for it to slide up, tap a slot.
  void chooseSlot(int slot) {
    tapAt(20, 10);
    tick(30);
    tapAt(slot * (display.width() / kCareCount) + 8, kPanelY + 16);
    tick(2);
  }
  // A finger scrubbing back and forth over the pet at ~300 px/s.
  void scrub(float seconds) {
    const int frames = static_cast<int>(seconds / kDt);
    for (int i = 0; i < frames; ++i) {
      input.next.touching = true;
      input.next.touchX = 140 + ((i % 6) < 3 ? (i % 6) * 10 : (6 - i % 6) * 10);
      input.next.touchY = 128;
      tick();
    }
    tick(2);
  }

  int64_t start;
  ManualClock base;
  ManualClockSetter setter{base};
  FakePower power;
  std::unique_ptr<AcceleratedClock> clock;
  Life life;
  FakeDisplay display;
  ScriptedInput input;
  ScriptedMotion motion;
  QuietSound sound;
  ImageCache images;
  std::unique_ptr<App> app;
};

}  // namespace harness
