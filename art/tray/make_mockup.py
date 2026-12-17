#!/usr/bin/env python3
"""Builds the true-size mockup of two polish items from #44: the care panel as a cream tray in the
pill family, and a stronger sick look for the husky (today's pale blue-grey tint sits too close to
its own grey-and-white coat).

Like art/hatch/make_mockup.py: a self-contained page, Yes / No and a feedback box per question
(kept in the browser under a per-build key, so a rebuilt page starts empty), "Copy my feedback".
The rooms are real frames from the simulator's preview recorder (the fetch beat, when the pet has
run out of the room, gives the empty room); the pets and the panel's icons are read out of the
asset packs (art/hatch/packpng.py), so the page can draw the panel the way CarePanel.cpp does and
recolour the pets with the game's own sick formula (Sprites.cpp, sickColour) in JS. The words
use the device's own font (Font0, read from M5GFX).

Record both pets first (from firmware/; one run at a time), then build (from the repo root):
    PET=sausage_dog RECORD=<dir>/sausage_dog/whole pio run -e sim -t exec
    PET=husky RECORD=<dir>/husky/whole pio run -e sim -t exec
    python3 art/tray/make_mockup.py <dir>
Output: art/tray/renders/tray_mockup.html (gitignored). Standard library only.
"""
import base64
import json
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "art" / "hatch"))
import packpng  # noqa: E402

OUT = ROOT / "art" / "tray" / "renders" / "tray_mockup.html"
FONT = ROOT / "firmware/.pio/libdeps/sim/M5GFX/src/lgfx/Fonts/glcdfont.h"
PETS = {"sausage_dog": "Sausage dog", "husky": "Husky"}
# The empty room (the pet has dashed out after the ball), today's panel and a sick teen eating (to
# check the page's sick formula against the game's), as recorded.
FRAMES = {"room": "fetch_out_090", "panel": "care_open_166", "sickeat": "teen_sick_eat_029"}
LOOPS = ["idle", "sick", "pat", "eat"]
ICONS = ["bowl", "bowl_grey", "biscuit", "heart", "heart_grey", "moon", "moon_grey", "bubbles", "bubbles_grey",
         "more", "medicine"]


def uri(b):
    return "data:image/png;base64," + base64.b64encode(b).decode()


def font():
    """Font0's 256 glyphs, 5 column bytes each (bit 0 = top row), as one flat list."""
    body = FONT.read_text()
    body = body[body.index("{", body.index("font[")) + 1:]
    body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body[:body.index("};")], flags=re.S)
    data = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", body)]
    if len(data) < 256 * 5:
        sys.exit(f"font: expected 1280 bytes, found {len(data)} in {FONT}")
    return data[:256 * 5]


def sprite(sp, name):
    w, h, ox, oy, rgba = sp[name]
    return {"src": uri(packpng.png(w, h, rgba)), "ox": ox, "oy": oy, "w": w, "h": h}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rec = Path(sys.argv[1])
    data = {"font": font(), "pets": {}}
    for pet, label in PETS.items():
        run = rec / pet / "whole"
        names = {re.sub(r"^\d+_", "", p.stem): p for p in run.glob("*.png")}
        missing = [f for f in FRAMES.values() if f not in names]
        if missing:
            sys.exit(f"{run}: missing frames {missing} (record the tour first, see the docstring)")
        sp = packpng.sprites(ROOT / "art" / "packs" / f"{pet}.pack")
        sprites = {}
        for stage in ("baby", "teen"):
            for loop in LOOPS:
                i = 0
                while f"{stage}/{loop}{i}" in sp:
                    sprites[f"{stage}/{loop}{i}"] = sprite(sp, f"{stage}/{loop}{i}")
                    i += 1
        for icon in ICONS:
            if f"ui/{icon}" in sp:
                sprites[f"ui/{icon}"] = sprite(sp, f"ui/{icon}")
        data["pets"][pet] = {
            "label": label,
            "frames": {k: uri(names[f].read_bytes()) for k, f in FRAMES.items()},
            "sprites": sprites,
        }
    html = (Path(__file__).parent / "template.html").read_text()
    html = (html.replace("/*DATA*/", "const DATA = " + json.dumps(data) + ";")
                .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(html)
    print(f"wrote {OUT} ({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
