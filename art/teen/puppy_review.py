"""Review page for the puppy (Stage 8, GitHub issue #32): every loop of the new baby beside the same
loop of today's art (the teen), on the home floor as the device draws it. Run after the pet scripts
(today's and STAGE=puppy; lib/stage.py):

    python3 art/teen/puppy_review.py            (numpy needed: Blender's own python has it)
    blender --background --factory-startup --python art/teen/puppy_review.py

Outputs in art/teen/renders/: puppy_review.html (per pet and loop, flipbooks at 1x and 3x: the
puppy, then today's), puppy_sheets/<pet>_<loop>_x1.png and _x3.png (every frame on the floor, today's
row over the puppy's), and puppy_sheets/<pet>_bowl_tub_x3.png (the stills below at 3x).

Which frames JSONs: packs.json's "teen" list (or, before it has one, its "baby" list: today's art),
and for each the puppy's twin under renders/<pet>/puppy/.

Placement copies the firmware, as stroke_review.py does: the pet's anchor at the home's x and 7 px
below its floor line (BabyView kAwakePx), anchors rounded as the pack rounds them, alpha cut at 50%,
the two-layer shadow sized from that stage's idle0 width (BabyView::render). Sleep, stir and wake are
drawn in the bed (the room with the bed, kInBedPx 3 px down, the rim over it).

The stills: the puppy at today's bowl (the pack's one "bowl" group, drawn at the puppy's @bowl:
bowl layer, pet, the bowl's front rim) and in today's tub (BathScene: tub/back with its contact
shadow, the pet kTubSinkPx 4 px down, tub/front; the water line at the tub's @water).
And the head box (@headbox0/1 on idle0, with the 10 px slop BabyView::hitHead adds), with how much of
the pet lies outside it: puppy_sheets/<pet>_headbox_x3.png.
"""
import base64
import json
import os
import re
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "art", "pack"))
from png import read_png  # noqa: E402

R = os.path.join(ROOT, "art", "models", "renders")
OUT = os.path.join(HERE, "renders")
SHEETS = os.path.join(OUT, "puppy_sheets")
AWAKE_PX, IN_BED_PX, TUB_SINK_PX = 7, 3, 4  # BabyView.cpp kAwakePx, kInBedPx, kTubSinkPx
IN_BED = ("sleep", "stir", "wake")
PETS = [p for p in ("sausage_dog", "husky") if not sys.argv[1:] or p in sys.argv[1:]]


def load(path):
    """RGBA floats, top row first, alpha cut to 0/1 as the pack does."""
    w, h, b = read_png(path)
    px = np.frombuffer(bytes(b), np.uint8).reshape(h, w, 4).astype(np.float32) / 255.0
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


