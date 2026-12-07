#include "petcore/MoreScreens.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "petcore/StickerArt.h"
#include "petcore/Tuning.h"

namespace petcore {

namespace {
constexpr int kW = 320, kH = 240;
constexpr int kHeaderH = 26;
constexpr int kRowH = 33, kRowTop = 30;             // the shop's rows
constexpr int kOptRowH = 42, kOptRowTop = 34;       // the options' rows
constexpr int kTileX = 8, kTileStep = 104, kTileW = 96, kTileY = 40, kTileH = 150;
constexpr float kPi = 3.14159265f;

// The palette of the true-size mockups (art/shop/template.html).
const uint16_t kBg = rgb565(29, 27, 43);
const uint16_t kPanel = rgb565(42, 40, 64);
const uint16_t kRowSel = rgb565(59, 56, 82);
const uint16_t kGreen = rgb565(108, 195, 160);
const uint16_t kGreenInk = rgb565(31, 92, 69);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kRed = rgb565(255, 138, 122);
const uint16_t kDim = rgb565(142, 138, 160);
const uint16_t kGold = rgb565(242, 184, 75);
const uint16_t kGoldDark = rgb565(176, 122, 24);
const uint16_t kDark = rgb565(42, 34, 48);
const uint16_t kGrey = rgb565(92, 90, 110);
const uint16_t kBlue = rgb565(127, 176, 224);
const uint16_t kBlueInk = rgb565(31, 60, 92);
const uint16_t kMenuInk = rgb565(92, 58, 16);

const char* const kMenuLabels[MoreScreens::kMenuCount] = {"Shop", "Book", "Options"};
const char* const kVolumeNames[kVolumeCount] = {"Loud", "Quiet", "Off"};
const char* const kBrightNames[kBrightnessSteps] = {"Dim", "Normal", "Bright"};
const char* const kItemSprite[kShopItemCount] = {"cheese", "jerky", "cookie", "squeaky", "rope", "skin1", "skin2"};

float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
int textW(const char* s, int size) { return static_cast<int>(std::strlen(s)) * 6 * size; }

void centred(Display& d, int cx, int y, const char* s, uint16_t c, int size = 2) {
  d.drawText(cx - textW(s, size) / 2, y, s, c, size);
}

// A coin of radius about r: the art (the small one 1:1 for prices and the counter, the big one
// scaled), else drawn.
void coin(Display& d, HomeView& home, int x, int y, int r) {
  if (const Image* img = home.plain(r <= 9 ? "ui/coin_sm" : "ui/coin")) {
    const float k = r <= 9 ? 1.0f : 2.0f * r / static_cast<float>(img->w);
    d.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(x), static_cast<float>(y), img->w * 0.5f,
                img->h * 0.5f, 0.0f, k, k);
    return;
  }
  d.fillEllipse(x, y, r, r, kDark);
  d.fillEllipse(x, y, r - 2, r - 2, kGold);
  d.fillEllipse(x, y, r - 4, r - 4, kGoldDark);
  d.fillEllipse(x, y, r - 5, r - 5, kGold);
}

void tick(Display& d, int cx, int cy) {  // the green badge an owned item shows where its price was
  d.fillEllipse(cx, cy, 10, 10, kDark);
  d.fillEllipse(cx, cy, 8, 8, kGreen);
  for (int o = -1; o <= 1; ++o) {
    d.drawLine(cx - 4, cy + o, cx - 1, cy + 3 + o, kBg);
    d.drawLine(cx - 1, cy + 3 + o, cx + 5, cy - 4 + o, kBg);
  }
}

float shakeDx(float t) { return t < 0.0f ? 0.0f : std::sin(t * 40.0f) * 4.0f * (1.0f - t); }
}  // namespace

MoreScreens::MoreScreens(Display& display, HomeView& home, SoundBank& sfx)
    : display_(display), home_(home), sfx_(sfx) {}

void MoreScreens::open() {
  go(Page::Menu);
  selected_ = 0;
  idleS_ = 0.0f;
}

int MoreScreens::count() const {
  switch (page_) {
    case Page::Menu: return kMenuCount;
    case Page::Shop: return kShopItemCount;
    case Page::Options: return kOptionCount;
    default: return 0;
  }
}

void MoreScreens::go(Page page) {
  page_ = page;
  selected_ = 0;
  shopTop_ = 0;
  confirming_ = false;
  boughtS_ = poorS_ = -1.0f;
  note_ = nullptr;
  sparklePending_ = false;
  redraw_ = true;
}

