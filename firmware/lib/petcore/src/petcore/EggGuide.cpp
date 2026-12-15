#include "petcore/EggGuide.h"

#include <cmath>
#include <cstring>

#include "petcore/Fx.h"
#include "petcore/Icons.h"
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
constexpr const char* kCrackBanner = "Hatching tomorrow!";
constexpr const char* kHatchDayBanner = "Hatch day!";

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
  bannerText_ = nullptr;
  seen_ = false;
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
    return;
  }
  if (phase == EggPhase::Cracked) startBanner(kCrackBanner);
  if (phase == EggPhase::HatchDay) startBanner(kHatchDayBanner);
}

void EggGuide::dismiss() {
  if (!card_) return;
  card_ = false;
  redraw_ = true;
  demoT_ = 0.0f;
  problemT_ = 0.0f;
}

void EggGuide::startBanner(const char* text) {
  bannerText_ = text;
  bannerT_ = 0.0f;
}

void EggGuide::update(float dt, const EggState& s, EggPhase phase, bool handled, const EggSpot& spot) {
  spot_ = spot;
  // A new phase while watching: its banner.
  if (seen_ && phase != seenPhase_) {
    if (phase == EggPhase::Cracked) startBanner(kCrackBanner);
    if (phase == EggPhase::HatchDay) startBanner(kHatchDayBanner);
  }
  seen_ = true;
  seenPhase_ = phase;

  say_ = nullptr;
  handShown_ = false;
  handPress_ = false;
  if (card_) {
    cardT_ += dt;
    return;  // the card covers everything; the problems wait behind it
  }
  if (bannerText_) {
    bannerT_ += dt;
    if (bannerT_ >= kGuideBannerS) bannerText_ = nullptr;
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
  if (problem_ == Problem::None || bannerText_) return;  // a banner has the moment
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
  if (!say_) return {};
  const int w = textWidth(say_) + 16, h = 8 * kText + 10;
  int x = spot_.x - w / 2 + 20;
  if (x > 292 - w) x = 292 - w;  // clear of the thermometer
  if (x < 2) x = 2;
  int y = spot_.topY - h - 14;
  if (y < 30) y = 30;  // under the clock
  return {x, y, w, h + 11};  // with its tail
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

Rect EggGuide::bannerRect() const {
  if (!bannerText_) return {};
  const float k = bannerT_ < kGuideBannerS - 0.4f ? fx::easeOutQuad(bannerT_ / 0.4f)
                                                   : 1.0f - fx::easeOutQuad((bannerT_ - (kGuideBannerS - 0.4f)) / 0.4f);
  const int w = textWidth(bannerText_) + 36, h = 34;
  return {(320 - w) / 2, -40 + static_cast<int>(52.0f * k), w, h};
}

void EggGuide::addDirty(DirtyRects& d) {
  for (int i = 0; i < prevN_; ++i) d.add(prev_[i]);
  prevN_ = 0;
  if (card_) {
    // Only "Tap to begin" changes while the card is up (it blinks).
    const bool on = std::fmod(cardT_, 1.0f) < 0.5f;
    const bool was = std::fmod(cardT_ - 1.0f / 30.0f, 1.0f) < 0.5f;
    if (on != was) d.add({kCardX + 3, kTapY - 2, kCardW - 6, 8 * kText + 4});
    return;
  }
  for (const Rect& r : {bubbleRect(), handRect(), bannerRect()}) {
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
  if (!b.empty()) {
    const int h = b.h - 11;
    const int tx = spot_.x < b.x + 12 ? b.x + 12 : spot_.x > b.right() - 12 ? b.right() - 12 : spot_.x;
    display_.fillTriangle(tx - 7, b.y + h - 2, tx + 7, b.y + h - 2, tx, b.y + h + 10, kInk);
    display_.fillTriangle(tx - 4, b.y + h - 3, tx + 4, b.y + h - 3, tx, b.y + h + 6, kWhite);
    box(display_, b.x, b.y, b.w, h, 2, kWhite);
    display_.fillRect(tx - 4, b.y + h - 2, 9, 2, kWhite);  // join the tail
    display_.drawText(b.x + 8, b.y + 5, say_, kInk, kText);
  }
  const Rect hand = handRect();
  if (!hand.empty()) drawIcon(display_, home_, Icon::Hand, hand.x + hand.w / 2, hand.y + hand.h / 2, kHandSize, false, kWhite);
  const Rect ban = bannerRect();
  if (!ban.empty()) {
    box(display_, ban.x, ban.y, ban.w, ban.h, 3, kCream);
    display_.drawText(160 - textWidth(bannerText_) / 2, ban.y + 9, bannerText_, kInk, kText);
  }
}

}  // namespace petcore
