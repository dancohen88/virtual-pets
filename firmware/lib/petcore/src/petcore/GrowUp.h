#pragma once
// Growing up on screen (docs/design.md, "Growing up on screen"; Growth.h decides when).
// - The day before (Simulation's growthSigns), every so often while you watch, the puppy shows a
//   sign, each in turn: it paces off and back, its tummy rumbles and it thinks of its bowl, or it
//   stretches up tall with a groan.
// - Once it's ready (readyToGrow), a bouncing "!" over its head. A tap on the pet starts the
//   moment; left alone it starts by itself after kGrowAutoStartS on screen, counting only while
//   someone is handling the device (a restart or a knock lights the screen with nobody there).
// - The moment: the room dims, the puppy glows and pulses faster and faster, a white flash, and
//   there's the teen, with sparkles, the fanfare and "I feel weird!". Then the room comes back
//   and the teen does its happy wiggle.
// Presentation only: App makes the pet a teen (Simulation::grow()) on the flash, when update()
// says so, and the views follow (App::syncGrowth).

#include <cstdint>

#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Sounds.h"
#include "petcore/Tuning.h"

namespace petcore {

enum class GrowSign { None, Pace, Rumble, Stretch };

class GrowUp {
 public:
  // The moment's beats, in seconds from its start.
  static constexpr float kDimS = 0.6f;        // dimmed; the glow and the pulsing begin
  static constexpr float kFlashS = 3.6f;      // the white flash: now it's a teen
  static constexpr float kBannerS = 4.0f;     // "I feel weird!" slides down; the fanfare
  static constexpr float kBannerOffS = 7.4f;  // the banner goes; the room comes back
  static constexpr float kEndS = 8.2f;        // back to the room; the teen's happy wiggle

  GrowUp(Display& display, HomeView& home, BabyView& baby, SoundBank& sfx, const tuning::GrowStyle& style);

  // Once a frame on the pet's screen. `signs`, `ready`: the Simulation's growth flags; `free`: up
  // and about with nothing else going on (no meal, bath, bed, cuddle, ball, panel or sticker);
  // `watched`: touched within kGrowWatchedS, so the "!" counts down to starting by itself.
  // Returns true on the frame of the flash: make the pet a teen then.
  bool update(float dt, bool signs, bool ready, bool free, bool watched);
  void begin();  // the "!" was tapped: the moment
  bool prompting() const { return phase_ == Phase::Prompt; }
  // A tap on the pet may start the moment: prompting, and the pet free (not in the tub, at a meal...).
  bool tapStarts() const { return phase_ == Phase::Prompt && free_; }
  bool active() const { return phase_ == Phase::Moment; }
  bool busy() const { return phase_ == Phase::Sign || active(); }  // no thought bubbles meanwhile
  GrowSign sign() const { return phase_ == Phase::Sign ? sign_ : GrowSign::None; }
  void addDirty(DirtyRects& d);
  void render();  // the moment over everything; else the "!" or the bowl thought over the room

 private:
  enum class Phase { Idle, Sign, Prompt, Moment };
  void startSign();
  void playSign();
  void endSign();
  bool playMoment(float dt);
  Rect head() const;          // the pet's head box (a guess for the placeholder)
  Rect overlay() const;       // what render() draws over the room outside the moment
  void drawPrompt();
  void drawMoment();

  Display& display_;
  HomeView& home_;
  BabyView& baby_;
  SoundBank& sfx_;
  const tuning::GrowStyle& style_;
  Phase phase_ = Phase::Idle;
  GrowSign sign_ = GrowSign::None;
  GrowSign lastSign_ = GrowSign::Stretch;  // so the first is the pacing
  float t_ = 0.0f;  // seconds into the sign, the prompt or the moment
  float signIn_ = tuning::kGrowFirstSignS;
  float promptT_ = 0.0f;  // on-screen seconds the "!" has waited
  float pulse_ = 0.0f;    // the moment's pulse phase (radians), sped up as it builds
  bool free_ = false;
  int cue_ = 0;  // the next sound cue of the sign or the moment
  bool clearNext_ = false;
  Rect shown_{};  // the overlay drawn last frame, to erase
};

}  // namespace petcore
