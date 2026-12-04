"""Review page for the stroking art: each pet's head pat, roll over, belly-up loop and roll back up
on its home's floor, composited the way the device draws it, the head box (head pat vs body rub)
outlined on a still, and the heart props. Run after the pet and prop scripts:

    blender --background --factory-startup --python art/models/sausage_dog.py
    blender --background --factory-startup --python art/models/husky.py
    blender --background --factory-startup --python art/models/props.py
    blender --background --factory-startup --python art/models/stroke_review.py

Outputs in art/models/renders/stroke_review/: stroke_review.html (plays pat, roll over, belly, roll
back, idle per pet, at 1x and 3x), <pet>_stroke_x2.png (every stroke frame on the floor, rows pat /
roll / belly) and hearts_x4.png.

Placement copies the firmware, as feeding_review.py does: the pet's anchor sits at the home's x and
7 px below its floor line (BabyView kAwakePx), every anchor is rounded as art/pack/build_pack.py
rounds it, alpha is cut at 50% (the pack's colour key), and the baby's two-layer shadow
(BabyView::render, sized from idle0's width) darkens the floor first. Whether the shadow should
widen for the lying-down frames is the firmware's call; this page shows today's.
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
OUT = os.path.join(R, "stroke_review")
AWAKE_PX = 7  # BabyView.cpp kAwakePx: the baby stands this far below the egg's floor line
PETS = ("sausage_dog", "husky")
LOOPS = ("pat", "roll", "belly")


def load(path):
    """RGBA, top row first, alpha cut to 0/1 as the pack does."""
    px = tk.load_rgba(path)[::-1].copy()
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


def save(px, path, scale=1):
    tk.save_rgba(tk.upscale(np.ascontiguousarray(px[::-1]), scale), path)


class Sprite:
    """A frame cropped to its pixels, positioned relative to its rounded anchor (like the pack)."""

    def __init__(self, path, anchor):
        px = load(path)
        ys, xs = np.where(px[..., 3] > 0)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        self.px = px[y0:y1, x0:x1]
        self.ox, self.oy = int(x0 - round(anchor[0])), int(y0 - round(anchor[1]))

    def box(self):
        return [self.ox, self.oy, self.ox + self.px.shape[1], self.oy + self.px.shape[0]]

    def blit(self, dst, x, y):
        h, w = self.px.shape[:2]
        X, Y = x + self.ox, y + self.oy
        sx0, sy0 = max(0, -X), max(0, -Y)
        dx0, dy0 = max(0, X), max(0, Y)
        dx1, dy1 = min(dst.shape[1], X + w), min(dst.shape[0], Y + h)
        if dx1 <= dx0 or dy1 <= dy0:
            return
        src = self.px[sy0:sy0 + dy1 - dy0, sx0:sx0 + dx1 - dx0]
        m = src[..., 3:4]
        dst[dy0:dy1, dx0:dx1] = src * m + dst[dy0:dy1, dx0:dx1] * (1 - m)

    def uri(self):
        tmp = os.path.join(OUT, "_uri.png")
        save(self.px, tmp)
        with open(tmp, "rb") as f:
            data = base64.b64encode(f.read()).decode()
        os.remove(tmp)
        return {"src": "data:image/png;base64," + data, "ox": self.ox, "oy": self.oy}


def frames_of(json_path):
    with open(json_path) as f:
        spec = json.load(f)
    base = os.path.dirname(json_path)
    return spec, {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()}


def shade_ellipse(img, cx, cy, rx, ry, factor):
    """Mirror of M5Platform::shadeEllipse: darken (multiply) what is already drawn, row by row."""
    if rx <= 0 or ry <= 0:
        return
    k = int(factor * 256.0) / 256.0
    for dy in range(-ry, ry + 1):
        y = cy + dy
        if not 0 <= y < img.shape[0]:
            continue
        half = int(rx * np.sqrt(1.0 - dy * dy / (ry * ry)))
        x0, x1 = max(0, cx - half), min(img.shape[1] - 1, cx + half)
        img[y, x0:x1 + 1, :3] *= k


def pet_scene(pet):
    with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
        home_json = os.path.join(ROOT, json.load(f)[pet]["home"])
    with open(home_json) as f:
        home = json.load(f)
    bg = load(os.path.join(os.path.dirname(home_json), home["frames"]["awake_day"]))
    ax = round(home["egg_ground"][0])
    ay = round(home["egg_ground"][1]) + AWAKE_PX
    _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
    idle = {k: v for k, v in idle.items() if "_" not in k}
    spec, stroke = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_stroke_frames.json"))
    pa = (round(spec["anchor"][0]), round(spec["anchor"][1]))
    hb = [round(spec["points"]["headbox0"][0]) - pa[0], round(spec["points"]["headbox0"][1]) - pa[1],
          round(spec["points"]["headbox1"][0]) - pa[0], round(spec["points"]["headbox1"][1]) - pa[1]]
    loops = {lp: [stroke[k] for k in stroke if k.startswith(lp)] for lp in LOOPS}
    boxes = {}
    for lp, fr in loops.items():
        bs = [s.box() for s in fr]
        boxes[lp] = [min(b[0] for b in bs), min(b[1] for b in bs), max(b[2] for b in bs), max(b[3] for b in bs)]
    return dict(bg=bg, anchor=(ax, ay), idle=idle, loops=loops, boxes=boxes, headbox=hb,
                fps={lp: spec.get("loops", {}).get(lp, {}).get("fps", 8) for lp in LOOPS},
                shadow_hw=idle["idle0"].px.shape[1] * 0.42)


def compose(sc, frame):
    """Draw as the device does: room, the baby's two-layer shadow (BabyView::render), the pet."""
    img = sc["bg"].copy()
    ax, ay = sc["anchor"]
    shade_ellipse(img, ax, ay - 2, int(sc["shadow_hw"] * 1.05), 9, 0.80)
    shade_ellipse(img, ax, ay - 3, int(sc["shadow_hw"] * 0.55), 4, 0.62)
    frame.blit(img, ax, ay)
    return img


