#pragma once
// How the baby looks while it's just being itself: the idle loop (breathing, ears, tail) from
// the asset pack's "baby/idle<i>" frames, with a blink now and then. Awake it stands on the
// floor of a room with no bed in it; asleep, the bed (the egg's nest) is back and it's in it.
// Going to bed the bed slides in under it as it hops up, and it lands in it; getting up, it hops
// out as the bed slides away.
// A blink is a face layer: "baby/idle<i>_blink" holds only the eye region of frame i with the
// lids shut, drawn over that frame (docs/design.md, "face as swappable layers").
// Presentation only, like EggView: it reads state and never changes the simulation, and runs on
// real frames (~30 fps) whatever the game-clock speed.

#include <functional>

#include "petcore/Dirty.h"
#include "petcore/Growth.h"
#include "petcore/Fx.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Sprites.h"

namespace petcore {

// What the baby is doing, which picks its frames. Eat, Pat (a head pat) and Belly (on its back)
// loop "baby/eat<i>", "baby/pat<i>", "baby/belly<i>"; Roll shows "baby/roll<i>" by how far over
// it is (setRoll); Catch and Bonk hold "baby/catch" / "baby/bonk". Asleep it loops "baby/sleep<i>";
// Fetch (FetchScene): Run, Carry (running with the ball), Ready (crouched, waiting for a throw)
// and Puffed (flopped, panting) loop "baby/run<i>" ... "baby/puffed<i>"; Grab, Drop and Skid play
// "baby/grab<i>", "baby/drop<i>", "baby/skid<i>" once from when they're set, holding the last frame;
// Snatch plays the drop backwards from its release frame (the ball taken back into its jaws).
// Run, Carry, Grab and Skid are side-on, drawn facing right and mirrored to go left; turning
// between them and its usual 3/4 facing plays "baby/turn0/1" ("baby/carryturn0/1" with the ball).
// Ready and Puffed have blink layers like the idle.
namespace babyart {  // the fetch art's own pace (its frames JSONs) and its events
constexpr float kRunFps = 12.0f, kGrabFps = 12.0f, kDropFps = 10.0f, kReadyFps = 8.0f, kPuffedFps = 10.0f,
                kSkidFps = 12.0f, kTurnFps = 12.0f;
constexpr int kGrabBite = 2;     // grab2: the jaws close on the ball (it's in the art from here)
constexpr int kDropRelease = 2;  // drop2: the ball leaves the jaws
}  // namespace babyart
// Stir and Wake play "baby/stir<i>" / "baby/wake<i>" once (stir(), wakeUp()). Any pose the pack
// has no art for shows the idle loop instead (asleep: with its eyes shut).
enum class BabyPose { Idle, Eat, Catch, Bonk, Pat, Roll, Belly, Sleep, Stir, Wake, Medicine, Excited,
                      Run, Carry, Grab, Drop, Ready, Skid, Puffed, Snatch };

// How it is in itself, which replaces the idle loop while it's awake and doing nothing else:
// "baby/sick<i>", "baby/sulk<i>" (back turned), "baby/plump<i>", "baby/wet<i>" (after the bath,
// before shaking dry). Plump and wet keep step with the idle loop and may have blink layers
// ("baby/plump<i>_blink"). Without the art, the idle loop as usual.
enum class BabyMood { Normal, Sick, Sulk, Plump, Wet };

class BabyView {
 public:
  BabyView(Display& display, ImageCache& images, HomeView& home);

