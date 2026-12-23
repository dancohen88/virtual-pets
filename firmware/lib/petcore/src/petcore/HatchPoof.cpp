#include "petcore/HatchPoof.h"

namespace petcore {

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kCream = rgb565(255, 248, 230);
const uint16_t kGold = rgb565(255, 176, 36);
// The cloud's puffs round the egg's height, from the mockup (its foot wider, past the long dog's tail): x from the nest, y up from its
// floor, radius. Each is inked, then all are filled, so they merge into one cloud.
struct Puff { int dx, up, r; };
constexpr Puff kPuffs[] = {{-24, 133, 26}, {20, 143, 24}, {0, 105, 32}, {-32, 75, 30}, {32, 71, 30},
                           {-18, 37, 30}, {22, 33, 30}, {-60, 9, 22}, {60, 7, 22}, {-58, 44, 24}, {58, 46, 24}, {0, 11, 24}};
constexpr int kReach = 88;  // the cloud's half-width with its rim, and how far up it reaches past the top puff
}  // namespace

void HatchPoof::start(float cx, float floorY, uint16_t shell) {
  cx_ = static_cast<int>(cx);
  floorY_ = static_cast<int>(floorY);
  t_ = 0.0f;
  bits_.clear();
  const float midY = floorY - 75.0f;
  fx::Emit shard;
  shard.kind = fx::ParticleKind::Shard;
  shard.color = shell;
  shard.size = 4.5f;
  shard.life = 0.75f;
  shard.gravity = 650.0f;
  shard.drag = 0.4f;
  shard.spin = 10.0f;
  bits_.burst(cx, midY, 12, 300.0f, shard, 160.0f, -90.0f);
  fx::Emit spark;
  spark.kind = fx::ParticleKind::Sparkle;
  spark.color = kGold;
  spark.size = 5.0f;
  spark.life = 0.55f;
  spark.drag = 2.5f;
  bits_.burst(cx, midY, 7, 260.0f, spark);
  sfx_.play("pop", kChEffect, 0.75f, true, 300, 90);  // a soft "poof": the pop, lower
}

void HatchPoof::update(float dt) {
  if (t_ < 0.0f) return;
  t_ += dt;
  bits_.update(dt);
  if (t_ >= kAllS && bits_.alive() == 0) t_ = -1.0f;
}

// Pops in most of the way at once (it has to hide the swap), fills out, then shrinks away.
float HatchPoof::cloudScale() const {
  if (t_ < 0.0f || t_ >= kPuffS) return 0.0f;
  if (t_ < 0.06f) return 0.75f + 0.25f * t_ / 0.06f;
  const float k = (t_ - 0.06f) / (kPuffS - 0.06f);
  return 1.0f - k * k * (3.0f - 2.0f * k);
}

Rect HatchPoof::cloudRect() const {
  int top = floorY_;
  for (const Puff& p : kPuffs) top = floorY_ - p.up - p.r < top ? floorY_ - p.up - p.r : top;
  return {cx_ - kReach, top - 4, 2 * kReach, floorY_ - top + 40};
}

void HatchPoof::addDirty(DirtyRects& d) {
  if (!shown_.empty()) d.add(shown_);
  shown_ = {};
  if (t_ < 0.0f) return;
  Rect r = cloudRect();
  int x0, y0, x1, y1;
  if (bits_.bounds(x0, y0, x1, y1)) {  // the bits fly further than the cloud
    const int l = x0 < r.x ? x0 : r.x, t = y0 < r.y ? y0 : r.y;
    const int rr = x1 > r.right() ? x1 : r.right(), b = y1 > r.bottom() ? y1 : r.bottom();
    r = {l, t, rr - l, b - t};
  }
  d.add(r);
  shown_ = r;
}

void HatchPoof::render() {
  if (t_ < 0.0f) return;
  const float k = cloudScale();
  if (k > 0.0f) {
    for (const Puff& p : kPuffs) {
      const int r = static_cast<int>(static_cast<float>(p.r) * k + 0.5f);
      if (r > 0) display_.fillEllipse(cx_ + p.dx, floorY_ - p.up, r + 2, r + 2, kInk);
    }
    for (const Puff& p : kPuffs) {
      const int r = static_cast<int>(static_cast<float>(p.r) * k + 0.5f);
      if (r > 0) display_.fillEllipse(cx_ + p.dx, floorY_ - p.up, r, r, kCream);
    }
  }
  bits_.render(display_);
}

}  // namespace petcore
