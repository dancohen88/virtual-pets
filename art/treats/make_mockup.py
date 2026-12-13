#!/usr/bin/env python3
"""Builds a self-contained, true-pixel mockup of choosing a bought treat (GitHub issue #21).

Like art/shop/make_mockup.py: real renders, simulator frames and the device's own sounds embedded
as data URIs; every option has Yes / No and a feedback box (kept in the browser under a per-build
key, so a rebuilt page starts empty); "Copy my feedback" gathers them. The room behind is the
simulator's own idle frame for each pet (a recorder run). Usage, from the repo root:
    python3 art/treats/make_mockup.py . <recorder dir with rec_sausage_dog/ and rec_husky/> \\
        art/treats/renders/treat_mockup.html
"""
import base64, io, json, struct, sys, time
from pathlib import Path

repo, rec, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
out.parent.mkdir(parents=True, exist_ok=True)
R = repo / "art/models/renders"
png = lambda p: "data:image/png;base64," + base64.b64encode(Path(p).read_bytes()).decode()


def wav(raw, rate=16000):
    pcm = Path(raw).read_bytes(); b = io.BytesIO()
    b.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt ")
    b.write(struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    b.write(b"data" + struct.pack("<I", len(pcm)) + pcm)
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()


img = {f"ui_{k}": png(R / "ui" / f"ui_{k}.png")
       for k in ("biscuit", "biscuit_sm", "bowl", "heart", "moon", "bubbles", "bowl_grey", "heart_grey", "moon_grey", "bubbles_grey")}
for k in ("more", "shop_cheese_md", "shop_jerky_md", "shop_cookie_md", "shop_cheese_chk", "shop_jerky_chk", "shop_cookie_chk"):
    img[f"ui_{k}"] = png(R / "ui_stage7" / f"ui_{k}.png")
img["props_biscuit"] = png(R / "props/props_biscuit.png")
for pet, folder in (("sausage", "rec_sausage_dog"), ("husky", "rec_husky")):
    img[f"{pet}_idle"] = png(next((rec / folder).glob("*_baby_idle_000.png")))
snd = {k: wav(repo / "sounds/device" / f"{k}.raw") for k in ("strip_move", "strip_open", "meter_tap", "pop", "snap", "crunch", "sparkle")}
html = (Path(__file__).parent / "template.html").read_text()
html = (html.replace("/*IMG*/", "const IMG = " + json.dumps(img) + ";")
            .replace("/*SND*/", "const SND = " + json.dumps(snd) + ";")
            .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
out.write_text(html)
print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
