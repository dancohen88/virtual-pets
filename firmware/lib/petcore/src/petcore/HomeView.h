#pragma once
// The pet's home: the day or night room by the clock, the day's weather falling past the
// window, and the window frame drawn over it so the glazing bars sit in front of the rain.
// Presentation only. Shared by every scene that happens at home (egg now, baby later).
//
// Sprites it looks for (from the home JSON via the asset packer), all anchored where the
// egg/pet stands: home/day + home/night (or a single home/bg), home/frame_day and
// home/frame_night (window frame overlays), home/front_day + home/front_night (the nest's near
// rim), and home/glass (a pixel-less sprite whose rectangle is the window's glass, used to clip
// the weather). Optionally home/awake_day + home/awake_night: the same room with no bed, shown
// while the pet is awake (the bed appears at bedtime, and for the egg, whose nest it is).
// With home/bed_day + home/bed_night (the bed alone, cut out by the packer) the bed slides in
// from the right and back out again instead of popping in and out.

#include <cstdint>

#include "petcore/Dirty.h"
#include "petcore/Fx.h"
#include "petcore/Platform.h"
#include "petcore/Sprites.h"
#include "petcore/Weather.h"

namespace petcore {

class HomeView {
 public:
  HomeView(Display& display, ImageCache& images);

  void update(int64_t localMs, float dt);
  void render(int ox, int oy);       // the whole room (the caller draws the pet on top)
  void renderFront(int ox, int oy);  // the nest's front rim, drawn over the pet's base
  // What changed since the last call: the window while weather falls; everything if the
  // light or weather switched.
  void addDirty(DirtyRects& d);
  // The awake room: no bed, and no nest rim (no effect if the home has no awake room). At once.
  void setAwake(bool on) { setBed(!on, false); }
  // The bed in the room or not; `animate` slides it in or out (over kBedSlideS) when the pack
  // has the bed sprites, else it's there or gone at once.
  void setBed(bool shown, bool animate);
  bool awake() const { return bedT_ <= 0.0f; }
  bool bedVisible() const { return bedT_ > 0.0f; }
  bool bedMoving() const { return bedT_ > 0.0f && bedT_ < 1.0f; }

  bool night() const { return night_; }
  Weather weather() const { return weather_; }
  int floorY() const { return floorY_; }
  float homeX() const { return homeX_; }
  uint16_t floorColor() const { return floor_; }

  // A sprite as it should look in the current light: darker and bluer at night.
  const Image* lit(const char* name) { return night_ ? images_.getNight(name) : images_.get(name); }
  const Image* litSick(const char* name) { return images_.getSick(name, night_); }  // lit, looking unwell
  const Image* plain(const char* name) { return images_.get(name); }  // never dimmed (UI icons)
  // Glowing white (growing up): `level` of ImageCache::kGlowSteps, outshining day or night.
  const Image* glowing(const char* name, int level) { return images_.getGlow(name, level); }
  void dropGlows() { images_.dropGlows(); }
  void trimImages() { images_.trim(); }  // between frames: keeps the decoded pictures in budget
  bool info(const char* name, Sprite& out) const { return images_.info(name, out); }  // size, no decode

 private:
  void spawn(float dt);
  float bedOffsetX(float t) const;  // how far right of its place the bed is, sliding
  Rect bedRect(float t) const;      // the bed and its rim at that point of the slide

  Display& display_;
  ImageCache& images_;
  int floorY_ = 206;
  float homeX_ = 160.0f;
  uint16_t floor_;
  bool hasGlass_ = false;
  bool hasAwake_ = false;
  bool hasBedSprite_ = false;
  float bedT_ = 1.0f;        // 0 gone .. 1 in its place (the egg's nest starts there)
  float bedTarget_ = 1.0f;
  int gx_ = 0, gy_ = 0, gw_ = 0, gh_ = 0;  // window glass, screen px

  bool night_ = false;
  Weather weather_ = Weather::Clear;
  bool started_ = false;
  bool dirtyNight_ = false;
  float dirtyBedT_ = 1.0f;
  Weather dirtyWeather_ = Weather::Clear;
  bool dirtySeen_ = false;
  fx::Particles drops_{11};
};

}  // namespace petcore
