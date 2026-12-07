#include "petcore/StickerArt.h"

#include <cstdio>
#include <cstring>

#include "petcore/Awards.h"

namespace petcore {

namespace {
const uint16_t kDark = rgb565(42, 34, 48);
const uint16_t kGrey = rgb565(92, 90, 110);
const uint16_t kDim = rgb565(142, 138, 160);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kGold = rgb565(242, 184, 75);

void drawScaled(Display& d, const uint16_t* px, const Image& img, int cx, int cy, float scale) {
  d.drawImage(px, img.w, img.h, static_cast<float>(cx), static_cast<float>(cy), img.w * 0.5f, img.h * 0.5f, 0.0f,
              scale, scale);
}
}  // namespace

void drawSticker(Display& d, HomeView& home, int index, bool big, bool earned, int cx, int cy, float scale,
                 std::vector<uint16_t>& scratch) {
  if (index < 0 || index >= kStickerCount || scale <= 0.0f) return;
  const int r = static_cast<int>((big ? kStickerBigR : kStickerThumbR) * scale + 0.5f);
  if (!earned && kStickers[index].secret) {
    const int size = big ? 6 : 2;
    d.fillEllipse(cx, cy, r, r, kDark);
    d.fillEllipse(cx, cy, r - 2, r - 2, rgb565(20, 18, 30));
    d.drawText(cx - 3 * size + 1, cy - 4 * size, "?", kDim, size);
    return;
  }
  char name[28];
  std::snprintf(name, sizeof name, "sticker/%02d_%s", index, big ? "big" : "thumb");
  if (const Image* img = home.plain(name)) {
    const uint16_t* px = img->pixels.data();
    if (!earned) {  // its mask in flat grey
      scratch.assign(img->pixels.begin(), img->pixels.end());
      for (uint16_t& p : scratch) {
        if (p != kTransparent) p = kGrey;
      }
      px = scratch.data();
    }
    drawScaled(d, px, *img, cx, cy, scale);
    return;
  }
  // Stand-in: a die-cut disc, a white rim, the number.
  const uint16_t hue[6] = {rgb565(240, 120, 110), rgb565(250, 200, 90), rgb565(120, 200, 140),
                           rgb565(110, 170, 230), rgb565(190, 140, 220), rgb565(240, 160, 200)};
  d.fillEllipse(cx, cy, r, r, kDark);
  d.fillEllipse(cx, cy, r - 1, r - 1, earned ? kWhite : kGrey);
  if (!earned || r < 8) return;
  const int rim = r / 12 + 2;
  d.fillEllipse(cx, cy, r - rim, r - rim, hue[index % 6]);
  char num[4];
  std::snprintf(num, sizeof num, "%d", index + 1);
  const int size = r > 40 ? 3 : 1;
  d.drawText(cx - static_cast<int>(std::strlen(num)) * 3 * size, cy - 4 * size, num, kDark, size);
}

void drawAlbum(Display& d, HomeView& home, int cx, int cy, float scale) {
  if (const Image* img = home.plain("ui/album")) {
    drawScaled(d, img->pixels.data(), *img, cx, cy, scale);
    return;
  }
  auto s = [scale](int v) { return static_cast<int>(v * scale + 0.5f); };
  d.fillRect(cx - s(18), cy - s(12), s(40), s(28), kDark);   // pages peeking out, inked
  d.fillRect(cx - s(17), cy - s(11), s(38), s(26), kWhite);
  d.fillRect(cx - s(21), cy - s(15), s(40), s(28), kDark);   // the cover
  d.fillRect(cx - s(20), cy - s(14), s(38), s(26), rgb565(200, 80, 70));
  d.fillRect(cx - s(20), cy - s(14), s(6), s(26), rgb565(150, 50, 45));  // the spine
  for (int k = 0; k < 4; ++k) d.fillRect(cx - s(18), cy - s(12) + s(k * 6 + 1), s(2) > 0 ? s(2) : 1, s(3), kWhite);
  d.fillEllipse(cx + s(2), cy - s(1), s(8), s(8), kWhite);   // a sticker on the cover
  d.fillEllipse(cx + s(2), cy - s(1), s(6), s(6), kGold);
}

}  // namespace petcore
