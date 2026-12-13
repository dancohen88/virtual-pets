#!/usr/bin/env python3
"""Builds a self-contained, true-pixel mockup of the free ball and fetch (GitHub issue #22).

Like art/treats/make_mockup.py: simulator frames and the device's own sounds embedded as data URIs;
every option has Yes / No and a feedback box (kept in the browser under a per-build key, so a
rebuilt page starts empty); "Copy my feedback" gathers them. The page cuts each pet out of the
simulator's idle frames by comparing them with the empty room (home/awake_day), so the pet can be
moved about the room as a stand-in for running art that doesn't exist yet. Usage, from the repo root:
    python3 art/ball/make_mockup.py . <recorder dir with rec_sausage_dog/ and rec_husky/> \\
        art/ball/renders/ball_mockup.html
"""
import base64, io, json, struct, sys, time
from pathlib import Path

repo, rec, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
out.parent.mkdir(parents=True, exist_ok=True)
png = lambda p: "data:image/png;base64," + base64.b64encode(Path(p).read_bytes()).decode()


def wav(raw, rate=16000):
    pcm = Path(raw).read_bytes(); b = io.BytesIO()
    b.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt ")
    b.write(struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    b.write(b"data" + struct.pack("<I", len(pcm)) + pcm)
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()


img = {
    "sausage_room": png(repo / "art/homes/renders/sausage_dog/tartan_dusk_awake_day.png"),
    "husky_room": png(repo / "art/homes/renders/husky/snowy_window_awake_day.png"),
}
for k in ("shop_squeaky_chk", "shop_rope_chk"):
    img[f"ui_{k}"] = png(repo / "art/models/renders/ui_stage7" / f"ui_{k}.png")
for pet, folder in (("sausage", "rec_sausage_dog"), ("husky", "rec_husky")):
    frames = sorted((rec / folder).glob("*_baby_idle_*.png"))[:8]
    for i, f in enumerate(frames):
        img[f"{pet}_idle{i}"] = png(f)
snd = {k: wav(repo / "sounds/device" / f"{k}.raw")
       for k in ("strip_open", "strip_move", "pop", "bump", "bonk", "snap", "sniff", "pant", "grunt", "awoo", "boop", "sparkle", "rustle", "sigh")}
html = (Path(__file__).parent / "template.html").read_text()
html = (html.replace("/*IMG*/", "const IMG = " + json.dumps(img) + ";")
            .replace("/*SND*/", "const SND = " + json.dumps(snd) + ";")
            .replace("/*BUILD*/", "const BUILD = " + json.dumps(time.strftime("%Y%m%d-%H%M%S")) + ";"))
out.write_text(html)
print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
