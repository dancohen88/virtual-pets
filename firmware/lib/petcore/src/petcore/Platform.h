#pragma once
// The hardware abstraction boundary. The game core only ever talks to these small
// interfaces; the simulator and the Core2 each provide their own implementations.

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace petcore {

// 16-bit colour as the display stores it: 5 bits red, 6 green, 5 blue.
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

class Display {
 public:
  virtual ~Display() = default;
  virtual int width() const = 0;
  virtual int height() const = 0;
  virtual void beginFrame(uint16_t background) = 0;
  virtual void fillRect(int x, int y, int w, int h, uint16_t color) = 0;
  virtual void drawRect(int x, int y, int w, int h, uint16_t color) = 0;
  virtual void fillEllipse(int cx, int cy, int rx, int ry, uint16_t color) = 0;
  virtual void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color) = 0;
  virtual void drawLine(int x0, int y0, int x1, int y1, uint16_t color) = 0;
  virtual void drawText(int x, int y, const char* text, uint16_t color, int size = 1) = 0;
  // Draw RGB565 pixels (kTransparent = see-through) so the image point (pivotX, pivotY) lands
  // on screen point (x, y), rotated angleDeg clockwise and scaled along the image's own axes
  // around that point. Rotation samples the nearest pixel (no smoothing: speed matters more).
  virtual void drawImage(const uint16_t* pixels, int w, int h, float x, float y, float pivotX,
                         float pivotY, float angleDeg = 0.0f, float scaleX = 1.0f,
                         float scaleY = 1.0f) = 0;
  // Darken what's already drawn inside an ellipse (factor 0..1): a shadow that keeps the
  // pattern underneath visible, which a flat colour wouldn't.
  virtual void shadeEllipse(int cx, int cy, int rx, int ry, float factor) = 0;
  // The same inside a rectangle (a tray's soft shadow, drawn row by row for rounded corners).
  virtual void shadeRect(int x, int y, int w, int h, float factor) = 0;
  // Limit drawing to a rectangle until clearClip() (e.g. weather seen through a window).
  virtual void setClip(int x, int y, int w, int h) = 0;
  virtual void clearClip() = 0;
  virtual void endFrame() = 0;  // push the finished frame to the screen
  virtual void setBrightness(uint8_t level) = 0;  // backlight 0 (off) .. 255

  // Region rendering (dirty rectangles): send only parts of the screen. For each region,
  // beginRegion clears it to `background`; draw the whole scene in screen coordinates as usual
  // (the display offsets and clips to the region); endRegion sends it. finishRegions() after
  // the last one. regionCapacity() is the most pixels a region may hold (0 = unsupported:
  // use beginFrame/endFrame).
  virtual int regionCapacity() const { return 0; }
  virtual void beginRegion(int x, int y, int w, int h, uint16_t background) {
    (void)x, (void)y, (void)w, (void)h, (void)background;
  }
  virtual void endRegion() {}
  virtual void finishRegions() {}
};

// The colour key: image pixels of this colour (magenta) are see-through.
constexpr uint16_t kTransparent = 0xF81F;

// One frame's worth of input. Buttons are the Core2's three touch buttons under the screen.
struct InputFrame {
  bool a = false, b = false, c = false;  // pressed this frame
  bool tapped = false;                   // screen tapped this frame
  int tapX = 0, tapY = 0;
  bool touching = false;                 // a finger (or the mouse button) is down right now
  int touchX = 0, touchY = 0;
};

class Input {
 public:
  virtual ~Input() = default;
  virtual InputFrame poll() = 0;
};

// One reading of the motion sensor, in screen terms.
// Gravity is in g along the screen's right (gx), down (gy) and out-of-the-glass (gz) axes:
// held upright gx = 0, gy = 1; lying flat face-up gz = -1.
struct MotionFrame {
  float gx = 0.0f, gy = 1.0f, gz = 0.0f;
  bool shake = false;     // a shake was detected this frame
  bool faceDown = false;  // lying face-down (the pet naps)
};

// Sideways lean in degrees: the angle of gravity away from the plane through the screen's
// vertical axis. Works the same whether the device is held upright or lying flat, so
// tilting it left/right (rolling it) always leans the egg. Positive = leaning right.
inline float leanDegrees(const MotionFrame& m) {
  const float mag = std::sqrt(m.gx * m.gx + m.gy * m.gy + m.gz * m.gz);
  if (mag < 0.2f) return 0.0f;  // free fall or no data: treat as upright
  float s = m.gx / mag;
  if (s > 1.0f) s = 1.0f;
  if (s < -1.0f) s = -1.0f;
  return std::asin(s) * 57.29578f;
}

class Motion {
 public:
  virtual ~Motion() = default;
  virtual MotionFrame read() = 0;
};

class Sound {
 public:
  virtual ~Sound() = default;
  virtual void tone(int frequencyHz, int durationMs) = 0;
  // Play 16-bit mono PCM (it must stay valid while playing: clips live in the asset pack).
  // Raising sampleRate raises the pitch. `channel` picks a mixer voice (0..7) so overlapping
  // sounds don't cut each other off; `interrupt` replaces whatever that channel is playing.
  // Without it the clip queues behind the current one, and is dropped if one is already
  // queued (play never waits).
  virtual void play(const int16_t* pcm, size_t samples, int sampleRate, int channel,
                    bool interrupt) = 0;
  // Overall loudness, 0 (silent) .. 1 (as loud as it was made); the players' volume option.
  virtual void setVolume(float level) { (void)level; }
};

// Named blobs that survive power-off: flash (NVS) on the device, files in the simulator.
// SaveStore (Save.h) builds the pet's save slots on top of this.
// Battery and sleep. Device: the AXP192 power chip and ESP32 deep sleep. Simulator: no battery.
class Power {
 public:
  virtual ~Power() = default;
  virtual int batteryPercent() = 0;  // 0..100, or -1 if unknown
  virtual bool externalPower() = 0;  // on USB power
  // Deep sleep until a tap on the screen (or the power button). The device never returns from
  // it: it boots again, loads the save and catches up. Save first.
  // `wakeAfterMs` > 0 also sets a timer (alerts), in real time; 0 sleeps until touched.
  virtual void deepSleep(int64_t wakeAfterMs) = 0;
  virtual bool wokeByTimer() = 0;   // this boot came from deep sleep's timer, not a tap
  virtual void buzz(int ms) = 0;    // the vibration motor (may block for ms: only used while dark)
  virtual void powerOff() = 0;  // switch off; the power button turns it back on. Save first.
};

class Storage {
 public:
  virtual ~Storage() = default;
  // Replace the blob under `key`. False if it couldn't be written.
  virtual bool save(const char* key, const uint8_t* data, size_t length) = 0;
  // Copy the blob under `key` into `data`: its length, or 0 if there's none (or it's bigger
  // than `capacity`).
  virtual size_t load(const char* key, uint8_t* data, size_t capacity) = 0;
};

}  // namespace petcore