def outline(img, x0, y0, x1, y1, color=(0.1, 0.75, 0.2)):
    img[y0, x0:x1, :3] = color
    img[y1 - 1, x0:x1, :3] = color
    img[y0:y1, x0, :3] = color
    img[y0:y1, x1 - 1, :3] = color


def main():
    os.makedirs(OUT, exist_ok=True)
    _, props = frames_of(os.path.join(R, "props", "props_frames.json"))
    hearts = {k: props[k] for k in ("heart", "heart_small")}
    page = {}
    for pet in PETS:
        sc = pet_scene(pet)
        ax, ay = sc["anchor"]
        allb = list(sc["boxes"].values()) + [sc["idle"]["idle0"].box()]
        y0 = max(0, ay + min(b[1] for b in allb) - 10)
        y1 = min(240, ay + max(b[3] for b in allb) + 8)
        x0 = max(0, ax + min(b[0] for b in allb) - 10)
        x1 = min(320, ax + max(b[2] for b in allb) + 10)
        # Contact sheet: first cell of each row is idle0 (with the head box on the top row), then
        # every frame of that loop.
        rows = []
        for lp in LOOPS:
            still = compose(sc, sc["idle"]["idle0"])
            if lp == "pat":
                hb = sc["headbox"]
                outline(still, ax + hb[0], ay + hb[1], ax + hb[2], ay + hb[3])
            rows.append([still] + [compose(sc, f) for f in sc["loops"][lp]])
        width = max(len(r) for r in rows)
        blank = np.ones((240, 320, 4), dtype=np.float32)
        gap = np.ones((y1 - y0, 3, 4), dtype=np.float32)
        lines = [np.concatenate(sum([[c[y0:y1, x0:x1], gap] for c in r + [blank] * (width - len(r))], [])[:-1],
                                axis=1) for r in rows]
        hgap = np.ones((3, lines[0].shape[1], 4), dtype=np.float32)
        save(np.concatenate(sum([[ln, hgap] for ln in lines], [])[:-1], axis=0),
             os.path.join(OUT, f"{pet}_stroke_x2.png"), 2)
        bgs = Sprite.__new__(Sprite)
        bgs.px, bgs.ox, bgs.oy = sc["bg"], 0, 0
        page[pet] = dict(anchor=sc["anchor"], crop=[x0, y0, x1, y1], shadow_hw=sc["shadow_hw"],
                         headbox=sc["headbox"], boxes=sc["boxes"], fps=sc["fps"], bg=bgs.uri(),
                         idle=[sc["idle"][f"idle{i}"].uri() for i in range(len(sc["idle"]))],
                         loops={lp: [f.uri() for f in fr] for lp, fr in sc["loops"].items()})
    # The hearts alone at 4x on the backdrop.
    cells = []
    H = max(h.px.shape[0] for h in hearts.values()) + 8
    for h in hearts.values():
        cell = np.zeros((H, h.px.shape[1] + 12, 4), dtype=np.float32)
        y = (H - h.px.shape[0]) // 2
        cell[y:y + h.px.shape[0], 6:6 + h.px.shape[1]] = h.px
        cells.append(tk.over_backdrop(cell))
    save(np.concatenate(cells, axis=1), os.path.join(OUT, "hearts_x4.png"), 4)
    sizes = {f"props/{k}": list(v.px.shape[1::-1]) for k, v in hearts.items()}
    write_html(page, {k: v.uri() for k, v in hearts.items()}, sizes)
    print("DONE ->", OUT)


