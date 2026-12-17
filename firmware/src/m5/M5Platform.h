#pragma once
// Platform implementations built on M5Unified. M5Unified also runs on SDL, so the
// simulator and the Core2 share these; only the clock and motion differ.

#include <M5Unified.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(ARDUINO)
#include <esp_heap_caps.h>
#endif

#include "petcore/Platform.h"

// Draws a frame one of two ways:
// - Whole frames (beginFrame/endFrame) into an off-screen canvas in PSRAM, pushed in one go
//   (double buffering, so the screen never shows a half-drawn frame). Simple but slow on the
//   Core2: PSRAM is slow and a full-screen push takes ~32 ms.
// - Regions (beginRegion/endRegion): only the dirty rectangles, each drawn into a small tile in
//   fast internal RAM and sent with DMA while the next tile is being drawn. Drawing calls stay
//   in screen coordinates; this class offsets them into whichever target is active.
class M5CanvasDisplay : public petcore::Display {
 public:
  static constexpr int kTilePixels = 320 * 64;  // 40 KB per tile, two tiles

  void begin() {
    canvas_.setColorDepth(16);
    canvas_.createSprite(M5.Display.width(), M5.Display.height());
    canvas_.setFont(&fonts::Font0);
    for (auto& buf : tileBuf_) {
#if defined(ARDUINO)
      buf = static_cast<uint16_t*>(heap_caps_malloc(kTilePixels * 2, MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
#else
      buf = static_cast<uint16_t*>(std::malloc(kTilePixels * 2));
#endif
    }
    tile_.setColorDepth(16);
    tile_.setFont(&fonts::Font0);
  }
  int width() const override { return canvas_.width(); }
  int height() const override { return canvas_.height(); }
  void setBrightness(uint8_t level) override { M5.Display.setBrightness(level); }

  // --- whole frames
  void beginFrame(uint16_t background) override {
    ++fullFrames;
    target_ = &canvas_;
    ox_ = oy_ = 0;
    canvas_.fillScreen(background);
  }
  void endFrame() override {
    M5.Display.waitDMA();
    canvas_.pushSprite(0, 0);
  }

  // --- regions
  int regionCapacity() const override { return tileBuf_[0] && tileBuf_[1] ? kTilePixels : 0; }
  void beginRegion(int x, int y, int w, int h, uint16_t background) override {
    regionPixels += static_cast<uint32_t>(w) * static_cast<uint32_t>(h);  // for the frame report
    ++regionCount;
    if (!writing_) {
      M5.Display.startWrite();  // hold the bus for the whole frame so DMA pushes can overlap drawing
      writing_ = true;
    }
    // This tile's previous push was two regions ago; pushImageDMA waits for the one before
    // it, so that transfer has finished and the buffer is free to reuse.
    tile_.setBuffer(tileBuf_[next_], w, h, 16);
    tile_.clearClipRect();
    target_ = &tile_;
    ox_ = x;
    oy_ = y;
    tile_.fillScreen(background);
  }
  void endRegion() override {
    M5.Display.pushImageDMA(ox_, oy_, tile_.width(), tile_.height(),
                            reinterpret_cast<const lgfx::swap565_t*>(tileBuf_[next_]));
#if !defined(ARDUINO)
    // Simulator only: keep the whole-frame canvas a copy of what the screen shows, so the
    // preview recorder's PNGs capture region-rendered frames exactly as the device sends them.
    canvas_.pushImage(ox_, oy_, tile_.width(), tile_.height(),
                      reinterpret_cast<const lgfx::swap565_t*>(tileBuf_[next_]));
#endif
    next_ ^= 1;
  }
  // Redrawn since the frame report last read them: pixels and tiles (the report resets them).
  uint32_t regionPixels = 0, regionCount = 0;
  uint32_t fullFrames = 0;

  void finishRegions() override {
    if (writing_) M5.Display.endWrite();  // waits for the last transfer
    writing_ = false;
    target_ = &canvas_;
    ox_ = oy_ = 0;
  }

  // --- drawing (screen coordinates; offset into the active target)
  void fillRect(int x, int y, int w, int h, uint16_t color) override {
    target_->fillRect(x - ox_, y - oy_, w, h, color);
  }
  void drawRect(int x, int y, int w, int h, uint16_t color) override {
    target_->drawRect(x - ox_, y - oy_, w, h, color);
  }
  void fillEllipse(int cx, int cy, int rx, int ry, uint16_t color) override {
    target_->fillEllipse(cx - ox_, cy - oy_, rx, ry, color);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color) override {
    target_->fillTriangle(x0 - ox_, y0 - oy_, x1 - ox_, y1 - oy_, x2 - ox_, y2 - oy_, color);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t color) override {
    target_->drawLine(x0 - ox_, y0 - oy_, x1 - ox_, y1 - oy_, color);
  }
  void drawText(int x, int y, const char* text, uint16_t color, int size) override {
    target_->setTextColor(color);
    target_->setTextSize(size);
    target_->drawString(text, x - ox_, y - oy_);
  }
  void drawImage(const uint16_t* pixels, int w, int h, float x, float y, float pivotX, float pivotY,
                 float angleDeg, float scaleX, float scaleY) override {
    // Spell out the pixel type: M5GFX reads a bare uint16_t* as byte-swapped (the panel's
    // wire order), but our packs store plain little-endian RGB565.
    const auto* px = reinterpret_cast<const lgfx::rgb565_t*>(pixels);
    // The colour key is compared after the pixels are converted to the canvas's own byte order
    // (big-endian), so it has to be byte-swapped too. A wrong key shows as a magenta box
    // around the sprite: the preview recorder catches it.
    const uint32_t key = lgfx::getSwap16(petcore::kTransparent);
    const float tx = x - static_cast<float>(ox_), ty = y - static_cast<float>(oy_);
    if (angleDeg == 0.0f && scaleX == 1.0f && scaleY == 1.0f) {
      // Nothing to resample: a plain copy is pixel-exact and cheapest (backgrounds, overlays).
      target_->pushImage(static_cast<int>(std::lround(tx - pivotX)), static_cast<int>(std::lround(ty - pivotY)),
                         w, h, px, key);
    } else if (angleDeg == 0.0f && scaleX == -1.0f && scaleY == 1.0f) {
      // A plain mirror (the pet running left): each row copied reversed, pixel-exact like the
      // plain copy, so it lands the same in every dirty region (the rotate-zoom path doesn't).
      // Source column c lands on column (x + pivotX) - 1 - c.
      if (static_cast<int>(mirrorRow_.size()) < w) mirrorRow_.resize(w);
      const int left = static_cast<int>(std::lround(tx + pivotX)) - w;
      const int top = static_cast<int>(std::lround(ty - pivotY));
      for (int r = 0; r < h; ++r) {
        const uint16_t* src = pixels + static_cast<size_t>(r) * w;
        for (int c = 0; c < w; ++c) mirrorRow_[w - 1 - c] = src[c];
        target_->pushImage(left, top + r, w, 1, reinterpret_cast<const lgfx::rgb565_t*>(mirrorRow_.data()), key);
      }
    } else if (angleDeg == 0.0f && scaleX == 1.0f && scaleY == -1.0f) {
      // Upside down (the hint's hand pointing at the buttons): the rows in reverse order, pixel-
      // exact like the mirror. Source row r lands on row (y + pivotY) - 1 - r.
      const int left = static_cast<int>(std::lround(tx - pivotX));
      const int bottom = static_cast<int>(std::lround(ty + pivotY)) - 1;
      for (int r = 0; r < h; ++r) {
        target_->pushImage(left, bottom - r, w, 1, px + static_cast<size_t>(r) * w, key);
      }
    } else {
      // Nearest-neighbour rotation (~2 ms for the egg). The anti-aliased version reads four
      // source pixels per output pixel and cost ~25 ms on the ESP32, most of the frame budget.
      target_->pushImageRotateZoom(tx, ty, pivotX, pivotY, angleDeg, scaleX, scaleY, w, h, px, key);
    }
  }
  void shadeEllipse(int cx, int cy, int rx, int ry, float factor) override {
    // Read-modify-write straight on the target's pixel buffer (stored big-endian, so each
    // pixel is byte-swapped on the way in and out).
    auto* buf = static_cast<uint16_t*>(target_->getBuffer());
    if (!buf || rx <= 0 || ry <= 0) return;
    const int w = target_->width(), h = target_->height();
    cx -= ox_;
    cy -= oy_;
    const int k = static_cast<int>(factor * 256.0f);
    for (int dy = -ry; dy <= ry; ++dy) {
      const int y = cy + dy;
      if (y < 0 || y >= h) continue;
      const float t = 1.0f - static_cast<float>(dy * dy) / static_cast<float>(ry * ry);
      const int half = static_cast<int>(static_cast<float>(rx) * std::sqrt(t));
      shadeSpan(buf, w, y, std::max(0, cx - half), std::min(w - 1, cx + half), k);
    }
  }
  void shadeRect(int x, int y, int w, int h, float factor) override {
    auto* buf = static_cast<uint16_t*>(target_->getBuffer());
    if (!buf || w <= 0 || h <= 0) return;
    const int tw = target_->width(), th = target_->height();
    x -= ox_;
    y -= oy_;
    const int k = static_cast<int>(factor * 256.0f);
    for (int row = std::max(0, y); row < std::min(th, y + h); ++row) {
      shadeSpan(buf, tw, row, std::max(0, x), std::min(tw - 1, x + w - 1), k);
    }
  }
  void setClip(int x, int y, int w, int h) override { target_->setClipRect(x - ox_, y - oy_, w, h); }
  void clearClip() override { target_->clearClipRect(); }

  // Save the current whole frame as a PNG (the simulator's preview recorder uses this).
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
  // Darken pixels x0..x1 of one row to k/256, straight on the target's buffer (stored big-endian,
  // so each pixel is byte-swapped on the way in and out).
  static void shadeSpan(uint16_t* buf, int width, int y, int x0, int x1, int k) {
    for (int x = x0; x <= x1; ++x) {
      uint16_t& p = buf[y * width + x];
      const uint16_t c = static_cast<uint16_t>((p >> 8) | (p << 8));
      const int r = ((c >> 11) * k) >> 8, g = (((c >> 5) & 63) * k) >> 8, b = ((c & 31) * k) >> 8;
      const uint16_t d = static_cast<uint16_t>((r << 11) | (g << 5) | b);
      p = static_cast<uint16_t>((d >> 8) | (d << 8));
    }
  }

  M5Canvas canvas_{&M5.Display};
  M5Canvas tile_{&M5.Display};
  uint16_t* tileBuf_[2] = {nullptr, nullptr};
  int next_ = 0;
  bool writing_ = false;
  M5Canvas* target_ = &canvas_;
  int ox_ = 0, oy_ = 0;
  std::vector<uint16_t> mirrorRow_;  // one reversed row, for drawing a sprite mirrored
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
  void play(const int16_t* pcm, size_t samples, int sampleRate, int channel, bool interrupt) override {
    // A channel holds the playing clip plus one queued. Queueing onto a full channel makes
    // playRaw wait for a free slot, which would stall the frame loop: drop the clip instead.
    if (!interrupt && M5.Speaker.isPlaying(static_cast<uint8_t>(channel)) >= 2) return;
    M5.Speaker.playRaw(pcm, samples, static_cast<uint32_t>(sampleRate), false, 1, channel, interrupt);
  }
  // Scales the speaker's master volume from what it was at the first call (as M5Unified set it up).
  void setVolume(float level) override {
    if (loud_ < 0) loud_ = M5.Speaker.getVolume();
    M5.Speaker.setVolume(static_cast<uint8_t>(static_cast<float>(loud_) * level + 0.5f));
  }

 private:
  int loud_ = -1;
};
