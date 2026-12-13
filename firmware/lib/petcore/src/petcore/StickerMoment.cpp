#include "petcore/StickerMoment.h"

#include <cmath>
#include <cstring>

#include "petcore/Awards.h"
#include "petcore/StickerArt.h"

namespace petcore {

namespace {
constexpr float kPi = 3.14159265f;
constexpr int kCx = 160, kCy = 112;  // where the sticker shows
const uint16_t kRay = rgb565(255, 236, 170);
const uint16_t kBand = rgb565(42, 34, 48);
const uint16_t kGold = rgb565(242, 184, 75);
const uint16_t kWhite = rgb565(255, 255, 255);

float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
float easeInOut(float p) { return p * p * (3.0f - 2.0f * p); }

void centred(Display& d, int cx, int y, const char* s, uint16_t c, int size) {
  d.drawText(cx - static_cast<int>(std::strlen(s)) * 3 * size, y, s, c, size);
}

void star(Display& d, int x, int y, int r, uint16_t c) {  // a four-pointed sparkle
  d.fillTriangle(x - r, y, x + r, y, x, y - r * 2, c);
  d.fillTriangle(x - r, y, x + r, y, x, y + r * 2, c);
  d.fillTriangle(x, y - r, x, y + r, x - r * 2, y, c);
  d.fillTriangle(x, y - r, x, y + r, x + r * 2, y, c);
}
}  // namespace

StickerMoment::StickerMoment(Display& display, HomeView& home, SoundBank& sfx)
    : display_(display), home_(home), sfx_(sfx) {}

void StickerMoment::start(int sticker) {
  if (sticker < 0 || sticker >= kStickerCount) return;
  sticker_ = sticker;
  t_ = 0.0f;
  fanfare_ = sparkle_ = tick_ = false;
}

int StickerMoment::update(float dt) {
  if (!active()) return -1;
  t_ += dt;
  if (!fanfare_ && t_ >= kPopS) {
    sfx_.play("fanfare", kChEffect, 1.0f, true, 660, 200);
    fanfare_ = true;
  }
  if (!sparkle_ && t_ >= kPopS + 0.15f) {
    sfx_.play("sparkle", kChChime, 1.0f, true);
    sparkle_ = true;
  }
  if (!tick_ && t_ >= kLandS) {
    sfx_.play("strip_move", kChChime, 1.0f, true);
    tick_ = true;
  }
  if (t_ < kEndS) return -1;
  const int done = sticker_;
  sticker_ = -1;
  clearNext_ = true;
  return done;
}

void StickerMoment::addDirty(DirtyRects& d) {
  if (active() || clearNext_) d.addFull();
  clearNext_ = false;
}

void StickerMoment::render() {
  if (!active()) return;
  Display& d = display_;
  const int w = d.width(), h = d.height();
  // Dim the room: in over the first beat, back out as the sticker flies away.
  const float dim = t_ < kPopS ? t_ / kPopS : t_ < kFlyS ? 1.0f : 1.0f - clamp01((t_ - kFlyS) / (kLandS - kFlyS));
  if (dim > 0.0f) d.shadeEllipse(w / 2, h / 2, 240, 200, 1.0f - 0.55f * dim);

  if (t_ >= kPopS && t_ < kFlyS) {  // light rays, turning slowly
    const float spin = t_ * 0.6f;
    for (int k = 0; k < 12; ++k) {
      const float a0 = spin + k * kPi / 6.0f, a1 = a0 + kPi / 24.0f;  // thin: the room shows between
      d.fillTriangle(kCx, kCy, kCx + static_cast<int>(std::cos(a0) * 260.0f), kCy + static_cast<int>(std::sin(a0) * 260.0f),
                     kCx + static_cast<int>(std::cos(a1) * 260.0f), kCy + static_cast<int>(std::sin(a1) * 260.0f), kRay);
    }
  }

  // The album, from the pop on; it bounces when the sticker lands.
  if (t_ >= kPopS) {
    const float b = t_ >= kLandS ? std::sin(kPi * clamp01((t_ - kLandS) / 0.35f)) : 0.0f;
    drawAlbum(d, home_, kAlbumX, kAlbumY - static_cast<int>(b * 4.0f), 1.0f + 0.25f * b);
  }

  // The sticker: pops in with an overshoot, holds, then flies to the album, shrinking.
  if (t_ >= kPopS && t_ < kLandS) {
    float scale = 1.0f;
    int x = kCx, y = kCy;
    const float pop = clamp01((t_ - kPopS) / 0.35f);
    if (pop < 0.7f) scale = 1.15f * pop / 0.7f;
    else if (pop < 1.0f) scale = 1.15f - 0.15f * (pop - 0.7f) / 0.3f;
    if (t_ >= kFlyS) {
      const float p = easeInOut(clamp01((t_ - kFlyS) / (kLandS - kFlyS)));
      x = kCx + static_cast<int>((kAlbumX - kCx) * p);
      y = kCy + static_cast<int>((kAlbumY - kCy) * p) - static_cast<int>(std::sin(p * kPi) * 30.0f);
      scale = 1.0f - 0.88f * p;
    }
    drawSticker(d, home_, sticker_, true, true, x, y, scale, scratch_);
    if (t_ < kPopS + 1.0f) {  // sparkles burst outwards
      const float s = clamp01((t_ - kPopS) / 1.0f);
      for (int k = 0; k < 8; ++k) {
        const float a = k * kPi / 4.0f + 0.3f;
        const float r = 60.0f + 50.0f * s;
        const int sz = static_cast<int>(5.0f * (1.0f - s)) + 1;
        star(d, kCx + static_cast<int>(std::cos(a) * r), kCy + static_cast<int>(std::sin(a) * r * 0.8f), sz, kWhite);
      }
    }
  }

  if (t_ >= kPopS + 0.2f && t_ < kFlyS) {  // the banner and the name
    d.fillRect(0, 4, w, 30, kBand);
    centred(d, w / 2, 8, "NEW STICKER!", kGold, 3);
    const char* name = kStickers[sticker_].name;
    d.fillRect(0, 194, w, 24, kBand);
    centred(d, w / 2, 198, name, kWhite, 2);
  }
}

}  // namespace petcore
