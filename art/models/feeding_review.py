"""Review page for the feeding art: each pet's eat loop with its bowl on its home's floor, composited
the way the device draws it, plus the props on their own. Run after the pet and prop scripts:

    blender --background --factory-startup --python art/models/sausage_dog.py
    blender --background --factory-startup --python art/models/husky.py
    blender --background --factory-startup --python art/models/props.py
    blender --background --factory-startup --python art/models/feeding_review.py

Outputs in art/models/renders/feeding_review/: feeding_review.html (plays a whole meal per pet at
1x and 2x), and PNGs: <pet>_meal_x2.png (a whole meal, frame by frame), <pet>_dive_x2.png (the
head-in-the-bowl frames against each bowl state), feeding_screens_x2.png (one full screen per pet)
and props_x3.png.

Placement copies the firmware (BabyView): the pet's anchor sits at the home's x and 7 px below its
floor line, every anchor is rounded as art/pack/build_pack.py rounds it, alpha is cut at 50% (the
pack's colour key), and the draw order is the baby's shadow, the bowl's contact shadow, the bowl,
the pet, then the bowl's front rim over the pet. The bowl layer follows the food left as FeedView
picks it: full > 0.7, half > 0.4, low > 0, else empty.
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
OUT = os.path.join(R, "feeding_review")
AWAKE_PX = 7  # BabyView.cpp kAwakePx: the baby stands this far below the egg's floor line
BACKDROP = (0.98, 0.90, 0.84)
# Tuning.h kSausageDogEating / kHuskyEating: gulps per bowl; frames per gulp follow the loops.
MEAL = {"sausage_dog": dict(gulps=3, frames_per_gulp=6, spills=0),
        "husky": dict(gulps=8, frames_per_gulp=4, spills=2)}
# Eat frames with the head down in the bowl (the rest are the husky's tosses and the sausage dog's
# head-up gulp and smug look), for the dive sheet.
DIVE_FRAMES = {"sausage_dog": ["eat0", "eat1", "eat2", "eat5"],
               "husky": ["eat0", "eat1", "eat3", "eat4", "eat5", "eat7"]}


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
        self.ox, self.oy = x0 - round(anchor[0]), y0 - round(anchor[1])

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
        return {"src": "data:image/png;base64," + data, "ox": int(self.ox), "oy": int(self.oy)}


def frames_of(json_path, prefix=None):
    with open(json_path) as f:
        spec = json.load(f)
    base = os.path.dirname(json_path)
    out = {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()
           if prefix is None or (k.startswith(prefix) and "_" not in k)}
    return spec, out


def pet_scene(pet):
    with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
        home_json = os.path.join(ROOT, json.load(f)[pet]["home"])
    with open(home_json) as f:
        home = json.load(f)
    bg = load(os.path.join(os.path.dirname(home_json), home["frames"]["awake_day"]))
    ax = round(home["egg_ground"][0])
    ay = round(home["egg_ground"][1]) + AWAKE_PX
    _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"), "idle")
    eat_spec, eat = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_eat_frames.json"))
    bowl_spec, bowl = frames_of(os.path.join(R, pet, "props", f"{pet}_bowl_frames.json"))
    # Shadow sizes as the firmware takes them: idle0's width (BabyView), and the box round every
    # bowl layer (FeedView's bowlHalfW_ is half its width).
    x0 = min(s.ox for s in bowl.values())
    x1 = max(s.ox + s.px.shape[1] for s in bowl.values())
    return dict(bg=bg, anchor=(ax, ay), idle=idle, eat=eat, eat_spec=eat_spec, bowl=bowl,
                bowl_at=(ax + bowl_spec["pet_offset"][0], ay + bowl_spec["pet_offset"][1]),
                rim=bowl_spec.get("rim", [0, -16]),
                shadow_hw=idle["idle0"].px.shape[1] * 0.42, bowl_hw=(x1 - x0) * 0.5)


def bowl_state(f):
    """FeedView's choice of bowl layer by the food left (0..1)."""
    return "full" if f > 0.7 else "half" if f > 0.4 else "low" if f > 0 else "empty"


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


