#include "petcore/SickGuide.h"

#include <cmath>

#include "petcore/Icons.h"
#include "petcore/Pill.h"
#include "petcore/Speech.h"
#include "petcore/Tuning.h"

namespace petcore {

using namespace tuning;

namespace {
const uint16_t kInk = rgb565(60, 35, 20);
const uint16_t kWhite = rgb565(255, 255, 255);
constexpr int kHandSize = 12;
constexpr int kHandX = 160, kHandY = 222;  // pointing down at the buttons under the screen

// Each request, within its kSickHintEveryS cycle (seconds after the wait), as mocked.
constexpr float kPoorlyTo = 2.6f, kMedicineFrom = 3.0f, kMedicineTo = 6.0f, kMedicineHand = 3.8f;
constexpr float kBedTo = 3.6f, kBedHand = 0.8f;
// The one-offs as it gets up.
constexpr float kStillFrom = 0.6f, kStillTo = 3.0f, kLetFrom = 3.4f, kLetTo = 6.4f;
constexpr float kBetterFrom = 0.3f, kBetterTo = 3.6f, kCheerAt = 2.0f;

constexpr const char* kPoorly = "I feel poorly...";
constexpr const char* kMedicine = "Medicine please!";
constexpr const char* kBed = "Sleepy... bed please";
constexpr const char* kStill = "Still poorly...";
constexpr const char* kLetMe = "Let me sleep";
constexpr const char* kBetter = "I feel better!";
}  // namespace

void SickGuide::update(float dt, const PetState& s, bool free, const Rect& head) {
  head_ = head;
  sick_ = s.sick;
  say_ = nullptr;
  handShown_ = false;

  // Getting up: cured in that sleep, or woken before it.
  if (s.sleeping && !wasSleeping_) sickInBed_ = s.sick, dosedInBed_ = s.medicated;
  if (!s.sleeping && wasSleeping_ && sickInBed_) {
    onceCured_ = !s.sick;
    onceDosed_ = dosedInBed_ && s.medicated;
    onceT_ = 0.0f;
    problemT_ = 0.0f;
  }
  if (s.sleeping) onceT_ = -1.0f;
  wasSleeping_ = s.sleeping;

  if (onceT_ >= 0.0f) {
    onceT_ += dt;
    if (onceCured_) {
      if (onceT_ >= kCheerAt && onceT_ - dt < kCheerAt) cheer_ = true;  // a hop, after the stretch and yawn
      if (onceT_ >= kBetterFrom && onceT_ < kBetterTo) say_ = kBetter;
      if (onceT_ >= kBetterTo) onceT_ = -1.0f;
    } else {
      // "Let me sleep" only when the bed will take it: dosed, its cure cut short. Without medicine
      // a rested pet won't settle in the day and sleep doesn't cure it, so it goes back to asking
      // for medicine instead (from the device: it asked for bed, then wouldn't sleep).
      if (onceT_ >= kStillFrom && onceT_ < kStillTo) say_ = kStill;
      if (onceDosed_ && onceT_ >= kLetFrom && onceT_ < kLetTo) say_ = kLetMe;
      if (onceT_ >= (onceDosed_ ? kLetTo : kStillTo)) onceT_ = -1.0f;
    }
    if (onceT_ >= 0.0f) return;
  }

  const int now = !s.sick || s.sleeping ? 0 : s.medicated ? 2 : 1;
  if (now != problem_ || !free) {
    problem_ = now;
    problemT_ = 0.0f;
    return;
  }
  problemT_ += dt;
  if (problem_ == 0) return;
  const float c = problemT_ - kSickHintDelayS;
  if (c < 0.0f) return;
  const float m = std::fmod(c, kSickHintEveryS);
  if (problem_ == 1) {
    if (m < kPoorlyTo) say_ = kPoorly;
    if (m >= kMedicineFrom && m < kMedicineTo) say_ = kMedicine;
    if (m >= kMedicineHand && m < kMedicineTo) handShown_ = true, handT_ = m - kMedicineHand;
  } else {
    if (m < kBedTo) say_ = kBed;
    if (m >= kBedHand && m < kBedTo) handShown_ = true, handT_ = m - kBedHand;
  }
}

bool SickGuide::takeCheer() {
  const bool c = cheer_;
  cheer_ = false;
  return c;
}

Rect SickGuide::bubbleRect() const {
  return say_ ? speechRect(say_, head_.x + head_.w / 2, head_.y) : Rect{};
}

Rect SickGuide::handRect() const {
  if (!handShown_) return {};
  const int bob = static_cast<int>(std::lround(3.0f * std::sin(handT_ * 7.0f)));
  return {kHandX - 44, kHandY - kHandSize - 6 + bob, 89, 2 * kHandSize + 8};
}

void SickGuide::addDirty(DirtyRects& d) {
  for (int i = 0; i < prevN_; ++i) d.add(prev_[i]);
  prevN_ = 0;
  for (const Rect& r : {bubbleRect(), handRect()}) {
    if (r.empty()) continue;
    d.add(r);
    prev_[prevN_++] = r;
  }
}

void SickGuide::render() {
  const Rect b = bubbleRect();
  if (!b.empty()) drawSpeech(display_, b, head_.x + head_.w / 2, say_);
  const Rect h = handRect();
  if (h.empty()) return;
  // The hand upside down, its finger at the buttons, with A and B as keycaps either side of it
  // (the same chips as the hint bar, Pill.h).
  const int cy = h.y + h.h / 2;
  drawIconTurned(display_, home_, Icon::Hand, kHandX, cy, kHandSize, kWhite);
  drawKeyChip(display_, kHandX - 42, cy - kChipSize / 2, 'A');
  drawKeyChip(display_, kHandX + 20, cy - kChipSize / 2, 'B');
}

}  // namespace petcore
