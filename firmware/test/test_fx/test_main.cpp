// The juice toolkit: easing, springs, squash, particles, screen shake, hit-stop.
#include <unity.h>

#include <cmath>
#include <initializer_list>

#include "petcore/Fx.h"

using namespace petcore::fx;

void setUp() {}
void tearDown() {}

namespace {
constexpr float kDt = 1.0f / 30.0f;  // the app's frame rate
}

void test_easing_endpoints() {
  float (*curves[])(float) = {linear,     easeInQuad,     easeOutQuad,   easeInOutSine,
                              easeInBack, easeOutBack, easeOutElastic, easeOutBounce};
  for (auto ease : curves) {
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, ease(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, ease(1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, ease(2.0f));  // clamped past the end
  }
  TEST_ASSERT_TRUE(easeOutBack(0.7f) > 1.0f);  // overshoot is the point
  TEST_ASSERT_TRUE(easeInBack(0.2f) < 0.0f);   // anticipation pulls back first
}

void test_spring_converges() {
  Spring s(0.0f, 4.0f, 0.4f);
  s.setTarget(1.0f);
  float peak = 0.0f;
  for (int i = 0; i < 90; ++i) {  // 3 seconds
    s.step(kDt);
    if (s.value() > peak) peak = s.value();
  }
  TEST_ASSERT_TRUE(peak > 1.05f);  // under-damped: it wobbles past the target
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, s.value());
}

void test_stiff_spring_stable_at_30fps() {
  // 20 Hz would blow up a single Euler step per frame (omega * dt ~ 4.2 > 2).
  Spring s(0.0f, 20.0f, 0.3f);
  s.impulse(50.0f);
  for (int i = 0; i < 60; ++i) {
    s.step(kDt);
    TEST_ASSERT_TRUE(std::fabs(s.value()) < 10.0f);
  }
  TEST_ASSERT_TRUE(s.settled(0.01f));
}

void test_squash_preserves_area() {
  for (float sq : {-0.5f, -0.2f, 0.0f, 0.15f, 0.4f}) {
    const Scale k = squash(sq);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, k.sx * k.sy);
  }
  const Scale flat = squash(0.2f);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.8f, flat.sy);
  TEST_ASSERT_TRUE(flat.sx > 1.0f);
}

void test_particles_expire() {
  Particles p(7);
  Emit e;
  e.life = 0.5f;
  p.burst(160, 120, 10, 100.0f, e);
  TEST_ASSERT_EQUAL_INT(10, p.alive());
  for (int i = 0; i < 18; ++i) p.update(kDt);  // 0.6 s, past the longest jittered life
  TEST_ASSERT_EQUAL_INT(0, p.alive());
}

void test_pool_never_overflows() {
  Particles p(7);
  Emit e;
  e.life = 10.0f;
  p.burst(160, 120, kMaxParticles + 40, 100.0f, e);
  TEST_ASSERT_EQUAL_INT(kMaxParticles, p.alive());
}

void test_burst_deterministic() {
  Particles a(42), b(42);
  Emit e;
  e.gravity = 300.0f;
  e.kind = ParticleKind::Shard;
  e.spin = 6.0f;
  a.burst(100, 100, 12, 150.0f, e, 120.0f);
  b.burst(100, 100, 12, 150.0f, e, 120.0f);
  for (int f = 0; f < 10; ++f) {
    a.update(kDt);
    b.update(kDt);
  }
  for (int i = 0; i < kMaxParticles; ++i) {
    TEST_ASSERT_EQUAL(a.at(i).alive, b.at(i).alive);
    TEST_ASSERT_EQUAL_FLOAT(a.at(i).e.x, b.at(i).e.x);
    TEST_ASSERT_EQUAL_FLOAT(a.at(i).e.y, b.at(i).e.y);
  }
}

void test_burst_flies_outward() {
  // Upward cone: every particle starts moving up the screen.
  Particles p(3);
  Emit e;
  p.burst(160, 120, 20, 200.0f, e, 90.0f, -90.0f);
  p.update(kDt);
  for (int i = 0; i < kMaxParticles; ++i) {
    if (p.at(i).alive) TEST_ASSERT_TRUE(p.at(i).e.y < 120.0f);
  }
}

void test_shake_decays() {
  ScreenShake s(6.0f, 1.5f);
  s.add(0.8f);
  bool moved = false;
  for (int i = 0; i < 10; ++i) {
    s.step(kDt);
    if (s.offsetX() != 0 || s.offsetY() != 0) moved = true;
  }
  TEST_ASSERT_TRUE(moved);
  for (int i = 0; i < 30; ++i) s.step(kDt);  // well past 0.8 / 1.5 s
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.trauma());
  TEST_ASSERT_EQUAL_INT(0, s.offsetX());
  TEST_ASSERT_EQUAL_INT(0, s.offsetY());
}

void test_hitstop_counts_down() {
  HitStop h;
  TEST_ASSERT_FALSE(h.consume());
  h.freeze(3);
  h.freeze(2);  // a smaller hit doesn't shorten a bigger freeze
  TEST_ASSERT_TRUE(h.consume());
  TEST_ASSERT_TRUE(h.consume());
  TEST_ASSERT_TRUE(h.consume());
  TEST_ASSERT_FALSE(h.consume());
  TEST_ASSERT_FALSE(h.frozen());
}

void test_rolling_circle_moves_r_times_angle() {
  // A wheel of radius 30 turned 1 radian rolls 30 px along the floor.
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 30.0f, rollOffset(30, 30, 57.29578f));
}

void test_rolling_egg_rocks_toward_its_lean() {
  // Upright: no offset. Leaning right: the centre moves right (it rolls on its base rather
  // than its base sliding left). Mirror-symmetric.
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, rollOffset(37, 50, 0));
  const float right = rollOffset(37, 50, 20);
  TEST_ASSERT_TRUE(right > 5.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -right, rollOffset(37, 50, -20));
  TEST_ASSERT_TRUE(rollOffset(37, 50, 30) > right);  // further lean, further roll
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_easing_endpoints);
  RUN_TEST(test_spring_converges);
  RUN_TEST(test_stiff_spring_stable_at_30fps);
  RUN_TEST(test_squash_preserves_area);
  RUN_TEST(test_particles_expire);
  RUN_TEST(test_pool_never_overflows);
  RUN_TEST(test_burst_deterministic);
  RUN_TEST(test_burst_flies_outward);
  RUN_TEST(test_shake_decays);
  RUN_TEST(test_hitstop_counts_down);
  RUN_TEST(test_rolling_circle_moves_r_times_angle);
  RUN_TEST(test_rolling_egg_rocks_toward_its_lean);
  return UNITY_END();
}