def write_html(page, hearts, sizes):
    html = """<!doctype html><meta charset="utf-8"><title>Stroking art review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root:not([data-theme="light"]){--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
:root[data-theme="dark"]{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1100px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:18px;margin:28px 0 6px}p{color:var(--muted);margin:4px 0 12px;max-width:70ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin:10px 0;overflow-x:auto}
canvas,img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:18px;align-items:flex-end;flex-wrap:wrap}
.cap{font-size:13px;color:var(--muted)}
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 12px 2px 0;text-align:left}
</style>
<h1>Stroking art: second pass</h1>
<p>Each pet on its home floor, composited as the device draws it (anchors rounded as in the pack,
alpha cut at 50%, the baby's two-layer shadow from idle0's width). The sequence repeats: head pat
(two loops, 8 fps, hearts rising from the head), roll over (12 fps), belly up (two loops, 8 fps,
hearts from the tummy), roll back up (the roll frames backwards), a second of idle. The hearts here
are a sketch of the device's particles. Left: 1x (the device is smaller still, ~200 ppi);
right: 3x. The green box on the still is the head box: a stroke inside it is a head pat.</p>
<div id="pets"></div>
<h2>Every frame on the floor</h2>
<p>Rows: pat, roll, belly. The first cell of each row is idle0, to check the stroke frames line up
with it; the top one has the head box.</p>
<div class="card"><img src="sausage_dog_stroke_x2.png"></div>
<div class="card"><img src="husky_stroke_x2.png"></div>
<h2>Hearts</h2>
<p>props/heart (to read past a fingertip) and props/heart_small, shared by both pets. 4x.</p>
<div class="card"><img src="hearts_x4.png"></div>
<script>
const PAGE = __PAGE__, HEARTS = __HEARTS__, SIZES = __SIZES__;
const load = s => { const i = new Image(); i.src = s.src; return Object.assign(i, {ox: s.ox, oy: s.oy}); };
const draw = (g, s, x, y) => g.drawImage(s, x + s.ox, y + s.oy);
// M5Platform::shadeEllipse: multiply what is already drawn, row by row (Math.trunc = C++'s int cast).
function shade(im, cx, cy, rx, ry, factor) {
  if (rx <= 0 || ry <= 0) return;
  const k = Math.trunc(factor * 256) / 256;
  for (let dy = -ry; dy <= ry; dy++) {
    const y = cy + dy; if (y < 0 || y >= im.height) continue;
    const half = Math.trunc(rx * Math.sqrt(1 - dy * dy / (ry * ry)));
    for (let x = Math.max(0, cx - half); x <= Math.min(im.width - 1, cx + half); x++) {
      const i = (y * im.width + x) * 4;
      im.data[i] *= k; im.data[i + 1] *= k; im.data[i + 2] *= k;
    }
  }
}
const hearts = {big: load(HEARTS.heart), small: load(HEARTS.heart_small)};
for (const [pet, d] of Object.entries(PAGE)) {
  const card = document.createElement("div"); card.className = "card";
  const bx = d.boxes, hb = d.headbox;
  const fmt = b => `(${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})`;
  card.innerHTML = `<h2 style="margin-top:0">${pet.replace("_", " ")}</h2><div class="row"></div>
    <div class="cap" id="cap-${pet}"></div>
    <table><tr><th>from the anchor (px)</th><th>top-left to bottom-right (exclusive)</th></tr>
    <tr><td>head box (idle0)</td><td>${fmt(hb)}</td></tr>
    <tr><td>pat frames</td><td>${fmt(bx.pat)}</td></tr><tr><td>roll frames</td><td>${fmt(bx.roll)}</td></tr>
    <tr><td>belly frames</td><td>${fmt(bx.belly)}</td></tr></table>`;
  document.getElementById("pets").appendChild(card);
  const row = card.querySelector(".row"), cap = card.querySelector(".cap");
  const [cx0, cy0, cx1, cy1] = d.crop, cw = cx1 - cx0, ch = cy1 - cy0;
  const still = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
  still.style.width = cw * 3 + "px"; still.style.maxWidth = "100%";
  const c1 = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
  const c3 = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
  c3.style.width = cw * 3 + "px"; c3.style.maxWidth = "100%";
  row.append(c1, c3);
  const stillRow = document.createElement("div"); stillRow.className = "row";
  stillRow.append(still); card.insertBefore(stillRow, cap);
  const screen = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  const S = screen.getContext("2d"); S.imageSmoothingEnabled = false;
  const bg = load(d.bg), idle = d.idle.map(load), L = {};
  for (const k in d.loops) L[k] = d.loops[k].map(load);
  // The sequence: [frame, ms, phase]
  const seq = [];
  const add = (fr, fps, phase) => fr.forEach(f => seq.push([f, 1000 / fps, phase]));
  add([...L.pat, ...L.pat], d.fps.pat, "pat");
  add(L.roll, d.fps.roll, "roll over");
  add([...L.belly, ...L.belly], d.fps.belly, "belly");
  add([...L.roll].reverse(), d.fps.roll, "roll back up");
  add(idle, 8, "idle");
  const [ax, ay] = d.anchor;
  function floor() {
    S.drawImage(bg, 0, 0);
    const im = S.getImageData(0, 0, 320, 240);
    shade(im, ax, ay - 2, Math.trunc(d.shadow_hw * 1.05), 9, 0.80);
    shade(im, ax, ay - 3, Math.trunc(d.shadow_hw * 0.55), 4, 0.62);
    S.putImageData(im, 0, 0);
  }
  let i = 0, parts = [], last = 0;
  function tick() {
    const [f, ms, phase] = seq[i];
    floor();
    draw(S, f, ax, ay);
    // hearts: from the head on a pat, from the middle of the tummy on a belly rub; rising, drifting out
    if ((phase === "pat" || phase === "belly") && i % 3 === 0) {
      const src = phase === "pat" ? [ax + (hb[0] + hb[2]) / 2, ay + hb[1] + 6]
                                  : [ax + (bx.belly[0] + bx.belly[2]) / 2, ay + bx.belly[1] + 14];
      const dir = (i / 3) % 2 ? 1 : -1;
      parts.push({x: src[0], y: src[1], vx: dir * (0.6 + Math.random() * 0.8), vy: -1.6, life: 14,
                  s: Math.random() < 0.5 ? "big" : "small"});
    }
    for (const p of parts) { p.x += p.vx * 2; p.y += p.vy * 2; p.vy *= 0.94; p.life--; }
    parts = parts.filter(p => p.life > 0);
    for (const p of parts) draw(S, hearts[p.s], Math.round(p.x) - 20, Math.round(p.y) - 16);
    for (const c of [c1, c3]) {
      const g = c.getContext("2d"); g.imageSmoothingEnabled = false;
      g.drawImage(screen, cx0, cy0, cw, ch, 0, 0, cw, ch);
    }
    cap.textContent = `${phase}: frame ${i + 1} of ${seq.length}`;
    i = (i + 1) % seq.length;
    setTimeout(tick, ms);
  }
  idle[0].onload = () => {
    floor(); draw(S, idle[0], ax, ay);
    const g = still.getContext("2d"); g.imageSmoothingEnabled = false;
    g.drawImage(screen, cx0, cy0, cw, ch, 0, 0, cw, ch);
    g.strokeStyle = "#1fbf3a"; g.lineWidth = 1;
    g.strokeRect(ax + hb[0] - cx0 + 0.5, ay + hb[1] - cy0 + 0.5, hb[2] - hb[0] - 1, hb[3] - hb[1] - 1);
  };
  setTimeout(tick, 300);
}
</script>"""
    html = (html.replace("__PAGE__", json.dumps(page)).replace("__HEARTS__", json.dumps(hearts))
            .replace("__SIZES__", json.dumps(sizes)))
    with open(os.path.join(OUT, "stroke_review.html"), "w") as f:
        f.write(html)


main()
