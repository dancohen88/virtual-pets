// M5Stack Core2 entry point. Same game core as the simulator; real RTC, IMU and touch.

#include <M5Unified.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <esp_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>

#include "../m5/M5Platform.h"
#include "HardwareTuning.h"
#include "NvsStorage.h"
#include "PackPartition.h"
#include "SelfTest.h"
#include "petcore/App.h"
#include "petcore/Life.h"
#include "petcore/PowerPolicy.h"
#include "petcore/Save.h"
#include "petcore/TimeUtil.h"

// The pet's name and pack length, generated into PackData.cpp by scripts/pack_partition.py.
// Declared at file scope: inside the anonymous namespace below they'd get internal linkage and
// never link.
extern const size_t kPackSize;
extern const char kPetName[];

namespace {

// Local time from the battery-backed RTC, read once at boot, then advanced with the
// 64-bit microsecond timer (millis() would wrap after ~49 days).
// Build timestamp from the compiler's __DATE__ ("Nov 24 2026") and __TIME__ ("16:40:12"),
// in the build machine's local time. Used as a floor: the clock can never be earlier than
// the firmware it's running. Until Wi-Fi time sync (Stage 6) this is how a new board gets
// a roughly right time; it's as fresh as the last compile of this file.
struct BuildTime {
  int year, month, day, hour, minute, second;
};
BuildTime buildTime() {
  static const char* kMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* d = __DATE__;
  const char* t = __TIME__;
  BuildTime b{};
  for (int i = 0; i < 12; ++i) {
    if (d[0] == kMonths[i * 3] && d[1] == kMonths[i * 3 + 1] && d[2] == kMonths[i * 3 + 2]) b.month = i + 1;
  }
  b.day = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0');
  b.year = (d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + (d[10] - '0');
  b.hour = (t[0] - '0') * 10 + (t[1] - '0');
  b.minute = (t[3] - '0') * 10 + (t[4] - '0');
  b.second = (t[6] - '0') * 10 + (t[7] - '0');
  return b;
}

constexpr const char* kBuildStamp = __DATE__ " " __TIME__;
// Compile -> upload -> boot takes about this long, so the stamp is that far behind real time.
// A full upload writes the ~4 MB pack partition as well as the app: measured at 85 s (main.cpp
// compiled 22:22:17, booted about 22:23:42). A flash of the app alone boots ~1 min sooner, so
// its clock runs that much ahead until the next full upload.
constexpr int64_t kFlashLagMs = 85 * 1000;

void setRtc(int64_t localMs) {
  int year, month, day, hour, minute, second;
  petcore::timeutil::civilFromLocalMs(localMs, year, month, day, hour, minute, second);
  m5::rtc_datetime_t dt;
  dt.date.year = year;
  dt.date.month = month;
  dt.date.date = day;
  dt.time.hours = hour;
  dt.time.minutes = minute;
  dt.time.seconds = second;
  M5.Rtc.setDateTime(dt);
}

class RtcClock : public petcore::Clock, public petcore::ClockSetter {
 public:
  // Every fresh flash sets the clock once: the device remembers (in flash, via Preferences)
  // which build last set it. A new build sets the RTC from its build stamp whether the clock
  // was ahead or behind (a factory clock can be either); later boots keep the RTC's time,
  // except that it may never read earlier than the build (flat backup battery).
  // Until Wi-Fi time sync (Stage 6) this is how a board gets the right time.
  // The parent menu's "Date & time" (setLocalMs) also sets the RTC, and flags it in flash as set
  // by hand: such a setting survives reboots, even if it is earlier than the build, and is only
  // replaced by the next fresh flash.
  void begin() {
    const BuildTime b = buildTime();
    const int64_t buildMs =
        petcore::timeutil::localMsFromCivil(b.year, b.month, b.day, b.hour, b.minute, b.second) +
        kFlashLagMs;
    int64_t rtcMs = buildMs;  // if the RTC can't be read at all
    if (M5.Rtc.isEnabled()) {
      const auto dt = M5.Rtc.getDateTime();
      rtcMs = petcore::timeutil::localMsFromCivil(dt.date.year, dt.date.month, dt.date.date,
                                                  dt.time.hours, dt.time.minutes,
                                                  dt.time.seconds);
      Preferences prefs;
      prefs.begin("clock", false);
      const bool newBuild = prefs.getString("build", "") != String(kBuildStamp);
      const bool byHand = !newBuild && prefs.getBool("manual", false);
      // The clock chip flags a supply dip that stopped it (the battery ran flat): its time is then
      // garbage, so start again from the build time (the pet carries on from its save's clock).
      const bool lostPower = M5.Rtc.getVoltLow();
      if (newBuild || lostPower || (rtcMs < buildMs && !byHand)) {
        setRtc(buildMs);
        rtcMs = buildMs;
        prefs.putString("build", kBuildStamp);
        prefs.putBool("manual", false);  // a fresh flash replaces any hand-set time
        source_ = newBuild    ? "set from this build's stamp"
                  : lostPower ? "reset to the build time (the clock lost power)"
                              : "raised to the build time (RTC was behind)";
      } else {
        source_ = byHand ? "kept from the RTC (set by hand)" : "kept from the RTC";
      }
      prefs.end();
    }
    offsetMs_ = rtcMs - esp_timer_get_time() / 1000;
  }
  int64_t nowMs() override { return offsetMs_ + esp_timer_get_time() / 1000; }
  void setLocalMs(int64_t localMs) override {
    if (M5.Rtc.isEnabled()) {
      setRtc(localMs);
      Preferences prefs;
      prefs.begin("clock", false);
      prefs.putString("build", kBuildStamp);  // keep this build as the one that last set the clock
      prefs.putBool("manual", true);
      prefs.end();
    }
    offsetMs_ = localMs - esp_timer_get_time() / 1000;
    source_ = "set by hand";
  }
  const char* source() const { return source_; }

 private:
  int64_t offsetMs_ = 0;
  const char* source_ = "no RTC: build time";
};

// Gravity, shake and face-down from the accelerometer (in g). Constants in HardwareTuning.h.
class ImuMotion : public petcore::Motion {
 public:
  petcore::MotionFrame read() override {
    petcore::MotionFrame m;
    float ax = 0, ay = 0, az = 0;
    if (!M5.Imu.isEnabled() || !M5.Imu.getAccel(&ax, &ay, &az)) return m;
    m.gx = hw::kImuSignX * ax;
    m.gy = hw::kImuSignY * ay;
    m.gz = az;
    m.faceDown = az < hw::kFaceDownZ;
    if (m.faceDown != faceDown_) {  // for checking the sign on a real board
      faceDown_ = m.faceDown;
      Serial.printf("Motion: face-%s (z %+.2f g)\n", m.faceDown ? "down" : "up", az);
    }
    const float mag = std::sqrt(ax * ax + ay * ay + az * az);
    if (cooldown_ > 0) {
      --cooldown_;
    } else if (std::fabs(mag - 1.0f) > hw::kShakeG) {
      m.shake = true;
      cooldown_ = hw::kShakeCooldownFrames;
    }
    return m;
  }

 private:
  int cooldown_ = 0;
  bool faceDown_ = false;
};

RtcClock rtcClock;

// Battery and sleep (petcore/PowerPolicy.h decides when). The AXP192 power chip reports the
// battery and USB power; deep sleep wakes on a touch (the panel's interrupt) or the power button.
class M5Power : public petcore::Power {
 public:
  int batteryPercent() override { return static_cast<int>(M5.Power.getBatteryLevel()); }
  bool externalPower() override {
    if (M5.Power.getType() != m5::Power_Class::pmic_axp192) {  // a Core2 v1.1 has an AXP2101
      return M5.Power.getVBUSVoltage() > 4000;                 // mV; <0 unsupported
    }
    uint8_t status = 0;
    if (M5.Power.Axp192.readRegister(0x00, &status, 1)) onUsb_ = petcore::axp192OnUsb(status);
    return onUsb_;  // a failed read keeps the last answer
  }
  void deepSleep(int64_t wakeAfterMs) override {
    Serial.printf("Power: deep sleep until a tap%s\n", wakeAfterMs > 0 ? " or the alert timer" : "");
    Serial.flush();
    // A touch wakes it; with a timer it also wakes to see whether the pet wants to call. It puts the
    // display to sleep itself, and doesn't return unless it could not sleep.
    M5.Power.deepSleep(petcore::sleepTimerUs(wakeAfterMs, M5.Power.sleep_no_timer), true);
    Serial.println("Power: deep sleep refused, still awake");
  }
  bool wokeByTimer() override { return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER; }
  void buzz(int ms) override {
    M5.Power.setVibration(200);
    M5.delay(ms);
    M5.Power.setVibration(0);
  }
  void powerOff() override {
    Serial.println("Power: battery nearly flat, switching off");
    Serial.flush();
    M5.Power.powerOff();
  }

 private:
  bool onUsb_ = true;  // until the chip answers: stay awake
};
M5Power powerCtl;
M5CanvasDisplay display;
M5Input input;
M5Sound sound;
ImuMotion motion;
std::unique_ptr<petcore::AcceleratedClock> gameClock;
std::unique_ptr<petcore::Life> life;
// The pet's art, in its own flash partition (empty if no pack was built: then the egg is
// drawn with the plain fallback shape).
PartitionPackSource packFlash;
petcore::SpritePack pack;
petcore::ImageCache images(&pack);
std::unique_ptr<petcore::App> app;
NvsStorage storage;
petcore::SaveStore saves(storage);
selftest::SecretKnock selfTestKnock;

// What started this boot, and how long ago: at boot, then with every memory report, as a board
// that slept on battery is only plugged in to be read afterwards. Tells a wake from deep sleep
// (a boot) from a screen that was only dark.
void wakeReport() {
  const char* why = "power on or reset, not from deep sleep";
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_UNDEFINED: break;
    case ESP_SLEEP_WAKEUP_EXT0:
    case ESP_SLEEP_WAKEUP_EXT1: why = "a touch, from deep sleep"; break;
    case ESP_SLEEP_WAKEUP_TIMER: why = "the alert timer, from deep sleep"; break;
    default: why = "something else, from deep sleep"; break;
  }
  Serial.printf("Power: started by %s, %.1f s ago; now on %s (%s)\n", why, esp_timer_get_time() / 1e6,
                powerCtl.externalPower() ? "USB" : "battery",
                M5.Power.getType() == m5::Power_Class::pmic_axp192 ? "AXP192" : "not an AXP192");
}

// Memory report on the serial monitor: at boot, then every ~30 s. The decoded pictures live in
// PSRAM, which the ESP32 reaches 4 MB of; the image cache keeps them under its budget. "lowest"
// is the least PSRAM free after any frame since boot (sampled here, as the framework's own
// minimum, heap_caps_get_minimum_free_size, reads 0 for PSRAM from the first line of setup()),
// "block" the largest single allocation still possible (fragmentation shows as a block much
// smaller than free).
size_t psramLowest = SIZE_MAX;
void notePsram() { psramLowest = std::min(psramLowest, heap_caps_get_free_size(MALLOC_CAP_SPIRAM)); }
void memoryReport() {
  Serial.printf("memory: PSRAM free %u KB (lowest %u, block %u), internal free %u KB (lowest %u); pictures %u KB in %u\n",
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
                static_cast<unsigned>(psramLowest / 1024),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                static_cast<unsigned>(images.bytes() / 1024), static_cast<unsigned>(images.count()));
}

#if defined(DEV_SPEED)
// Development build (SPEED=N, for a soak test): game time runs N times faster. The pace is
// anchored in flash (Preferences "devspeed") at the first boot, so a deep-sleep wake, which is a
// reboot, carries on where the fast clock had got to, and time asleep counts N times too. Saves
// made at speed are ahead of the real clock: restore an NVS backup afterwards (which also drops
// the anchor), or a normal build would see the pet's clock in the future and hold it still.
void devSpeedBegin() {
  Preferences prefs;
  prefs.begin("devspeed", false);
  const int64_t real = rtcClock.nowMs();
  if (!prefs.isKey("real0")) {
    prefs.putLong64("real0", real);
    prefs.putLong64("virt0", real);
  }
  const int64_t real0 = prefs.getLong64("real0", real), virt0 = prefs.getLong64("virt0", real);
  prefs.end();
  gameClock->setNowMs(virt0 + (real - real0) * static_cast<int64_t>(DEV_SPEED));
  gameClock->setSpeed(DEV_SPEED);
  Serial.printf("Clock: SPEED=%d, game time %lld min ahead of the real clock\n", DEV_SPEED,
                static_cast<long long>((gameClock->nowMs() - real) / 60000));
}
#endif

}  // namespace

