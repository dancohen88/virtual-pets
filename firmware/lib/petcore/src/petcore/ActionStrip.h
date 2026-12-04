#pragma once
// The B strip: a row of action icons along the bottom (docs/design.md, "Needs you can see
// (slice 6)"). The selected one sits up on a highlighted pad, bigger, with its name underneath,
// so it works for a player who can't read yet. Drawing only: App keeps whether it is open and
// which action is selected; the preview recorder draws it too.

#include "petcore/HomeView.h"
#include "petcore/Platform.h"

namespace petcore {

constexpr int kActionCount = 5;  // Feed, Treat, Pet, Sleep, Bath (App's Action order)
constexpr int kStripY = 196;
constexpr int kStripH = 40;

const char* actionLabel(int action);
// The strip with `selected` highlighted; `treats` is today's stash, shown by the biscuit.
void drawActionStrip(Display& d, HomeView& home, int selected, int treats);
// Which action a tap at (x, y) lands on, or -1 off the strip.
int actionStripHit(const Display& d, int x, int y);

}  // namespace petcore
