#pragma once
// Battery life (docs/design.md, "Time" and "Power"): when the device goes into deep sleep or
// switches itself off. A pure decision, so it's tested on the host; the device carries it out
// (Power in Platform.h).
//
// Deep sleep loses RAM, and that's fine by design: the pet is saved when the screen goes dark,
// and on waking the device boots, loads it and catches up (deterministic fixed-step catch-up,
// see Simulation.h), exactly as after a power cut. A tap on the screen wakes it.

#include <cstdint>

#include "petcore/Tuning.h"

namespace petcore {

enum class PowerAction { Stay, DeepSleep, PowerOff };

struct PowerReading {
  int darkFrames = 0;          // frames the screen has been off (0 while lit)
  bool busy = false;           // something must finish first (the hatch; a menu)
  int batteryPercent = -1;     // 0..100; -1 unknown (the simulator, or no battery gauge)
  bool externalPower = false;  // on USB: charging, or charged and still plugged in
};

inline bool batteryLow(const PowerReading& r) {
  return !r.externalPower && r.batteryPercent >= 0 && r.batteryPercent <= tuning::kBatteryLowPercent;
}

inline PowerAction decidePower(const PowerReading& r) {
  // Nearly flat: switch off cleanly while there's charge left to keep the clock running, rather
  // than browning out mid-frame (the clock then loses the time and the save may tear).
  if (!r.externalPower && r.batteryPercent >= 0 && r.batteryPercent <= tuning::kBatteryOffPercent) {
    return PowerAction::PowerOff;
  }
  // On USB there's no battery to save: stay awake, so a tap wakes it instantly (and a development
  // board keeps its serial port).
  if (r.externalPower || r.busy) return PowerAction::Stay;
  return r.darkFrames >= tuning::kDeepSleepAfterDarkFrames ? PowerAction::DeepSleep : PowerAction::Stay;
}

// Power::deepSleep's `wakeAfterMs` as the microseconds the device's sleep call takes. In ours 0
// means "no timer, sleep until touched" (an egg, or alerts off), but in M5Unified's 0 means "don't
// sleep at all" and no timer is a value of its own: `noTimer`, its Power.sleep_no_timer.
inline uint64_t sleepTimerUs(int64_t wakeAfterMs, uint64_t noTimer) {
  return wakeAfterMs > 0 ? static_cast<uint64_t>(wakeAfterMs) * 1000ULL : noTimer;
}

}  // namespace petcore
