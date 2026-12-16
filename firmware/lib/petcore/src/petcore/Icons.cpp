#include "petcore/Icons.h"

#include <cstdio>

namespace petcore {

namespace {
const uint16_t kInk = rgb565(48, 52, 74);
const uint16_t kGrey = rgb565(196, 196, 204);

struct Pen {
  Display& d;
  uint16_t c;
  int grow;  // 1 for the ink pass (one px bigger all round), 0 for the colour
  void circle(int x, int y, int r) const { d.fillEllipse(x, y, r + grow, r + grow, c); }
  void oval(int x, int y, int rx, int ry) const { d.fillEllipse(x, y, rx + grow, ry + grow, c); }
  void rect(int x, int y, int w, int h) const { d.fillRect(x - grow, y - grow, w + 2 * grow, h + 2 * grow, c); }
  void tri(int x0, int y0, int x1, int y1, int x2, int y2) const { d.fillTriangle(x0, y0, x1, y1, x2, y2, c); }
};

// One pass of an icon's shapes (ink, then colour).
void shapes(const Pen& p, Icon icon, int cx, int cy, int s, uint16_t paper) {
  switch (icon) {
    case Icon::Bone:
    case Icon::Biscuit: {
      const int k = s * 3 / 10 + 1;
      p.rect(cx - s * 6 / 10, cy - s / 4, s * 12 / 10, s / 2 + 1);
      for (int sx : {-1, 1}) {
        for (int sy : {-1, 1}) p.circle(cx + sx * s * 65 / 100, cy + sy * s / 4, k);
      }
      break;
    }
    case Icon::Heart:
      p.circle(cx - s * 45 / 100, cy - s / 4, s / 2 + 1);
      p.circle(cx + s * 45 / 100, cy - s / 4, s / 2 + 1);
      p.tri(cx - s - p.grow, cy - s / 10, cx + s + p.grow, cy - s / 10, cx, cy + s * 9 / 10 + p.grow);
      break;
    case Icon::Moon:
      p.circle(cx, cy, s * 9 / 10);
      if (p.grow == 0) {  // the crescent: a bite out of the colour pass, in the paper colour
        p.d.fillEllipse(cx + s * 45 / 100, cy - s * 3 / 10, s * 7 / 10, s * 7 / 10, paper);
      }
      break;
    case Icon::Bubbles:
      p.circle(cx - s * 3 / 10, cy + s * 2 / 10, s * 6 / 10);
      p.circle(cx + s * 45 / 100, cy - s * 3 / 10, s * 4 / 10);
      p.circle(cx + s * 4 / 10, cy + s * 55 / 100, s * 25 / 100 + 1);
      break;
    case Icon::Bowl:
      p.oval(cx, cy - s / 5, s, s * 3 / 10);
      p.tri(cx - s - p.grow, cy - s / 5, cx + s + p.grow, cy - s / 5, cx + s * 6 / 10 + p.grow, cy + s * 7 / 10 + p.grow);
      p.tri(cx - s - p.grow, cy - s / 5, cx + s * 6 / 10 + p.grow, cy + s * 7 / 10 + p.grow, cx - s * 6 / 10 - p.grow,
            cy + s * 7 / 10 + p.grow);
      break;
    case Icon::Hand:
      p.oval(cx, cy + s / 4, s * 6 / 10, s * 55 / 100);  // palm
      for (int f = 0; f < 4; ++f) {                      // fingers
        const int fx = cx - s * 45 / 100 + f * s * 3 / 10;
        p.rect(fx - s / 8, cy - s * 7 / 10 + (f == 0 || f == 3 ? s / 5 : 0), s / 4 + 1, s * 7 / 10);
        p.circle(fx, cy - s * 7 / 10 + (f == 0 || f == 3 ? s / 5 : 0), s / 8 + 1);
      }
      p.oval(cx - s * 7 / 10, cy + s / 5, s / 4 + 1, s / 6 + 1);  // thumb
      break;
    case Icon::Tub:
      p.oval(cx, cy - s / 5, s, s / 4 + 1);
      p.tri(cx - s - p.grow, cy - s / 5, cx + s + p.grow, cy - s / 5, cx + s * 7 / 10 + p.grow, cy + s * 6 / 10 + p.grow);
      p.tri(cx - s - p.grow, cy - s / 5, cx + s * 7 / 10 + p.grow, cy + s * 6 / 10 + p.grow, cx - s * 7 / 10 - p.grow,
            cy + s * 6 / 10 + p.grow);
      p.circle(cx - s * 3 / 10, cy - s / 2, s / 4 + 1);  // foam on top
      p.circle(cx + s / 10, cy - s * 6 / 10, s / 5 + 1);
      break;
    case Icon::Medicine:  // a little bottle: body, neck, cap
      p.rect(cx - s * 6 / 10, cy - s * 3 / 10, s * 12 / 10 + 1, s * 12 / 10);
      p.rect(cx - s * 3 / 10, cy - s * 7 / 10, s * 6 / 10 + 1, s * 4 / 10 + 1);
      p.rect(cx - s * 4 / 10, cy - s, s * 8 / 10 + 1, s * 3 / 10 + 1);
      if (p.grow == 0) {  // a white cross on the label
        p.d.fillRect(cx - s / 10, cy - s / 10, s / 5 + 1, s * 7 / 10, rgb565(255, 255, 255));
        p.d.fillRect(cx - s * 35 / 100, cy + s * 15 / 100, s * 7 / 10, s / 5 + 1, rgb565(255, 255, 255));
      }
      break;
  }
}
}  // namespace

static const Image* sprite(HomeView& home, Icon icon, int size, bool grey) {
  char name[24];
  std::snprintf(name, sizeof name, "ui/%s%s", iconName(icon), grey ? "_grey" : size <= kSmallIcon ? "_sm" : "");
  return home.plain(name);
}

const char* iconName(Icon icon) {
  switch (icon) {
    case Icon::Bone: return "bone";
    case Icon::Heart: return "heart";
    case Icon::Moon: return "moon";
    case Icon::Bubbles: return "bubbles";
    case Icon::Bowl: return "bowl";
    case Icon::Biscuit: return "biscuit";
    case Icon::Hand: return "hand";
    case Icon::Tub: return "tub";
    case Icon::Medicine: return "medicine";
  }
  return "";
}

uint16_t iconColor(Icon icon) {
  switch (icon) {
    case Icon::Bone: return rgb565(236, 214, 170);
    case Icon::Heart: return rgb565(240, 92, 112);
    case Icon::Moon: return rgb565(250, 214, 92);
    case Icon::Bubbles: return rgb565(132, 196, 238);
    case Icon::Bowl: return rgb565(214, 96, 70);
    case Icon::Biscuit: return rgb565(214, 160, 96);
    case Icon::Hand: return rgb565(246, 200, 168);
    case Icon::Tub: return rgb565(160, 178, 198);
    case Icon::Medicine: return rgb565(96, 186, 150);
  }
  return kInk;
}

void drawIcon(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, bool grey, uint16_t paper) {
  if (const Image* img = sprite(home, icon, size, grey)) {  // the art's icon, when the pack has one
    d.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(cx), static_cast<float>(cy),
                static_cast<float>(-img->ox), static_cast<float>(-img->oy));
    return;
  }
  shapes(Pen{d, kInk, 1}, icon, cx, cy, size, paper);
  shapes(Pen{d, grey ? kGrey : iconColor(icon), 0}, icon, cx, cy, size, paper);
}