void MoreScreens::back() {
  sfx_.play("card_up", kChChime, 1.0f, true);
  if (page_ == Page::Menu) {
    close();
    return;
  }
  const int from = page_ == Page::Shop ? 0 : page_ == Page::Book ? 1 : 2;
  go(Page::Menu);
  selected_ = from;
}

void MoreScreens::move(int step) {
  const int n = count() + 1;  // Back is the last stop
  selected_ = ((selected_ + step) % n + n) % n;
  if (page_ == Page::Shop && selected_ < kShopItemCount) {  // keep the selection in view
    if (selected_ < shopTop_) shopTop_ = selected_;
    if (selected_ >= shopTop_ + kShopRows) shopTop_ = selected_ - kShopRows + 1;
  }
  poorS_ = -1.0f;
  note_ = nullptr;
  sfx_.play("strip_move", kChChime, 1.0f, true);
  redraw_ = true;
}

void MoreScreens::nope() { sfx_.play("cant_afford", kChEffect, 1.0f, true, 330, 120); }

MoreScreens::Result MoreScreens::input(const InputFrame& in, Simulation& sim, Settings& settings) {
  if (!isOpen()) return Result::None;
  if (in.a || in.b || in.c || in.tapped) idleS_ = 0.0f;

  if (confirming_) {  // "Buy for 4?": B yes, A (or a tap) no
    if (in.b) return buy(sim);
    if (in.a || in.tapped) {
      confirming_ = false;
      sfx_.play("strip_move", kChChime, 1.0f, true);
      redraw_ = true;
    }
    return Result::None;
  }
  if (in.tapped && in.tapY < kHeaderH) {  // the header is a way back from everywhere
    back();
    return isOpen() ? Result::None : Result::Closed;
  }

  if (page_ == Page::Book) {
    if (in.b) {
      back();
      return Result::None;
    }
    if (in.a || in.c) {
      bookPage_ = (bookPage_ + (in.c ? 1 : kBookPages - 1)) % kBookPages;
      bookPick_ = bookPage_ * kStickersPerPage;
      sfx_.play("page_turn", kChEffect, 1.0f, true);
      redraw_ = true;
    }
    if (in.tapped && in.tapX >= 164) {  // a thumbnail: show it big
      const int col = (in.tapX - 164) / 76, row = (in.tapY - kRowTop) / 50;
      const int i = bookPage_ * kStickersPerPage + row * 2 + col;
      if (row >= 0 && row < 3 && col < 2 && i < kStickerCount) {
        bookPick_ = i;
        sfx_.play("strip_move", kChChime, 1.0f, true);
        redraw_ = true;
      }
    }
    return Result::None;
  }

  if (in.a) move(-1);
  if (in.c) move(1);
  if (in.tapped) {  // a tap on a tile or row chooses it
    int hit = -1;
    if (page_ == Page::Menu && in.tapY >= kTileY && in.tapY < kTileY + kTileH) {
      const int i = (in.tapX - kTileX) / kTileStep;
      if (in.tapX >= kTileX && i < kMenuCount) hit = i;
    } else if (page_ == Page::Shop && in.tapY >= kRowTop) {
      const int r = (in.tapY - kRowTop) / kRowH;
      if (r < kShopRows && shopTop_ + r < kShopItemCount) hit = shopTop_ + r;
    } else if (page_ == Page::Options && in.tapY >= kOptRowTop) {
      const int r = (in.tapY - kOptRowTop) / kOptRowH;
      if (r < kOptionCount) hit = r;
    }
    if (hit < 0) return Result::None;
    selected_ = hit;
    redraw_ = true;
    return choose(sim, settings);
  }
  if (in.b) return choose(sim, settings);
  return Result::None;
}

