"""Review page for the Stage 7 looks (sick, medicine, sulk, plump, wet) of both pets, on their home
floors, composited the way the device draws them. Run after the looks passes:

    blender --background --factory-startup --python art/models/husky_looks.py
    blender --background --factory-startup --python art/models/sausage_dog_looks.py
    blender --background --factory-startup --python art/models/looks_review.py

Output: art/models/renders/looks_review.html. Each loop plays on its own at 1x and 3x (the idle
beside it for comparison); loops with blink layers blink every few seconds; medicine plays once,
then holds sick0 for a second. The spoon's point (baby/@spoon) is marked on a still.

Placement copies the firmware as stroke_review.py does: the anchor at the home's x and 7 px below its
floor line (BabyView kAwakePx), anchors rounded as the pack rounds them, alpha cut at 50%, and the
baby's two-layer shadow (BabyView::render, sized from idle0's width) darkening the floor first.
"""
import base64
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
from lib import toon as tk  # noqa: E402

R = os.path.join(HERE, "renders")
TMP = os.path.join(R, "_looks_review_tmp")
AWAKE_PX = 7
PETS = ("sausage_dog", "husky")
LOOPS = ("sick", "medicine", "sulk", "plump", "wet")


def load(path):
    px = tk.load_rgba(path)[::-1].copy()
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


class Sprite:
    def __init__(self, path=None, anchor=None, px=None):
        if px is not None:
            self.px, self.ox, self.oy = px, 0, 0
            return
        px = load(path)
        ys, xs = np.where(px[..., 3] > 0)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        self.px = px[y0:y1, x0:x1]
        self.ox, self.oy = int(x0 - round(anchor[0])), int(y0 - round(anchor[1]))

    def box(self):
        return [self.ox, self.oy, self.ox + self.px.shape[1], self.oy + self.px.shape[0]]

    def uri(self):
        tmp = os.path.join(TMP, "_uri.png")
        tk.save_rgba(np.ascontiguousarray(self.px[::-1]), tmp)
        with open(tmp, "rb") as f:
            data = base64.b64encode(f.read()).decode()
        os.remove(tmp)
        return {"src": "data:image/png;base64," + data, "ox": self.ox, "oy": self.oy}


def frames_of(json_path):
    with open(json_path) as f:
        spec = json.load(f)
    base = os.path.dirname(json_path)
    return spec, {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()}


def numbered(fr, prefix, suffix=""):
    out, i = [], 0
    while f"{prefix}{i}{suffix}" in fr:
        out.append(fr[f"{prefix}{i}{suffix}"])
        i += 1
    return out


def union(sprites):
    bs = [s.box() for s in sprites]
    return [min(b[0] for b in bs), min(b[1] for b in bs), max(b[2] for b in bs), max(b[3] for b in bs)]


def main():
    os.makedirs(TMP, exist_ok=True)
    with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
        manifest = json.load(f)
    page = {}
    for pet in PETS:
        home_json = os.path.join(ROOT, manifest[pet]["home"])
        with open(home_json) as f:
            home = json.load(f)
        bg = Sprite(px=load(os.path.join(os.path.dirname(home_json), home["frames"]["awake_day"])))
        anchor = (round(home["egg_ground"][0]), round(home["egg_ground"][1]) + AWAKE_PX)
        _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
        idle_f, idle_b = numbered(idle, "idle"), numbered(idle, "idle", "_blink")
        loops, info = {}, {}
        for lp in LOOPS:
            spec, fr = frames_of(os.path.join(R, pet, "looks", f"{pet}_baby_{lp}_frames.json"))
            f, b = numbered(fr, lp), numbered(fr, lp, "_blink")
            pa = (round(spec["anchor"][0]), round(spec["anchor"][1]))
            pts = {k: [round(v[0]) - pa[0], round(v[1]) - pa[1]] for k, v in spec.get("points", {}).items()}
            loops[lp] = {"frames": [s.uri() for s in f], "blinks": [s.uri() for s in b],
                         "fps": spec["loops"][lp]["fps"], "box": union(f), "points": pts}
            info[lp] = (len(f), spec["loops"][lp]["fps"], union(f), pts)
        allb = [l["box"] for l in loops.values()] + [union(idle_f)]
        crop = [max(0, anchor[0] + min(b[0] for b in allb) - 8), max(0, anchor[1] + min(b[1] for b in allb) - 8),
                min(320, anchor[0] + max(b[2] for b in allb) + 8), min(240, anchor[1] + max(b[3] for b in allb) + 6)]
        page[pet] = dict(anchor=anchor, crop=crop, shadow_hw=idle["idle0"].px.shape[1] * 0.42, bg=bg.uri(),
                         idle={"frames": [s.uri() for s in idle_f], "blinks": [s.uri() for s in idle_b], "fps": 8},
                         loops=loops)
        for lp, (n, fps, box, pts) in info.items():
            print(f"{pet} {lp}: {n} frames @ {fps} fps, box {box} from the anchor, points {pts}")
    os.rmdir(TMP)
    write_html(page)
    print("DONE ->", os.path.join(R, "looks_review.html"))


