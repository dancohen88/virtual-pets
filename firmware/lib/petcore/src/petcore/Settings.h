#pragma once
// The parent's settings that aren't part of the routine (Schedule): the menu's PIN and how
// insistent alerts should be. They live inside Life, so SaveStore keeps them with the pet
// (save section SaveTag::Settings) and a "new egg" can carry them over.
//
// There is deliberately no default PIN: a fresh device has none, and the first time the parent
// menu opens it asks the parent to choose one.

#include "petcore/Save.h"

namespace petcore {

enum class AlertLevel : int { Off = 0, Rare = 1, Normal = 2, Persistent = 3 };
constexpr int kAlertLevelCount = 4;
constexpr int kPinDigits = 4;
// The players' own options (the More slot's Options, not the parent menu).
enum class Volume : int { Loud = 0, Quiet = 1, Off = 2 };
constexpr int kVolumeCount = 3;
constexpr int kBrightnessSteps = 3;  // dim, normal, bright (Tuning.h: kBrightnessStep)

struct Settings {
  bool pinSet = false;
  int pin = 0;  // 0..9999, meaningful only if pinSet
  AlertLevel alerts = AlertLevel::Normal;  // how often the pet may call (AlertPolicy.h)
  Volume volume = Volume::Loud;  // the players' Options (Stage 7)
  int brightness = 1;            // 0..kBrightnessSteps-1; 1 is the backlight as it always was

  // Fields in this order forever; append new ones at the end (see Save.h). A save without the
  // section (older firmware) leaves the defaults: no PIN chosen yet.
  void save(SaveWriter& w) const {
    w.flag(pinSet);
    w.i32(pin);
    w.i32(static_cast<int32_t>(alerts));
    w.i32(static_cast<int32_t>(volume));
    w.i32(brightness);
  }
  void load(SaveReader& r) {
    r.flag(pinSet);
    int p = 0;
    if (r.i32(p, 0, 9999)) pin = p;
    else pinSet = false;  // a PIN that can't be read is the same as none
    int a = static_cast<int>(AlertLevel::Normal);
    if (r.i32(a, 0, kAlertLevelCount - 1)) alerts = static_cast<AlertLevel>(a);
    int v = static_cast<int>(Volume::Loud);
    if (r.i32(v, 0, kVolumeCount - 1)) volume = static_cast<Volume>(v);
    int b = 1;
    if (r.i32(b, 0, kBrightnessSteps - 1)) brightness = b;
  }
};

}  // namespace petcore