MoreScreens::Result MoreScreens::choose(Simulation& sim, Settings& settings) {
  redraw_ = true;
  if (selected_ == count()) {
    back();
    return isOpen() ? Result::None : Result::Closed;
  }
  switch (page_) {
    case Page::Menu:
      sfx_.play("meter_tap", kChChime, 1.0f, true);
      go(selected_ == 0 ? Page::Shop : selected_ == 1 ? Page::Book : Page::Options);
      if (page_ == Page::Book) bookPage_ = bookPick_ = 0;
      return Result::None;
    case Page::Shop: {
      const ShopItem item = static_cast<ShopItem>(selected_);
      const ItemInfo& info = itemInfo(item);
      const Inventory& inv = sim.state().inventory;
      if (!inv.canAdd(item)) {
        note_ = info.kind == ItemKind::Treat ? "Tin full" : "Owned";
        noteS_ = 1.5f;
        nope();
      } else if (sim.state().coins < info.price) {
        poorS_ = 0.0f;
        poorNeed_ = info.price - sim.state().coins;
        nope();
      } else {
        confirming_ = true;
        sfx_.play("pop", kChEffect, 1.0f, true);
      }
      return Result::None;
    }
    case Page::Options:
      switch (selected_) {
        case 0:
          settings.volume = static_cast<Volume>((static_cast<int>(settings.volume) + 1) % kVolumeCount);
          sfx_.play("meter_tap", kChChime, 1.0f, true);
          return Result::SettingsChanged;
        case 1:
          settings.brightness = (settings.brightness + 1) % kBrightnessSteps;
          sfx_.play("meter_tap", kChChime, 1.0f, true);
          return Result::SettingsChanged;
        case 2: {  // the next owned skin, then back to the home as it came
          const Inventory& inv = sim.state().inventory;
          int next = inv.skinWorn + 1;
          while (next < kShopSkinCount && !inv.skins[next]) ++next;
          if (next >= kShopSkinCount) next = -1;
          if (next == inv.skinWorn) {
            note_ = "Buy one in the shop";
            noteS_ = 1.5f;
            nope();
            return Result::None;
          }
          sim.wearSkin(next);
          sfx_.play("meter_tap", kChChime, 1.0f, true);
          return Result::PetChanged;
        }
        default:
          close();
          return Result::OpenCredits;
      }
    default: return Result::None;
  }
}

MoreScreens::Result MoreScreens::buy(Simulation& sim) {
  confirming_ = false;
  redraw_ = true;
  if (!sim.buy(static_cast<ShopItem>(selected_))) {  // can't happen after the check, but be safe
    nope();
    return Result::None;
  }
  boughtS_ = 0.0f;
  sparklePending_ = true;
  sfx_.play("snap", kChEffect, 1.0f, true);
  return Result::PetChanged;
}

bool MoreScreens::update(float dt) {
  if (!isOpen()) return false;
  if ((idleS_ += dt) >= kIdleS) {  // left alone: back to the room
    close();
    return true;
  }
  if (boughtS_ >= 0.0f) {
    boughtS_ += dt;
    if (sparklePending_ && boughtS_ >= 0.45f) {
      sfx_.play("sparkle", kChChime, 1.0f, true);
      sparklePending_ = false;
    }
    if (boughtS_ > 1.4f) boughtS_ = -1.0f;
    redraw_ = true;
  }
  if (poorS_ >= 0.0f) {
    poorS_ += dt;
    if (poorS_ > 2.0f) poorS_ = -1.0f;  // the shake is over by 0.7 s; the words linger
    redraw_ = true;
  }
  if (note_ && (noteS_ -= dt) <= 0.0f) {
    note_ = nullptr;
    redraw_ = true;
  }
  return false;
}

// ---------------------------------------------------------------- drawing
void MoreScreens::render(const Simulation& sim, const Settings& settings) {
  switch (page_) {
    case Page::Menu: renderMenu(); break;
    case Page::Shop: renderShop(sim); break;
    case Page::Book: renderBook(sim); break;
    case Page::Options: renderOptions(sim, settings); break;
    case Page::Closed: break;
  }
}

void MoreScreens::header(const char* title, uint16_t band, uint16_t ink, int coins, float shake) {
  Display& d = display_;
  d.fillRect(0, 0, kW, kH, kBg);
  d.fillRect(0, 0, kW, kHeaderH, band);
  const bool onBack = page_ != Page::Book && selected_ == count();
  if (onBack) {  // Back is selected: the arrow lights up
    d.fillEllipse(14, 13, 12, 11, kDark);
    d.fillEllipse(14, 13, 10, 9, kWhite);
  }
  d.fillTriangle(8, 13, 17, 6, 17, 20, onBack ? kDark : ink);
  d.drawText(30, 5, title, ink, 2);
  if (coins < 0) return;
  const int dx = static_cast<int>(shakeDx(shake));
  d.fillRect(kW - 82 + dx, 3, 70, 20, ink);
  d.fillEllipse(kW - 82 + dx, 13, 10, 10, ink);
  d.fillEllipse(kW - 12 + dx, 13, 10, 10, ink);
  coin(d, home_, kW - 80 + dx, 13, 8);
  char s[12];
  std::snprintf(s, sizeof s, "%d", coins);
  d.drawText(kW - 10 + dx - textW(s, 2), 5, s, kWhite, 2);
}

