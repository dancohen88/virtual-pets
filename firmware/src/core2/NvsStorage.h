#pragma once
// The Core2's Storage: blobs in the ESP32's NVS (non-volatile storage, a wear-levelled key-value
// store in flash), through Arduino's Preferences, in their own namespace. NVS keeps the old
// value until a new one is fully written, and SaveStore's two slots add a second guard.

#include <Preferences.h>

#include "petcore/Platform.h"

class NvsStorage : public petcore::Storage {
 public:
  bool save(const char* key, const uint8_t* data, size_t length) override {
    Preferences prefs;
    if (!prefs.begin(kNamespace, false)) return false;
    const bool ok = prefs.putBytes(key, data, length) == length;
    prefs.end();
    return ok;
  }

  size_t load(const char* key, uint8_t* data, size_t capacity) override {
    Preferences prefs;
    if (!prefs.begin(kNamespace, true)) return 0;  // read-only: fails if nothing's been saved
    size_t n = prefs.isKey(key) ? prefs.getBytesLength(key) : 0;
    if (n > capacity || (n > 0 && prefs.getBytes(key, data, n) != n)) n = 0;
    prefs.end();
    return n;
  }

 private:
  static constexpr const char* kNamespace = "pet";
};
