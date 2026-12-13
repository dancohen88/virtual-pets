"""Review page for the bought-treat art (GitHub issue #21): the floor treats beside the biscuit on
both rooms' floors, the treat tin opened over the dimmed room with the shop pictures laid in, and
each pet's excited action (the favourite treat) cutting in and out of its idle. Run after
art/models/treats.py and art/models/excited.py:

    blender --background --factory-startup --python art/models/treat_review.py

Outputs in art/models/renders/treat_review/: treat_review.html (flipbooks at 1x and 3x on the home
floor with the firmware's shadow), floor_1x3x.png, tin_1x3x.png, <pet>_excited_x3.png.

Placement copies the firmware as stroke_review.py does: the pet's anchor at the home's x and 7 px
below its floor line, anchors rounded as the pack rounds them, alpha cut at 50%, the baby's
two-layer shadow (BabyView::render, sized from idle0's width) darkening the floor first. The tin's
layout follows the approved mockup (art/treats/template.html, option C): the room dimmed, cells
a quarter of the clear inside apart, the lid above.
"""
import base64
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
from lib import toon as tk  # noqa: E402

R = os.path.join(HERE, "renders")
OUT = os.path.join(R, "treat_review")
AWAKE_PX = 7  # BabyView.cpp kAwakePx: the baby stands this far below the egg's floor line


# ---------------------------------------------------------------- copied from stroke_review.py
# (that script renders its page when imported, so its helpers are repeated here)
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


ROOT = os.path.dirname(os.path.dirname(HERE))
PETS = ("sausage_dog", "husky")
TREATS = ("biscuit", "treat_cheese", "treat_jerky", "treat_cookie")
DIM = np.array([10, 8, 20]) / 255.0, 0.55   # the mockup's dimming: rgba(10, 8, 20, .55)


def home(pet, room):
    with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
        home_json = os.path.join(ROOT, json.load(f)[pet]["home"])
    with open(home_json) as f:
        h = json.load(f)
    bg = load(os.path.join(os.path.dirname(home_json), h["frames"][room]))
    return bg, (round(h["egg_ground"][0]), round(h["egg_ground"][1]) + AWAKE_PX)


def shadow(img, ax, ay, hw):
    shade_ellipse(img, ax, ay - 2, int(hw * 1.05), 9, 0.80)
    shade_ellipse(img, ax, ay - 3, int(hw * 0.55), 4, 0.62)


def props_sprites():
    _, p = frames_of(os.path.join(R, "props", "props_frames.json"))
    _, t = frames_of(os.path.join(R, "treats", "treats_props_frames.json"))
    return {"biscuit": p["biscuit"], **t}


def floor_sheet(props):
    """Each room (day and night of both homes): idle0 with its shadow, and the biscuit and the three
    treats lying on the floor in front of it, at 1x and 3x."""
    rows = []
    for pet in PETS:
        _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
        for room in ("awake_day", "awake_night"):
            bg, (ax, ay) = home(pet, room)
            img = bg.copy()
            shadow(img, ax, ay, idle["idle0"].px.shape[1] * 0.42)
            idle["idle0"].blit(img, ax, ay)
            y = ay + 22
            for k, name in enumerate(TREATS):
                s = props[name]
                # lying on the floor: the sprite's bottom on the line y
                s.blit(img, 160 - 81 + k * 54, y - (s.oy + s.px.shape[0]))
            rows.append(img[ay - 100:min(240, ay + 30)])
    one = np.concatenate(rows, axis=0)
    save(one, os.path.join(OUT, "floor_1x.png"))
    save(one, os.path.join(OUT, "floor_3x.png"), 3)
    # The treats alone, 6x on the floor colours (to judge the shapes).
    cells = []
    for name in TREATS:
        s = props[name]
        cell = np.zeros((36, 40, 4), dtype=np.float32)
        y, x = (36 - s.px.shape[0]) // 2, (40 - s.px.shape[1]) // 2
        cell[y:y + s.px.shape[0], x:x + s.px.shape[1]] = s.px
        cells.append(cell)
    strip = np.concatenate(cells, axis=1)
    save(np.concatenate([tk.over_backdrop(strip, bg) for bg in ((0.62, 0.46, 0.36), (0.80, 0.84, 0.90), (0.25, 0.24, 0.36))],
                        axis=0), os.path.join(OUT, "treats_6x.png"), 6)


