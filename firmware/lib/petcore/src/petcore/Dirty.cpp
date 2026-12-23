#include "petcore/Dirty.h"

#include <cmath>

namespace petcore {

namespace {
int imin(int a, int b) { return a < b ? a : b; }
int imax(int a, int b) { return a > b ? a : b; }
constexpr int kMergeGap = 8;  // merging near neighbours saves per-region overhead
}  // namespace

Rect unite(const Rect& a, const Rect& b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  const int x = imin(a.x, b.x), y = imin(a.y, b.y);
  return {x, y, imax(a.right(), b.right()) - x, imax(a.bottom(), b.bottom()) - y};
}

Rect intersect(const Rect& a, const Rect& b) {
  const int x = imax(a.x, b.x), y = imax(a.y, b.y);
  const int r = imin(a.right(), b.right()), btm = imin(a.bottom(), b.bottom());
  if (r <= x || btm <= y) return {};
  return {x, y, r - x, btm - y};
}

bool near(const Rect& a, const Rect& b, int gap) {
  if (a.empty() || b.empty()) return false;
  return a.x - gap < b.right() && b.x - gap < a.right() && a.y - gap < b.bottom() &&
         b.y - gap < a.bottom();
}

Rect transformedBounds(float x, float y, float w, float h, float pivotX, float pivotY,
                       float angleDeg, float sx, float sy, int pad) {
  const float a = angleDeg * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
  float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
  const float cx[4] = {0.0f, w, 0.0f, w}, cy[4] = {0.0f, 0.0f, h, h};
  for (int i = 0; i < 4; ++i) {
    const float lx = (cx[i] - pivotX) * sx, ly = (cy[i] - pivotY) * sy;
    const float px = x + lx * c - ly * s, py = y + lx * s + ly * c;
    minX = px < minX ? px : minX;
    minY = py < minY ? py : minY;
    maxX = px > maxX ? px : maxX;
    maxY = py > maxY ? py : maxY;
  }
  const int x0 = static_cast<int>(std::floor(minX)) - pad, y0 = static_cast<int>(std::floor(minY)) - pad;
  return {x0, y0, static_cast<int>(std::ceil(maxX)) + pad - x0, static_cast<int>(std::ceil(maxY)) + pad - y0};
}

void DirtyRects::add(const Rect& r) {
  if (r.empty() || full_) return;
  if (count_ == kMax) {  // too many to track: fold everything into one box
    for (int i = 1; i < count_; ++i) rects_[0] = unite(rects_[0], rects_[i]);
    count_ = 1;
  }
  rects_[count_++] = r;
}

void DirtyRects::hideUnder(const Rect& cover) {
  if (full_ || cover.empty()) return;
  Rect old[kMax];
  const int n = count_;
  for (int i = 0; i < n; ++i) old[i] = rects_[i];
  count_ = 0;
  for (int i = 0; i < n; ++i) {
    const Rect& r = old[i];
    const Rect c = intersect(r, cover);
    if (c.empty()) {
      add(r);
      continue;
    }
    // What sticks out: full-width bands above and below, then the sides between them.
    add({r.x, r.y, r.w, c.y - r.y});
    add({r.x, c.bottom(), r.w, r.bottom() - c.bottom()});
    add({r.x, c.y, c.x - r.x, c.h});
    add({c.right(), c.y, r.right() - c.right(), c.h});
  }
}

int DirtyRects::tiles(int screenW, int screenH, int maxPixels, Rect* out, int maxOut) const {
  const Rect screen{0, 0, screenW, screenH};
  Rect work[kMax];
  int n = 0;
  if (full_) {
    work[n++] = screen;
  } else {
    for (int i = 0; i < count_; ++i) {
      const Rect r = intersect(rects_[i], screen);
      if (!r.empty()) work[n++] = r;
    }
  }
  // Merge until no two rects overlap or nearly touch.
  for (bool merged = true; merged;) {
    merged = false;
    for (int i = 0; i < n && !merged; ++i) {
      for (int j = i + 1; j < n; ++j) {
        if (near(work[i], work[j], kMergeGap)) {
          work[i] = intersect(unite(work[i], work[j]), screen);
          work[j] = work[--n];
          merged = true;
          break;
        }
      }
    }
  }
  // Cut into strips that fit the buffer.
  int count = 0;
  for (int i = 0; i < n; ++i) {
    const Rect& r = work[i];
    const int rows = imax(1, maxPixels / r.w);
    for (int y = r.y; y < r.bottom() && count < maxOut; y += rows) {
      out[count++] = {r.x, y, r.w, imin(rows, r.bottom() - y)};
    }
  }
  return count;
}

}  // namespace petcore
