#!/usr/bin/env python3
"""Builds the true-size mockup of growing up, puppy to teen (Stage 8, GitHub issue #34).

Like art/teen/make_mockup.py: a self-contained page (images and the device's own sounds as data
URIs), Yes / No and a feedback box per question (kept in the browser under a per-build key, so a
rebuilt page starts empty), and "Copy my feedback". The puppy and the teen are the concept stills
from the teen-look pass (TEEN=P and TEEN=baby: today's art), standing where BabyView draws the pet;
the animations are stand-ins built from those stills (moved, squashed, faded), for choosing the
shape of the moment before its art is made. From the repo root (standard library only):
    python3 art/growup/make_mockup.py
Output: art/growup/renders/growup_mockup.html (gitignored).
"""
import base64
import io
import json
import struct
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "art" / "growup" / "renders" / "growup_mockup.html"
AWAKE_PX = 7  # BabyView.cpp kAwakePx
PETS = {
    "sausage_dog": ("Sausage dog", "art/homes/renders/sausage_dog/tartan_dusk.json", "tartan_dusk_awake_day.png",
                    ["alert_sausage", "grunt", "sniff"]),
    "husky": ("Husky", "art/homes/renders/husky/snowy_window.json", "snowy_window_awake_day.png",
              ["alert_husky", "awoo", "pant"]),
}
SOUNDS = ["patter_sausage", "patter_husky", "grumble", "strain", "yawn", "pop", "hatch_pop", "heartbeat",
          "sparkle", "fanfare", "shiver", "rustle", "boop"]


def png(path):
    return "data:image/png;base64," + base64.b64encode(Path(path).read_bytes()).decode()


def wav(name):
    spec = json.loads((ROOT / "sounds/device/sounds.json").read_text())[name]
    pcm = (ROOT / "sounds/device" / spec["file"]).read_bytes()
    rate, b = spec["rate"], io.BytesIO()
    b.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt ")
    b.write(struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    b.write(b"data" + struct.pack("<I", len(pcm)) + pcm)
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()


def main():
    data = {"pets": {}, "snd": {}}
    voices = set()
    for pet, (label, home_json, room_png, voice) in PETS.items():
        home = json.loads((ROOT / home_json).read_text())
        folder = ROOT / "art/models/renders" / pet / "teen_concepts"
        stage = {}
        for key, variant in (("puppy", "P"), ("teen", "baby")):
            stage[key] = {"img": png(folder / f"{pet}_{variant}.png"),
                          "meta": json.loads((folder / f"{pet}_{variant}.json").read_text())}
        data["pets"][pet] = {"label": label, "room": png((ROOT / home_json).parent / room_png),
                             "anchor": [round(home["egg_ground"][0]), round(home["egg_ground"][1]) + AWAKE_PX],
                             "stage": stage, "voice": voice}
        voices.update(voice)
    for name in SOUNDS + sorted(voices):
        data["snd"][name] = wav(name)
    html = (Path(__file__).parent / "template.html").read_text()
    html = (html.replace("/*DATA*/", "const DATA = " + json.dumps(data) + ";")
                .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(html)
    print(f"wrote {OUT} ({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