void MoreScreens::renderMenu() {
  Display& d = display_;
  header("More", kGold, kMenuInk, -1, -1.0f);
  for (int i = 0; i < kMenuCount; ++i) {
    const int x = kTileX + i * kTileStep, cx = x + kTileW / 2, cy = kTileY + 58;
    const bool sel = i == selected_;
    if (sel) d.fillRect(x - 2, kTileY - 2, kTileW + 4, kTileH + 4, kGreen);
    d.fillRect(x, kTileY, kTileW, kTileH, sel ? kRowSel : kPanel);
    if (i == 0) {
      coin(d, home_, cx + 8, cy + 8, 18);
      coin(d, home_, cx - 8, cy - 6, 18);
    } else if (i == 1) {
      drawAlbum(d, home_, cx, cy, 2.0f);
    } else {  // a cog
      for (int t = 0; t < 8; ++t) {
        const float a = t * kPi / 4.0f;
        const int tx = cx + static_cast<int>(std::cos(a) * 20.0f), ty = cy + static_cast<int>(std::sin(a) * 20.0f);
        d.fillEllipse(tx, ty, 6, 6, kDim);
      }
      d.fillEllipse(cx, cy, 20, 20, kDim);
      d.fillEllipse(cx, cy, 8, 8, sel ? kRowSel : kPanel);
    }
    centred(d, cx, kTileY + kTileH - 30, kMenuLabels[i], kWhite);
  }
  centred(d, kW / 2, 216, selected_ == kMenuCount ? "B: back" : "B: open", kDim);
}

void MoreScreens::itemIcon(int item, int cx, int cy, int half) {
  Display& d = display_;
  char name[24];
  std::snprintf(name, sizeof name, "ui/shop_%s_sm", kItemSprite[item]);  // list rows: drawn near 1:1
  const Image* img = half <= 16 ? home_.plain(name) : nullptr;
  if (!img) {
    std::snprintf(name, sizeof name, "ui/shop_%s", kItemSprite[item]);
    img = home_.plain(name);
  }
  if (img) {  // the art, scaled to fit the box
    const float k = 2.0f * half / static_cast<float>(img->w > img->h ? img->w : img->h);
    d.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(cx), static_cast<float>(cy),
                img->w * 0.5f, img->h * 0.5f, 0.0f, k, k);
    return;
  }
  const int h = half;  // stand-ins until the icons are drawn
  switch (static_cast<ShopItem>(item)) {
    case ShopItem::CheeseCube:
      d.fillTriangle(cx - h, cy + h * 2 / 3, cx + h, cy + h * 2 / 3, cx + h / 2, cy - h * 2 / 3, kDark);
      d.fillTriangle(cx - h + 3, cy + h * 2 / 3 - 2, cx + h - 2, cy + h * 2 / 3 - 2, cx + h / 2, cy - h * 2 / 3 + 3,
                     rgb565(250, 214, 92));
      break;
    case ShopItem::ChickenJerky:
      d.fillRect(cx - h, cy - h / 3, 2 * h, h * 2 / 3, kDark);
      d.fillRect(cx - h + 2, cy - h / 3 + 2, 2 * h - 4, h * 2 / 3 - 4, rgb565(170, 90, 60));
      break;
    case ShopItem::PeanutCookie:
      d.fillEllipse(cx, cy, h, h, kDark);
      d.fillEllipse(cx, cy, h - 2, h - 2, rgb565(217, 160, 102));
      d.fillEllipse(cx - h / 3, cy - h / 4, 2, 2, kGoldDark);
      d.fillEllipse(cx + h / 3, cy + h / 5, 2, 2, kGoldDark);
      break;
    case ShopItem::SqueakyToy:
      d.fillEllipse(cx, cy, h, h * 3 / 4, kDark);
      d.fillEllipse(cx, cy, h - 2, h * 3 / 4 - 2, rgb565(232, 106, 138));
      break;
    case ShopItem::Rope:
      d.fillRect(cx - h, cy - 3, 2 * h, 6, rgb565(127, 176, 224));
      d.fillEllipse(cx - h, cy, 5, 5, kWhite);
      d.fillEllipse(cx + h, cy, 5, 5, kWhite);
      break;
    default:  // a home skin: a little room
      d.fillRect(cx - h, cy - h * 3 / 4, 2 * h, h * 3 / 2, kDark);
      d.fillRect(cx - h + 2, cy - h * 3 / 4 + 2, 2 * h - 4, h * 3 / 2 - 4,
                 item == static_cast<int>(ShopItem::Skin1) ? rgb565(160, 200, 150) : rgb565(200, 170, 220));
      d.fillRect(cx - h / 3, cy - h / 2, h * 2 / 3, h / 2, kBlue);
      break;
  }
}