  bool available() const { return frames_ > 0; }  // the pack has baby art
  // Growing up (Growth.h): draw the teen's art ("teen/..." sprites) once it's a teen, if the pack
  // has it, else carry on with the baby's. Measures the new art again (bounds, head, points).
  void setGrowth(Growth growth);
  // Which art it draws: "baby" or "teen", the prefix of every sprite and point it uses.
  const char* artGroup() const { return group_; }
  // A sprite or point of the art it draws, by its name without the group ("@mouth", "grab0").
  bool artInfo(const char* name, Sprite& out) const;
  // Once per frame: steps the idle loop and the blink timer. Asleep: eyes shut, slow breaths.
  void update(float dt, bool asleep);
  // Being settled in bed (Settling), before update: in its bed, eyes drooping (0 open .. 1 shut),
  // blinking slower and longer, its breathing slowing towards sleep.
  void setSettling(bool inBed, float droop) {
    settling_ = inBed;
    droop_ = inBed ? droop : 0.0f;
  }
  // In the bath tub (BathScene), before update: it hops in and sits sunk in the water, and hops
  // out again when this goes false.
  void setInTub(bool inTub) { inTub_ = inTub; }
  // Shaking itself dry (0 .. 1 through the shake-off; negative: not shaking): a fast wiggle.
  void setShake(float progress) { shake_ = progress; }
  // Half its width standing (from the idle art), for props sized to it (the tub).
  float halfWidth() const { return shadowHalfW_ / 0.84f; }
  // The next update puts it straight where it belongs (in bed or on the floor) with no hop and
  // the bed already there or gone: a new scene, like booting up.
  void place() { started_ = false; }
  void setPose(BabyPose pose);
  bool hasArt(BabyPose pose) const;  // the pack has frames for it (else it shows the idle loop)
  // Away from its spot (fetching): `dx` px along the floor, facing right (1, as drawn) or left
  // (-1: mirrored about its feet). Hit tests and the dirty box move with it.
  void setTravel(float dx, int facing);
  float travel() const { return dx_; }
  // Asleep and touched: a sleepy stir, back to sleep. Woken in the morning: a stretch and a yawn
  // in bed, then it hops out. Each plays once, when the pack has the frames.
  void stir();
  void wakeUp();
  // A spoonful of medicine: "baby/medicine<i>" played once, when the pack has it.
  void takeMedicine();
  bool medicinePlaying() const { return once_ == BabyPose::Medicine; }
  // Its secret favourite treat: "baby/excited<i>" played once (a bounce without the art).
  void excite();
  // Just hatched (HatchPoof): it drops the last few px out of the puff and lands with a squash.
  void dropIn() { dropT_ = 0.0f; }
  bool dropping() const { return dropT_ < kDropS; }
  bool excitedPlaying() const { return once_ == BabyPose::Excited; }
  void setMood(BabyMood mood) { mood_ = mood; }  // before update
  // Sick (whatever mood wins): every pose is drawn tinted unwell, except the art's own sick and
  // medicine loops, which are drawn that way already.
  void setSick(bool sick) { sick_ = sick; }
  BabyMood mood() const { return mood_; }
  // Where a sleeping pet's snores rise from (the art's "baby/@zz" in its sleep pose): false
  // without sleep art, when the standing head box is the guide.
  bool snoutTop(float& x, float& y) const;
  // Rolling over (0 standing .. 1 on its back): the Roll pose at that point of the roll.
  void setRoll(float progress);
  // Squash and stretch: a kick of `amount` (0.15 = 15% shorter), springing back with a wobble.
  void squash(float amount) { squash_.impulse(-amount * 18.0f); }
  // Growing up (GrowUp.h), set each frame while they play: a white glow over its art (0 none ..
  // 1 a white silhouette), and a stretch about its feet (1, 1: as drawn).
  void setGlow(float glow) { glow_ = glow; }
  void setScale(float sx, float sy) {
    scaleX_ = sx;
    scaleY_ = sy;
  }
  // Draw the scene (home, shadow, baby, and the bed's rim when asleep). The caller begins/ends
  // the frame. `behind` draws whatever stands behind the baby (the bowl), over the floor.
  void render(const std::function<void()>& behind = nullptr);
  // Just the pet, as render() draws it (no room, shadow or bed): GrowUp draws it again, glowing,
  // over the dimmed room.
  void drawPet();
  // The screen areas this frame changes: the baby's box, only when its picture changed.
  void addDirty(DirtyRects& d);
  bool hit(int x, int y) const;  // generous: a fingertip is ~80 px across
  Rect placed() const;           // its box where it is now (travelled, mirrored)
  // Its head on screen, standing (from the art's "baby/@headbox0/1" points, else a guess): a
  // finger stroking here is a head pat rather than a body rub. Generous like hit().
  bool hitHead(int x, int y) const;
  const Rect& headBox() const { return head_; }
  const Rect& bounds() const { return bounds_; }
  float anchorX() const { return x_; }        // its feet, standing awake on the floor
  float anchorY() const { return yAwake_; }

 private:
  bool frameName(char* out, size_t n, int frame, bool blink) const;
  bool poseFrameName(char* out, size_t n) const;  // the current pose's picture
  int countFrames(const char* pattern) const;  // pattern: "%s/idle%d" (group, frame)
  void load();  // measure the art of group_
  int loopFrames() const;  // the current pose's loop length (0: not a loop)
  int rollFrame() const;
  void addBounds(const char* name, float y);

  Display& display_;
  ImageCache& images_;
  HomeView& home_;

