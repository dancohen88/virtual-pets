#!/usr/bin/env python3
"""Builds a self-contained, true-pixel mockup of the shop screen for review.

Like art/stickers/make_mockup.py: real renders and the device's own sounds are embedded as data
URIs, every view has Yes / No and a feedback box (kept in the browser; "Copy my feedback" gathers
them). Item icons for treats and toys are placeholders until their art; the home skins are the
alternative home concepts from Stage 3. Usage, from the repo root:
    python3 art/shop/make_mockup.py . art/shop/renders/shop_mockup.html
"""
import base64, io, json, struct, sys
from pathlib import Path

repo, out = Path(sys.argv[1]), Path(sys.argv[2])
out.parent.mkdir(parents=True, exist_ok=True)
R = repo / "art/models/renders"
png = lambda p: "data:image/png;base64," + base64.b64encode(Path(p).read_bytes()).decode()

def wav(raw, rate=16000):
    pcm = Path(raw).read_bytes(); b = io.BytesIO()
    b.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt ")
    b.write(struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    b.write(b"data" + struct.pack("<I", len(pcm)) + pcm)
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()

img = {f"ui_{k}": png(R / "ui" / f"ui_{k}.png") for k in ("biscuit", "bone", "hand", "heart", "bowl")}
H = repo / "art/homes/renders"
img["sausage_skin0"] = png(H / "sausage_dog/cosy_corner.png")
img["sausage_skin1"] = png(H / "sausage_dog/biscuit_stash.png")
img["husky_skin0"] = png(H / "husky/igloo.png")
img["husky_skin1"] = png(H / "husky/snow_yard.png")
snd = {k: wav(repo / "sounds/device" / f"{k}.raw") for k in ("sparkle", "meter_tap", "bonk", "pop", "snap")}
html = (Path(__file__).parent / "template.html").read_text()
html = html.replace("/*IMG*/", "const IMG = " + json.dumps(img) + ";").replace("/*SND*/", "const SND = " + json.dumps(snd) + ";")
out.write_text(html)
print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
