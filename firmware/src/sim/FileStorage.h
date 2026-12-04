#pragma once
// The simulator's Storage: one file per key in SAVE_DIR (set in platformio.ini), prefixed by
// the pet so the sausage dog and the husky keep separate saves. Each write goes to a temporary
// file that's then renamed over the old one: rename is atomic, so a crash mid-write leaves the
// old file whole (SaveStore's two slots guard the device the same way).
//
// Start over with a new egg: START=egg pio run -e sim -t exec, or delete the files.

#include <sys/stat.h>

#include <cstdio>
#include <string>

#include "petcore/Platform.h"

class FileStorage : public petcore::Storage {
 public:
  FileStorage(const char* dir, const char* pet) : dir_(dir), pet_(pet) { mkdir(dir, 0755); }

  bool save(const char* key, const uint8_t* data, size_t length) override {
    const std::string path = pathFor(key), temp = path + ".tmp";
    FILE* f = std::fopen(temp.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(data, 1, length, f) == length;
    if (std::fclose(f) != 0 || !ok) return false;
    return std::rename(temp.c_str(), path.c_str()) == 0;
  }

  size_t load(const char* key, uint8_t* data, size_t capacity) override {
    FILE* f = std::fopen(pathFor(key).c_str(), "rb");
    if (!f) return 0;
    const size_t n = std::fread(data, 1, capacity, f);
    const bool tooBig = std::fgetc(f) != EOF;
    std::fclose(f);
    return tooBig ? 0 : n;
  }

  std::string pathFor(const char* key) const { return dir_ + "/" + pet_ + "_" + key + ".bin"; }

 private:
  std::string dir_, pet_;
};