def png_bytes(px):
    img = (np.clip(px[..., :3], 0, 1) * 255).round().astype(np.uint8)
    h, w = img.shape[:2]
    raw = b"".join(b"\0" + img[y].tobytes() for y in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def save(px, path, k=1):
    with open(path, "wb") as f:
        f.write(png_bytes(px.repeat(k, 0).repeat(k, 1)))


def uri(px):
    return "data:image/png;base64," + base64.b64encode(png_bytes(px)).decode()


class Sprite:
    """A frame cropped to its pixels, positioned from its rounded anchor (as the pack stores it)."""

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
        sx0, sy0, dx0, dy0 = max(0, -X), max(0, -Y), max(0, X), max(0, Y)
        dx1, dy1 = min(dst.shape[1], X + w), min(dst.shape[0], Y + h)
        if dx1 <= dx0 or dy1 <= dy0:
            return
        src = self.px[sy0:sy0 + dy1 - dy0, sx0:sx0 + dx1 - dx0]
        m = src[..., 3:4]
        dst[dy0:dy1, dx0:dx1] = src * m + dst[dy0:dy1, dx0:dx1] * (1 - m)


def frames_of(path):
    with open(path) as f:
        spec = json.load(f)
    base = os.path.dirname(path)
    return spec, {k: Sprite(os.path.join(base, v), spec["anchor"]) for k, v in spec["frames"].items()}


def shade_ellipse(img, cx, cy, rx, ry, factor):
    """M5Platform::shadeEllipse: darken what is already drawn, row by row."""
    if rx <= 0 or ry <= 0:
        return
    k = int(factor * 256.0) / 256.0
    for dy in range(-ry, ry + 1):
        y = cy + dy
        if 0 <= y < img.shape[0]:
            half = int(rx * np.sqrt(1.0 - dy * dy / (ry * ry)))
            img[y, max(0, cx - half):min(img.shape[1] - 1, cx + half) + 1, :3] *= k


def puppy_path(teen_rel, pet):
    """renders/<pet>/<sub>/<file> -> renders/<pet>/puppy/<sub>/<file>."""
    head = os.path.join("art", "models", "renders", pet) + os.sep
    assert teen_rel.startswith(head), teen_rel
    return os.path.join(ROOT, head, "puppy", teen_rel[len(head):])


class Stage:
    """One stage's frames for a pet: loops by name, points, idle0's shadow width."""

    def __init__(self, paths):
        self.loops, self.fps, self.points, self.frames = {}, {}, {}, {}
        for p in paths:
            if not os.path.exists(p):
                continue
            spec, fr = frames_of(p)
            a = (round(spec["anchor"][0]), round(spec["anchor"][1]))
            for k, (x, y) in spec.get("points", {}).items():
                self.points[k] = (round(x) - a[0], round(y) - a[1])
            for k, s in fr.items():
                self.frames[k] = s
                if "_" in k:
                    continue
                loop = re.sub(r"\d+$", "", k)
                self.loops.setdefault(loop, []).append(s)
                lp = spec.get("loops", {}).get(loop)
                self.fps[loop] = lp["fps"] if lp else spec.get("fps", 8)
        idle0 = self.frames.get("idle0")
        self.shadow_hw = idle0.px.shape[1] * 0.42 if idle0 else 0


class Room:
    def __init__(self, pet):
        with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
            self.manifest = json.load(f)[pet]
        home_json = os.path.join(ROOT, self.manifest["home"])
        with open(home_json) as f:
            home = json.load(f)
        base = os.path.dirname(home_json)
        self.awake = load(os.path.join(base, home["frames"]["awake_day"]))
        self.bed = load(os.path.join(base, home["frames"]["day"]))
        self.front = load(os.path.join(base, home["frames"]["front_day"]))
        self.x = round(home["egg_ground"][0])
        self.floor = round(home["egg_ground"][1])

    def compose(self, st, sprite, in_bed=False, bowl=None):
        img = (self.bed if in_bed else self.awake).copy()
        ax, ay = self.x, self.floor + (IN_BED_PX if in_bed else AWAKE_PX)
        shade_ellipse(img, ax, ay - 2, int(st.shadow_hw * 1.05), 9, 0.80)
        shade_ellipse(img, ax, ay - 3, int(st.shadow_hw * 0.55), 4, 0.62)
        if bowl:  # FeedView: the bowl's layer behind the pet, its front rim over it, at the stage's @bowl
            bowl["half"].blit(img, ax + st.points["bowl"][0], ay + st.points["bowl"][1])
        sprite.blit(img, ax, ay)
        if bowl:
            bowl["front"].blit(img, ax + st.points["bowl"][0], ay + st.points["bowl"][1])
        if in_bed:
            m = self.front[..., 3:4]
            img = self.front * m + img * (1 - m)
        return img


def bowl_still(room, st, bowl, pet_frame, x, y):
    img = room.awake.copy()
    shade_ellipse(img, x, y - 2, int(st.shadow_hw * 1.05), 9, 0.80)
    shade_ellipse(img, x, y - 3, int(st.shadow_hw * 0.55), 4, 0.62)
    bx, by = x + st.points["bowl"][0], y + st.points["bowl"][1]
    bowl["full"].blit(img, bx, by)
    pet_frame.blit(img, x, y)
    bowl["front"].blit(img, bx, by)
    return img


def tub_still(room, st, tub, water, pet_frame, x, y):
    img = room.awake.copy()
    y += TUB_SINK_PX
    b = tub["back"].box()
    scx, sy = x + b[0] + (b[2] - b[0]) // 2, y + b[3] - 4
    shade_ellipse(img, scx, sy, (b[2] - b[0]) // 2 + 2, 8, 0.80)
    shade_ellipse(img, scx, sy, (b[2] - b[0]) * 3 // 8, 4, 0.70)
    tub["back"].blit(img, x, y)
    pet_frame.blit(img, x, y)
    tub["front"].blit(img, x, y)
    return img, y + water


HIT_SLOP = 10  # BabyView::hitHead's kSlop


def head_still(room, st, x, y):
    """idle0 on the floor with its head box (red: the art's @headbox0/1) and the box the firmware
    tests a touch against (orange: 10 px slop each side), and how much of the pet is outside each:
    the body a finger can rub without it counting as a head pat. None if it has no head box."""
    if "headbox0" not in st.points or "idle0" not in st.frames:
        return None
    img = room.compose(st, st.frames["idle0"])
    (hx0, hy0), (hx1, hy1) = st.points["headbox0"], st.points["headbox1"]
    spr = st.frames["idle0"]
    ys, xs = np.where(spr.px[..., 3] > 0)
    xs, ys = xs + spr.ox, ys + spr.oy
    stats = []
    for s, col in ((0, (0.85, 0.1, 0.1)), (HIT_SLOP, (1.0, 0.55, 0.0))):
        x0, y0, x1, y1 = hx0 - s, hy0 - s, hx1 + s, hy1 + s
        for X in (x + x0, x + x1 - 1):
            img[max(0, y + y0):y + y1, X, :3] = col
        for Y in (y + y0, y + y1 - 1):
            img[Y, max(0, x + x0):x + x1, :3] = col
        dx = np.maximum(np.maximum(x0 - xs, xs - (x1 - 1)), 0)
        dy = np.maximum(np.maximum(y0 - ys, ys - (y1 - 1)), 0)
        d = np.hypot(dx, dy)
        stats.append(f"{100 * (d > 0).mean():.0f}% outside, {d.max():.0f} px reach")
    return img, f"box ({hx0}, {hy0})-({hx1}, {hy1}): {stats[0]}; with the slop {stats[1]}"


def main():
    os.makedirs(SHEETS, exist_ok=True)
    page = []
    for pet in PETS:
        room = Room(pet)
        teen_rel = room.manifest.get("teen", room.manifest["baby"])
        teen = Stage([os.path.join(ROOT, p) for p in teen_rel])
        pup = Stage([puppy_path(p, pet) for p in teen_rel])
        x, y = room.x, room.floor + AWAKE_PX
        _, bowl = frames_of(os.path.join(ROOT, room.manifest["bowl"]))
        entry = {"pet": pet, "loops": [], "points": {"puppy": pup.points, "teen": teen.points}}
        for loop, tfr in teen.loops.items():
            pfr = pup.loops.get(loop)
            bed = loop in IN_BED
            bw = bowl if loop == "eat" else None
            rows = [[room.compose(teen, s, bed, bw if "bowl" in teen.points else None) for s in tfr]]
            if pfr:
                rows.append([room.compose(pup, s, bed, bw if "bowl" in pup.points else None) for s in pfr])
            boxes = [s.box() for s in tfr + (pfr or [])]
            ay = room.floor + (IN_BED_PX if bed else AWAKE_PX)
            cx0 = max(0, x + min(b[0] for b in boxes) - 8)
            cx1 = min(320, x + max(b[2] for b in boxes) + 8)
            cy0 = max(0, ay + min(b[1] for b in boxes) - 8)
            cy1 = min(240, ay + max(b[3] for b in boxes) + 12)
            n = max(len(r) for r in rows)
            gap = np.ones((cy1 - cy0, 2, 4), np.float32)
            lines = []
            for r in rows:
                cells = [c[cy0:cy1, cx0:cx1] for c in r] + [np.ones_like(r[0][cy0:cy1, cx0:cx1])] * (n - len(r))
                lines.append(np.concatenate(sum([[c, gap] for c in cells], [])[:-1], axis=1))
            hgap = np.ones((2, lines[0].shape[1], 4), np.float32)
            sheet = np.concatenate(sum([[ln, hgap] for ln in lines], [])[:-1], axis=0)
            save(sheet, os.path.join(SHEETS, f"{pet}_{loop}_x1.png"))
            save(sheet, os.path.join(SHEETS, f"{pet}_{loop}_x3.png"), 3)
            if pfr:  # the puppy's frames alone, cropped to them, at 4x (for a close look)
                pb = [s.box() for s in pfr] + ([[v + pup.points["bowl"][i % 2] for i, v in enumerate(bowl["half"].box())]] if bw else [])
                px0, px1 = max(0, x + min(b[0] for b in pb) - 4), min(320, x + max(b[2] for b in pb) + 4)
                py0, py1 = max(0, ay + min(b[1] for b in pb) - 4), min(240, ay + max(b[3] for b in pb) + 6)
                g = np.ones((py1 - py0, 1, 4), np.float32)
                save(np.concatenate(sum([[c[py0:py1, px0:px1], g] for c in rows[1]], [])[:-1], axis=1),
                     os.path.join(SHEETS, f"{pet}_{loop}_puppy_x4.png"), 4)

            def bbox(fr):
                bs = [s.box() for s in fr]
                return [min(b[0] for b in bs), min(b[1] for b in bs), max(b[2] for b in bs), max(b[3] for b in bs)]
            entry["loops"].append({
                "loop": loop, "w": cx1 - cx0, "h": cy1 - cy0,
                "puppy": [uri(c[cy0:cy1, cx0:cx1]) for c in rows[1]] if pfr else [],
                "teen": [uri(c[cy0:cy1, cx0:cx1]) for c in rows[0]],
                "fps": {"puppy": pup.fps.get(loop), "teen": teen.fps[loop]},
                "box": {"puppy": bbox(pfr) if pfr else None, "teen": bbox(tfr)}})
            print(f"{pet} {loop}: teen {len(tfr)} @ {teen.fps[loop]} box {bbox(tfr)}"
                  + (f" | puppy {len(pfr)} @ {pup.fps[loop]} box {bbox(pfr)}" if pfr else " | puppy MISSING"))
        # The stills: the puppy at today's bowl and in today's tub (the pack's shared groups).
        stills = []
        if "bowl" in pup.points and "idle0" in pup.frames:
            eat0 = pup.frames.get("eat0", pup.frames["idle0"])
            for label, fr in (("idle0", pup.frames["idle0"]), ("eat0", eat0), ("eat1", pup.frames.get("eat1", eat0))):
                stills.append((f"puppy {label} at today's bowl", bowl_still(room, pup, bowl, fr, x, y)))
            tb = teen.frames.get("eat0")
            if tb and "bowl" in teen.points:
                stills.append(("today's eat0 at its bowl", bowl_still(room, teen, bowl, tb, x, y)))
        tub_json = os.path.join(ROOT, room.manifest["tub"])
        if os.path.exists(tub_json) and "idle0" in pup.frames:
            tspec, tub = frames_of(tub_json)
            water = round(tspec["points"]["water"][1]) - round(tspec["anchor"][1])
            for label, st in (("puppy", pup), ("today's", teen)):
                img, wy = tub_still(room, st, tub, water, st.frames["idle0"], x, y)
                stills.append((f"{label} idle0 in today's tub (water line y={wy})", img))
        if stills:
            gap = np.ones((180, 2, 4), np.float32)
            save(np.concatenate(sum([[im[60:240], gap] for _, im in stills], [])[:-1], axis=1),
                 os.path.join(SHEETS, f"{pet}_bowl_tub_x3.png"), 3)
        # The hatch: the egg's own pup head peeking out (hatch3) and in its shell hat (hatch4), in the nest
        # (EggView: the room with the bed, the egg sunk 3 px with the rim over it), beside the puppy it hatches into.
        egg_json = os.path.join(ROOT, room.manifest["egg"]["json"])
        if os.path.exists(egg_json) and "idle0" in pup.frames:
            _, egg = frames_of(egg_json)
            for k in ("hatch3", "hatch4"):
                img = room.bed.copy()
                egg[k].blit(img, x, room.floor + 3)
                m = room.front[..., 3:4]
                stills.append((f"the egg's {k} (its own pup head)", room.front * m + img * (1 - m)))
            stills.append(("puppy idle0", room.compose(pup, pup.frames["idle0"])))
            stills.append(("today's idle0", room.compose(teen, teen.frames["idle0"])))
            hatch = [im for lb, im in stills[-4:]]
            g = np.ones((150, 2, 4), np.float32)
            save(np.concatenate(sum([[im[80:230, x - 115:x + 115], g] for im in hatch], [])[:-1], axis=1),
                 os.path.join(SHEETS, f"{pet}_hatch_x3.png"), 3)
        heads = []  # the head box a pat must land in, the puppy's then today's (red; orange with the firmware's slop)
        for label, st in (("puppy", pup), ("today's", teen)):
            hs = head_still(room, st, x, y)
            if hs:
                heads.append(hs[0])
                stills.append((f"{label} head box: {hs[1]}", hs[0]))
        if heads:
            g = np.ones((150, 2, 4), np.float32)
            save(np.concatenate(sum([[im[80:230, x - 100:x + 100], g] for im in heads], [])[:-1], axis=1),
                 os.path.join(SHEETS, f"{pet}_headbox_x3.png"), 3)
        entry["stills"] = [{"label": lb, "src": uri(im[60:240])} for lb, im in stills]
        page.append(entry)
    write_html(page)
    print("DONE ->", os.path.join(OUT, "puppy_review.html"))


def write_html(page):
    html = """<!doctype html><meta charset="utf-8"><title>Puppy review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1200px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:20px;margin:30px 0 6px}h3{font-size:15px;margin:0 0 6px}
p{color:var(--muted);margin:4px 0 12px;max-width:75ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px;margin:10px 0;overflow-x:auto}
img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:16px;align-items:flex-end;flex-wrap:wrap}
.cap{font-size:12px;color:var(--muted)}
</style>
<h1>The puppy: every baby loop, beside today's art</h1>
<p>Stage 8 (#32): the baby is the new, smaller puppy; today's art carries on as the teen. Each loop on
its home floor as the device draws it (anchor rounded, alpha cut at 50%, the shadow sized from that
stage's idle0). Per loop: the puppy at 1x and 3x, then today's at 1x and 3x. Sleep, stir and wake
are in the bed. 1x on a laptop is still bigger than the device (~200 ppi).</p>
<div id="pets"></div>
<script>
const PAGE = __PAGE__;
const root = document.getElementById("pets");
const fmt = b => b ? `(${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})` : "missing";
for (const pet of PAGE) {
  const h = document.createElement("h2"); h.textContent = pet.pet.replace("_", " "); root.append(h);
  const pts = document.createElement("p");
  pts.textContent = "Points from the anchor. Puppy: " + JSON.stringify(pet.points.puppy) +
    "  Today's: " + JSON.stringify(pet.points.teen);
  root.append(pts);
  if (pet.stills.length) {
    const card = document.createElement("div"); card.className = "card";
    card.innerHTML = "<h3>Stills (1x, then 3x): the puppy at today's bowl and in today's tub (the pack's shared groups), the hatch: the egg's own pup head beside the puppy, and the head box (red; orange: as the firmware tests a touch, 10 px slop each side): a stroke inside is a head pat, outside a body rub</h3>";
    for (const k of [1, 3]) {
      const row = document.createElement("div"); row.className = "row";
      for (const s of pet.stills) {
        const fig = document.createElement("div");
        const im = new Image(); im.src = s.src; im.onload = () => { im.width = im.naturalWidth * k; };
        fig.append(im); const c = document.createElement("div"); c.className = "cap"; c.textContent = s.label;
        fig.append(c); row.append(fig);
      }
      card.append(row);
    }
    root.append(card);
  }
  for (const lp of pet.loops) {
    const card = document.createElement("div"); card.className = "card";
    card.innerHTML = `<h3>${lp.loop}</h3><div class="cap">puppy ${lp.puppy.length} frames at ${lp.fps.puppy} fps,
      box ${fmt(lp.box.puppy)} &middot; today's ${lp.teen.length} at ${lp.fps.teen} fps, box ${fmt(lp.box.teen)}</div>`;
    const row = document.createElement("div"); row.className = "row";
    for (const [who, k] of [["puppy", 1], ["puppy", 3], ["teen", 1], ["teen", 3]]) {
      const fr = lp[who]; if (!fr.length) continue;
      const fig = document.createElement("div");
      const im = new Image(); im.width = lp.w * k; im.height = lp.h * k; fig.append(im);
      const c = document.createElement("div"); c.className = "cap";
      c.textContent = (who === "puppy" ? "puppy " : "today's ") + k + "x"; fig.append(c); row.append(fig);
      let i = 0; const fps = lp.fps[who] || 8;
      setInterval(() => { im.src = fr[i]; i = (i + 1) % fr.length; }, 1000 / fps);
    }
    card.append(row); root.append(card);
  }
}
</script>"""
    with open(os.path.join(OUT, "puppy_review.html"), "w") as f:
        f.write(html.replace("__PAGE__", json.dumps(page)))


main()
