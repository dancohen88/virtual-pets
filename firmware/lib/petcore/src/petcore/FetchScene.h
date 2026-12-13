#pragma once
// The free ball on screen (docs/design.md, "The free ball and fetch"): the ball lying on the floor,
// the flick, the pet's fetch (Fetch) drawn with BabyView's fetch poses, the sounds, and the
// Simulation told when a ball is brought back. Shared by the App and the preview recorder, so the
// recorded tour plays what the device does.
//
// While a fetch is under way (busy()) the scene has the hands: no panel, no stroking, no other
// care, as the pet may be on the other side of the room or out of it. The ball is only shown while
// the pet is awake and nothing else is up (not at a meal, in the tub or in bed).

#include "petcore/Ball.h"
#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/Fetch.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/PetTraits.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"

namespace petcore {

class FetchScene {
 public:
  FetchScene(Display& display, ImageCache& images, HomeView& home, BabyView& baby, SoundBank& sfx,
             const PetTraits& traits);

  // Playing: the pet's after the ball, carrying it or flopped, or the ball's in the air or in
  // hand. The App gives this scene all input then.
  bool busy() const;
  // Show the ball (the pet's awake and free) or tuck it away. Hidden, it can't be touched.
  void setShown(bool shown);
  // A finger, every frame the ball is shown and the panel shut. True when it was this scene's
  // (on the ball, or a fetch under way), so nothing else should take it.
  bool input(const InputFrame& in, float dt, Simulation& sim);
  void update(float dt, Simulation& sim);
  // Another scene needs the pet on its spot (the panel opened, a new egg): there at once.
  void reset() { fetch_.reset(); }
  // A new pet: the ball back in its corner.
  void restart();

  void addDirty(DirtyRects& d);
  void renderBehind();  // the ball when it's further back than the pet's feet (inside BabyView::render)
  void render();        // the ball in front of it, a carried ball, a speech bubble

  const Ball& ball() const { return ball_; }      // for tests and the recorder
  const Fetch& fetch() const { return fetch_; }
  Ball& ballForTour() { return ball_; }           // the recorder's scripted throws
  // The pet's reach for fetch, from the art it draws now (its group's points and grab/drop frames).
  static FetchBody bodyFrom(ImageCache& images, const BabyView& baby);

 private:
  bool ballBehind() const { return ball_.y() < baby_.anchorY() - 2.0f; }
  bool ballLoose() const;  // on the floor or in the air (not in the mouth, not out of the room)
  bool carriedByScene() const;  // in its mouth and no art draws it there
  Rect ballBox() const;
  Rect carriedBox() const;
  Rect bubbleBox() const;
  void drawBall(float cx, float cy, float spin);
  void showPose();
  void stepDust(float dt);
  Rect dustBox() const;
  struct Puff {
    float x = 0, y = 0, age = 0;
    bool alive = false;
  };
  Puff dust_[8];
  float dustIn_ = 0.0f;
  Rect shownDust_{};

  Display& display_;
  ImageCache& images_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  PetTraits traits_;
  Ball ball_;
  Fetch fetch_;
  bool shown_ = true;
  bool fingerDown_ = false;  // last frame's touch, to tell a new touch from one sliding on
  int ballFrames_ = 0;
  bool owned_ = false;      // the pet's pose is this scene's (not idle at its spot)
  FetchPose shownPose_ = FetchPose::Idle;
  float patterIn_ = 0.0f, puffIn_ = 0.0f;
  float grabHideS_ = 0.0f;  // the grab art shows the ball in its mouth from this far in
  // What the screen last showed, to redraw only what changed.
  Rect shownBall_{}, shownCarried_{}, shownBubble_{};
  const char* shownSay_ = nullptr;
  fx::Rng rng_{0xBA11u};    // bounce pitches (seeded: the preview recorder stays repeatable)
};

}  // namespace petcore
