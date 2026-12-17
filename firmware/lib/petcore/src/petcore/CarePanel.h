#pragma once
// The care panel (docs/design.md, "Needs you can see (slice 6)"): one place to see how the pet is
// and to look after it. A, B or a tap on the clock slides it up: a cream tray floating over the
// bottom of the room (ink rim, rounded, a soft shadow; #44, decided 2026-12-17), six slots,
// Feed, Treat, Pet, Sleep, Bath and More (the shop, the sticker book and options; MoreScreens). Four are meters that fill with colour as the need is met (a bone,
// a heart, a moon, bubbles) and flash when low; Treat shows today's stash. The selected slot sits
// up on a pad with its name underneath, so it works for a player who can't read yet. Tap a slot,
// or move with A/C and choose with B; it opens on the most urgent need, so B straight away does
// the right thing. A tap elsewhere closes it, and it tucks itself away when left alone.

#include "petcore/Pill.h"
#include "petcore/Dirty.h"
#include "petcore/HomeView.h"
#include "petcore/Needs.h"
#include "petcore/Platform.h"
#include "petcore/Sounds.h"

namespace petcore {

constexpr int kCareCount = 6;  // Feed, Treat, Pet, Sleep, Bath, More (App's Action order)
constexpr int kMoreSlot = 5;
constexpr int kTreatSlot = 1;  // Medicine takes its place while the pet is sick
constexpr int kSleepSlot = 3;  // flashing, and opened on, once a sick pet has had its medicine
constexpr int kPanelY = 193;   // the tray's top edge when it's up
constexpr int kPanelH = 40;
constexpr int kTrayX = 4;      // its margin from the screen's sides

const char* careLabel(int slot);
int careNeed(int slot);  // the need a slot's meter shows (-1: Treat, which has no meter)

// The choosing rules on their own (no drawing), so they're unit-tested (test_care).
class CareMenu {
 public:
  // Up, on the most urgent need; on Medicine (in the Treat slot) when it's sick and not dosed yet,
  // on Sleep once it is (its cure is a sleep).
  void open(const Needs& needs, bool medicineDue = false, bool bedDue = false);
  void close() { open_ = false; }
  bool isOpen() const { return open_; }
  int selected() const { return selected_; }
  void move(int step);  // A/C: one slot along, wrapping round
  void poke() { idleS_ = 0.0f; }  // something was pressed: stay up
  // Returns true when it just tucked itself away (left alone for kCareIdleS).
  bool update(float dt);
  static int urgent(const Needs& needs);  // the slot of the lowest need (ties: the first)

 private:
  bool open_ = false;
  int selected_ = 0;
  float idleS_ = 0.0f;
};

class CarePanel {
 public:
  CarePanel(Display& display, HomeView& home, SoundBank& sfx);

  void open(const Needs& needs);
  void close();
  void move(int step);
  // While sick, the Treat slot is Medicine (flashing until it's been given). Set every frame.
  void setSick(bool sick, bool dosed) {
    sick_ = sick;
    medicineDue_ = sick && !dosed;
    bedDue_ = sick && dosed;
  }
  bool medicineShown() const { return sick_; }
  bool isOpen() const { return menu_.isOpen(); }
  int selected() const { return menu_.selected(); }
  int hit(int x, int y) const;  // the slot under a tap (-1: not on the panel, or not up yet)
  int slotX(int slot) const;    // a slot's centre, across the screen
  // A slot chosen: it bounces as the panel tucks away; the caller starts that care. Choosing Pet
  // shows "stroke me!" for a few seconds (stroking itself is by touch).
  void choose(int slot);
  Hint hint() const { return strokeHintS_ > 0.0f ? Hint{"Stroke me!"} : Hint{}; }
  void update(float dt, const Needs& needs);
  void addDirty(DirtyRects& d);
  void render(const Needs& needs, int treats);

 private:
  int panelY() const;

  Display& display_;
  HomeView& home_;
  SoundBank& sfx_;
  CareMenu menu_;
  float slide_ = 0.0f;  // 0 tucked away .. 1 up
  float t_ = 0.0f;
  bool flashOn_ = false;
  int pressed_ = -1;    // the slot just chosen, bouncing
  float pressS_ = 0.0f;
  float strokeHintS_ = 0.0f;
  bool dirty_ = true;   // something on it changed since the last frame
  int shownY_ = -1, shownSelected_ = -1;
  bool shownFlash_ = false;
  float shownLevels_[kNeedCount] = {};
  int shownTreats_ = -1;
  int treats_ = 0;
  Needs needs_{};
  bool sick_ = false, medicineDue_ = false, bedDue_ = false, shownSick_ = false;
};

}  // namespace petcore
