#pragma once
// The bath on screen (docs/design.md, "Bath (slice 5)"): B -> Bath slides a tub in and the pet
// hops in; a finger scrubbing it piles foam bubbles where it goes (Bathing gives the hygiene);
// a tap on the jug pours water over it and the foam washes away; out it hops, dripping, as the
// tub slides off; shaken, it shakes itself dry, spraying droplets, some onto the screen glass.
// The husky splashes in the tub; the sausage dog sulks. Low on hygiene, wavy green smell lines
// rise from it. Placeholder props (drawn shapes) until the tub and jug art exist.
// Shared by the App and the preview recorder, so the recorded tour plays what the device does.

#include "petcore/BabyView.h"
#include "petcore/Bathing.h"
#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"

namespace petcore {

class BathScene {
 public:
  BathScene(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const PetTraits& traits);

  void start();   // B -> Bath
  void cancel();  // another action took over: the tub goes (wet if it was scrubbed)
  bool inTub() const { return bathing_.inTub(); }
  bool wet() const { return bathing_.wet(); }
  const Bathing& bathing() const { return bathing_; }

  // Every frame the baby is up and nothing else is going on. Returns true when the input was the
  // bath's (in the tub, or a shake while wet), so the caller shouldn't stroke with it.
  bool input(const InputFrame& in, const MotionFrame& motion, Simulation& sim, bool onPet);
  // Before BabyView::update: the tub, foam, drips and smell lines.
  void update(float dt, const Simulation& sim);

  void addDirty(DirtyRects& d);
  void renderBehind();  // the tub's back and its water, behind the pet
  void render();        // the tub's front, foam, jug, droplets, splashes on the glass, smell lines
  const char* hint() const;  // what to do next, for the HUD (nullptr: nothing to say)

 private:
  struct Bubble {
    float dx = 0, dy = 0;  // from the pet's anchor
    int r = 4;
    float phase = 0;
  };
  struct Splash {  // a drop on the screen glass
    float x = 0, y = 0, age = 0, life = 0;
    int r = 6;
    bool alive = false;
  };
  bool jugHit(int x, int y) const;
  float tubOffset() const;  // how far right of its place the tub is, sliding
  Rect sceneBox() const;    // everything this scene might draw
  void addBubble(float x, float y);
  void drawTubBack(int cx);
  void drawTubFront(int cx);
  void drawJug(int x, int y, bool tipped);
  void drawSmell();

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  tuning::BathStyle style_;
  Bathing bathing_;
  float tubT_ = 0.0f;      // 0 gone .. 1 in place
  float tubTarget_ = 0.0f;
  bool wasInTub_ = false;
  static constexpr int kBubbles = 40;
  Bubble bubbles_[kBubbles];
  int bubbleCount_ = 0;
  float bubbleIn_ = 0.0f;
  float t_ = 0.0f;          // scene clock, for wobbles and the smell lines
  float splashIn_ = 0.0f;   // the husky's next splash
  float scrubSoundIn_ = 0.0f;
  float dripIn_ = 0.0f;
  bool smelly_ = false;
  fx::Particles drops_{0xBA7Eu};
  static constexpr int kSplashes = 6;
  Splash splashes_[kSplashes];
  Rect shown_{};
  fx::Rng rng_{0xF0A3u};
};

}  // namespace petcore