def compose(sc, frame, state, spills=(), kibble=None):
    """Draw as the device does: room, the baby's two-layer shadow (BabyView::render), the bowl's
    contact shadow and the bowl (FeedView), spilled kibble, the pet, then the bowl's front rim."""
    img = sc["bg"].copy()
    ax, ay = sc["anchor"]
    shade_ellipse(img, ax, ay - 2, int(sc["shadow_hw"] * 1.05), 9, 0.80)
    shade_ellipse(img, ax, ay - 3, int(sc["shadow_hw"] * 0.55), 4, 0.62)
    bx, by = sc["bowl_at"]
    shade_ellipse(img, bx, by, int(sc["bowl_hw"] * 0.9), 4, 0.75)
    sc["bowl"][state].blit(img, bx, by)
    for (x, y) in spills:
        kibble.blit(img, x, y)
    frame.blit(img, ax, ay)
    sc["bowl"]["front"].blit(img, bx, by)
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    _, props = frames_of(os.path.join(R, "props", "props_frames.json"))
    scenes = {pet: pet_scene(pet) for pet in MEAL}
    rng = np.random.default_rng(7)
    page = {}
    screens = []
    for pet, sc in scenes.items():
        bx, by = sc["bowl_at"]
        m = MEAL[pet]
        spills = []  # where the husky's spills land, in order; the meal sheet adds them as they fly
        for _ in range(m["spills"] * m["gulps"]):
            spills.append((int(bx + rng.choice([-1, 1]) * rng.integers(22, 44)), int(by + rng.integers(-3, 9))))
        idle0 = sc["idle"]["idle0"]
        names = list(sc["eat"])
        ax, ay = sc["anchor"]
        # crop to everything that changes: the pet's frames, its shadow and the bowl, with a margin
        boxes = []
        for s in [idle0] + [sc["eat"][n] for n in names]:
            boxes.append((ay + s.oy, ay + s.oy + s.px.shape[0], ax + s.ox, ax + s.ox + s.px.shape[1]))
        b = sc["bowl"]["full"]
        boxes.append((by + b.oy, by + b.oy + b.px.shape[0], bx + b.ox, bx + b.ox + b.px.shape[1]))
        boxes.append((ay - 12, ay + 8, ax - int(sc["shadow_hw"] * 1.05) - 1, ax + int(sc["shadow_hw"] * 1.05) + 1))
        y0 = max(0, min(q[0] for q in boxes) - 8)
        y1 = min(240, max(q[1] for q in boxes) + 8)
        x0 = max(0, min(q[2] for q in boxes) - 46)
        x1 = min(320, max(q[3] for q in boxes) + 46)

        def sheet(rows, path):
            """Rows of composited screens, cropped, 3 px white gaps, at 2x."""
            width = max(len(r) for r in rows)
            blank = np.ones((240, 320, 4), dtype=np.float32)  # a full screen, cropped like the rest
            gap = np.ones((y1 - y0, 3, 4), dtype=np.float32)
            lines = [np.concatenate(sum([[c[y0:y1, x0:x1], gap] for c in r + [blank] * (width - len(r))],
                                        [])[:-1], axis=1) for r in rows]
            hgap = np.ones((3, lines[0].shape[1], 4), dtype=np.float32)
            save(np.concatenate(sum([[ln, hgap] for ln in lines], [])[:-1], axis=0), path, 2)

        # 1) The whole meal, frame by frame: the bowl chosen by food left (f = 1 - gulpsDone/gulps)
        #    as FeedView chooses it, spills landing after each toss, and empty after the last gulp.
        tosses = {names.index(n) for n in sc["eat_spec"].get("events", {}).get("toss", [])}
        cells, landed = [], []
        for e in range(m["gulps"] * m["frames_per_gulp"]):
            fi = e % len(names)
            f = 1.0 - (e // m["frames_per_gulp"]) / m["gulps"]
            if fi in tosses:
                landed = spills[:len(landed) + m["spills"]]
            cells.append(compose(sc, sc["eat"][names[fi]], bowl_state(f), landed, props["kibble0"]))
        cells.append(compose(sc, idle0, "empty", landed, props["kibble0"]))
        sheet([cells[i:i + len(names)] for i in range(0, len(cells), len(names))],
              os.path.join(OUT, f"{pet}_meal_x2.png"))
        # 2) The head-in-the-bowl frames against each bowl state (first cell: idle0, to line up).
        dive = DIVE_FRAMES[pet]
        sheet([[compose(sc, idle0, st)] + [compose(sc, sc["eat"][n], st) for n in dive]
               for st in ("full", "half", "low", "empty")], os.path.join(OUT, f"{pet}_dive_x2.png"))
        key = next(iter(sc["eat_spec"].get("events", {}).values()), [names[1]])[0]
        shot = compose(sc, sc["eat"][key], "half", spills[:4], props["kibble0"])
        save(shot, os.path.join(OUT, f"{pet}_screen.png"))
        screens.append(shot)
        page[pet] = dict(
            anchor=sc["anchor"], bowl=[bx, by], rim=sc["rim"], meal=MEAL[pet],
            shadow_hw=sc["shadow_hw"], bowl_hw=sc["bowl_hw"],
            events=sc["eat_spec"].get("events", {}),
            bg=Sprite.__new__(Sprite), idle=[sc["idle"][k].uri() for k in sorted(sc["idle"])],
            eat=[sc["eat"][k].uri() for k in sc["eat"]],
            bowls={k: v.uri() for k, v in sc["bowl"].items()})
        bgs = Sprite.__new__(Sprite)
        bgs.px, bgs.ox, bgs.oy = sc["bg"], 0, 0
        page[pet]["bg"] = bgs.uri()
    gap = np.ones((240, 4, 4), dtype=np.float32)
    save(np.concatenate([screens[0], gap, screens[1]], axis=1), os.path.join(OUT, "feeding_screens_x2.png"), 2)

    # Props alone: each bowl's states, the kibble pieces and the biscuit, on the backdrop at 3x.
    cells = []
    for pet, sc in scenes.items():
        for k in ("empty", "low", "half", "full", "front"):
            cells.append(sc["bowl"][k].px)
    cells += [props[k].px for k in props]
    H = max(c.shape[0] for c in cells) + 8
    strip = []
    for c in cells:
        cell = np.zeros((H, c.shape[1] + 12, 4), dtype=np.float32)
        y = (H - c.shape[0]) // 2
        cell[y:y + c.shape[0], 6:6 + c.shape[1]] = c
        strip.append(tk.over_backdrop(cell))
    save(np.concatenate(strip, axis=1), os.path.join(OUT, "props_x3.png"), 3)
    sizes = {f"{pet}_bowl/{k}": list(sc["bowl"][k].px.shape[1::-1]) for pet, sc in scenes.items() for k in sc["bowl"]}
    sizes.update({f"props/{k}": list(v.px.shape[1::-1]) for k, v in props.items()})
    sizes.update({f"{pet}_baby_eat/{k}": list(v.px.shape[1::-1]) for pet, sc in scenes.items() for k, v in sc["eat"].items()})
    with open(os.path.join(OUT, "sizes.json"), "w") as f:
        json.dump(sizes, f, indent=1)
    write_html(page, {k: v.uri() for k, v in props.items()}, sizes)
    print("DONE ->", OUT)


def write_html(page, props, sizes):
    html = """<!doctype html><meta charset="utf-8"><title>Feeding art review</title>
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
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 10px 2px 0;text-align:left}
</style>
<h1>Feeding art: second pass</h1>
<p>Each pet's eat loop with its bowl on its home floor, composited as the device draws it (anchors
rounded as in the pack, alpha cut at 50%, the baby's two-layer shadow and the bowl's contact
shadow darkening the floor, the bowl's front rim drawn over the pet). One meal plays on repeat:
the full bowl, the gulps (Tuning.h counts), the bowl stepping full, half, low, empty by the food
left (as the firmware picks it: full &gt; 0.7, half &gt; 0.4, low &gt; 0), and a pause. The
husky's spills are a sketch of the device's particles. Left: 1x (the device is smaller still,
~200 ppi); right: 2x.</p>
<div id="pets"></div>
<h2>Props alone</h2>
<p>Per pet bowl: empty, low, half, full, front rim (the overlay). Kibble pieces and the biscuit
treat are shared. Shown at 3x.</p>
<div class="card"><img src="props_x3.png" style="max-width:100%"></div>
<div class="card"><div class="row" id="props"></div></div>
<h2>Head in the bowl</h2>
<p>The dive frames against each bowl state, rows full, half, low, empty. First cell: an idle
frame with the bowl, to check the eat frames line up with idle.</p>
<div class="card"><img src="sausage_dog_dive_x2.png"></div>
<div class="card"><img src="husky_dive_x2.png"></div>
<h2>A whole meal, frame by frame</h2>
<p>Each row is one pass of the loop; the bowl follows the food left, the husky's spills land
after each toss, and the last cell is idle with the empty bowl.</p>
<div class="card"><img src="sausage_dog_meal_x2.png"></div>
<div class="card"><img src="husky_meal_x2.png"></div>
<h2>Sprite sizes (px, cropped as in the pack)</h2>
<div class="card"><table id="sizes"></table></div>
<script>
const PAGE = __PAGE__, PROPS = __PROPS__, SIZES = __SIZES__;
const load = s => { const i = new Image(); i.src = s.src; return Object.assign(i, {ox: s.ox, oy: s.oy}); };
const draw = (g, s, x, y) => g.drawImage(s, x + s.ox, y + s.oy);
const bowlState = f => f > 0.7 ? "full" : f > 0.4 ? "half" : f > 0 ? "low" : "empty";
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
for (const [pet, d] of Object.entries(PAGE)) {
  const card = document.createElement("div"); card.className = "card";
  card.innerHTML = `<h2 style="margin-top:0">${pet.replace("_", " ")}</h2><div class="row"></div>
    <div class="cap">${d.eat.length} eat frames at 8 fps; ${d.meal.gulps} gulps of ${d.meal.frames_per_gulp} frames.
    Pet anchor (${d.anchor}); bowl anchor (${d.bowl}), offset (${d.bowl[0]-d.anchor[0]}, ${d.bowl[1]-d.anchor[1]}) px.</div>`;
  document.getElementById("pets").appendChild(card);
  const row = card.querySelector(".row");
  const c1 = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  const c2 = Object.assign(document.createElement("canvas"), {width: 320, height: 240});
  c2.style.width = "640px"; c2.style.maxWidth = "100%";
  row.append(c1, c2);
  const bg = load(d.bg), idle = d.idle.map(load), eat = d.eat.map(load), bowls = {};
  for (const k in d.bowls) bowls[k] = load(d.bowls[k]);
  const kib = [load(PROPS.kibble0), load(PROPS.kibble1)];
  const tosses = new Set((d.events.toss || []).map(n => +n.slice(3)));
  const pre = 8, post = 8, eatFrames = d.meal.gulps * d.meal.frames_per_gulp;
  let tick = 0, parts = [];
  setInterval(() => {
    const t = tick % (pre + eatFrames + post);
    if (t === 0) parts = [];
    let frame, state;
    if (t < pre) { frame = idle[t % idle.length]; state = "full"; }
    else if (t < pre + eatFrames) {
      const e = t - pre, gulpsDone = Math.floor(e / d.meal.frames_per_gulp);
      state = bowlState(1 - gulpsDone / d.meal.gulps);
      const fi = e % eat.length; frame = eat[fi];
      if (tosses.has(fi)) for (let k = 0; k < d.meal.spills; k++) {
        const dir = Math.random() < 0.5 ? -1 : 1;
        parts.push({x: d.bowl[0] + d.rim[0], y: d.bowl[1] + d.rim[1], vx: dir * (1.5 + Math.random() * 2.5),
                    vy: -3 - Math.random() * 2, floor: d.bowl[1] - 2 + Math.random() * 10, k: k % 2});
      }
    } else { frame = idle[(t - pre - eatFrames) % idle.length]; state = "empty"; }
    tick++;
    for (let s = 0; s < 4; s++) for (const p of parts) {   // a little physics between frames
      if (p.y < p.floor) { p.x += p.vx; p.y += p.vy; p.vy += 0.9; } else { p.y = p.floor; }
    }
    for (const c of [c1, c2]) {
      const g = c.getContext("2d"); g.imageSmoothingEnabled = false;
      g.drawImage(bg, 0, 0);
      const im = g.getImageData(0, 0, 320, 240);   // shadows first: the baby's (BabyView), then the bowl's
      shade(im, d.anchor[0], d.anchor[1] - 2, Math.trunc(d.shadow_hw * 1.05), 9, 0.80);
      shade(im, d.anchor[0], d.anchor[1] - 3, Math.trunc(d.shadow_hw * 0.55), 4, 0.62);
      shade(im, d.bowl[0], d.bowl[1], Math.trunc(d.bowl_hw * 0.9), 4, 0.75);
      g.putImageData(im, 0, 0);
      draw(g, bowls[state], d.bowl[0], d.bowl[1]);
      for (const p of parts) if (p.y >= p.floor) draw(g, kib[p.k], Math.round(p.x), Math.round(p.y));
      draw(g, frame, d.anchor[0], d.anchor[1]);
      draw(g, bowls.front, d.bowl[0], d.bowl[1]);
      for (const p of parts) if (p.y < p.floor) draw(g, kib[p.k], Math.round(p.x), Math.round(p.y));
    }
  }, 125);
}
const pr = document.getElementById("props");
for (const [k, s] of Object.entries(PROPS)) {
  const i = new Image(); i.src = s.src;
  i.onload = () => { i.width = i.naturalWidth * 4; };
  const f = document.createElement("div"); f.className = "cap"; f.append(i, document.createElement("br"), `${k} (4x)`);
  pr.append(f);
}
document.getElementById("sizes").innerHTML = "<tr><th>sprite</th><th>w x h</th></tr>" +
  Object.entries(SIZES).map(([k, v]) => `<tr><td>${k}</td><td>${v[0]} x ${v[1]}</td></tr>`).join("");
</script>"""
    html = (html.replace("__PAGE__", json.dumps(page)).replace("__PROPS__", json.dumps(props))
            .replace("__SIZES__", json.dumps(sizes)))
    with open(os.path.join(OUT, "feeding_review.html"), "w") as f:
        f.write(html)


main()
