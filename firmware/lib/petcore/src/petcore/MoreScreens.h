#pragma once
// The More slot's screens (docs/design.md, "Shop" and "Awards book"): the care panel's sixth
// slot opens a small menu of Shop, Book and Options, each taking the whole screen.
//
// - Shop: a list (icon, name, price with a coin). A/C move, B buys after a check ("Buy for 4?",
//   B yes, A no). Bought: coins fly from the counter to the item, which bounces, with a snap and
//   a sparkle. Too few coins: the price and counter shake, "Need N more", a gentle sound. Owned
//   toys and skins show a tick badge where the price was; treats show how many are in the tin.
// - Book: one big sticker beside the page's six thumbnails; A/C turn pages, a tap on a thumbnail
//   picks it. Not yet earned: a grey silhouette; secret ones a "?" on a dark disc.
// - Options: sound (loud, quiet, off), screen brightness, the home skin worn, credits.
//
// Every screen has a Back: the last stop of A/C (the arrow in the header lights up), or a tap
// on the header. Left alone for kMoreIdleS it closes. Presentation and input only: buying and
// skins go through Simulation, options into Settings; App saves and applies them.

#include <vector>

#include "petcore/Awards.h"
#include "petcore/HomeView.h"
#include "petcore/Platform.h"
#include "petcore/Settings.h"
#include "petcore/Shop.h"
#include "petcore/Simulation.h"
#include "petcore/Sounds.h"

namespace petcore {

class MoreScreens {
 public:
  enum class Page { Closed, Menu, Shop, Book, Options };
  enum class Result { None, Closed, PetChanged, SettingsChanged, OpenCredits };
  static constexpr int kMenuCount = 3;     // Shop, Book, Options
  static constexpr int kOptionCount = 4;   // Sound, Screen, Home, Credits
  static constexpr int kShopRows = 5;      // rows on screen at once
  static constexpr int kBookPages = (kStickerCount + kStickersPerPage - 1) / kStickersPerPage;
  static constexpr float kIdleS = 40.0f;

  MoreScreens(Display& display, HomeView& home, SoundBank& sfx);

  void open();
  void close() { page_ = Page::Closed; }
  bool isOpen() const { return page_ != Page::Closed; }
  Page page() const { return page_; }
  int selected() const { return selected_; }  // on Menu, Shop and Options; == count: Back
  bool confirming() const { return confirming_; }
  int bookPage() const { return bookPage_; }
  int bookPick() const { return bookPick_; }  // the sticker shown big (0..kStickerCount-1)

  Result input(const InputFrame& in, Simulation& sim, Settings& settings);
  bool update(float dt);  // true when it just closed itself (left alone for kIdleS)
  bool takeRedraw() {  // the whole screen is drawn again whenever anything on it moved
    const bool r = redraw_;
    redraw_ = false;
    return r;
  }
  void render(const Simulation& sim, const Settings& settings);

 private:
  int count() const;  // stops for A/C on this page, Back not included
  void go(Page page);
  void back();
  void move(int step);
  Result choose(Simulation& sim, Settings& settings);
  Result buy(Simulation& sim);
  void nope();

  void header(const char* title, uint16_t band, uint16_t ink, int coins, float shake);
  void renderMenu();
  void renderShop(const Simulation& sim);
  void renderBook(const Simulation& sim);
  void renderOptions(const Simulation& sim, const Settings& settings);
  void itemIcon(int item, int cx, int cy, int half);
  void sticker(int index, bool big, bool earned, int cx, int cy);

  Display& display_;
  HomeView& home_;
  SoundBank& sfx_;
  Page page_ = Page::Closed;
  int selected_ = 0;
  int shopTop_ = 0;
  bool confirming_ = false;
  int bookPage_ = 0, bookPick_ = 0;
  float idleS_ = 0.0f;
  float boughtS_ = -1.0f;   // time since a purchase (its coin fly and bounce), -1: none
  float poorS_ = -1.0f;     // time since a "need N more" (its shake), -1: none
  int poorNeed_ = 0;
  const char* note_ = nullptr;  // a short line under the list ("Tin full", "Owned")
  float noteS_ = 0.0f;
  bool sparklePending_ = false;
  bool redraw_ = false;
  std::vector<uint16_t> silhouette_;  // a sticker's mask in grey, for slots not yet earned
};

}  // namespace petcore
