#pragma once
// Platform implementations built on M5Unified. M5Unified also runs on SDL, so the
// simulator and the Core2 share these; only the clock and motion differ.

#include <M5Unified.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "petcore/Platform.h"

// Draws into an off-screen canvas, then pushes the whole frame at once (double
// buffering), so the screen never shows a half-drawn frame.
class M5CanvasDisplay : public petcore::Display {
 public:
  void begin() {
    canvas_.setColorDepth(16);
    canvas_.createSprite(M5.Display.width(), M5.Display.height());
    canvas_.setFont(&fonts::Font0);
  }
  int width() const override { return canvas_.width(); }
  int height() const override { return canvas_.height(); }
  void beginFrame(uint16_t background) override { canvas_.fillScreen(background); }
  void fillRect(int x, int y, int w, int h, uint16_t color) override {
    canvas_.fillRect(x, y, w, h, color);
  }
  void drawRect(int x, int y, int w, int h, uint16_t color) override {
    canvas_.drawRect(x, y, w, h, color);
  }
  void fillEllipse(int cx, int cy, int rx, int ry, uint16_t color) override {
    canvas_.fillEllipse(cx, cy, rx, ry, color);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color) override {
    canvas_.fillTriangle(x0, y0, x1, y1, x2, y2, color);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t color) override {
    canvas_.drawLine(x0, y0, x1, y1, color);
  }
  void drawText(int x, int y, const char* text, uint16_t color, int size) override {
    canvas_.setTextColor(color);
    canvas_.setTextSize(size);
    canvas_.drawString(text, x, y);
  }
  void drawImage(const uint16_t* pixels, int w, int h, float x, float y, float pivotX, float pivotY,
                 float angleDeg, float scaleX, float scaleY) override {
    // Spell out the pixel type: M5GFX reads a bare uint16_t* as byte-swapped (the panel's
    // wire order), but our packs store plain little-endian RGB565.
    const auto* px = reinterpret_cast<const lgfx::rgb565_t*>(pixels);
    // The colour key, as a raw number. The two paths compare it at different stages: the
    // rotate/zoom path in the source format, the plain copy after converting to the canvas's
    // own byte order (big-endian), so that one needs it byte-swapped. Checked by the preview
    // recorder: a wrong key shows as a magenta box around the sprite.
    const uint32_t key = petcore::kTransparent;
    if (angleDeg == 0.0f && scaleX == 1.0f && scaleY == 1.0f) {
      // Nothing to resample: a plain copy is pixel-exact and cheapest (backgrounds, upright eggs).
      canvas_.pushImage(static_cast<int>(std::lround(x - pivotX)),
                        static_cast<int>(std::lround(y - pivotY)), w, h, px,
                        static_cast<uint32_t>(lgfx::getSwap16(key)));
    } else {
      canvas_.pushImageRotateZoomWithAA(x, y, pivotX, pivotY, angleDeg, scaleX, scaleY, w, h, px,
                                        key);
    }
  }
  void endFrame() override { canvas_.pushSprite(0, 0); }

  // Save the current frame as a PNG (the simulator's preview recorder uses this).
  bool savePng(const char* path) {
    size_t len = 0;
    void* png = canvas_.createPng(&len, 0, 0, canvas_.width(), canvas_.height());
    if (!png) return false;
    FILE* f = std::fopen(path, "wb");
    const bool ok = f && std::fwrite(png, 1, len, f) == len;
    if (f) std::fclose(f);
    std::free(png);
    return ok;
  }

 private:
  M5Canvas canvas_{&M5.Display};
};

// Buttons A/B/C are the Core2's touch buttons under the screen (arrow keys in the simulator).
class M5Input : public petcore::Input {
 public:
  petcore::InputFrame poll() override {
    M5.update();
    petcore::InputFrame f;
    f.a = M5.BtnA.wasPressed();
    f.b = M5.BtnB.wasPressed();
    f.c = M5.BtnC.wasPressed();
    const auto touch = M5.Touch.getDetail();
    const bool onScreen = touch.y < M5.Display.height();  // below the screen = buttons
    if (touch.wasPressed() && onScreen) {
      f.tapped = true;
      f.tapX = touch.x;
      f.tapY = touch.y;
    }
    if (touch.isPressed() && onScreen) {  // held down: lets the app see a rubbing finger
      f.touching = true;
      f.touchX = touch.x;
      f.touchY = touch.y;
    }
    return f;
  }
};

class M5Sound : public petcore::Sound {
 public:
  void tone(int frequencyHz, int durationMs) override {
    M5.Speaker.tone(frequencyHz, durationMs);
  }
};