def write_html(page):
    html = """<!doctype html><meta charset="utf-8"><title>Looks review (Stage 7)</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1200px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:19px;margin:26px 0 6px}h3{font-size:15px;margin:0 0 6px}
p{color:var(--muted);margin:4px 0 12px;max-width:75ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px 14px;margin:10px 0;overflow-x:auto}
canvas,img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:16px;align-items:flex-end;flex-wrap:wrap}.cap{font-size:13px;color:var(--muted)}
.sheet{max-width:100%}
</style>
<h1>Stage 7 looks: sick, medicine, sulk, plump, wet</h1>
<p>Each loop on the pet's home floor, composited as the device draws it (anchors rounded as in the
pack, alpha cut at 50%, the baby's two-layer shadow from idle0's width). Left of each row: the
ordinary idle at 1x for comparison; then the loop at 1x (the device is smaller still, ~200 ppi) and
3x. Loops with blink layers blink every few seconds. Medicine plays once, then holds sick0 for a
second, then again. The red dot on the medicine still is <code>baby/@spoon</code>.</p>
<div id="pets"></div>
<script>
const PAGE = __PAGE__;
const NOTES = {sick: "loop: a slow heavy breath, a small shiver at the end", medicine: "once, from sick0, back to sick",
  sulk: "loop: 0-3 breathe, 4-5 peek, 6 huff, 7 turn back", plump: "swap for the idle", wet: "swap for the idle (drips are the firmware's)"};
const load = s => { const i = new Image(); i.src = s.src; return Object.assign(i, {ox: s.ox, oy: s.oy}); };
function shade(im, cx, cy, rx, ry, factor) {
  if (rx <= 0 || ry <= 0) return;
  const k = Math.trunc(factor * 256) / 256;
  for (let dy = -ry; dy <= ry; dy++) {
    const y = cy + dy; if (y < 0 || y >= im.height) continue;
    const half = Math.trunc(rx * Math.sqrt(1 - dy * dy / (ry * ry)));
    for (let x = Math.max(0, cx - half); x <= Math.min(im.width - 1, cx + half); x++) {
      const i = (y * im.width + x) * 4; im.data[i] *= k; im.data[i + 1] *= k; im.data[i + 2] *= k;
    }
  }
}
for (const [pet, d] of Object.entries(PAGE)) {
  const sec = document.createElement("div");
  sec.innerHTML = `<h2>${pet.replace("_", " ")}</h2>`;
  document.getElementById("pets").appendChild(sec);
  const [ax, ay] = d.anchor, [cx0, cy0, cx1, cy1] = d.crop, cw = cx1 - cx0, ch = cy1 - cy0;
  const bg = load(d.bg);
  function player(loop, once, mark) {
    const F = loop.frames.map(load), B = loop.blinks.map(load);
    const screen = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
    const S = screen.getContext("2d");
    const cans = [1, 3].map(k => { const c = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
      c.style.width = cw * k + "px"; return c; });
    let i = 0, blinkUntil = 0, nextBlink = Date.now() + 1500 + Math.random() * 2000, hold = 0;
    function tick() {
      const now = Date.now();
      if (B.length && now > nextBlink) { blinkUntil = now + 150; nextBlink = now + 2000 + Math.random() * 3000; }
      S.drawImage(bg, 0, 0);
      const im = S.getImageData(0, 0, 320, 240);
      shade(im, ax, ay - 2, Math.trunc(d.shadow_hw * 1.05), 9, 0.80);
      shade(im, ax, ay - 3, Math.trunc(d.shadow_hw * 0.55), 4, 0.62);
      S.putImageData(im, 0, 0);
      const f = (now < blinkUntil && B.length ? B : F)[hold ? 0 : i];
      const fr = hold ? once : f;
      S.drawImage(fr, ax + fr.ox, ay + fr.oy);
      for (const c of cans) { const g = c.getContext("2d"); g.imageSmoothingEnabled = false;
        g.drawImage(screen, cx0, cy0, cw, ch, 0, 0, cw, ch); }
      let ms = 1000 / loop.fps;
      if (once) { if (hold) { hold = 0; i = 0; } else if (++i >= F.length) { hold = 1; ms = 1000; } }
      else i = (i + 1) % F.length;
      setTimeout(tick, ms);
    }
    setTimeout(tick, 300);
    return cans;
  }
  const sickHold = load(d.loops.sick.frames[0]);
  for (const [lp, loop] of Object.entries(d.loops)) {
    const card = document.createElement("div"); card.className = "card";
    const b = loop.box, pts = Object.entries(loop.points).map(([k, v]) => `@${k} (${v[0]}, ${v[1]})`).join(", ");
    card.innerHTML = `<h3>${lp}: ${loop.frames.length} frames at ${loop.fps} fps${loop.blinks.length ? ", with blinks" : ""}</h3>
      <div class="cap">${NOTES[lp]}. Box from the anchor: (${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})${pts ? "; points " + pts : ""}</div>
      <div class="row"></div>`;
    sec.appendChild(card);
    const row = card.querySelector(".row");
    const [idle1] = player(d.idle, null);
    row.append(idle1, ...player(loop, lp === "medicine" ? sickHold : null));
    if (lp === "medicine") {
      const still = Object.assign(document.createElement("canvas"), {width: cw, height: ch}); still.style.width = cw * 3 + "px";
      const f0 = load(loop.frames[0]);
      f0.onload = () => { const g = still.getContext("2d"); g.imageSmoothingEnabled = false;
        g.drawImage(bg, cx0, cy0, cw, ch, 0, 0, cw, ch); g.drawImage(f0, ax + f0.ox - cx0, ay + f0.oy - cy0);
        const [px, py] = loop.points.spoon; g.fillStyle = "#e01010"; g.fillRect(ax + px - cx0 - 1, ay + py - cy0 - 1, 3, 3); };
      row.append(still);
    }
  }
  const sheets = document.createElement("div"); sheets.className = "card";
  sheets.innerHTML = "<h3>Contact sheets (3x, on the backdrop)</h3>" +
    Object.keys(d.loops).map(lp => `<div class="cap">${lp}</div><img class="sheet" src="${pet}/looks/${pet}_baby_${lp}_sheet_x3.png">`).join("");
  sec.appendChild(sheets);
}
</script>"""
    with open(os.path.join(R, "looks_review.html"), "w") as f:
        f.write(html.replace("__PAGE__", json.dumps(page)))


main()
