#include "petcore/Fx.h"

#include <cmath>

namespace petcore {

namespace {
const uint16_t kSparkleInk = rgb565(60, 35, 20);  // the game's ink
}  // namespace
namespace fx {

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kMaxSubstep = 1.0f / 120.0f;  // spring integration step (stability)

int roundi(float v) { return static_cast<int>(std::lround(v)); }
}  // namespace

// ------------------------------------------------------------------------------- spring
void Spring::step(float dt) {
  if (dt <= 0.0f) return;
  const float omega = 2.0f * kPi * freq_;
  const float k = omega * omega;      // stiffness
  const float c = 2.0f * zeta_ * omega;  // damping
  int n = static_cast<int>(std::ceil(dt / kMaxSubstep));
  if (n < 1) n = 1;
  const float h = dt / static_cast<float>(n);
  for (int i = 0; i < n; ++i) {
    // Semi-implicit Euler: update velocity first, then move with the new velocity.
    velocity_ += (-k * (value_ - target_) - c * velocity_) * h;
    value_ += velocity_ * h;
  }
}

// --------------------------------------------------------------------- squash & stretch
Scale squash(float s) {
  float sy = 1.0f - s;
  if (sy < 0.2f) sy = 0.2f;  // keep it from collapsing or exploding
  if (sy > 5.0f) sy = 5.0f;
  return {1.0f / sy, sy};
}

// ------------------------------------------------------------------------ rolling contact
float rollOffset(float rx, float ry, float angleDeg) {
  // Body point P(t) = (rx sin t, ry cos t), t = 0 at the bottom. Turned by phi, the lowest
  // point is where tan t = (rx / ry) tan phi.
  const float phi = angleDeg * 3.14159265f / 180.0f;
  const float t = std::atan2(rx * std::sin(phi), ry * std::cos(phi));
  // Arc length from the bottom to t (Simpson's rule; the integrand is smooth).
  constexpr int kSteps = 16;
  const float h = t / kSteps;
  auto speed = [&](float u) {
    const float a = rx * std::cos(u), b = ry * std::sin(u);
    return std::sqrt(a * a + b * b);
  };
  float sum = speed(0.0f) + speed(t);
  for (int i = 1; i < kSteps; ++i) sum += speed(h * static_cast<float>(i)) * (i % 2 ? 4.0f : 2.0f);
  const float arc = sum * h / 3.0f;
  // Where the contact point sits, sideways from the centre, once turned.
  const float contactX = rx * std::sin(t) * std::cos(phi) - ry * std::cos(t) * std::sin(phi);
  return arc - contactX;
}

// ---------------------------------------------------------------------------- particles
void Particles::emit(const Emit& e) {
  int slot = -1;
  float oldest = -1.0f;
  for (int i = 0; i < kMaxParticles; ++i) {
    if (!pool_[i].alive) {
      slot = i;
      break;
    }
    const float used = pool_[i].age / pool_[i].e.life;  // fraction of life used
    if (used > oldest) {
      oldest = used;
      slot = i;
    }
  }
  Particle& p = pool_[slot];
  p.e = e;
  if (p.e.life <= 0.0f) p.e.life = 0.01f;
  p.age = 0.0f;
  p.angle = rng_.range(0.0f, 2.0f * kPi);
  p.alive = true;
}

void Particles::burst(float x, float y, int count, float speed, const Emit& tmpl, float spreadDeg,
                      float dirDeg) {
  for (int i = 0; i < count; ++i) {
    const float a = (dirDeg + rng_.range(-0.5f, 0.5f) * spreadDeg) * (kPi / 180.0f);
    const float v = speed * rng_.range(0.5f, 1.0f);
    Emit e = tmpl;
    e.x = x;
    e.y = y;
    e.vx = tmpl.vx + std::cos(a) * v;
    e.vy = tmpl.vy + std::sin(a) * v;
    e.life = tmpl.life * rng_.range(0.8f, 1.2f);
    if (tmpl.spin != 0.0f) e.spin = tmpl.spin * rng_.range(-1.0f, 1.0f);
    emit(e);
  }
}

void Particles::update(float dt) {
  for (Particle& p : pool_) {
    if (!p.alive) continue;
    p.age += dt;
    if (p.age >= p.e.life) {
      p.alive = false;
      continue;
    }
    float keep = 1.0f - p.e.drag * dt;
    if (keep < 0.0f) keep = 0.0f;
    p.e.vx *= keep;
    p.e.vy = p.e.vy * keep + p.e.gravity * dt;
    p.e.x += p.e.vx * dt;
    p.e.y += p.e.vy * dt;
    p.angle += p.e.spin * dt;
  }
}

void Particles::render(Display& d, int offsetX, int offsetY) const {
  for (const Particle& p : pool_) {
    if (!p.alive) continue;
    const float f = p.age / p.e.life;
    // Flicker out: skip alternate ~1/20 s slices near the end of life.
    if (f > kFlickerFrom && (static_cast<int>(p.age * 20.0f) & 1)) continue;
    const int x = roundi(p.e.x) + offsetX, y = roundi(p.e.y) + offsetY;
    const uint16_t c = p.e.color;
    switch (p.e.kind) {
      case ParticleKind::Dot: {
        int r = roundi(p.e.size * (1.0f - 0.5f * f));
        if (r < 1) r = 1;
        d.fillEllipse(x, y, r, r, c);
        break;
      }
      case ParticleKind::Sparkle: {
        // Grows in fast, then shrinks: a twinkle. Lines doubled so they read at 200 ppi.
        const float grow = f < 0.2f ? f / 0.2f : 1.0f - (f - 0.2f) / 0.8f * 0.6f;
        int r = roundi(p.e.size * 2.0f * grow);
        if (r < 3) r = 3;
        // A filled four-point star with a pinched waist, inked round and with a white core: the
        // look of the sticker moment's stars (thin lines read as "+" crosshairs, #44).
        auto star = [&](int tip, int waist, uint16_t col) {
          d.fillTriangle(x, y - tip, x - waist, y, x + waist, y, col);
          d.fillTriangle(x, y + tip, x - waist, y, x + waist, y, col);
          d.fillTriangle(x - tip, y, x, y - waist, x, y + waist, col);
          d.fillTriangle(x + tip, y, x, y - waist, x, y + waist, col);
        };
        const int waist = r / 3 > 1 ? r / 3 : 1;
        star(r + 2, waist + 2, kSparkleInk);
        star(r, waist, c);
        d.fillRect(x - waist / 2, y - waist / 2, waist / 2 * 2 + 1, waist / 2 * 2 + 1, 0xFFFF);
        break;
      }
      case ParticleKind::Shard: {
        const float s = p.e.size * 1.6f;
        int px[3], py[3];
        for (int k = 0; k < 3; ++k) {
          const float a = p.angle + k * 2.3f;  // uneven angles: a jagged fragment, not a neat triangle
          const float r = k == 0 ? s : s * 0.7f;
          px[k] = x + roundi(std::cos(a) * r);
          py[k] = y + roundi(std::sin(a) * r);
        }
        d.fillTriangle(px[0], py[0], px[1], py[1], px[2], py[2], c);
        break;
      }
      case ParticleKind::Streak: {
        // A line trailing back along the direction of travel, `size` px long per 100 px/s.
        const float speed = std::sqrt(p.e.vx * p.e.vx + p.e.vy * p.e.vy);
        if (speed < 1.0f) break;
        const float len = p.e.size * speed / 100.0f;
        d.drawLine(x, y, x - roundi(p.e.vx / speed * len), y - roundi(p.e.vy / speed * len), c);
        break;
      }
      case ParticleKind::Heart: {
        int r = roundi(p.e.size);
        if (r < 2) r = 2;
        d.fillEllipse(x - r + 1, y, r, r, c);
        d.fillEllipse(x + r - 1, y, r, r, c);
        d.fillTriangle(x - 2 * r + 1, y + 1, x + 2 * r - 1, y + 1, x, y + 2 * r + 1, c);
        break;
      }
    }
  }
}

void Particles::clear() {
  for (Particle& p : pool_) p.alive = false;
}

bool Particles::bounds(int& x0, int& y0, int& x1, int& y1) const {
  bool any = false;
  for (const Particle& p : pool_) {
    if (!p.alive) continue;
    // Hearts and sparkles reach ~2-3x their size from the centre; streaks trail behind.
    const float pad = p.e.size * 3.0f + 3.0f + (p.e.kind == ParticleKind::Streak ? p.e.size * 5.0f : 0.0f);
    const int a = static_cast<int>(p.e.x - pad), b = static_cast<int>(p.e.y - pad);
    const int c = static_cast<int>(p.e.x + pad) + 1, d = static_cast<int>(p.e.y + pad) + 1;
    if (!any) {
      x0 = a, y0 = b, x1 = c, y1 = d;
      any = true;
    } else {
      x0 = a < x0 ? a : x0, y0 = b < y0 ? b : y0, x1 = c > x1 ? c : x1, y1 = d > y1 ? d : y1;
    }
  }
  return any;
}

int Particles::alive() const {
  int n = 0;
  for (const Particle& p : pool_) n += p.alive ? 1 : 0;
  return n;
}

// ------------------------------------------------------------------------- screen shake
void ScreenShake::add(float trauma) {
  trauma_ += trauma;
  if (trauma_ > 1.0f) trauma_ = 1.0f;
  if (trauma_ < 0.0f) trauma_ = 0.0f;
}

void ScreenShake::step(float dt) {
  time_ += dt;
  trauma_ -= decay_ * dt;
  if (trauma_ < 0.0f) trauma_ = 0.0f;
  const float amp = maxPx_ * trauma_ * trauma_;
  // Two sines at unrelated frequencies per axis: wobbly but smooth, never quite repeating.
  const float nx = 0.6f * std::sin(time_ * 47.0f) + 0.4f * std::sin(time_ * 83.0f + 1.3f);
  const float ny = 0.6f * std::sin(time_ * 53.0f + 2.1f) + 0.4f * std::sin(time_ * 71.0f + 0.4f);
  offX_ = roundi(amp * nx);
  offY_ = roundi(amp * ny);
}

}  // namespace fx
}  // namespace petcore