void MoreScreens::renderShop(const Simulation& sim) {
  Display& d = display_;
  const PetState& pet = sim.state();
  const float shake = poorS_ >= 0.0f && poorS_ < 0.7f ? poorS_ / 0.7f : -1.0f;
  header("Shop", kGreen, kGreenInk, pet.coins, shake);
  for (int r = 0; r < kShopRows; ++r) {
    const int n = shopTop_ + r, y = kRowTop + r * kRowH;
    if (n >= kShopItemCount) break;
    const ItemInfo& info = kCatalogue[n];
    if (n == selected_) {
      d.fillRect(4, y, kW - 8, kRowH - 3, kGreen);
      d.fillRect(6, y + 2, kW - 12, kRowH - 7, kRowSel);
    }
    float k = 1.0f;
    if (n == selected_ && boughtS_ >= 0.0f) k += 0.25f * std::sin(kPi * clamp01((boughtS_ - 0.5f) / 0.45f));
    itemIcon(n, 24, y + 15, static_cast<int>(12.0f * k + 0.5f));
    if (info.kind == ItemKind::Treat && pet.inventory.treats[info.slot] > 0) {  // how many in the tin
      char x[6];
      std::snprintf(x, sizeof x, "x%d", pet.inventory.treats[info.slot]);
      d.fillRect(28, y + 16, 18, 12, kGold);
      centred(d, 37, y + 18, x, kDark, 1);
    }
    d.drawText(50, y + 8, info.name, kWhite, 2);
    if (info.kind != ItemKind::Treat && pet.inventory.owns(static_cast<ShopItem>(n))) {
      tick(d, kW - 22, y + 15);
      continue;
    }
    char s[8];
    std::snprintf(s, sizeof s, "%d", info.price);
    const int dx = n == selected_ ? static_cast<int>(shakeDx(shake)) : 0;
    const int left = kW - 12 - textW(s, 2) - 18 + dx;
    coin(d, home_, left + 7, y + 15, 7);
    d.drawText(left + 18, y + 8, s, pet.coins >= info.price ? kWhite : kRed, 2);
  }
  if (shopTop_ > 0) centred(d, kW / 2, kRowTop - 3, "^", kDim, 1);
  if (shopTop_ + kShopRows < kShopItemCount) centred(d, kW / 2, kRowTop + kShopRows * kRowH, "v", kDim, 1);

  char line[24];
  const char* bottom = "B: buy";
  uint16_t colour = kDim;
  if (poorS_ >= 0.0f) {
    std::snprintf(line, sizeof line, "Need %d more", poorNeed_);
    bottom = line;
    colour = kRed;
  } else if (note_) {
    bottom = note_;
  } else if (selected_ == kShopItemCount) {
    bottom = "B: back";
  } else if (!pet.inventory.canAdd(static_cast<ShopItem>(selected_))) {
    bottom = kCatalogue[selected_].kind == ItemKind::Treat ? "Tin full" : "Owned";
    colour = kGreen;
  }
  centred(d, kW / 2, 216, bottom, colour);

  if (boughtS_ >= 0.0f && boughtS_ < 0.8f) {  // coins fly from the counter to the item
    const int toY = kRowTop + (selected_ - shopTop_) * kRowH + 15;
    for (int c = 0; c < 5; ++c) {
      const float p = clamp01((boughtS_ - c * 0.06f) / 0.5f);
      if (p <= 0.0f || p >= 1.0f) continue;
      const float x = (kW - 80) + (24 - (kW - 80)) * p;
      const float y = 13 + (toY - 13) * p - std::sin(p * kPi) * 30.0f;
      coin(d, home_, static_cast<int>(x), static_cast<int>(y), 7);
    }
  }

  if (confirming_) {  // the check
    d.shadeEllipse(kW / 2, kH / 2, 240, 200, 0.35f);
    d.fillRect(24, 32, 272, 176, kGreen);
    d.fillRect(26, 34, 268, 172, kPanel);
    itemIcon(selected_, kW / 2, 78, 34);
    const ItemInfo& info = kCatalogue[selected_];
    centred(d, kW / 2, 122, info.name, kWhite);
    char q[20];
    std::snprintf(q, sizeof q, "Buy for %d?", info.price);
    centred(d, kW / 2 + 10, 144, q, kGold);
    coin(d, home_, kW / 2 + 10 - textW(q, 2) / 2 - 12, 151, 7);
    d.fillRect(46, 170, 100, 26, kRowSel);
    centred(d, 96, 175, "A: No", rgb565(200, 196, 216));
    d.fillRect(174, 170, 100, 26, kGreen);
    centred(d, 224, 175, "B: Yes", kGreenInk);
  }
}

