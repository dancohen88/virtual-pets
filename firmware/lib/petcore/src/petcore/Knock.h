#pragma once
// A hidden knock: a short sequence of single taps on the touch buttons (A = 0, B = 1, C = 2)
// completed within a time window. Single taps on purpose: the Core2's virtual buttons register
// one touch at a time (docs/design.md, "Touch limits"), so sequences work where combos and
// holds don't. Pure logic, shared by the app (credits) and the device's hardware self-test.

#include "petcore/Platform.h"

namespace petcore {

// Which button was pressed this frame: 0 A, 1 B, 2 C, -1 none (A wins if several, which the
// hardware doesn't report anyway).
inline int buttonIndex(const InputFrame& in) { return in.a ? 0 : in.b ? 1 : in.c ? 2 : -1; }

class Knock {
 public:
  Knock(const int* pattern, int length, int windowFrames)
      : pattern_(pattern), length_(length), windowFrames_(windowFrames) {}

  // Call once per frame with the button pressed that frame (or -1). True on the frame the
  // knock is completed in time. A wrong tap, or taking too long, starts over (a wrong tap that
  // is itself the first button of the knock starts it afresh).
  bool update(int pressed) {
    ++frame_;
    if (step_ > 0 && frame_ - startFrame_ > windowFrames_) step_ = 0;  // too slow
    if (pressed < 0) return false;
    if (pressed == pattern_[step_]) {
      if (step_ == 0) startFrame_ = frame_;
      if (++step_ == length_) {
        step_ = 0;
        return true;
      }
    } else {
      step_ = (pressed == pattern_[0]) ? 1 : 0;
      if (step_ == 1) startFrame_ = frame_;
    }
    return false;
  }

 private:
  const int* pattern_;
  int length_;
  int windowFrames_;
  int step_ = 0;
  int frame_ = 0, startFrame_ = 0;
};

}  // namespace petcore
