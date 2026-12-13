#pragma once
// The treat tin (docs/design.md, "Giving a bought treat"; GitHub #21): with bought treats in the
// tin, B on Treat dims the room and the tin pops open in the middle with the daily biscuit (if any
// are left) and each bought treat in it, big, with how many. A/C move, B or a tap picks; the
// last stop of A/C is Back (B there, or a tap off the tin, puts it away). Left alone it closes.
// Presentation and input only: it says which treat was picked, and FeedScene throws it.
//
// Sprites: "ui/tin" (the open tin, anchored at its centre) and "ui/tin_lid" (the lifted lid,
// centred 74 px above it, "TREAT TIN" written on it); the treats are the shop's 40 px pictures
// ("ui/shop_<x>_md") and the biscuit icon, in 68 px cells. Without them it draws stand-ins.

#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Shop.h"
#include "petcore/Sounds.h"

namespace petcore {

constexpr int kBiscuitChoice = -1;  // what TreatTin picks for the daily biscuit (else a Shop.h slot)

class TreatTin {
 public:
  enum class Result { None, Closed, Picked };
  static constexpr int kMaxChoices = 1 + kShopTreatCount;
  static constexpr float kIdleS = 20.0f;

  TreatTin(Display& display, HomeView& home, SoundBank& sfx) : display_(display), home_(home), sfx_(sfx) {}

  // Is there anything to choose between? Only then does Treat open the tin (else: the biscuit).
  static bool worthOpening(const int (&tin)[kShopTreatCount]);
  void open(int biscuits, const int (&tin)[kShopTreatCount]);
  void close() { open_ = false; }
  bool isOpen() const { return open_; }
  int count() const { return n_; }             // treats on offer (Back not included)
  int selected() const { return selected_; }   // == count(): Back
  int choice(int i) const { return choice_[i]; }
  int picked() const { return picked_; }       // after Result::Picked: kBiscuitChoice or a slot

  Result input(const InputFrame& in);
  bool update(float dt);  // true when it just closed itself (left alone)
  bool takeRedraw() {
    const bool r = redraw_;
    redraw_ = false;
    return r;
  }
  void render();  // over the room as it is: dims it, then the tin

  // Where the tin's cells are (for taps, and the recorder): cell i's centre.
  int cellX(int i) const;
  int cellY() const;

 private:
  Result pick(int i);
  void move(int step);
  int width() const;

  Display& display_;
  HomeView& home_;
  SoundBank& sfx_;
  bool open_ = false, redraw_ = false;
  int n_ = 0, selected_ = 0, picked_ = kBiscuitChoice;
  int choice_[kMaxChoices] = {};
  int left_[kMaxChoices] = {};  // how many of each
  float idleS_ = 0.0f;
};

}  // namespace petcore