def tin_scene(pet, room, n_cells, sel=0):
    bg, _ = home(pet, room)
    img = bg.copy()
    c, a = DIM
    img[..., :3] = img[..., :3] * (1 - a) + c * a
    _, tin = frames_of(os.path.join(R, "treats", "treats_tin_frames.json"))
    _, ui = frames_of(os.path.join(R, "ui", "ui_frames.json"))
    _, ui7 = frames_of(os.path.join(R, "ui_stage7", "ui_stage7_frames.json"))
    cx, cy = 160, 108
    tin["tin_lid"].blit(img, cx, cy - 74)
    tin["tin"].blit(img, cx, cy)
    pics = [ui["biscuit"], ui7["shop_cheese_md"], ui7["shop_jerky_md"], ui7["shop_cookie_md"]][:n_cells]
    with open(os.path.join(R, "treats", "treats_tin_frames.json")) as f:
        spec = json.load(f)
    (ix0, iy0), (ix1, iy1) = [(round(x - spec["anchor"][0]), round(y - spec["anchor"][1])) for x, y in
                              (spec["points"]["tin_in0"], spec["points"]["tin_in1"])]
    cw = (ix1 - ix0) // 4   # four cells across the clear inside
    ink = (48 / 255, 52 / 255, 74 / 255)
    for k, p in enumerate(pics):
        x = round(cx + (k - (n_cells - 1) / 2) * cw)
        if k == sel:  # the mockup's highlight: a pad behind the chosen one, inside the clear lining
            px0, px1, py0, py1 = x - cw // 2 + 3, x + cw // 2 - 3, cy + iy0 + 2, cy + iy1 - 2
            img[py0:py1, px0:px1, :3] = (255 / 255, 205 / 255, 120 / 255)
            img[py0, px0:px1, :3] = img[py1 - 1, px0:px1, :3] = ink
            img[py0:py1, px0, :3] = img[py0:py1, px1 - 1, :3] = ink
        p.blit(img, x, cy + iy0 + 28)
        # a stand-in for the count under it ("x3"): a small ink bar
        img[cy + iy1 - 16:cy + iy1 - 9, x - 7:x + 7, :3] = ink
    return img


def tin_sheet():
    rows = [np.concatenate([tin_scene("sausage_dog", "awake_day", 4), tin_scene("husky", "awake_night", 3, sel=1)], axis=1)]
    one = rows[0]
    save(one, os.path.join(OUT, "tin_1x.png"))
    save(one[:, :320], os.path.join(OUT, "tin_3x.png"), 3)


def excited(pet):
    path = os.path.join(R, pet, "looks", f"{pet}_baby_excited_frames.json")
    if not os.path.exists(path):
        return None
    spec, ex = frames_of(path)
    _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
    idle = [idle[k] for k in sorted((k for k in idle if "_" not in k), key=lambda k: int(k[4:]))]
    ex = [ex[k] for k in sorted((k for k in ex if "_" not in k), key=lambda k: int(k[7:]))]
    bg, (ax, ay) = home(pet, "awake_day")
    hw = idle[0].px.shape[1] * 0.42
    bs = [s.box() for s in ex]
    box = [min(b[0] for b in bs), min(b[1] for b in bs), max(b[2] for b in bs), max(b[3] for b in bs)]
    allb = bs + [idle[0].box()]
    x0, x1 = max(0, ax + min(b[0] for b in allb) - 8), min(320, ax + max(b[2] for b in allb) + 8)
    y0, y1 = max(0, ay + min(b[1] for b in allb) - 8), min(240, ay + max(b[3] for b in allb) + 6)
    cells = []
    for s in [idle[0]] + ex + [idle[0]]:
        img = bg.copy()
        shadow(img, ax, ay, hw)
        s.blit(img, ax, ay)
        cells.append(img[y0:y1, x0:x1])
        cells.append(np.ones((y1 - y0, 2, 4), dtype=np.float32))
    strip = np.concatenate(cells[:-1], axis=1)
    save(strip, os.path.join(OUT, f"{pet}_excited_1x.png"))
    save(strip, os.path.join(OUT, f"{pet}_excited_x3.png"), 3)
    bgs = Sprite.__new__(Sprite)
    bgs.px, bgs.ox, bgs.oy = bg, 0, 0
    return dict(anchor=[ax, ay], crop=[x0, y0, x1, y1], shadow_hw=hw, box=box, fps=spec.get("fps", 10),
                bg=bgs.uri(), idle=[s.uri() for s in idle], excited=[s.uri() for s in ex])


def uri_png(path):
    with open(path, "rb") as f:
        return "data:image/png;base64," + base64.b64encode(f.read()).decode()


def main():
    os.makedirs(OUT, exist_ok=True)
    props = props_sprites()
    floor_sheet(props)
    tin_sheet()
    page = {pet: d for pet in PETS if (d := excited(pet))}
    sizes = {f"props/{k}": list(props[k].px.shape[1::-1]) for k in TREATS}
    _, tin = frames_of(os.path.join(R, "treats", "treats_tin_frames.json"))
    sizes.update({f"ui/{k}": list(v.px.shape[1::-1]) + [v.ox, v.oy] for k, v in tin.items()})
    html = PAGE.replace("__PAGE__", json.dumps(page)).replace("__SIZES__", json.dumps(sizes))
    with open(os.path.join(OUT, "treat_review.html"), "w") as f:
        f.write(html)
    print("SIZES", sizes)
    print("DONE ->", OUT)