void setup() {
  // Pictures in PSRAM, however small (see PixelMemory): before anything is decoded.
  petcore::PixelMemory::allocate = [](size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); };
  petcore::PixelMemory::release = [](void* p) { heap_caps_free(p); };
  M5.begin();
  rtcClock.begin();
  display.begin();
  Serial.begin(115200);
  wakeReport();
  {
    // Boot report: lets the clock be checked over USB without watching the screen.
    const auto dt = M5.Rtc.getDateTime();
    Serial.printf("Clock: %04d-%02d-%02d %02d:%02d:%02d (%s)\n", dt.date.year, dt.date.month, dt.date.date,
                  dt.time.hours, dt.time.minutes, dt.time.seconds, rtcClock.source());
  }
  if (packFlash.begin(kPackSize) && pack.open(packFlash)) {
    Serial.printf("Asset pack: %d sprites, %u bytes%s\n", pack.count(), static_cast<unsigned>(kPackSize),
                  pack.soundsMapped() ? "" : " (sounds could not be mapped: silent)");
  } else {
    Serial.printf("No asset pack in the pack partition (%u bytes expected): placeholder art\n",
                  static_cast<unsigned>(kPackSize));
  }
  gameClock = std::make_unique<petcore::AcceleratedClock>(rtcClock);  // runs at x1 on the device
