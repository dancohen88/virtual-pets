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
  // The awake room: no bed, and no nest rim (no effect if the home has no awake room).
  void setAwake(bool on) { awake_ = on && hasAwake_; }
  bool awake() const { return awake_; }

  bool night() const { return night_; }
  Weather weather() const { return weather_; }
  int floorY() const { return floorY_; }
  float homeX() const { return homeX_; }
  uint16_t floorColor() const { return floor_; }

  // A sprite as it should look in the current light: darker and bluer at night.
  const Image* lit(const char* name) { return night_ ? images_.getNight(name) : images_.get(name); }

 private:
  void spawn(float dt);

  Display& display_;
  ImageCache& images_;
  int floorY_ = 206;
  float homeX_ = 160.0f;
  uint16_t floor_;
  bool hasGlass_ = false;
  bool hasAwake_ = false;
  bool awake_ = false;
  int gx_ = 0, gy_ = 0, gw_ = 0, gh_ = 0;  // window glass, screen px

  bool night_ = false;
  Weather weather_ = Weather::Clear;
  bool started_ = false;
  bool dirtyNight_ = false;
  bool dirtyAwake_ = false;
  Weather dirtyWeather_ = Weather::Clear;
  bool dirtySeen_ = false;
  fx::Particles drops_{11};
};

}  // namespace petcore