PAGE = """<!doctype html><meta charset="utf-8"><title>Bought treats: art review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1100px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:18px;margin:28px 0 6px}p{color:var(--muted);margin:4px 0 12px;max-width:72ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin:10px 0;overflow-x:auto}
canvas,img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:18px;align-items:flex-end;flex-wrap:wrap}.cap{font-size:13px;color:var(--muted)}
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 12px 2px 0;text-align:left}
</style>
<h1>Bought treats: art review (issue #21)</h1>
<p>Composited as the device draws: anchors rounded as in the pack, alpha cut at 50%, the baby's
two-layer shadow. 1x is the screen's own pixels (the device is smaller still, ~200 ppi).</p>
<h2>The favourite's excited action</h2>
<p>Each plays idle, then the excited one-shot once, then idle again, so the cut in and out shows.</p>
<div id="pets"></div>
<h2>Floor treats</h2>
<p>Left to right: the biscuit (existing), cheese, jerky, cookie, on both rooms' floors by day and
night, beside idle0. 1x, then 3x.</p>
<div class="card"><img src="floor_1x.png"></div>
<div class="card"><img src="floor_3x.png"></div>
<div class="card"><img src="treats_6x.png"><div class="cap">6x on a floor brown, a snowy blue and the
dimmed room.</div></div>
<h2>The treat tin</h2>
<p>The room dimmed, the lid lifted above, the shop's 40 px pictures laid in at the clear inside's quarter spacing (68 px) (four
cells; three on the right), the mockup's highlight pad, and an ink bar standing in for each count.
1x, then 3x.</p>
<div class="card"><img src="tin_1x.png"></div>
<div class="card"><img src="tin_3x.png"></div>
<h2>Sizes</h2><div class="card"><pre id="sizes"></pre></div>
<script>
const PAGE = __PAGE__, SIZES = __SIZES__;
document.getElementById("sizes").textContent = JSON.stringify(SIZES, null, 1);
const load = s => { const i = new Image(); i.src = s.src; return Object.assign(i, {ox: s.ox, oy: s.oy}); };
const draw = (g, s, x, y) => g.drawImage(s, x + s.ox, y + s.oy);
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
  const card = document.createElement("div"); card.className = "card";
  card.innerHTML = `<h3 style="margin-top:0">${pet.replace("_", " ")}: ${d.excited.length} frames at ${d.fps} fps,
    box from the anchor (${d.box[0]}, ${d.box[1]}) to (${d.box[2]}, ${d.box[3]})</h3><div class="row"></div>
    <div class="cap"></div><img src="${pet}_excited_x3.png" style="max-width:100%;margin-top:10px">`;
  document.getElementById("pets").appendChild(card);
  const row = card.querySelector(".row"), cap = card.querySelector(".cap");
  const [cx0, cy0, cx1, cy1] = d.crop, cw = cx1 - cx0, ch = cy1 - cy0;
  const c1 = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
  const c3 = Object.assign(document.createElement("canvas"), {width: cw, height: ch});
  c3.style.width = cw * 3 + "px"; c3.style.maxWidth = "100%";
  row.append(c1, c3);
  const screen = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  const S = screen.getContext("2d");
  const bg = load(d.bg), idle = d.idle.map(load), ex = d.excited.map(load);
  const seq = [];
  [...idle, ...idle].forEach(f => seq.push([f, 125, "idle"]));
  ex.forEach(f => seq.push([f, 1000 / d.fps, "excited"]));
  [...idle, ...idle].forEach(f => seq.push([f, 125, "idle"]));
  const [ax, ay] = d.anchor;
  let i = 0;
  function tick() {
    const [f, ms, phase] = seq[i];
    S.drawImage(bg, 0, 0);
    const im = S.getImageData(0, 0, 320, 240);
    shade(im, ax, ay - 2, Math.trunc(d.shadow_hw * 1.05), 9, 0.80);
    shade(im, ax, ay - 3, Math.trunc(d.shadow_hw * 0.55), 4, 0.62);
    S.putImageData(im, 0, 0);
    draw(S, f, ax, ay);
    for (const c of [c1, c3]) { const g = c.getContext("2d"); g.imageSmoothingEnabled = false;
      g.drawImage(screen, cx0, cy0, cw, ch, 0, 0, cw, ch); }
    cap.textContent = `${phase}: frame ${i + 1} of ${seq.length}`;
    i = (i + 1) % seq.length;
    setTimeout(tick, ms);
  }
  setTimeout(tick, 300);
}
</script>"""

main()