#if defined(DEV_SPEED)
  devSpeedBegin();  // development build (SPEED=N): before the pet loads, so it catches up at speed
#endif
  life = std::make_unique<petcore::Life>(petcore::Schedule{}, gameClock->nowMs());
#if defined(DEV_START_BABY)
  life->devHatchNow();  // development build (START=baby): straight to the hatch
  Serial.println("Save: START=baby, a new pet (the saved one is replaced)");
#elif defined(DEV_START_TEEN)
  life->devHatchNow(petcore::Life::DevStart::Teen);  // development build (START=teen): the hatch, then a teen at once
  Serial.println("Save: START=teen, a new pet, a teen once hatched (the saved one is replaced)");
#elif defined(DEV_START_SIGNS)
  life->devHatchNow(petcore::Life::DevStart::Signs);  // development build: the signs of growing up at once
  Serial.println("Save: START=signs, a new pet showing the signs of growing up (the saved one is replaced)");
#elif defined(DEV_START_READY)
  life->devHatchNow(petcore::Life::DevStart::Ready);  // development build: ready to grow up at once
  Serial.println("Save: START=ready, a new pet ready to grow up (the saved one is replaced)");
#elif defined(DEV_START_EGG)
  Serial.println("Save: START=egg, a new egg (the saved one is replaced)");
