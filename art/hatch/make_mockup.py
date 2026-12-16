#!/usr/bin/env python3
"""Builds the true-size mockup of the hatch's ending (#44): today it cuts straight from the puppy's
head in the shell to the puppy standing on the floor (and the nest vanishes with it). Two endings
are drawn over the real hatch frames, each hiding the swap.

Like art/sick/make_mockup.py: a self-contained page, Yes / No and a feedback box per question,
"Copy my feedback". The hatch and the room after it are real frames from the simulator's preview
recorder; the shell, the puppy and the rooms are also read out of the asset packs (packpng.py) so
the endings can move them; puffs, shell bits and stars are drawn in the game's style.

Record both pets first (from firmware/; one run at a time), then build (from the repo root):
    RECORD=<dir>/sausage_dog/whole pio run -e sim -t exec
    RECORD=<dir>/husky/whole PET=husky pio run -e sim -t exec
    python3 art/hatch/make_mockup.py <dir>
Output: art/hatch/renders/hatch_mockup.html (gitignored). Standard library only.
"""
import base64
import json
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import packpng  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "art" / "hatch" / "renders" / "hatch_mockup.html"
PETS = {"sausage_dog": "Sausage dog", "husky": "Husky"}
LEAD = [f"hatch_{f:03d}" for f in range(96, 169, 6)]
IDLE = [f"baby_idle_{f:03d}" for f in range(0, 93, 4)]
SPRITES = ["home/day", "home/awake_day", "egg/hatch4"] + [f"baby/idle{i}" for i in range(8)] + \
          [f"baby/excited{i}" for i in range(10)]


def uri(b):
    return "data:image/png;base64," + base64.b64encode(b).decode()


# Rows of egg/hatch4, read off the sprite with a ruler: where the cap on its head ends, and the
# shell's rim just under its paws (the empty shell is the sprite from there down).
CUTS = {"sausage_dog": {"cap": 62, "rim": 112}, "husky": {"cap": 80, "rim": 121}}


def shell_colour(w, h, rgba, rim):
    """The shell's middle tone, from its lit pixels below the rim."""
    cols = []
    for y in range(rim + 10, h - 10):
        for x in range(w):
            i = (y * w + x) * 4
            r, g, b, a = rgba[i:i + 4]
            if a and (max(r, g, b) + min(r, g, b)) / 2 > 120:
                cols.append((r, g, b))
    cols.sort(key=sum)
    return cols[len(cols) // 2] if cols else (220, 170, 110)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rec = Path(sys.argv[1])
    data = {"pets": {}}
    for pet, label in PETS.items():
        run = rec / pet / "whole"
        names = {re.sub(r"^\d+_", "", p.stem): p for p in run.glob("*.png")}
        missing = [f for f in LEAD + IDLE if f not in names]
        if missing:
            sys.exit(f"{run}: missing frames {missing} (record the tour first, see the docstring)")
        sp = packpng.sprites(ROOT / "art" / "packs" / f"{pet}.pack")
        rim, cap = CUTS[pet]["rim"], CUTS[pet]["cap"]
        shell = shell_colour(*sp["egg/hatch4"][:2], sp["egg/hatch4"][4], rim)
        home = sp["home/day"]
        data["pets"][pet] = {
            "label": label,
            "frames": {f: uri(names[f].read_bytes()) for f in LEAD + IDLE},
            "sprites": {n: {"src": uri(packpng.png(sp[n][0], sp[n][1], sp[n][4])), "ox": sp[n][2], "oy": sp[n][3]}
                        for n in SPRITES if n in sp},
            "home": [-home[2], -home[3]],  # the nest's spot: the egg's feet; the puppy stands 7 px lower
            "rim": rim, "cap": cap, "shell": shell,
        }
    html = (Path(__file__).parent / "template.html").read_text()
    html = (html.replace("/*DATA*/", "const DATA = " + json.dumps(data) + ";")
                .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(html)
    print(f"wrote {OUT} ({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
