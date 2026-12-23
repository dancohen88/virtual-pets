#include "petcore/EggGuide.h"

#include <cmath>
#include <cstring>

#include "petcore/Fx.h"
#include "petcore/Icons.h"
#include "petcore/Speech.h"
#include "petcore/Tuning.h"

namespace petcore {

using namespace tuning;

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kCream = rgb565(255, 248, 230);
const uint16_t kWhite = rgb565(255, 255, 255);
const uint16_t kAccent = rgb565(192, 86, 58);  // "Tap to begin"
const uint16_t kRule = rgb565(232, 216, 191);
const uint16_t kLevel = rgb565(159, 211, 106);
const uint16_t kLevelBubble = rgb565(232, 255, 208);
constexpr int kText = 2;  // Font0 at size 2: 12 x 16 px a letter, as the other speech bubbles
constexpr int kHandSize = 12;

// The card: inset in the dimmed room.
constexpr int kCardX = 16, kCardY = 20, kCardW = 288, kCardH = 200;
constexpr int kTapY = 182;  // "Tap to begin"

// The demonstration after the card is tapped (seconds since the tap), as mocked (art/welcome/).
constexpr float kWarmFrom = 0.6f, kWarmTo = 4.8f, kRubFrom = 1.4f;
constexpr float kLevelFrom = 5.2f, kLevelTo = 7.8f, kDemoEnd = 8.0f;
constexpr float kHandAfterS = 0.8f;  // a hint's hand comes in a moment after its words

constexpr const char* kTitle = "Something's inside!";
constexpr const char* kWarmText = "Keep me warm!";
constexpr const char* kLevelText = "Don't tip me over!";
constexpr const char* kColdText = "Brrr! Stroke me";
constexpr const char* kToppledText = "Oops! Tap me up";
constexpr const char* kQuietText = "Stay with me!";

int textWidth(const char* s) { return static_cast<int>(std::strlen(s)) * 6 * kText; }

// A box with its corners knocked off, inked round: the look of the fetch speech bubble.
void box(Display& d, int x, int y, int w, int h, int border, uint16_t fill) {
  d.fillRect(x + 2, y, w - 4, h, kInk);
  d.fillRect(x, y + 2, w, h - 4, kInk);
  d.fillRect(x + border, y + border, w - 2 * border, h - 2 * border, fill);
}

void level(Display& d, int x, int y) {  // a spirit level: keep it steady
  box(d, x, y, 30, 14, 2, kLevel);
  d.fillEllipse(x + 15, y + 7, 5, 3, kLevelBubble);
  d.fillRect(x + 8, y + 3, 1, 8, kInk);
  d.fillRect(x + 21, y + 3, 1, 8, kInk);
}
}  // namespace

void EggGuide::reset() {
  card_ = false;
  demoT_ = -1.0f;
  problem_ = Problem::None;
  problemT_ = 0.0f;
  say_ = nullptr;
  handShown_ = false;
  redraw_ = true;
}

void EggGuide::woke(const EggState& s, EggPhase phase) {
  problemT_ = 0.0f;  // a fresh look: a hint waits its few seconds again
  if (phase != EggPhase::Hatched && s.screenOnMs < kWelcomeScreenOnMs) {
    if (!card_) redraw_ = true;
    card_ = true;
    cardT_ = 0.0f;
    demoT_ = -1.0f;
  }
  // No banner at the crack or on hatch day: when it hatches stays a surprise.
}

void EggGuide::dismiss() {
  if (!card_) return;
  card_ = false;
  redraw_ = true;
  demoT_ = 0.0f;
  problemT_ = 0.0f;
}