void drawIconTurned(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, uint16_t paper) {
  if (const Image* img = sprite(home, icon, size, false)) {
    d.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(cx), static_cast<float>(cy),
                static_cast<float>(-img->ox), static_cast<float>(-img->oy), 0.0f, 1.0f, -1.0f);
    return;
  }
  drawIcon(d, home, icon, cx, cy, size, false, paper);
}

void drawMeter(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, float level, uint16_t paper) {
  if (level < 0.0f) level = 0.0f;
  if (level > 1.0f) level = 1.0f;
  drawIcon(d, home, icon, cx, cy, size, true, paper);
  if (level <= 0.0f) return;
  // The colour from the bottom up to the level, over the icon's own height (the grey and colour
  // sprites share one outline, so the ink stays whole where the colour stops).
  int y0 = cy - size - 1, h = 2 * size + 2, x0 = cx - size - 3, w = 2 * size + 6;
  if (const Image* img = sprite(home, icon, size, false)) {
    y0 = cy + img->oy, h = img->h, x0 = cx + img->ox, w = img->w;
  }
  const int top = y0 + h - static_cast<int>(static_cast<float>(h) * level + 0.5f);
  d.setClip(x0, top, w, y0 + h + 2 - top);
  drawIcon(d, home, icon, cx, cy, size, false, paper);
  d.clearClip();
}

}  // namespace petcore
