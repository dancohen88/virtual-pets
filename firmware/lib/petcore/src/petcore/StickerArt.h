#pragma once
// Drawing a sticker and the sticker album (docs/design.md, "Awards book"), shared by the book
// (MoreScreens) and the moment a sticker is earned (StickerMoment). From the pack's art when it
// has it ("sticker/<NN>_big", "sticker/<NN>_thumb", "ui/album"), else simple stand-ins.

#include <vector>

#include "petcore/HomeView.h"
#include "petcore/Platform.h"

namespace petcore {

constexpr int kStickerBigR = 70;    // the stand-ins' radius; the art is ~150 px (big), ~44 (thumb)
constexpr int kStickerThumbR = 21;

// A sticker centred on (cx, cy), scaled by `scale`. Not yet earned: its silhouette in flat grey
// (made in `scratch`), or for a secret one a "?" on a dark disc.
void drawSticker(Display& d, HomeView& home, int index, bool big, bool earned, int cx, int cy, float scale,
                 std::vector<uint16_t>& scratch);
// The album centred on (cx, cy): about 40 x 30 px at scale 1, wide, a stitched spine, pages, a
// sticker on its cover.
void drawAlbum(Display& d, HomeView& home, int cx, int cy, float scale);

}  // namespace petcore