#else
  // The saved pet, caught up to now on the first tick (time passed while it was off).
  Serial.println(saves.load(*life) ? "Save: loaded the saved pet" : "Save: none, a new egg");
#endif
#if defined(DEV_TEST_KIT)
  // Development build (TEST=kit): catch the pet up now, then make it well, end any sulk, fill its
  // needs and give it coins, so the shop, the treat tin and fetch can be tried at once. Applied
  // again at every boot.
  life->advanceTo(gameClock->nowMs());
  if (life->stage() == petcore::LifeStage::Baby) {
    life->pet().devCure();
    life->pet().devAddCoins(30);
    Serial.println("Test kit: cured, no sulk, needs full, +30 coins");
  }
#endif
  app = std::make_unique<petcore::App>(*life, *gameClock, display, input, motion, sound, images,
                                       petcore::petTraits(kPetName), &saves, &rtcClock, &powerCtl);
}

void loop() {
  const int64_t start = esp_timer_get_time();
  app->tick();                                   // polls input, which calls M5.update()
  notePsram();
  if (selfTestKnock.update()) selftest::run();  // tap A, C, A, C within 3 s; never returns
  const int64_t workUs = esp_timer_get_time() - start;

  // Frame-time report on the serial monitor every ~3 s: how hard drawing works the ESP32.
  static int64_t sumUs = 0, maxUs = 0;
  static int frames = 0;
  sumUs += workUs;
  if (workUs > maxUs) maxUs = workUs;
  static int reports = 0;
  if (++frames == 90) {
    // And how much of the screen it redrew a frame (the share of 320x240, in dirty tiles), to
    // tell a slow scene from one that redraws more than it changes.
    Serial.printf("frame work: avg %.1f ms, max %.1f ms (budget 33 ms); redrawn %.0f%% of the screen in %.1f tiles, %u whole\n",
                  sumUs / 90 / 1000.0, maxUs / 1000.0, display.regionPixels * 100.0 / 90 / (320 * 240),
                  display.regionCount / 90.0, static_cast<unsigned>(display.fullFrames));
    display.regionPixels = display.regionCount = display.fullFrames = 0;
    sumUs = maxUs = frames = 0;
    if (++reports % 10 == 1) {  // the first report, then every ~30 s
      memoryReport();
      wakeReport();
    }
  }
  // Sleep only what's left of the ~33 ms frame, so drawing time doesn't slow the frame rate.
  const int left = 33 - static_cast<int>(workUs / 1000);
  M5.delay(left > 1 ? left : 1);
}
