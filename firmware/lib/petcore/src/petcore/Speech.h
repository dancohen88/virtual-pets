#pragma once
// A speech bubble in the device font (Font0 at size 2), with a tail pointing down at whoever is
// speaking: the egg's hints (EggGuide) and the sick pet's (SickGuide) look the same.

#include "petcore/Dirty.h"
#include "petcore/Platform.h"

namespace petcore {

// The bubble's box for `text`, its tail pointing at (x, topY): centred a little right of x, kept
// within [8, right] across (an 8 px safe margin from the screen's edges) and under the clock
// (y >= 30). The rect includes the tail.
Rect speechRect(const char* text, int x, int topY, int right = 312);
// Draws it (rect from speechRect), its tail at tailX, clamped to the box's ends.
void drawSpeech(Display& d, const Rect& r, int tailX, const char* text);

}  // namespace petcore
