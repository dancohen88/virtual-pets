#pragma once
// Dirty rectangles: the parts of the screen that changed this frame. Redrawing and sending
// only those (instead of all 320x240 every frame) is what lets the Core2 animate smoothly:
// its frame buffer would live in slow PSRAM and the full-screen SPI push alone takes ~32 ms.
// Views add the boxes of whatever moved (both where it was and where it is now); tiles()
// merges overlaps and cuts the result into strips small enough for a fast internal buffer.

#include "petcore/Platform.h"

namespace petcore {

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  bool empty() const { return w <= 0 || h <= 0; }
  int area() const { return empty() ? 0 : w * h; }
  int right() const { return x + w; }
  int bottom() const { return y + h; }
};

Rect unite(const Rect& a, const Rect& b);
Rect intersect(const Rect& a, const Rect& b);
// True if the rectangles overlap or come within `gap` px of each other.
bool near(const Rect& a, const Rect& b, int gap);
// Bounding box of a w x h image drawn with its point (pivotX, pivotY) at (x, y), rotated
// angleDeg and scaled (sx, sy): the same transform as Display::drawImage. Padded by `pad`.
Rect transformedBounds(float x, float y, float w, float h, float pivotX, float pivotY,
                       float angleDeg, float sx, float sy, int pad = 2);

class DirtyRects {
 public:
  static constexpr int kMax = 16;

  void clear() { count_ = 0; full_ = false; }
  void add(const Rect& r);
  void addFull() { full_ = true; }
  // Something opaque covers `cover` this frame: changes beneath it can't be seen, so only the
  // parts of the rects added so far that stick out of it stay (occlusion culling). A full redraw
  // stays full. Call it after the scene beneath has added its boxes, before the cover's own.
  void hideUnder(const Rect& cover);
  bool full() const { return full_; }
  int count() const { return count_; }

  // Clip to the screen, merge rects that overlap or nearly touch, then cut each into
  // horizontal strips of at most maxPixels. Returns how many tiles were written to out.
  int tiles(int screenW, int screenH, int maxPixels, Rect* out, int maxOut) const;

 private:
  Rect rects_[kMax];
  int count_ = 0;
  bool full_ = false;
};

// Draw a frame: only the dirty regions where the display supports it (the Core2), otherwise
// the whole screen. `draw` paints the full scene in screen coordinates; for regions the
// display offsets and clips it, so the same code serves both.
template <typename Draw>
void drawDirty(Display& display, const DirtyRects& dirty, uint16_t background, Draw&& draw) {
  const int capacity = display.regionCapacity();
  if (capacity <= 0) {
    display.beginFrame(background);
    draw();
    display.endFrame();
    return;
  }
  Rect tiles[40];
  const int n = dirty.tiles(display.width(), display.height(), capacity, tiles, 40);
  for (int i = 0; i < n; ++i) {
    display.beginRegion(tiles[i].x, tiles[i].y, tiles[i].w, tiles[i].h, background);
    draw();
    display.endRegion();
  }
  display.finishRegions();
}

}  // namespace petcore
