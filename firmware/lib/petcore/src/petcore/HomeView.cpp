#include "petcore/HomeView.h"

namespace petcore {

namespace {

const uint16_t kFloorDefault = rgb565(232, 206, 186);
// Rain must contrast with the sky behind it: dark streaks on a pale day sky, pale at night.
const uint16_t kRainDay = rgb565(78, 100, 146);
const uint16_t kRainNight = rgb565(176, 196, 232);
const uint16_t kSnow = rgb565(255, 255, 255);
const uint16_t kSnowNight = rgb565(222, 232, 255);

constexpr float kBedSlideS = 0.45f;  // the bed sliding in or out

const Image* background(ImageCache& images, bool night, bool awake) {
  if (awake) {
    if (const Image* img = images.get(night ? "home/awake_night" : "home/awake_day")) return img;
  }
  const Image* img = images.get(night ? "home/night" : "home/day");
  return img ? img : images.get("home/bg");
}

}  // namespace

HomeView::HomeView(Display& display, ImageCache& images)
    : display_(display), images_(images), floor_(kFloorDefault) {
  if (const Image* home = background(images_, false, false)) {
    // The background's anchor is where the egg/pet stands.
    homeX_ = static_cast<float>(-home->ox);
    floorY_ = -home->oy;
    const int fx = -home->ox, fy = -home->oy + 3;
    if (fx >= 0 && fy >= 0 && fx < home->w && fy < home->h) {
      floor_ = home->pixels[static_cast<size_t>(fy) * home->w + fx];
    }
  }
  Sprite awake;
  hasAwake_ = images_.info("home/awake_day", awake);
  Sprite bed;
  hasBedSprite_ = hasAwake_ && images_.info("home/bed_day", bed);
  Sprite glass;
  if (images_.info("home/glass", glass)) {
    hasGlass_ = true;
    gx_ = static_cast<int>(homeX_) + glass.ox;
    gy_ = floorY_ + glass.oy;
    gw_ = glass.w;
    gh_ = glass.h;
  }
}

void HomeView::setBed(bool shown, bool animate) {
  if (!hasAwake_) shown = true;  // no bed-less room: the bed is always there
  bedTarget_ = shown ? 1.0f : 0.0f;
  if (!animate || !hasBedSprite_) bedT_ = bedTarget_;
}

// Whole pixels only, wherever it is drawn or its dirty box worked out: a fractional x would put
// the sprite a pixel past the box the dirty regions redraw.
float HomeView::bedOffsetX(float t) const {
  Sprite bed;
  if (!images_.info("home/bed_day", bed)) return 0.0f;
  // From just off the right edge; eases into place (and out again from rest).
  const float away = static_cast<float>(display_.width()) - (homeX_ + static_cast<float>(bed.ox)) + 2.0f;
  const float u = 1.0f - t;
  return away * u * u * u;
}

Rect HomeView::bedRect(float t) const {
  if (t <= 0.0f) return {};
  const int off = static_cast<int>(bedOffsetX(t));
  Rect r{};
  for (const char* name : {"home/bed_day", "home/front_day"}) {
    Sprite s;
    if (!images_.info(name, s)) continue;
    const Rect sr{static_cast<int>(homeX_) + s.ox + off, floorY_ + s.oy, s.w, s.h};
    r = r.empty() ? sr : unite(r, sr);
  }
  return r;
}

void HomeView::update(int64_t localMs, float dt) {
  night_ = !isDaylight(localMs);
  weather_ = weatherOn(localMs);
  if (bedT_ < bedTarget_) bedT_ = bedT_ + dt / kBedSlideS > bedTarget_ ? bedTarget_ : bedT_ + dt / kBedSlideS;
  if (bedT_ > bedTarget_) bedT_ = bedT_ - dt / kBedSlideS < bedTarget_ ? bedTarget_ : bedT_ - dt / kBedSlideS;
  if (!hasGlass_) return;
  if (!started_) {
    // Pre-warm: run the weather for a few seconds so the window doesn't start empty.
    started_ = true;
    for (int i = 0; i < 120; ++i) {
      spawn(1.0f / 30.0f);
      drops_.update(1.0f / 30.0f);
    }
  }
  spawn(dt);
  drops_.update(dt);
}

void HomeView::spawn(float dt) {
  fx::Rng& rng = drops_.rng();
  const float h = static_cast<float>(gh_ + 10);
  if (weather_ == Weather::Rain) {
    // About one streak per 18 px of window width per frame, slanting a little in the wind.
    const float perFrame = static_cast<float>(gw_) / 18.0f * dt * 30.0f;
    for (float n = perFrame; n > 0.0f; n -= 1.0f) {
      if (n < 1.0f && rng.unit() > n) break;
      fx::Emit e;
      e.kind = fx::ParticleKind::Streak;
      e.color = night_ ? kRainNight : kRainDay;
      e.size = 2.2f;  // ~7 px long at this speed
      e.vx = -40.0f;
      e.vy = 330.0f;
      e.x = static_cast<float>(gx_) + rng.range(0.0f, static_cast<float>(gw_) + 20.0f);
      e.y = static_cast<float>(gy_) - 6.0f;
      e.life = h / e.vy / fx::kFlickerFrom;  // flicker-out happens below the glass, unseen
      drops_.emit(e);
    }
  } else if (weather_ == Weather::Snow) {
    if (rng.unit() > static_cast<float>(gw_) / 160.0f * dt * 30.0f) return;
    fx::Emit e;
    e.kind = fx::ParticleKind::Dot;
    e.color = night_ ? kSnowNight : kSnow;
    e.size = rng.unit() < 0.3f ? 2.0f : 1.4f;  // a few bigger, nearer flakes
    e.vx = rng.range(-10.0f, 6.0f);
    e.vy = rng.range(22.0f, 38.0f);
    e.x = static_cast<float>(gx_) + rng.range(0.0f, static_cast<float>(gw_));
    e.y = static_cast<float>(gy_) - 3.0f;
    e.life = h / e.vy / fx::kFlickerFrom;
    drops_.emit(e);
  }
}

void HomeView::render(int ox, int oy) {
  // At rest in its place, the room with the bed baked in; otherwise the bare room, plus the bed
  // sprite wherever it has slid to.
  const Image* bg = background(images_, night_, bedT_ < 1.0f);
  if (!bg) {
    display_.fillRect(0, floorY_ + oy, display_.width(), display_.height() - floorY_ + 8, floor_);
    return;
  }
  display_.drawImage(bg->pixels.data(), bg->w, bg->h, static_cast<float>(ox), static_cast<float>(oy),
                     0.0f, 0.0f);
  if (bedMoving()) {
    if (const Image* bed = images_.get(night_ ? "home/bed_night" : "home/bed_day")) {
      display_.drawImage(bed->pixels.data(), bed->w, bed->h,
                         homeX_ + static_cast<float>(static_cast<int>(bedOffsetX(bedT_)) + bed->ox + ox),
                         static_cast<float>(floorY_ + bed->oy + oy), 0.0f, 0.0f);
    }
  }
  if (hasGlass_ && weather_ != Weather::Clear) {
    display_.setClip(gx_ + ox, gy_ + oy, gw_, gh_);
    drops_.render(display_, ox, oy);
    display_.clearClip();
  }
  if (const Image* frame = images_.get(night_ ? "home/frame_night" : "home/frame_day")) {
    display_.drawImage(frame->pixels.data(), frame->w, frame->h,
                       homeX_ + static_cast<float>(frame->ox + ox),
                       static_cast<float>(floorY_ + frame->oy + oy), 0.0f, 0.0f);
  }
}

void HomeView::renderFront(int ox, int oy) {
  if (bedT_ <= 0.0f) return;  // no bed in the room
  if (const Image* front = images_.get(night_ ? "home/front_night" : "home/front_day")) {
    display_.drawImage(front->pixels.data(), front->w, front->h,
                       homeX_ + static_cast<float>(static_cast<int>(bedOffsetX(bedT_)) + front->ox + ox),
                       static_cast<float>(floorY_ + front->oy + oy), 0.0f, 0.0f);
  }
}

void HomeView::addDirty(DirtyRects& d) {
  const bool bedJumped = (bedT_ <= 0.0f) != (dirtyBedT_ <= 0.0f) && !hasBedSprite_;
  if (!dirtySeen_ || night_ != dirtyNight_ || weather_ != dirtyWeather_ || bedJumped) {
    d.addFull();
  } else {
    if (hasGlass_ && weather_ != Weather::Clear) d.add({gx_, gy_, gw_, gh_});
    if (bedT_ != dirtyBedT_) {  // where the bed was, and where it is now
      const Rect was = bedRect(dirtyBedT_), now = bedRect(bedT_);
      if (!was.empty()) d.add(was);
      if (!now.empty()) d.add(now);
    }
  }
  dirtySeen_ = true;
  dirtyNight_ = night_;
  dirtyBedT_ = bedT_;
  dirtyWeather_ = weather_;
}

}  // namespace petcore
