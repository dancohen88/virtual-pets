#include "petcore/TreatTin.h"

#include <cstdio>
#include <cstring>

#include "petcore/Icons.h"

namespace petcore {

namespace {
constexpr int kCellW = 68;   // one treat's cell inside the tin: four fit its 272 px inside
constexpr int kTinW = 304;   // the tin art's size (ui/tin, anchored at its centre)
constexpr int kTinY = 44;    // the tin's top edge
constexpr int kTinH = 116;
constexpr int kTinCY = kTinY + kTinH / 2;
constexpr int kLidDY = 74;   // the lifted lid's centre, above the tin's
constexpr int kPicHalf = 20; // a treat's picture: the shop's 40 px version

const uint16_t kInk = rgb565(29, 27, 43);
const uint16_t kEnamel = rgb565(228, 106, 90);
const uint16_t kLid = rgb565(201, 79, 79);
const uint16_t kInside = rgb565(255, 243, 214);
const uint16_t kPick = rgb565(255, 205, 120);
const uint16_t kPickInk = rgb565(60, 35, 20);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kDim = rgb565(200, 196, 216);
const char* const kSprite[kShopTreatCount] = {"ui/shop_cheese_md", "ui/shop_jerky_md", "ui/shop_cookie_md"};
const char* const kName[kShopTreatCount] = {"Cheese cube", "Chicken jerky", "Peanut cookie"};

int textW(const char* s, int size) { return static_cast<int>(std::strlen(s)) * 6 * size; }
void centred(Display& d, int cx, int y, const char* s, uint16_t c, int size) {
  d.drawText(cx - textW(s, size) / 2, y, s, c, size);
}
void drawCentred(Display& d, const Image& img, int cx, int cy) {
  d.drawImage(img.pixels.data(), img.w, img.h, static_cast<float>(cx), static_cast<float>(cy), img.w * 0.5f,
              img.h * 0.5f);
}
}  // namespace

bool TreatTin::worthOpening(const int (&tin)[kShopTreatCount]) {
  for (int t : tin)
    if (t > 0) return true;
  return false;
}

void TreatTin::open(int biscuits, const int (&tin)[kShopTreatCount]) {
  n_ = 0;
  if (biscuits > 0) {
    choice_[n_] = kBiscuitChoice;
    left_[n_++] = biscuits;
  }
  for (int s = 0; s < kShopTreatCount; ++s) {
    if (tin[s] <= 0) continue;
    choice_[n_] = s;
    left_[n_++] = tin[s];
  }
  selected_ = 0;
  idleS_ = 0.0f;
  open_ = n_ > 0;
  redraw_ = true;
  if (open_) sfx_.play("strip_open", kChChime, 1.0f, true);
}

int TreatTin::width() const { return home_.plain("ui/tin") ? kTinW : n_ * kCellW + 32; }
int TreatTin::cellX(int i) const { return display_.width() / 2 - (n_ - 1) * kCellW / 2 + i * kCellW; }
int TreatTin::cellY() const { return kTinCY - 22; }

void TreatTin::move(int step) {
  const int stops = n_ + 1;  // the treats, then Back
  selected_ = (selected_ + step + stops) % stops;
  sfx_.play("strip_move", kChChime, 1.0f, true);
  redraw_ = true;
}

TreatTin::Result TreatTin::pick(int i) {
  picked_ = choice_[i];
  open_ = false;
  sfx_.play("pop", kChEffect, 1.0f, true);
  return Result::Picked;
}

TreatTin::Result TreatTin::input(const InputFrame& in) {
  if (!open_) return Result::None;
  if (in.a || in.b || in.c || in.tapped) idleS_ = 0.0f;
  if (in.a) move(-1);
  if (in.c) move(1);
  if (in.b) {
    if (selected_ < n_) return pick(selected_);
    open_ = false;  // Back
    return Result::Closed;
  }
  if (in.tapped) {
    const int left = (display_.width() - width()) / 2;
    if (in.tapY >= kTinY && in.tapY < kTinY + kTinH && in.tapX >= left && in.tapX < left + width()) {
      const int from = cellX(0) - kCellW / 2;
      const int i = in.tapX >= from ? (in.tapX - from) / kCellW : -1;
      if (i >= 0 && i < n_) return pick(i);
      return Result::None;
    }
    open_ = false;  // a tap off the tin puts it away
    return Result::Closed;
  }
  return Result::None;
}

bool TreatTin::update(float dt) {
  if (!open_) return false;
  if ((idleS_ += dt) >= kIdleS) {
    open_ = false;
    return true;
  }
  return false;
}

void TreatTin::render() {
  Display& d = display_;
  const int W = d.width(), H = d.height();
  d.shadeEllipse(W / 2, H / 2, W * 3 / 4, H * 5 / 6, 0.45f);  // the room dimmed behind
  const int w = width(), x = (W - w) / 2, cx = W / 2;

  // The lid, lifted off, and the tin.
  if (const Image* lid = home_.plain("ui/tin_lid")) {
    drawCentred(d, *lid, cx, kTinCY - kLidDY);
    centred(d, cx, kTinCY - kLidDY - 3, "TREAT TIN", kInside, 1);
  } else {
    d.fillRect(x + 10, kTinY - 26, w - 20, 22, kInk);
    d.fillRect(x + 12, kTinY - 24, w - 24, 18, kLid);
    centred(d, cx, kTinY - 20, "TREAT TIN", kInside, 1);
  }
  if (const Image* tin = home_.plain("ui/tin")) {
    drawCentred(d, *tin, cx, kTinCY);
  } else {
    d.fillRect(x, kTinY, w, kTinH, kInk);
    d.fillRect(x + 3, kTinY + 3, w - 6, kTinH - 6, kEnamel);
    d.fillRect(x + 10, kTinY + 10, w - 20, kTinH - 20, kInside);
  }

  // Each treat: the chosen one on a highlight; its picture and how many are left.
  for (int i = 0; i < n_; ++i) {
    const int tx = cellX(i);
    if (i == selected_) {
      d.fillRect(tx - 32, kTinCY - 44, 64, 70, kPickInk);  // within the tin's clear inside
      d.fillRect(tx - 30, kTinCY - 42, 60, 66, kPick);
    }
    const int c = choice_[i];
    const Image* img = c == kBiscuitChoice ? nullptr : home_.plain(kSprite[c]);
    if (img) {
      drawCentred(d, *img, tx, cellY());
    } else if (c == kBiscuitChoice) {
      drawIcon(d, home_, Icon::Biscuit, tx, cellY(), 20, false, i == selected_ ? kPick : kInside);
    } else {
      d.fillEllipse(tx, cellY(), kPicHalf - 8, kPicHalf - 12, kPickInk);
    }
    char count[6];
    std::snprintf(count, sizeof count, "x%d", left_[i]);
    centred(d, tx, kTinCY + 6, count, kPickInk, 2);
  }

  // What's chosen, and what B does.
  const bool back = selected_ >= n_;
  const int c = back ? 0 : choice_[selected_];
  centred(d, cx, kTinY + kTinH + 10, back ? "Back" : c == kBiscuitChoice ? "Biscuit" : kName[c], kWhite, 2);
  centred(d, cx, kTinY + kTinH + 32, back ? "B: put it away" : "B: throw it", kDim, 2);
}

}  // namespace petcore
