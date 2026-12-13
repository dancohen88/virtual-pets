#pragma once
// Earning a sticker is a moment (docs/design.md, "Awards book"): over the room as it is, the
// screen dims, light rays turn, the sticker pops in with sparkles and the fanfare, a "NEW
// STICKER!" banner and its name show for about 2 s, then it flies into the sticker album at the
// bottom right, which bounces with a soft tick. App starts one whenever the pet is free and a
// sticker is waiting (Simulation::nextStickerMoment), so one earned during catch-up waits for the
// screen to be on. Presentation only: App marks the sticker shown when it ends.

#include <vector>

#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Sounds.h"

namespace petcore {

class StickerMoment {
 public:
  // The beats, in seconds from the start.
  static constexpr float kPopS = 0.3f;     // dimmed; the sticker pops in, the fanfare plays
  static constexpr float kFlyS = 2.6f;     // the banner has shown; off it flies
  static constexpr float kLandS = 3.1f;    // into the album, which bounces
  static constexpr float kEndS = 3.6f;
  static constexpr int kAlbumX = 290, kAlbumY = 214;

  StickerMoment(Display& display, HomeView& home, SoundBank& sfx);

  void start(int sticker);
  bool active() const { return sticker_ >= 0; }
  int sticker() const { return sticker_; }
  // Returns the sticker whose moment just ended (-1 otherwise).
  int update(float dt);
  void addDirty(DirtyRects& d);  // the whole screen while it plays, and once after
  void render();
  void hurry() {  // a tap or button: on to the fly into the album
    if (active() && t_ > kPopS + 0.5f && t_ < kFlyS) t_ = kFlyS;
  }

 private:
  Display& display_;
  HomeView& home_;
  SoundBank& sfx_;
  int sticker_ = -1;
  float t_ = 0.0f;
  bool fanfare_ = false, sparkle_ = false, tick_ = false;
  bool clearNext_ = false;
  std::vector<uint16_t> scratch_;
};

}  // namespace petcore
