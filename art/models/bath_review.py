"""Review page for the UI icons (art/models/ui.py) and the bath props (the tubs in art/models/<pet>.py,
the jug and bits in art/models/bath.py). Run after those scripts:

    blender --background --factory-startup --python art/models/bath_review.py

Outputs in art/models/renders/bath_review/bath_review.html, plus the stills it shows:
  * the icons at 1x and 3x on the strip's white and the meter card's cream (rgb 252, 246, 236),
    meters full, half (grey, the colour clipped to the bottom half), a quarter and empty;
  * a mock screen per pet: room, needs card at the top, the B strip at the bottom (Bath selected);
  * each pet in its tub (back layer, the pet sunk 4 px, front layer) playing its idle loop, then the
    jug: standing at the tub's tub/@jug spot, lifted over the head so the stream's foot
    (props/@jugsplash) lands on the top of the head box, tipping, pouring, tipping back.

Placement copies the firmware as stroke_review.py does (anchors rounded as the pack rounds them,
alpha cut at 50%, the baby's two-layer shadow); a contact shadow under the tub (a suggestion for
the firmware, sized from the back layer) darkens the floor first. The meter clip uses the sprite's
own height: the firmware's present clip assumes an icon 2 * size + 2 px tall.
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
OUT = os.path.join(R, "bath_review")
AWAKE_PX = 7   # BabyView kAwakePx
SINK_PX = 4    # BabyView kTubSinkPx
PETS = ("sausage_dog", "husky")
INK = np.array((48, 52, 74), dtype=np.float32) / 255
CARD = np.array((252, 246, 236), dtype=np.float32) / 255
WHITE = np.ones(3, dtype=np.float32)
HIGHLIGHT = np.array((255, 205, 120), dtype=np.float32) / 255
STRIP_Y, STRIP_H = 196, 40           # App.cpp
CARD_W, CARD_H, CARD_TOP = 216, 36, 4  # NeedsView.cpp
ACTIONS = ("bowl", "biscuit", "hand", "moon", "tub")
METERS = ("bone", "heart", "moon", "bubbles")


def load(path):
    px = tk.load_rgba(path)[::-1].copy()  # top row first
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


def save(px, path, scale=1):
    tk.save_rgba(tk.upscale(np.ascontiguousarray(px[::-1]), scale), path)


def uri(px, scale=1):
    tmp = os.path.join(OUT, "_uri.png")
    save(px, tmp, scale)
    with open(tmp, "rb") as f:
        data = base64.b64encode(f.read()).decode()
    os.remove(tmp)
    return "data:image/png;base64," + data


class Sprite:
    """A frame cropped to its pixels, offset from its rounded anchor (as the pack stores it)."""

    def __init__(self, path, anchor):
        px = load(path)
        ys, xs = np.where(px[..., 3] > 0)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        self.px = px[y0:y1, x0:x1]
        self.ox, self.oy = int(x0 - round(anchor[0])), int(y0 - round(anchor[1]))
        self.w, self.h = int(x1 - x0), int(y1 - y0)

    def box(self):
        return [self.ox, self.oy, self.ox + self.w, self.oy + self.h]

    def blit(self, dst, x, y, clip_top=None):
        X, Y = x + self.ox, y + self.oy
        for yy in range(self.h):
            ty = Y + yy
            if not 0 <= ty < dst.shape[0] or (clip_top is not None and ty < clip_top):
                continue
            for_x0, for_x1 = max(0, X), min(dst.shape[1], X + self.w)
            if for_x1 <= for_x0:
                continue
            src = self.px[yy, for_x0 - X:for_x1 - X]
            m = src[:, 3:4]
            dst[ty, for_x0:for_x1] = src * m + dst[ty, for_x0:for_x1] * (1 - m)

    def centred(self, dst, cx, cy, clip_top=None):
        """Drawn as Icons.cpp draws a ui sprite: its own centre on (cx, cy)."""
        self.blit(dst, cx - self.w // 2 - self.ox, cy - self.h // 2 - self.oy, clip_top)


def frames_of(json_path):
    with open(json_path) as f:
        spec = json.load(f)
    base = os.path.dirname(json_path)
    return spec, {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()}


def point(spec, name):
    """A frames JSON point as an offset from its rounded anchor (as the pack stores it)."""
    p, a = spec["points"][name], spec["anchor"]
    return round(p[0]) - round(a[0]), round(p[1]) - round(a[1])


def shade_ellipse(img, cx, cy, rx, ry, factor):
    """M5Platform::shadeEllipse: multiply what is drawn, row by row."""
    if rx <= 0 or ry <= 0:
        return
    k = int(factor * 256.0) / 256.0
    for dy in range(-ry, ry + 1):
        y = cy + dy
        if not 0 <= y < img.shape[0]:
            continue
        half = int(rx * np.sqrt(1.0 - dy * dy / (ry * ry)))
        img[y, max(0, cx - half):min(img.shape[1] - 1, cx + half) + 1, :3] *= k


def ellipse(img, cx, cy, rx, ry, color):
    ys, xs = np.ogrid[:img.shape[0], :img.shape[1]]
    m = ((xs - cx) / max(rx, 0.5)) ** 2 + ((ys - cy) / max(ry, 0.5)) ** 2 <= 1.0
    img[m, :3] = color
    img[m, 3] = 1


def rect(img, x, y, w, h, color):
    img[max(0, y):max(0, y + h), max(0, x):max(0, x + w), :3] = color
    img[max(0, y):max(0, y + h), max(0, x):max(0, x + w), 3] = 1


# ------------------------------------------------------------------ the UI
def meter(img, icons, name, cx, cy, level):
    """Grey, then the colour clipped from the bottom up to `level`, by the sprite's own height."""
    grey, col = icons[f"{name}_grey"], icons[name]
    grey.centred(img, cx, cy)
    if level > 0:
        top = cy - col.h // 2 + int(round(col.h * (1.0 - level)))
        col.centred(img, cx, cy, clip_top=top)


