#pragma once
// How the egg looks and feels: sprites from the asset pack, plus the juice (springs, squash,
// particles, shake, hit-stop) that makes it react. Presentation only: it reads the egg's
// state and never changes it, so the simulation stays deterministic. Everything here runs on
// real frames (~30 fps), so effects play at normal speed whatever the game-clock speed.

#include "petcore/Dirty.h"
#include "petcore/Egg.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Sounds.h"
#include "petcore/Sprites.h"

namespace petcore {

class EggView {
 public:
  EggView(Display& display, SoundBank& sfx, ImageCache& images, HomeView& home);

  // Once per frame while the egg is on screen: spots new cracks, topples, rightings and
  // shakes in the state and starts their effects; steps every spring and particle.
  void update(const EggState& s, float dt);
  // A rubbing stroke landed at (x, y): squash and fling warmth outward.
  void stroked(int x, int y, const EggState& s);
  // Draw the scene (home, shadow, egg, effects, thermometer). The caller begins/ends the frame.
  void render(const EggState& s);
  bool hit(int x, int y) const;  // generous: a fingertip is ~80 px across
  // The screen areas this frame changes (where things are now and where they were), for
  // drawing only those. Call once per frame after update/updateHatch, before rendering.
  void addDirty(const EggState* s, DirtyRects& d);  // s == nullptr: the hatch

  // The hatch: a timed sequence of key poses with effects. Starts on the first call.
  void updateHatch(float dt);
  void renderHatch();
  bool hatchDone() const;
  uint16_t shellColour() const { return shell_; }  // for the hatch's poof (HatchPoof)
  void restartHatch() { hatchFrame_ = -1; }  // a new egg: its hatch hasn't been seen yet
  void skipHatch();  // a pet loaded from a save as a baby: its hatch was seen long ago

  int floorY() const { return floorY_; }
  // Where the egg was last drawn (EggGuide hangs its bubbles and hand on it): its centre, and its
  // top (the side, when it lies toppled).
  int eggX() const { return static_cast<int>(lastCx_); }
  int eggCentreY() const { return static_cast<int>(lastCy_); }
  int eggTopY() const { return static_cast<int>(lastCy_ - (lastLying_ ? rx_ : ry_)); }

 private:
  struct Pose {
    float x, angle, sx, sy;
    int shakeX, shakeY;
    float lift = 0.0f;     // px above its resting height (hopping out of / into the nest)
    bool inFront = false;  // drawn in front of the nest's rim: out of the bowl, not sitting in it
  };
  Pose pose(const EggState& s) const;
  Pose hatchPose(const char** frame) const;
  Rect eggBounds(const char* frame, const Pose& p) const;
  float footHalfWidth(const Pose& p) const;  // half the egg's width on the floor, as it leans
  void drawShadow(const Pose& p, int ox, int oy);
  void drawEgg(const char* frame, const Pose& p, int ox, int oy);
  void drawThermometer(const EggState& s, int ox, int oy);
  int mercuryPx() const;  // the height of the thermometer's mercury as drawn
  void drawDizzyStars(const Pose& p, int ox, int oy);
  void crackBurst(float strength);
  float centreY(float angleDeg, float sx, float sy) const;

  Display& display_;
  SoundBank& sfx_;
  ImageCache& images_;
  HomeView& home_;

  // Layout, from the home's art (so the egg sits in the nest).
  int floorY_ = 206;
  float homeX_ = 160.0f;
  float rx_ = 40.0f, ry_ = 67.0f;  // egg half-width/height in px (from the stage0 sprite)
  float pivotX_ = 40.0f, pivotY_ = 67.0f;  // egg centre inside its sprite
  uint16_t shell_ = 0xFFFF, floor_ = 0;

  // Motion.
  fx::Spring angle_{0.0f, 2.2f, 0.5f};   // lean: a loose spring, so it rocks before settling
  fx::Spring squash_{0.0f, 4.5f, 0.45f};  // squash & stretch amount (fx::squash)
  fx::Spring mercury_{0.0f, 2.0f, 0.5f};  // thermometer level 0..1
  float x_ = 160.0f;
  // A tween (from -> to over a duration, shaped by an easing curve) for rolls and righting.
  struct Tween {
    float x0 = 0, x1 = 0, a0 = 0, a1 = 0, t = 1.0f, duration = 1.0f;
    bool bounce = false;
    bool running() const { return t < 1.0f; }
  } roll_;

  fx::Particles particles_{7};
  fx::ScreenShake shake_{5.0f, 1.8f};
  fx::HitStop hitStop_;

  // Seen state, to spot changes.
  bool seen_ = false;
  bool wasToppled_ = false;
  int shownCracks_ = 0;
  int64_t seenWobbleUntil_ = 0;

  unsigned frame_ = 0;
  int wobbleFrames_ = 0;   // dizzy after a shake
  int dizzyFrames_ = 0;    // stars circling
  int strokeCount_ = 0;
  long hatchFrame_ = -1;
  float lastCx_ = 160.0f, lastCy_ = 140.0f;  // where the egg was last drawn, for hit tests
  bool lastLying_ = false;
  float lastRollT_ = 1.0f;  // to hear each bounce of a roll
  Rect prev_[6];            // last frame's dirty boxes, to erase what moved away
  int prevN_ = 0;
  bool prevShake_ = false;
  int dirtyMercury_ = -1;   // the thermometer as last marked: mercury height, and red or blue
  bool dirtyWarm_ = false;
};

}  // namespace petcore
