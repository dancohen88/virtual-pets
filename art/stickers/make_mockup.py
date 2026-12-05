#!/usr/bin/env python3
"""Builds a self-contained, true-pixel mockup of the sticker moment and sticker book.

Images (real renders and recorded simulator frames) and sounds (the device's own clips) are
embedded as data URIs, so the page works opened straight from disk. Each view has Yes / No
and a feedback box (kept in the browser; "Copy my feedback" gathers them). Usage, from the
repo root, after recording the husky's preview tour (CLAUDE.md, "Preview frames"):
    python3 art/stickers/make_mockup.py . <recorded frames dir> art/stickers/renders/stickers_mockup.html
(art/**/renders/ is gitignored.) Sticker art is the pets' poses for now; swap in the real
sticker renders when they exist and judge them at "True size".
"""
import base64
import io
import json
import struct
import sys
from pathlib import Path

repo, rec, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
R = repo / "art/models/renders"


def png(path):
    return "data:image/png;base64," + base64.b64encode(Path(path).read_bytes()).decode()


def wav(raw_path, rate=16000):
    pcm = Path(raw_path).read_bytes()
    b = io.BytesIO()
    b.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt ")
    b.write(struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    b.write(b"data" + struct.pack("<I", len(pcm)) + pcm)
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()


img = {}
for pet, folder, egg in (("husky", "husky", "egg_husky"), ("sausage", "sausage_dog", "egg_sausage_dog")):
    pre = R / folder / "baby" / f"{folder}_baby"
    img[f"{pet}_idle"] = png(f"{pre}_idle0.png")
    img[f"{pet}_eat"] = png(f"{pre}_eat_eat2.png")
    img[f"{pet}_sleep"] = png(f"{pre}_sleep_sleep2.png")
    img[f"{pet}_wake"] = png(f"{pre}_sleep_wake0.png")
    img[f"{pet}_pat"] = png(f"{pre}_stroke_pat3.png")
    img[f"{pet}_belly"] = png(f"{pre}_stroke_belly3.png")
    img[f"{pet}_egg"] = png(R / egg / f"{egg}_hatch3_sprite.png")
for k in ("bowl", "heart", "moon", "bubbles", "biscuit", "bone", "tub", "hand"):
    img[f"ui_{k}"] = png(R / "ui" / f"ui_{k}.png")
img["foam"] = png(R / "bath" / "bath_foam1.png")


def frame(beat, pick=-1):
    files = sorted(rec.glob(f"*_{beat}_*.png"))
    return png(files[pick])


img["ref_idle"] = frame("baby_idle", 0)
img["ref_care"] = frame("care_open", -1)
img["ref_credits"] = frame("credits_page1", -1)
snd = {k: wav(repo / "sounds/device" / f"{k}.raw") for k in ("fanfare", "sparkle", "meter_tap")}

html = (Path(__file__).parent / "template.html").read_text()
html = html.replace("/*IMG*/", "const IMG = " + json.dumps(img) + ";")
html = html.replace("/*SND*/", "const SND = " + json.dumps(snd) + ";")
out.write_text(html)
print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
