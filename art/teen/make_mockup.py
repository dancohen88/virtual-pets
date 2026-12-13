#!/usr/bin/env python3
"""Builds the true-size review page for the teen look (Stage 8, GitHub issue #30).

Like art/ball/make_mockup.py: a self-contained page (every image a data URI), Yes / No and a
feedback box per question (kept in the browser under a per-build key, so a rebuilt page starts
empty), and "Copy my feedback". The page composites each still on its pet's home the way the
device draws the baby: the anchor at the home's floor point plus BabyView's kAwakePx, alpha cut at
50% (the pack's colour key), and the two-layer shadow sized from the still's width.

Make the stills first (each pet, each variant; "baby" first, it saves the camera the rest use):
    for v in baby A B C P; do TEEN=$v blender --background --factory-startup --python art/models/sausage_dog.py; done
    for v in baby A B C P; do TEEN=$v blender --background --factory-startup --python art/models/husky.py; done
then, from the repo root (standard library only):
    python3 art/teen/make_mockup.py
Output: art/teen/renders/teen_mockup.html (gitignored).
"""
import base64
import json
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "art" / "teen" / "renders" / "teen_mockup.html"
AWAKE_PX = 7  # BabyView.cpp kAwakePx: the baby stands this far below the home's floor line
PETS = {
    "sausage_dog": ("Sausage dog", "art/homes/renders/sausage_dog/tartan_dusk.json", "tartan_dusk_awake_day.png"),
    "husky": ("Husky", "art/homes/renders/husky/snowy_window.json", "snowy_window_awake_day.png"),
}
VARIANTS = ("baby", "A", "B", "C", "P")


def uri(path):
    return "data:image/png;base64," + base64.b64encode(Path(path).read_bytes()).decode()


def main():
    data = {"pets": {}, "biscuit": uri(ROOT / "art/models/renders/props/props_biscuit.png")}
    for pet, (label, home_json, room_png) in PETS.items():
        home = json.loads((ROOT / home_json).read_text())
        anchor = [round(home["egg_ground"][0]), round(home["egg_ground"][1]) + AWAKE_PX]
        folder = ROOT / "art/models/renders" / pet / "teen_concepts"
        variants = {}
        for v in VARIANTS:
            meta = json.loads((folder / f"{pet}_{v}.json").read_text())
            variants[v] = {"img": uri(folder / f"{pet}_{v}.png"), "plump": uri(folder / f"{pet}_{v}_plump.png"),
                           "meta": meta}
        data["pets"][pet] = {"label": label, "room": uri((ROOT / home_json).parent / room_png),
                             "anchor": anchor, "variants": variants}
    html = (Path(__file__).parent / "template.html").read_text()
    html = (html.replace("/*DATA*/", "const DATA = " + json.dumps(data) + ";")
                .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(html)
    print(f"wrote {OUT} ({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