  const char* group_ = "baby";  // the art drawn: "baby" or "teen" (setGrowth)
  int frames_ = 0;          // idle frames in the pack
  int eatFrames_ = 0;       // eat loop frames (0: eats in its idle pose for now)
  int patFrames_ = 0, rollFrames_ = 0, bellyFrames_ = 0;
  int sleepFrames_ = 0, stirFrames_ = 0, wakeFrames_ = 0, medicineFrames_ = 0, excitedFrames_ = 0;
  int sickFrames_ = 0, sulkFrames_ = 0, plumpFrames_ = 0, wetFrames_ = 0;
  int runFrames_ = 0, carryFrames_ = 0, grabFrames_ = 0, dropFrames_ = 0, readyFrames_ = 0, skidFrames_ = 0,
      puffedFrames_ = 0;
  int poseFrames(BabyPose pose) const;  // its frame count (0: no art)
  static bool poseLoops(BabyPose pose);
  float dx_ = 0.0f;         // fetching: along the floor from its spot...
  int face_ = 1;            // ...and which way it faces
  Rect shownPlaced_{};      // where the screen last showed it
  int turnFrames_ = 0, carryTurnFrames_ = 0;
  static bool sideOn(BabyPose pose);
  // Drawn mirrored when facing left: the side-on poses, and eating (a missed treat to its left).
  static bool mirrors(BabyPose pose);
  bool mirroredNow() const;  // drawn mirrored this frame (a turn frame, or a mirroring pose facing left)
  static float poseFps(BabyPose pose);
  // Turning between side-on and its 3/4 facing: a few frames, each a turn picture and a mirror.
  struct TurnStep {
    int frame;
    bool mirrored;
  };
  TurnStep turn_[3] = {};
  int turnLen_ = 0;
  float turnT_ = 0.0f;
  bool turnCarry_ = false;
  bool lastSide_ = false, lastCarry_ = false;
  int lastFace_ = 1;
  void queueTurn(bool fromSide, int fromFace, bool toSide, int toFace, bool carry);
  bool turning() const { return turnLen_ > 0 && turnT_ < static_cast<float>(turnLen_); }
  bool blinkLayer(char* out, size_t n) const;  // the current pose's blink layer (ready, puffed)
  BabyMood mood_ = BabyMood::Normal;
  bool sick_ = false;
  float moodT_ = 0.0f;      // position in the sick or sulk loop, in frames
  float sulkPeekIn_ = 4.0f; // seconds of back-turned breathing before the next peek
  int moodFrames() const;   // the mood's loop length (0: no art, or not showing now)
  bool moodLoop(char* out, size_t n, bool blink) const;  // the mood's picture, if it shows
  float sleepT_ = 0.0f;               // position in the sleep loop, in frames
  BabyPose once_ = BabyPose::Idle;    // Stir or Wake playing through (Idle: none)
  float onceT_ = 0.0f;
  bool hasZz_ = false;
  int zzX_ = 0, zzY_ = 0;
  float roll_ = 0.0f;       // the Roll pose's progress
  Rect head_{};
  bool hasCatch_ = false, hasBonk_ = false;
  BabyPose pose_ = BabyPose::Idle;
  float poseT_ = 0.0f;      // position in the pose's loop, in frames
  fx::Spring squash_{0.0f, 5.0f, 0.35f};
  bool squashing_ = false;  // was squashed last frame: redraw once more as it settles
  float x_ = 160.0f;        // anchor on screen: the home's nest
  float yAwake_ = 206.0f;   // standing on the floor
  float yInBed_ = 206.0f;   // asleep in its bed
  float shadowHalfW_ = 40.0f;
  // Hopping into or out of bed: from one height to the other over kHopS, arcing up in between.
  bool started_ = false;    // the first update places it without a hop (booting into bed)
  float hopT_ = 1.0f;       // 0 .. 1 through the hop (1: not hopping)
  static constexpr float kDropS = 0.28f;  // dropIn: the fall's length
  float dropT_ = kDropS;    // time into it (kDropS: not dropping)
  float hopFrom_ = 206.0f, hopTo_ = 206.0f;
  bool hopping_ = false;    // was hopping last frame: redraw once more as it lands
  Rect bounds_{};           // every idle frame and blink layer, plus the shadow

  float t_ = 0.0f;          // position in the idle loop, in frames
  int frame_ = 0;
  bool asleep_ = false;
  bool settling_ = false;   // in bed, being rocked to sleep
  float droop_ = 0.0f;
  bool inBed_ = false;      // asleep or settling
  bool inTub_ = false;
  float shake_ = -1.0f;
  float glow_ = 0.0f, scaleX_ = 1.0f, scaleY_ = 1.0f;
  int shownGlow_ = 0;
  Rect shownStretch_{};  // the stretched box last drawn (empty: drawn as is)
  int glowLevel() const;
  const Image* art(const char* name);  // lit, or glowing while it glows
  float hopTarget_ = 0.0f;  // where its feet are heading (in bed, in the tub, on the floor)
  bool blink_ = false;
  float blinkIn_ = 1.5f;    // seconds until the next blink
  float blinkLeft_ = 0.0f;  // seconds the current blink still holds
  fx::Rng rng_{0xB1A4u};    // blink timing (seeded: the preview recorder stays repeatable)

  uint32_t shownFrame_ = 0;     // what the screen last showed, to redraw only on a change
  bool shownBlink_ = false;

  float groundY() const;    // where its feet are (or are heading), under any hop
  float hopLift() const;    // how high in the air it is
};

}  // namespace petcore