void EggGuide::update(float dt, const EggState& s, EggPhase phase, bool handled, const EggSpot& spot) {
  spot_ = spot;

  say_ = nullptr;
  handShown_ = false;
  handPress_ = false;
  if (card_) {
    cardT_ += dt;
    return;  // the card covers everything; the problems wait behind it
  }

  // The demonstration straight after the card.
  if (demoT_ >= 0.0f) {
    demoT_ += dt;
    if (demoT_ >= kDemoEnd) {
      demoT_ = -1.0f;
    } else {
      if (demoT_ >= kWarmFrom && demoT_ < kWarmTo) say_ = kWarmText;
      if (demoT_ >= kLevelFrom && demoT_ < kLevelTo) say_ = kLevelText;
      if (demoT_ >= kRubFrom && demoT_ < kWarmTo) {
        handShown_ = true;
        handT_ = demoT_ - kRubFrom;
      }
      return;
    }
  }

  // The egg speaks up only when something needs doing, the most urgent first.
  Problem now = Problem::None;
  if (phase != EggPhase::Hatched) {
    if (s.toppled) {
      now = Problem::Toppled;
    } else if (s.warmth < kEggWarmThreshold) {
      now = Problem::Cold;
    } else if (phase == EggPhase::HatchDay && !handled) {
      now = Problem::Quiet;
    }
  }
  if (now != problem_) {
    problem_ = now;
    problemT_ = 0.0f;
  } else {
    problemT_ += dt;
  }
  if (problem_ == Problem::None) return;
  const float c = problemT_ - kEggHintDelayS;
  if (c < 0.0f) return;
  const float m = std::fmod(c, kEggHintEveryS);
  if (m >= kEggHintShowS) return;
  say_ = problem_ == Problem::Toppled ? kToppledText : problem_ == Problem::Cold ? kColdText : kQuietText;
  if (m >= kHandAfterS) {
    handShown_ = true;
    handT_ = m - kHandAfterS;
    handPress_ = problem_ == Problem::Toppled;
  }
}

bool EggGuide::takeRedraw() {
  const bool r = redraw_;
  redraw_ = false;
  return r;
}

Rect EggGuide::bubbleRect() const {
  return say_ ? speechRect(say_, spot_.x, spot_.topY, 292) : Rect{};  // clear of the thermometer
}

Rect EggGuide::handRect() const {
  if (!handShown_) return {};
  int x = spot_.x, y = spot_.centreY;
  if (handPress_) {
    y += std::fmod(handT_, 1.0f) > 0.6f ? 3 : 0;  // a tap now and then
  } else {
    x += static_cast<int>(16.0f * std::sin(handT_ * 9.0f));  // rubbing side to side
  }
  const int r = kHandSize + 4;
  return {x - r, y - r, 2 * r + 1, 2 * r + 1};
}

void EggGuide::addDirty(DirtyRects& d) {
  for (int i = 0; i < prevN_; ++i) d.add(prev_[i]);
  prevN_ = 0;
  if (card_) {
    // The egg and the weather keep moving beneath the card, which hides them: only what shows
    // round its edges is redrawn (the card's box, less its knocked-off corners).
    d.hideUnder({kCardX + 2, kCardY + 2, kCardW - 4, kCardH - 4});
    // On the card itself only "Tap to begin" changes (it blinks).
    const bool on = std::fmod(cardT_, 1.0f) < 0.5f;
    const bool was = std::fmod(cardT_ - 1.0f / 30.0f, 1.0f) < 0.5f;
    if (on != was) d.add({kCardX + 3, kTapY - 2, kCardW - 6, 8 * kText + 4});
    return;
  }
  for (const Rect& r : {bubbleRect(), handRect()}) {
    if (r.empty()) continue;
    d.add(r);
    prev_[prevN_++] = r;
  }
}

void EggGuide::drawCard() {
  display_.shadeEllipse(160, 120, 240, 200, 0.45f);  // the room dims behind it
  box(display_, kCardX, kCardY, kCardW, kCardH, 3, kCream);
  display_.drawText(160 - textWidth(kTitle) / 2, 34, kTitle, kInk, kText);
  display_.fillRect(40, 60, 240, 2, kRule);
  drawIcon(display_, home_, Icon::Hand, 52, 90, kHandSize, false, kCream);
  display_.drawText(84, 84, "Stroke me warm", kInk, kText);
  level(display_, 37, 127);
  display_.drawText(84, 128, "Keep me level", kInk, kText);
  if (std::fmod(cardT_, 1.0f) < 0.5f) {
    const char* tap = "Tap to begin";
    display_.drawText(160 - textWidth(tap) / 2, kTapY, tap, kAccent, kText);
  }
}

void EggGuide::render() {
  if (card_) {
    drawCard();
    return;
  }
  const Rect b = bubbleRect();
  if (!b.empty()) drawSpeech(display_, b, spot_.x, say_);
  const Rect hand = handRect();
  if (!hand.empty()) drawIcon(display_, home_, Icon::Hand, hand.x + hand.w / 2, hand.y + hand.h / 2, kHandSize, false, kWhite);
}

}  // namespace petcore
