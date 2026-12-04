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

struct Settings {
  bool pinSet = false;
  int pin = 0;  // 0..9999, meaningful only if pinSet
  AlertLevel alerts = AlertLevel::Normal;  // stored for later: alerts themselves come in a later stage

  // Fields in this order forever; append new ones at the end (see Save.h). A save without the
  // section (older firmware) leaves the defaults: no PIN chosen yet.
  void save(SaveWriter& w) const {
    w.flag(pinSet);
    w.i32(pin);
    w.i32(static_cast<int32_t>(alerts));
  }
  void load(SaveReader& r) {
    r.flag(pinSet);
    int p = 0;
    if (r.i32(p, 0, 9999)) pin = p;
    else pinSet = false;  // a PIN that can't be read is the same as none
    int a = static_cast<int>(AlertLevel::Normal);
    if (r.i32(a, 0, kAlertLevelCount - 1)) alerts = static_cast<AlertLevel>(a);
  }
};

}  // namespace petcore
