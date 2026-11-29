#pragma once
// How the baby looks while it's just being itself: the idle loop (breathing, ears, tail) from
// the asset pack's "baby/idle<i>" frames, with a blink now and then. Awake it stands on the
// floor of a room with no bed in it; asleep, the bed (the egg's nest) is back and it's in it.
// A blink is a face layer: "baby/idle<i>_blink" holds only the eye region of frame i with the
// lids shut, drawn over that frame (docs/design.md, "face as swappable layers").
// Presentation only, like EggView: it reads state and never changes the simulation, and runs on
// real frames (~30 fps) whatever the game-clock speed.

#include <functional>

#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Sprites.h"

namespace petcore {

// What the baby is doing, which picks its frames. Eat loops "baby/eat<i>"; Catch and Bonk hold
// "baby/catch" / "baby/bonk". Any pose the pack has no art for shows the idle loop instead.
enum class BabyPose { Idle, Eat, Catch, Bonk };

class BabyView {
 public:
  BabyView(Display& display, ImageCache& images, HomeView& home);

  bool available() const { return frames_ > 0; }  // the pack has baby art
  // Once per frame: steps the idle loop and the blink timer. Asleep: eyes shut, slow breaths.
  void update(float dt, bool asleep);
  void setPose(BabyPose pose);
  // Squash and stretch: a kick of `amount` (0.15 = 15% shorter), springing back with a wobble.
  void squash(float amount) { squash_.impulse(-amount * 18.0f); }
  // Draw the scene (home, shadow, baby, and the bed's rim when asleep). The caller begins/ends
  // the frame. `behind` draws whatever stands behind the baby (the bowl), over the floor.
  void render(const std::function<void()>& behind = nullptr);
  // The screen areas this frame changes: the baby's box, only when its picture changed.
  void addDirty(DirtyRects& d);
  bool hit(int x, int y) const;  // generous: a fingertip is ~80 px across
  const Rect& bounds() const { return bounds_; }
  float anchorX() const { return x_; }        // its feet, standing awake on the floor
  float anchorY() const { return yAwake_; }

 private:
  bool frameName(char* out, size_t n, int frame, bool blink) const;
  bool poseFrameName(char* out, size_t n) const;  // the current pose's picture
  int countFrames(const char* pattern) const;
  void addBounds(const char* name, float y);

  Display& display_;
  ImageCache& images_;
  HomeView& home_;

  int frames_ = 0;          // idle frames in the pack
  int eatFrames_ = 0;       // eat loop frames (0: eats in its idle pose for now)
  bool hasCatch_ = false, hasBonk_ = false;
  BabyPose pose_ = BabyPose::Idle;
  float poseT_ = 0.0f;      // position in the pose's loop, in frames
  fx::Spring squash_{0.0f, 5.0f, 0.35f};
  bool squashing_ = false;  // was squashed last frame: redraw once more as it settles
  float x_ = 160.0f;        // anchor on screen: the home's nest
  float yAwake_ = 206.0f;   // standing on the floor
  float yInBed_ = 206.0f;   // asleep in its bed
  float shadowHalfW_ = 40.0f;
  Rect bounds_{};           // every idle frame and blink layer, plus the shadow

  float t_ = 0.0f;          // position in the idle loop, in frames
  int frame_ = 0;
  bool asleep_ = false;
  bool blink_ = false;
  float blinkIn_ = 1.5f;    // seconds until the next blink
  float blinkLeft_ = 0.0f;  // seconds the current blink still holds
  fx::Rng rng_{0xB1A4u};    // blink timing (seeded: the preview recorder stays repeatable)

  int shownFrame_ = -1;     // what the screen last showed, to redraw only on a change
  bool shownBlink_ = false;
};

}  // namespace petcore