void MoreScreens::sticker(int index, bool big, bool earned, int cx, int cy) {
  drawSticker(display_, home_, index, big, earned, cx, cy, 1.0f, silhouette_);
}

void MoreScreens::renderBook(const Simulation& sim) {
  Display& d = display_;
  const AwardsBook& book = sim.state().awards;
  header("Stickers", kGold, kMenuInk, -1, -1.0f);
  char got[12];
  std::snprintf(got, sizeof got, "%d/%d", book.count(), kStickerCount);
  d.drawText(kW - 8 - textW(got, 2), 5, got, kMenuInk, 2);

  d.fillRect(6, kRowTop, 152, 152, kPanel);  // the big one
  sticker(bookPick_, true, book.has(static_cast<Sticker>(bookPick_)), 82, kRowTop + 72);
  for (int p = 0; p < kBookPages; ++p) {  // page pips
    const int px = 82 - (kBookPages - 1) * 6 + p * 12;
    d.fillEllipse(px, kRowTop + 146, 3, 3, p == bookPage_ ? kGold : kGrey);
  }
  for (int k = 0; k < kStickersPerPage; ++k) {  // the page's six
    const int i = bookPage_ * kStickersPerPage + k;
    if (i >= kStickerCount) break;
    const int x = 164 + (k % 2) * 76, y = kRowTop + (k / 2) * 50;
    if (i == bookPick_) {
      d.fillRect(x, y, 72, 48, kGreen);
      d.fillRect(x + 2, y + 2, 68, 44, kRowSel);
    }
    sticker(i, false, book.has(static_cast<Sticker>(i)), x + 36, y + 24);
  }
  const StickerInfo& info = kStickers[bookPick_];
  const bool earned = book.has(static_cast<Sticker>(bookPick_));
  const bool hidden = info.secret && !earned;
  centred(d, kW / 2, 190, hidden ? "???" : info.name, earned ? kWhite : kDim);
  centred(d, kW / 2, 214, hidden ? "A secret!" : info.hint, kDim);
}

void MoreScreens::renderOptions(const Simulation& sim, const Settings& settings) {
  Display& d = display_;
  header("Options", kBlue, kBlueInk, -1, -1.0f);
  const int worn = sim.state().inventory.skinWorn;
  char skin[16];
  std::snprintf(skin, sizeof skin, "Skin %d", worn + 1);
  const char* labels[kOptionCount] = {"Sound", "Screen", "Home", "Credits"};
  const char* values[kOptionCount] = {kVolumeNames[static_cast<int>(settings.volume)],
                                      kBrightNames[settings.brightness], worn < 0 ? "As it came" : skin, ">"};
  for (int r = 0; r < kOptionCount; ++r) {
    const int y = kOptRowTop + r * kOptRowH;
    if (r == selected_) {
      d.fillRect(4, y, kW - 8, kOptRowH - 6, kBlue);
      d.fillRect(6, y + 2, kW - 12, kOptRowH - 10, kRowSel);
    }
    d.drawText(16, y + 10, labels[r], kWhite, 2);
    d.drawText(kW - 16 - textW(values[r], 2), y + 10, values[r], kGold, 2);
  }
  const char* bottom = note_ ? note_ : selected_ == kOptionCount ? "B: back" : selected_ == 3 ? "B: open" : "B: change";
  centred(d, kW / 2, 216, bottom, kDim);
}

}  // namespace petcore
