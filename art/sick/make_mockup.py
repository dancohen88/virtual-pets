#!/usr/bin/env python3
"""Builds the true-size mockup of the sick pet's hints: what to do to make it better (#42, soak).

Like art/growup/make_mockup.py: a self-contained page, Yes / No and a feedback box per question
(kept in the browser under a per-build key, so a rebuilt page starts empty), "Copy my feedback".
The screens under the overlays are real frames from the simulator's preview recorder, so the egg,
room, pet and care panel are exactly what the device draws; the overlays (bubbles, the pointing
hand, the slot's pulse) are drawn on top with the device's own font (Font0, the classic 6x8 GLCD
font, read from M5GFX) at the sizes the firmware would use.

Record both pets first (from firmware/; one run at a time), then build (from the repo root):
    PET=sausage_dog RECORD=<dir>/sausage_dog/whole pio run -e sim -t exec
    PET=husky RECORD=<dir>/husky/whole pio run -e sim -t exec
    python3 art/sick/make_mockup.py <dir>
Output: art/sick/renders/sick_mockup.html (gitignored). Standard library only.
"""
import base64
import json
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "art" / "sick" / "renders" / "sick_mockup.html"
FONT = ROOT / "firmware/.pio/libdeps/sim/M5GFX/src/lgfx/Fonts/glcdfont.h"
PETS = {"sausage_dog": "Sausage dog", "husky": "Husky"}
FRAMES = ["mood_sick_000", "mood_sick_012", "mood_sick_024", "mood_sick_036", "mood_medicine_000",
          "mood_medicine_012", "mood_medicine_024", "mood_medicine_036", "care_open_016", "care_medicine_019",
          "sleep_into_bed_015", "sleep_into_bed_105", "sleep_zs_050", "sleep_wake_030", "baby_idle_000"]


def png(path):
    return "data:image/png;base64," + base64.b64encode(Path(path).read_bytes()).decode()


def font():
    """Font0's 256 glyphs, 5 column bytes each (bit 0 = top row), as one flat list."""
    body = FONT.read_text()
    body = body[body.index("{", body.index("font[")) + 1:]
    body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body[:body.index("};")], flags=re.S)
    data = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", body)]
    if len(data) < 256 * 5:
        sys.exit(f"font: expected 1280 bytes, found {len(data)} in {FONT}")
    return data[:256 * 5]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rec = Path(sys.argv[1])
    data = {"font": font(), "pets": {}}
    for pet, label in PETS.items():
        run = rec / pet / "whole"
        names = {re.sub(r"^\d+_", "", p.stem): p for p in run.glob("*.png")}
        missing = [f for f in FRAMES if f not in names]
        if missing:
            sys.exit(f"{run}: missing frames {missing} (record the tour first, see the docstring)")
        data["pets"][pet] = {"label": label, "frames": {f: png(names[f]) for f in FRAMES}}
    html = (Path(__file__).parent / "template.html").read_text()
    html = (html.replace("/*DATA*/", "const DATA = " + json.dumps(data) + ";")
                .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(html)
    print(f"wrote {OUT} ({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
