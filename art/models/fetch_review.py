"""Review page for the fetch art (GitHub issue #22): each pet on its home floor, composited the way
the device draws it, playing a scripted game of fetch at 1x and 3x, plus every loop on its own and a
contact sheet of every frame. Run after the pet scripts and art/models/fetch.py:

    blender --background --factory-startup --python art/models/fetch.py
    blender --background --factory-startup --python art/models/fetch_review.py

Outputs in art/models/renders/fetch_review/: fetch_review.html and <pet>_fetch_x2.png.

Placement copies the firmware, as stroke_review.py does: the pet's anchor sits at the home's x and
7 px below its floor line (BabyView kAwakePx), anchors are rounded as art/pack/build_pack.py rounds
them, alpha is cut at 50% (the pack's colour key), and the baby's two-layer shadow (BabyView::render,
sized from idle0's width) is drawn under the anchor wherever the pet is. Travelling poses face right
and are mirrored about the anchor (scaleX -1) to go left. The ball is drawn as the firmware draws it:
props/ball<i> centred radius-high over its floor spot, with a sketch of a shadow under it (the
firmware's own is its call). The script of the game is a stand-in for Fetch.cpp: an in-room fetch
to the right, then a long throw out of the room to the left (the husky overshoots and skids).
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
OUT = os.path.join(R, "fetch_review")
AWAKE_PX = 7
PETS = ("sausage_dog", "husky")
LOOPS = ("run", "carry", "turn", "grab", "drop", "ready", "puffed", "skid")
SPEED = {"sausage_dog": 220, "husky": 300}  # px/s on screen, from the mockup (art/ball/template.html)


def load(path):
    px = tk.load_rgba(path)[::-1].copy()
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


def save(px, path, scale=1):
    tk.save_rgba(tk.upscale(np.ascontiguousarray(px[::-1]), scale), path)


class Sprite:
    def __init__(self, path, anchor):
        px = load(path)
        ys, xs = np.where(px[..., 3] > 0)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        self.px = px[y0:y1, x0:x1]
        self.ox, self.oy = int(x0 - round(anchor[0])), int(y0 - round(anchor[1]))

    def blit(self, dst, x, y, mirror=False):
        px = self.px[:, ::-1] if mirror else self.px
        h, w = px.shape[:2]
        X = x - (self.ox + w) if mirror else x + self.ox
        Y = y + self.oy
        sx0, sy0, dx0, dy0 = max(0, -X), max(0, -Y), max(0, X), max(0, Y)
        dx1, dy1 = min(dst.shape[1], X + w), min(dst.shape[0], Y + h)
        if dx1 <= dx0 or dy1 <= dy0:
            return
        src = px[sy0:sy0 + dy1 - dy0, sx0:sx0 + dx1 - dx0]
        m = src[..., 3:4]
        dst[dy0:dy1, dx0:dx1] = src * m + dst[dy0:dy1, dx0:dx1] * (1 - m)

    def uri(self):
        tmp = os.path.join(OUT, "_uri.png")
        save(self.px, tmp)
        with open(tmp, "rb") as f:
            data = base64.b64encode(f.read()).decode()
        os.remove(tmp)
        return {"src": "data:image/png;base64," + data, "ox": self.ox, "oy": self.oy,
                "w": int(self.px.shape[1]), "h": int(self.px.shape[0])}


def frames_of(json_path):
    with open(json_path) as f:
        spec = json.load(f)
    base = os.path.dirname(json_path)
    return spec, {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()}


def shade_ellipse(img, cx, cy, rx, ry, factor):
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
    ax, ay = round(home["egg_ground"][0]), round(home["egg_ground"][1]) + AWAKE_PX
    _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
    idle = {k: v for k, v in idle.items() if "_" not in k}
    fetch = os.path.join(R, pet, "fetch")
    sprites, points, fps, boxes = {}, {}, {}, {}
    for lp in LOOPS:
        path = os.path.join(fetch, f"{pet}_baby_{lp}_frames.json")
        if not os.path.exists(path):
            continue
        spec, fr = frames_of(path)
        pa = (round(spec["anchor"][0]), round(spec["anchor"][1]))
        for k, (px, py) in spec.get("points", {}).items():
            points[k] = [round(px) - pa[0], round(py) - pa[1]]
        for name, info in spec["loops"].items():
            fps[name] = info["fps"]
        sprites.update(fr)
    _, ball = frames_of(os.path.join(fetch, f"{pet}_ball_frames.json"))
    for lp in list(fps):
        fr = [s for k, s in sprites.items() if k.rstrip("0123456789") == lp]
        bs = [[s.ox, s.oy, s.ox + s.px.shape[1], s.oy + s.px.shape[0]] for s in fr]
        boxes[lp] = [min(b[0] for b in bs), min(b[1] for b in bs), max(b[2] for b in bs), max(b[3] for b in bs)]
    return dict(bg=bg, anchor=(ax, ay), idle=idle, sprites=sprites, points=points, fps=fps, boxes=boxes, ball=ball,
                shadow_hw=idle["idle0"].px.shape[1] * 0.42)


def compose(sc, frame, mirror=False):
    img = sc["bg"].copy()
    ax, ay = sc["anchor"]
    shade_ellipse(img, ax, ay - 2, int(sc["shadow_hw"] * 1.05), 9, 0.80)
    shade_ellipse(img, ax, ay - 3, int(sc["shadow_hw"] * 0.55), 4, 0.62)
    frame.blit(img, ax, ay, mirror)
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    page = {}
    for pet in PETS:
        sc = pet_scene(pet)
        ax, ay = sc["anchor"]
        spr = sc["sprites"]
        # contact sheet: a row per loop (idle0 first), every frame on the floor, at 2x
        rows = []
        order = [lp for lp in ("run", "carry", "turn", "carryturn", "grab", "skid", "drop", "ready", "puffed") if lp in sc["fps"]]
        for lp in order:
            fr = [s for k, s in spr.items() if k.rstrip("0123456789") == lp and "_" not in k]
            rows.append([compose(sc, sc["idle"]["idle0"])] + [compose(sc, f) for f in fr])
        allb = list(sc["boxes"].values())
        y0, y1 = max(0, ay + min(b[1] for b in allb) - 6), min(240, ay + max(b[3] for b in allb) + 6)
        x0, x1 = max(0, ax + min(b[0] for b in allb) - 6), min(320, ax + max(b[2] for b in allb) + 6)
        width = max(len(r) for r in rows)
        blank = np.ones((240, 320, 4), dtype=np.float32)
        gap = np.ones((y1 - y0, 3, 4), dtype=np.float32)
        lines = [np.concatenate(sum([[c[y0:y1, x0:x1], gap] for c in r + [blank] * (width - len(r))], [])[:-1], axis=1)
                 for r in rows]
        hgap = np.ones((3, lines[0].shape[1], 4), dtype=np.float32)
        save(np.concatenate(sum([[ln, hgap] for ln in lines], [])[:-1], axis=0), os.path.join(OUT, f"{pet}_fetch_x2.png"), 2)
        bgs = Sprite.__new__(Sprite)
        bgs.px, bgs.ox, bgs.oy = sc["bg"], 0, 0
        page[pet] = dict(anchor=sc["anchor"], shadow_hw=sc["shadow_hw"], points=sc["points"], fps=sc["fps"],
                         boxes=sc["boxes"], speed=SPEED[pet], bg=bgs.uri(), order=order,
                         idle=[sc["idle"][f"idle{i}"].uri() for i in range(len(sc["idle"]))],
                         sprites={k: v.uri() for k, v in spr.items() if "_" not in k},
                         blinks={k: v.uri() for k, v in spr.items() if k.endswith("_blink")},
                         ball=[sc["ball"][f"ball{i}"].uri() for i in range(4)])
    html = TEMPLATE.replace("__PAGE__", json.dumps(page))
    with open(os.path.join(OUT, "fetch_review.html"), "w") as f:
        f.write(html)
    print("DONE ->", OUT)


TEMPLATE = r"""<!doctype html><meta charset="utf-8"><title>Fetch art review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1150px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:18px;margin:24px 0 6px}p{color:var(--muted);margin:4px 0 12px;max-width:75ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin:10px 0;overflow-x:auto}
canvas,img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:18px;align-items:flex-end;flex-wrap:wrap}
.cap{font-size:13px;color:var(--muted)} button{font:inherit;margin:2px}
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 12px 2px 0;text-align:left}
</style>
<h1>Fetch art (issue #22)</h1>
<p>Each pet on its home floor, composited as the device draws it: anchors rounded as in the pack,
alpha cut at 50%, the baby's two-layer shadow (idle0's width) under the anchor wherever the pet is,
travelling poses mirrored about the anchor to go left. Left: 1x (the device is smaller still, ~200 ppi);
right: 3x. The game is a stand-in for the firmware: you hold the ball (ready), throw it into the room
to the right, it runs over, grabs it, turns round and brings it back; then a long throw out of the room
to the left, and it comes back in carrying it (the husky overshoots and skids); after that, played
out (puffed). The buttons play one loop on the spot.</p>
<div id="pets"></div>
<h2>Every frame on the floor (2x)</h2>
<p>Rows: run, carry, turn, carryturn, grab, skid (husky), drop, ready, puffed. The first cell of each row is idle0, to check the frames line up with it.</p>
<div class="card"><img src="sausage_dog_fetch_x2.png"></div>
<div class="card"><img src="husky_fetch_x2.png"></div>
<script>
const PAGE = __PAGE__;
const load = s => { const i = new Image(); i.src = s.src; return Object.assign(i, {ox: s.ox, oy: s.oy, sw: s.w, sh: s.h}); };
function draw(g, s, x, y, mirror) {
  if (!mirror) { g.drawImage(s, x + s.ox, y + s.oy); return; }
  g.save(); g.translate(x, 0); g.scale(-1, 1); g.drawImage(s, s.ox, y + s.oy); g.restore();
}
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
const BALL_R = 12;
for (const [pet, d] of Object.entries(PAGE)) {
  const card = document.createElement("div"); card.className = "card";
  const fmt = b => `(${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})`;
  let rows = Object.entries(d.boxes).map(([k, b]) => `<tr><td>${k}</td><td>${fmt(b)}</td><td>${d.fps[k]} fps</td></tr>`).join("");
  const pts = Object.entries(d.points).map(([k, p]) => `@${k} (${p[0]}, ${p[1]})`).join(", ");
  card.innerHTML = `<h2 style="margin-top:0">${pet.replace("_", " ")}</h2><div class="row"></div><div class="cap"></div>
    <div class="btns"></div><p class="cap">Points from the anchor: ${pts}. Run speed in this page: ${d.speed} px/s.</p>
    <table><tr><th>loop</th><th>box from the anchor (px)</th><th></th></tr>${rows}</table>`;
  document.getElementById("pets").appendChild(card);
  const row = card.querySelector(".row"), cap = card.querySelector(".cap"), btns = card.querySelector(".btns");
  const c1 = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  const c3 = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  c3.style.width = "960px"; c3.style.maxWidth = "100%";
  row.append(c1, c3);
  const screen = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  const S = screen.getContext("2d"); S.imageSmoothingEnabled = false;
  const bg = load(d.bg), idle = d.idle.map(load), F = {}, ball = d.ball.map(load);
  for (const k in d.sprites) F[k] = load(d.sprites[k]);
  const loop = name => Object.keys(F).filter(k => k.replace(/\d+$/, "") === name).sort((a, b) => +a.match(/\d+$/) - +b.match(/\d+$/)).map(k => F[k]);
  const [ax, ay] = d.anchor, grab = d.points.grab, drop = d.points.drop;
  const floorY = ay + grab[1] + BALL_R;  // the ball's floor spot: where @grab puts its middle
  // ---- the script: a list of steps {frames, fps, mirror, dx0, dx1 (pet offsets), ball}
  let steps = [];
  const hold = (frames, fps, n, o) => { for (let r = 0; r < n; r++) steps.push(Object.assign({frames, fps}, o)); };
  const travel = (frames, fps, x0, x1, mirror, b) => {   // run from x0 to x1 at speed, looping frames
    const t = Math.abs(x1 - x0) / d.speed, n = Math.max(1, Math.round(t * fps));
    for (let i = 0; i < n; i++) steps.push({frames: [frames[i % frames.length]], fps, mirror, dx0: x0 + (x1 - x0) * i / n, dx1: x0 + (x1 - x0) * (i + 1) / n, ball: b});
  };
  const once = (frames, fps, mirror, dx, b) => frames.forEach(f => steps.push({frames: [f], fps, mirror, dx0: dx, dx1: dx, ball: b}));
  function build() {
    steps = [];
    const run = loop("run"), carry = loop("carry"), t = loop("turn"), ct = loop("carryturn");
    const R = d.fps.run, gX = 300;                         // ball lands at x = 300 (right of the pet)
    const dxR = gX - (ax + grab[0]);                       // pet offset whose @grab sits on the ball
    hold(idle, 8, 1, {mirror: false, dx0: 0, dx1: 0, ball: {x: 290, y: floorY + 8, z: 0}});
    hold(loop("ready"), d.fps.ready, 4, {mirror: false, dx0: 0, dx1: 0, ball: {x: 290, y: floorY + 8, z: 40, held: true}});   // under your finger
    once(idle.slice(0, 4), 8, false, 0, {x: gX, y: floorY, z: 0});
    once([t[0]], 12, false, 0, {x: gX, y: floorY, z: 0});
    travel(run, R, 0, dxR, false, {x: gX, y: floorY, z: 0});
    once(loop("grab").slice(0, 2), d.fps.grab, false, dxR, {x: gX, y: floorY, z: 0});
    once(loop("grab").slice(2), d.fps.grab, false, dxR, null);
    once([ct[0], ct[1]], 10, false, dxR, null);
    once([ct[0]], 10, true, dxR, null);
    travel(carry, R, dxR, 0, true, null);
    once([ct[0], ct[1]], 10, true, 0, null);
    dropAt(0, false);
    hold(idle, 8, 1, {mirror: false, dx0: 0, dx1: 0, ball: "dropped"});
    // the long throw, out to the left
    const out = -(ax + d.boxes.run[2] + 10);
    once([t[1]], 10, false, 0, "dropped");
    once([t[0]], 10, true, 0, "dropped");
    travel(run, R, 0, out, true, "gone");
    hold([idle[0]], 2, 1, {mirror: false, dx0: 9999, dx1: 9999, ball: "gone"});   // off screen: thump, chomp
    const over = d.fps.skid ? 55 : 0;
    travel(carry, R, out, over, false, null);
    if (over) {
      once(loop("skid"), d.fps.skid, false, over, null);
      once([ct[0], ct[1]], 10, false, over, null); once([ct[0]], 10, true, over, null);
      travel(carry, R, over, 0, true, null);
      once([ct[0], ct[1]], 10, true, 0, null);
    } else once([ct[0]], 10, false, 0, null);
    dropAt(0, true);
    hold(idle, 8, 1, {mirror: false, dx0: 0, dx1: 0, ball: "dropped"});
    hold(loop("puffed"), d.fps.puffed, 6, {mirror: false, dx0: 0, dx1: 0, ball: "dropped"});
  }
  function dropAt(dx) {
    const dr = loop("drop");
    once(dr.slice(0, 2), d.fps.drop, false, dx, null);
    steps.push({frames: [dr[2]], fps: d.fps.drop, mirror: false, dx0: dx, dx1: dx, ball: "release"});
    once(dr.slice(3), d.fps.drop, false, dx, "dropped");
  }
  let solo = null;
  for (const name of [...d.order]) {
    const b = document.createElement("button"); b.textContent = name;
    b.onclick = () => { solo = name; i = 0; }; btns.append(b);
  }
  const bAll = document.createElement("button"); bAll.textContent = "the game"; bAll.onclick = () => { solo = null; i = 0; build(); }; btns.append(bAll);
  const bm = document.createElement("label"); bm.innerHTML = ' <input type="checkbox"> mirrored'; btns.append(bm);
  build();
  let i = 0, sub = 0, ballSt = {x: ax + 70, y: floorY, z: 0, vz: 0, spin: 0};
  function floorAndShadow(x) {
    S.drawImage(bg, 0, 0);
    const im = S.getImageData(0, 0, 320, 240);
    shade(im, x, ay - 2, Math.trunc(d.shadow_hw * 1.05), 9, 0.80);
    shade(im, x, ay - 3, Math.trunc(d.shadow_hw * 0.55), 4, 0.62);
    return im;
  }
  function drawBall(b) {   // the firmware's Ball: its middle radius-high over its floor spot, z above that
    const k = ((Math.round(b.spin || 0) % 4) + 4) % 4;
    draw(S, ball[k], Math.round(b.x), Math.round(b.y - b.z - BALL_R), false);
  }
  function tick() {
    let ms = 125;
    if (solo) {
      const fr = solo === "idle" ? idle : loop(solo);
      const mir = bm.querySelector("input").checked;
      S.putImageData(floorAndShadow(ax), 0, 0);
      draw(S, fr[i % fr.length], ax, ay, mir);
      cap.textContent = `${solo}: frame ${i % fr.length} of ${fr.length} at ${d.fps[solo]} fps`;
      ms = 1000 / (d.fps[solo] || 8); i++;
    } else {
      const st = steps[i % steps.length];
      const f = st.frames[sub % st.frames.length];
      const x = Math.round(ax + st.dx0);
      const im = floorAndShadow(x);
      // ball shadow (a sketch) and ball
      let b = st.ball;
      if (b === "release") { ballSt = {x: x + (st.mirror ? -drop[0] : drop[0]), y: floorY, z: ay + drop[1] - floorY + BALL_R, vz: 0, spin: 0}; b = "dropped"; }
      if (b === "dropped") { ballSt.vz -= 900 / (d.fps.drop || 10); ballSt.z += ballSt.vz / (d.fps.drop || 10); if (ballSt.z < 0) { ballSt.z = 0; ballSt.vz = -ballSt.vz * 0.35; } b = ballSt; }
      const seen = b && b !== "gone";
      if (seen && !b.held) shade(im, Math.round(b.x), Math.round(b.y), 9, 3, 0.70);
      S.putImageData(im, 0, 0);
      if (st.dx0 < 5000) draw(S, f, x, ay, st.mirror);
      if (seen) drawBall(b);   // in front of the pet: its floor spot is nearer than the pet's feet
      cap.textContent = `step ${i % steps.length + 1} of ${steps.length}`;
      ms = 1000 / st.fps; sub++; if (sub >= st.frames.length) { sub = 0; i++; }
    }
    for (const c of [c1, c3]) { const g = c.getContext("2d"); g.imageSmoothingEnabled = false; g.drawImage(screen, 0, 0); }
    setTimeout(tick, ms);
  }
  setTimeout(tick, 400);
}
</script>"""


main()