def card(img, icons, levels, y=CARD_TOP):
    x = (img.shape[1] - CARD_W) // 2
    rect(img, x + 4, y - 1, CARD_W - 8, CARD_H + 2, INK)
    rect(img, x - 1, y + 4, CARD_W + 2, CARD_H - 8, INK)
    for cx in (x + 4, x + CARD_W - 5):
        for cy in (y + 4, y + CARD_H - 5):
            ellipse(img, cx, cy, 5, 5, INK)
    rect(img, x + 4, y, CARD_W - 8, CARD_H, CARD)
    rect(img, x, y + 4, CARD_W, CARD_H - 8, CARD)
    for cx in (x + 4, x + CARD_W - 5):
        for cy in (y + 4, y + CARD_H - 5):
            ellipse(img, cx, cy, 4, 4, CARD)
    step = CARD_W // 4
    for i, (name, level) in enumerate(zip(METERS, levels)):
        meter(img, icons, name, x + step // 2 + i * step, y + CARD_H // 2, level)


def strip(img, icons, selected):
    w = img.shape[1]
    sw = w // len(ACTIONS)
    rect(img, 0, STRIP_Y, w, STRIP_H, INK)
    rect(img, 0, STRIP_Y + 2, w, STRIP_H - 2, WHITE)
    for i, name in enumerate(ACTIONS):
        cx = i * sw + sw // 2
        if i == selected:
            ellipse(img, cx, STRIP_Y + 15, sw // 2 - 3, 14, INK)
            ellipse(img, cx, STRIP_Y + 15, sw // 2 - 4, 13, HIGHLIGHT)
            icons[name].centred(img, cx, STRIP_Y + 15)
        else:
            icons[f"{name}_sm"].centred(img, cx, STRIP_Y + 18)


# ---------------------------------------------------------------- the bath
def pet_scene(pet):
    with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
        home_json = os.path.join(ROOT, json.load(f)[pet]["home"])
    with open(home_json) as f:
        home = json.load(f)
    bg = load(os.path.join(os.path.dirname(home_json), home["frames"]["awake_day"]))
    anchor = (round(home["egg_ground"][0]), round(home["egg_ground"][1]) + AWAKE_PX)
    _, idle = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json"))
    idle = [idle[f"idle{i}"] for i in range(len([k for k in idle if "_" not in k]))]
    sspec, _ = frames_of(os.path.join(R, pet, "baby", f"{pet}_baby_stroke_frames.json"))
    head = point(sspec, "headbox0") + point(sspec, "headbox1")
    tspec, tub = frames_of(os.path.join(R, pet, "props", f"{pet}_tub_frames.json"))
    return dict(bg=bg, anchor=anchor, idle=idle, head=head, tub=tub, tspec=tspec,
                shadow_hw=idle[0].w * 0.42)


def tub_shadow(img, sc, ax, ay):
    """The suggested contact shadow under the tub: as wide as the back layer, at its base."""
    b = sc["tub"]["back"].box()
    cx, cy = ax + (b[0] + b[2]) // 2, ay + b[3] - 4
    hw = (b[2] - b[0]) // 2 + 2
    shade_ellipse(img, cx, cy, hw, 8, 0.80)
    shade_ellipse(img, cx, cy - 1, int(hw * 0.75), 4, 0.70)


def bath_screen(sc, frame, jug=None, icons=None):
    """Room, tub shadow, tub back, the pet sunk in it, tub front, the jug. jug: (sprite, x, y)."""
    img = sc["bg"].copy()
    ax, ay = sc["anchor"]
    tub_shadow(img, sc, ax, ay)
    shade_ellipse(img, ax, ay + SINK_PX - 2, int(sc["shadow_hw"] * 1.05), 9, 0.80)  # BabyView's, under the water
    sc["tub"]["back"].blit(img, ax, ay)
    frame.blit(img, ax, ay + SINK_PX)
    sc["tub"]["front"].blit(img, ax, ay)
    if jug is not None:
        jug[0].blit(img, jug[1], jug[2])
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    _, icons = frames_of(os.path.join(R, "ui", "ui_frames.json"))
    jspec, jug = frames_of(os.path.join(R, "bath", "bath_jug_frames.json"))
    _, bits = frames_of(os.path.join(R, "bath", "bath_bits_frames.json"))
    jugs = [jug[f"jug{i}"] for i in range(len(jug))]
    spout, splash = point(jspec, "jugspout"), point(jspec, "jugsplash")

    # 1. Icons on white and cream, 1x; meters at four levels.
    rows = []
    for bg in (WHITE, CARD):
        names = list(icons)
        cell = 34
        row = np.zeros((40, cell * len(names), 4), dtype=np.float32)
        row[..., :3], row[..., 3] = bg, 1
        for i, n in enumerate(names):
            icons[n].centred(row, i * cell + cell // 2, 20)
        rows.append(row)
    all_icons = np.concatenate(rows, axis=0)
    meters = np.zeros((44, CARD_W + 8, 4), dtype=np.float32)
    meters[..., :3], meters[..., 3] = (0.93, 0.93, 0.93), 1
    levels = {"full": (1, 1, 1, 1), "half": (0.5, 0.5, 0.5, 0.5), "quarter": (0.25, 0.25, 0.25, 0.25),
              "empty": (0, 0, 0, 0), "mixed": (0.9, 0.5, 0.2, 0.65)}
    cards = {}
    for k, lv in levels.items():
        m = meters.copy()
        card(m, icons, lv, y=4)
        cards[k] = m
    # 2. Mock screens and 3. the bath per pet.
    pets = {}
    for pet in PETS:
        sc = pet_scene(pet)
        ax, ay = sc["anchor"]
        hx0, hy0, hx1, _ = sc["head"]
        # Jug beside the tub (its anchor on tub/@jug), then over the head: the stream's foot on the
        # top middle of the head box (as sunk in the tub).
        jx, jy = point(sc["tspec"], "jug")
        rest = (ax + jx, ay + jy)
        over = (ax + (hx0 + hx1) // 2 - splash[0], ay + SINK_PX + hy0 + 4 - splash[1])
        seq = []
        for i in range(16):  # idle in the tub, the jug waiting beside it
            seq.append((bath_screen(sc, sc["idle"][i % 8], (jugs[0], *rest)), 125, "in the tub (idle loop)"))
        for i in range(6):  # carried over (the firmware slides it; here three steps)
            u = (i + 1) / 6
            p = (round(rest[0] + (over[0] - rest[0]) * u), round(rest[1] + (over[1] - rest[1]) * u))
            seq.append((bath_screen(sc, sc["idle"][i % 8], (jugs[1 if u > 0.3 else 0], *p)), 60, "jug up"))
        order = [2, 3, 4, 3, 4, 3, 4, 5, 1]
        for k, j in enumerate(order):
            seq.append((bath_screen(sc, sc["idle"][k % 8], (jugs[j], *over)), 125, f"jug{j}"))
        ys = [s[0] for s in seq]
        crop = (0, 0, 320, 240)
        still = bath_screen(sc, sc["idle"][0], (jugs[0], *rest))
        # Mock screen: the room with the pet standing, the needs card and the strip.
        screen = sc["bg"].copy()
        shade_ellipse(screen, ax, ay - 2, int(sc["shadow_hw"] * 1.05), 9, 0.80)
        shade_ellipse(screen, ax, ay - 3, int(sc["shadow_hw"] * 0.55), 4, 0.62)
        sc["idle"][0].blit(screen, ax, ay)
        card(screen, icons, levels["mixed"])
        strip(screen, icons, 4)
        tb = sc["tub"]["back"].box()
        tf = sc["tub"]["front"].box()
        pets[pet] = dict(screen=uri(screen), screen3=uri(screen, 3), still3=uri(still[crop[1]:crop[3]], 3),
                         frames=[uri(f[crop[1]:crop[3]]) for f in ys], ms=[s[1] for s in seq],
                         phase=[s[2] for s in seq],
                         info=dict(back=tb, front=tf, water=point(sc["tspec"], "water"), jug=[jx, jy],
                                   anchor=[ax, ay], over=[over[0] - ax, over[1] - ay]))
        save(still, os.path.join(OUT, f"{pet}_tub.png"), 1)
    jug_cells = np.zeros((112, 88 * len(jugs), 4), dtype=np.float32)
    jug_cells[..., :3], jug_cells[..., 3] = (0.98, 0.90, 0.84), 1
    for i, s in enumerate(jugs):
        s.blit(jug_cells, i * 88 + round(jspec["anchor"][0]), round(jspec["anchor"][1]))
        jug_cells[round(jspec["anchor"][1]), i * 88 + round(jspec["anchor"][0]), :3] = (0.1, 0.7, 0.2)
    for name, (dx, dy) in (("jugspout", spout), ("jugsplash", splash)):
        for i in (3, 4):
            jug_cells[round(jspec["anchor"][1]) + dy, i * 88 + round(jspec["anchor"][0]) + dx, :3] = (0.9, 0.1, 0.6)
    bit_row = np.zeros((24, 24 * len(bits), 4), dtype=np.float32)
    bit_row[..., :3], bit_row[..., 3] = (0.80, 0.86, 0.92), 1
    for i, s in enumerate(bits.values()):
        s.centred(bit_row, i * 24 + 12, 12)
    sizes = {f"ui/{k}": [v.w, v.h] for k, v in icons.items()}
    sizes.update({f"props/jug{i}": [s.w, s.h, s.ox, s.oy] for i, s in enumerate(jugs)})
    sizes.update({f"props/{k}": [v.w, v.h] for k, v in bits.items()})
    page = dict(icons1=uri(all_icons), icons3=uri(all_icons, 3), cards={k: [uri(v), uri(v, 3)] for k, v in cards.items()},
                pets=pets, jug3=uri(jug_cells, 3), jugs=[uri(np.pad(s.px, ((2, 2), (2, 2), (0, 0)))) for s in jugs],
                bits=uri(bit_row, 4), sizes=sizes, jugpts=dict(spout=spout, splash=splash))
    write_html(page)
    print("DONE ->", OUT)


def write_html(page):
    html = """<!doctype html><meta charset="utf-8"><title>UI icons and bath props review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root:not([data-theme="light"]){--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
:root[data-theme="dark"]{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1100px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:18px;margin:28px 0 6px}p{color:var(--muted);margin:4px 0 12px;max-width:72ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin:10px 0;overflow-x:auto}
img{image-rendering:pixelated;vertical-align:bottom;max-width:100%}
.row{display:flex;gap:18px;align-items:flex-end;flex-wrap:wrap}
.cap{font-size:13px;color:var(--muted)}
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 12px 2px 0;text-align:left}
</style>
<h1>UI icons and bath props</h1>
<p>Rendered in the pets' cel style (three-band toon ramp, ink outlines). Everything is composited as
the device draws it: anchors rounded as in the pack, alpha cut at 50%. 1x images are true pixels
(the device is smaller still, ~200 ppi); 3x beside them.</p>

<h2>Icons</h2>
<p>Every ui sprite on the strip's white and the meter card's cream: bone, heart, moon, bubbles (each
with _sm), bowl, biscuit, hand, tub (with _sm), then the four _grey meters.</p>
<div class="card"><img src="__ICONS1__"><br><br><img src="__ICONS3__"></div>
<h2>Meters</h2>
<p>The card with every meter full, half, a quarter and empty, and mixed (90, 50, 20, 65%). The grey
icon, then the colour one clipped from the bottom up by the sprite's own height.</p>
<div class="card" id="cards"></div>
<h2>On the screen</h2>
<p>A mock screen per pet: the needs card dropped down (mixed levels), the B strip with Bath selected
(the selected icon full size on its pad; the others are the _sm sprites).</p>
<div class="card row" id="screens"></div>
<h2>Bath</h2>
<p>Each pet in its tub (tub/back, the pet's idle loop sunk 4 px, tub/front), the jug standing at
tub/@jug; then the jug goes over its head, the stream's foot (props/@jugsplash) on the top of the
head box, and tips, pours (jug3/jug4 alternating) and tips back. The contact shadow under the tub is
a suggestion (the back layer's width, at its base).</p>
<div id="pets"></div>
<h2>Jug frames</h2>
<p>jug0..jug5 on one canvas, 3x; green: the anchor (the standing jug's base); magenta in jug3/jug4:
props/@jugspout and props/@jugsplash.</p>
<div class="card"><img src="__JUG3__"><br><br><div class="row"><img id="jugflip" style="width:auto;height:300px"></div></div>
<h2>Foam and droplet</h2>
<p>props/foam0, foam1, foam2, drop, 4x on a pale blue.</p>
<div class="card"><img src="__BITS__"></div>
<h2>Sprite sizes</h2>
<div class="card"><table id="sizes"></table></div>
<script>
const P = __PAGE__;
for (const [k, [a, b]] of Object.entries(P.cards)) {
  const d = document.createElement("div"); d.className = "row";
  d.innerHTML = `<img src="${a}"><img src="${b}"><span class="cap">${k}</span>`;
  document.getElementById("cards").append(d);
}
for (const [pet, d] of Object.entries(P.pets)) {
  const s = document.createElement("div");
  s.innerHTML = `<div class="cap">${pet.replace("_", " ")}: 1x</div><img src="${d.screen}">`;
  document.getElementById("screens").append(s);
  const s3 = document.createElement("div");
  s3.innerHTML = `<div class="cap">3x</div><img src="${d.screen3}" style="width:960px">`;
  document.getElementById("screens").append(s3);
  const c = document.createElement("div"); c.className = "card";
  const i = d.info, f = b => `(${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})`;
  c.innerHTML = `<h2 style="margin-top:0">${pet.replace("_", " ")}</h2><div class="row">
    <img class="a"><img class="b" style="width:960px"></div><div class="cap"></div>
    <table><tr><th>from the pet's anchor (px)</th><th></th></tr>
    <tr><td>tub/back box</td><td>${f(i.back)}</td></tr><tr><td>tub/front box</td><td>${f(i.front)}</td></tr>
    <tr><td>tub/@water</td><td>(${i.water})</td></tr><tr><td>tub/@jug (the jug's anchor beside the tub)</td><td>(${i.jug})</td></tr>
    <tr><td>jug anchor while pouring (here)</td><td>(${i.over})</td></tr></table>`;
  document.getElementById("pets").append(c);
  const a = c.querySelector(".a"), b = c.querySelector(".b"), cap = c.querySelector(".cap");
  let n = 0;
  (function tick() {
    a.src = b.src = d.frames[n]; cap.textContent = `${d.phase[n]} (frame ${n + 1} of ${d.frames.length})`;
    const ms = d.ms[n]; n = (n + 1) % d.frames.length; setTimeout(tick, ms);
  })();
}
const order = [0, 0, 0, 0, 1, 2, 3, 4, 3, 4, 3, 4, 5, 1];
let j = 0;
setInterval(() => { document.getElementById("jugflip").src = P.jugs[order[j]]; j = (j + 1) % order.length; }, 125);
document.getElementById("sizes").innerHTML = "<tr><th>sprite</th><th>w x h (and offset from the anchor)</th></tr>" +
  Object.entries(P.sizes).map(([k, v]) => `<tr><td>${k}</td><td>${v[0]} x ${v[1]}${v.length > 2 ? ` at (${v[2]}, ${v[3]})` : ""}</td></tr>`).join("");
</script>"""
    html = (html.replace("__PAGE__", json.dumps(page)).replace("__ICONS1__", page["icons1"])
            .replace("__ICONS3__", page["icons3"]).replace("__JUG3__", page["jug3"]).replace("__BITS__", page["bits"]))
    with open(os.path.join(OUT, "bath_review.html"), "w") as f:
        f.write(html)


main()
