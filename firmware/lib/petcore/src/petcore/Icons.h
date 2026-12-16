#pragma once
// Small icons for the needs meters, the thought bubble and the action strip (docs/design.md,
// "Needs you can see (slice 6)"). Each is drawn from the asset pack's "ui/<name>" sprite when it
// has one, else from simple inked shapes. A meter is the icon drawn grey, then in colour up to
// its level from the bottom, so it fills like a glass.

#include "petcore/HomeView.h"
#include "petcore/Platform.h"

namespace petcore {

enum class Icon { Bone, Heart, Moon, Bubbles, Bowl, Biscuit, Hand, Tub, Medicine };

const char* iconName(Icon icon);  // "bone", "heart", ... (the sprite is "ui/<name>")
uint16_t iconColor(Icon icon);

// The icon centred on (cx, cy), about 2 * size px across, in its own colour (or grey when
// `grey`). `paper` is the colour behind it (the moon's crescent is cut out with it). From the art,
// sizes up to kSmallIcon use the small sprite ("ui/<name>_sm"), larger ones the full one; icons
// are never dimmed at night, as the card and strip behind them aren't.
constexpr int kSmallIcon = 10;
void drawIcon(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, bool grey, uint16_t paper);
// The same icon upside down (the hand pointing down at the buttons); upright without the art.
void drawIconTurned(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, uint16_t paper);
// A meter: grey, filled with colour from the bottom up to `level` (0..1).
void drawMeter(Display& d, HomeView& home, Icon icon, int cx, int cy, int size, float level, uint16_t paper);

}  // namespace petcore
