#!/usr/bin/env python3
"""Builds a self-contained, true-pixel mockup of the sticker moment and sticker book.

Images (real renders and recorded simulator frames) and sounds (the device's own clips) are
embedded as data URIs, so the page works opened straight from disk. Each view has Yes / No
and a feedback box (kept in the browser; "Copy my feedback" gathers them). Usage, from the
repo root, after recording the husky's preview tour (CLAUDE.md, "Preview frames"):
    python3 art/stickers/make_mockup.py . <recorded frames dir> art/stickers/renders/stickers_mockup.html
(art/**/renders/ is gitignored.) The stickers and the album are the real renders: run
art/models/stickers.py for husky, sausage_dog and album first.
"""
import base64
import io
import json
import struct
import sys
import time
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
S = R / "stickers"
for pet, folder in (("husky", "husky"), ("sausage", "sausage_dog")):
    for i in range(24):
        for size in ("big", "thumb"):
            img[f"{pet}_st{i}_{size}"] = png(S / folder / f"sticker_{i}_{size}.png")
for k in ("album", "album_2x"):
    img[f"ui_{k}"] = png(S / "album" / f"ui_{k}.png")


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
# A build stamp: the page keeps answers in localStorage under a key that includes it, so each
# rebuilt page starts empty (round 1's notes once showed up again as if they were new).
html = html.replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";")
out.write_text(html)
print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
