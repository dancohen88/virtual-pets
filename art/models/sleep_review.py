"""Review page for the sleep art: each pet's sleep, stir and wake in its real bed, day and night,
composited the way the device draws a pet asleep. Run after the pet scripts:

    blender --background --factory-startup --python art/models/sausage_dog.py
    blender --background --factory-startup --python art/models/husky.py
    blender --background --factory-startup --python art/models/sleep_review.py

Outputs in art/models/renders/sleep_review/: sleep_review.html (per pet and light, a flipbook at
1x and 3x playing sleep, a stir, more sleep, the wake and a second of idle; and today's asleep look,
idle0 with its blink layer, beside the new sleep0) and <pet>_sleep_x2.png (every frame in the bed,
day row then night row).

Placement copies the firmware: the room with the bed baked in (home/day or home/night), the baby's
two-layer shadow (BabyView::render, sized from idle0's width) at its in-bed spot (the home's floor
line + kInBedPx 3 px), the frame with its anchor rounded as art/pack/build_pack.py rounds it, alpha
cut at 50% (the pack's colour key), darkened at night as ImageCache::getNight does, and the bed's
rim (home/front_day or front_night) over it.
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
OUT = os.path.join(R, "sleep_review")
IN_BED_PX = 3                          # BabyView.cpp kInBedPx
NIGHT = np.array([222, 214, 234]) / 256  # ImageCache::getNight's multipliers
PETS = ("sausage_dog", "husky")
LOOPS = ("sleep", "stir", "wake")


def load(path):
    """RGBA, top row first, alpha cut to 0/1 as the pack does."""
    px = tk.load_rgba(path)[::-1].copy()
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    return px


def save(px, path, scale=1):
    tk.save_rgba(tk.upscale(np.ascontiguousarray(px[::-1]), scale), path)


def blit(dst, src, x, y):
    """Draw src with its top-left at (x, y), where its alpha is set."""
    h, w = src.shape[:2]
    sx0, sy0 = max(0, -x), max(0, -y)
    dx0, dy0 = max(0, x), max(0, y)
    dx1, dy1 = min(dst.shape[1], x + w), min(dst.shape[0], y + h)
    if dx1 <= dx0 or dy1 <= dy0:
        return
    s = src[sy0:sy0 + dy1 - dy0, sx0:sx0 + dx1 - dx0]
    m = s[..., 3:4]
    dst[dy0:dy1, dx0:dx1] = s * m + dst[dy0:dy1, dx0:dx1] * (1 - m)


def shade_ellipse(img, cx, cy, rx, ry, factor):
    """Mirror of M5Platform::shadeEllipse: darken (multiply) what is already drawn, row by row."""
    k = int(factor * 256.0) / 256.0
    for dy in range(-ry, ry + 1):
        y = cy + dy
        if not 0 <= y < img.shape[0]:
            continue
        half = int(rx * np.sqrt(1.0 - dy * dy / (ry * ry)))
        img[y, max(0, cx - half):min(img.shape[1] - 1, cx + half) + 1, :3] *= k


def uri(px):
    tmp = os.path.join(OUT, "_uri.png")
    save(px, tmp)
    with open(tmp, "rb") as f:
        data = base64.b64encode(f.read()).decode()
    os.remove(tmp)
    return "data:image/png;base64," + data


class Bed:
    """One pet's room at bedtime, in one light."""

    def __init__(self, pet, light):
        with open(os.path.join(ROOT, "art", "pack", "packs.json")) as f:
            home_json = os.path.join(ROOT, json.load(f)[pet]["home"])
        with open(home_json) as f:
            home = json.load(f)
        base = os.path.dirname(home_json)
        self.room = load(os.path.join(base, home["frames"][light]))
        self.front = load(os.path.join(base, home["frames"][f"front_{light}"]))
        self.x = round(home["egg_ground"][0])
        self.y = round(home["egg_ground"][1]) + IN_BED_PX
        self.night = light == "night"
        idle = json.load(open(os.path.join(R, pet, "baby", f"{pet}_baby_frames.json")))
        i0 = load(os.path.join(R, pet, "baby", idle["frames"]["idle0"]))
        xs = np.where(i0[..., 3].any(axis=0))[0]
        self.shadow_hw = (xs.max() + 1 - xs.min()) * 0.42

    def draw(self, frames, anchor):
        """The room, the shadow, the frame (and any layers over it, e.g. a blink), the bed's rim."""
        img = self.room.copy()
        shade_ellipse(img, self.x, self.y - 2, int(self.shadow_hw * 1.05), 9, 0.80)
        shade_ellipse(img, self.x, self.y - 3, int(self.shadow_hw * 0.55), 4, 0.62)
        for f in frames:
            f = f.copy()
            if self.night:
                f[..., :3] *= NIGHT
            blit(img, f, self.x - round(anchor[0]), self.y - round(anchor[1]))
        blit(img, self.front, 0, 0)
        return img


def main():
    os.makedirs(OUT, exist_ok=True)
    page = {}
    for pet in PETS:
        base = os.path.join(R, pet, "baby")
        spec = json.load(open(os.path.join(base, f"{pet}_baby_sleep_frames.json")))
        idle = json.load(open(os.path.join(base, f"{pet}_baby_frames.json")))
        sprites = {k: load(os.path.join(base, v)) for k, v in spec["frames"].items()}
        ipx = {k: load(os.path.join(base, v)) for k, v in idle["frames"].items()}
        loops = {lp: [k for k in spec["frames"] if k.startswith(lp)] for lp in LOOPS}
        ax, ay = round(spec["anchor"][0]), round(spec["anchor"][1])
        boxes = {}
        for lp, names in loops.items():
            ys, xs = np.where(np.any([sprites[k][..., 3] > 0 for k in names], axis=0))
            boxes[lp] = [int(xs.min()) - ax, int(ys.min()) - ay, int(xs.max()) + 1 - ax, int(ys.max()) + 1 - ay]
        pts = {k: [round(v[0]) - ax, round(v[1]) - ay] for k, v in spec.get("points", {}).items()}
        crop = [40, 50, 280, 215]
        x0, y0, x1, y1 = crop
        rows, lights = [], {}
        for light in ("day", "night"):
            bed = Bed(pet, light)
            seq = []
            add = lambda names, fps, phase: seq.append((names, fps, phase))  # noqa: E731
            add(loops["sleep"] * 3, spec["loops"]["sleep"]["fps"], "sleep")
            add(loops["stir"], spec["loops"]["stir"]["fps"], "stir (a touch)")
            add(loops["sleep"] * 2, spec["loops"]["sleep"]["fps"], "sleep")
            add(loops["wake"], spec["loops"]["wake"]["fps"], "wake (a tap in the morning)")
            add([f"idle{i}" for i in range(8)], idle["fps"], "idle in bed, about to hop out")
            frames = []
            for names, fps, phase in seq:
                for k in names:
                    px, a = (sprites[k], spec["anchor"]) if k in sprites else (ipx[k], idle["anchor"])
                    frames.append([uri(bed.draw([px], a)[y0:y1, x0:x1]), round(1000 / fps), phase])
            before = bed.draw([ipx["idle0"], ipx["idle0_blink"]], idle["anchor"])[y0:y1, x0:x1]
            after = bed.draw([sprites["sleep0"]], spec["anchor"])
            zx, zy = bed.x + pts["zz"][0], bed.y + pts["zz"][1]  # the Zs' start, marked on a copy
            marked = after.copy()
            marked[zy - 1:zy + 2, zx - 1:zx + 2, :3] = (0.9, 0.1, 0.6)
            lights[light] = dict(frames=frames, before=uri(before), after=uri(after[y0:y1, x0:x1]),
                                 marked=uri(marked[y0:y1, x0:x1]))
            cells = [bed.draw([sprites[k]], spec["anchor"])[y0:y1, x0:x1] for k in spec["frames"]]
            gap = np.ones((y1 - y0, 3, 4), dtype=np.float32)
            rows.append(np.concatenate(sum([[c, gap] for c in cells], [])[:-1], axis=1))
        hgap = np.ones((3, rows[0].shape[1], 4), dtype=np.float32)
        save(np.concatenate([rows[0], hgap, rows[1]], axis=0), os.path.join(OUT, f"{pet}_sleep_x2.png"), 2)
        page[pet] = dict(lights=lights, boxes=boxes, points=pts, loops=spec["loops"], size=[x1 - x0, y1 - y0],
                         names=list(spec["frames"]))
    write_html(page)
    print("DONE ->", OUT)


def write_html(page):
    html = """<!doctype html><meta charset="utf-8"><title>Sleep art review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root{--bg:#f3eee8;--ink:#2a2420;--muted:#6d625a;--card:#fffaf4;--line:#e2d8cc}
@media (prefers-color-scheme: dark){:root{--bg:#1d1a18;--ink:#eee6dc;--muted:#a99d92;--card:#28231f;--line:#3a332d}}
body{font:15px/1.5 system-ui,sans-serif;margin:0 auto;padding:24px 16px;max-width:1150px;background:var(--bg);color:var(--ink)}
h1{font-size:24px;margin:0 0 4px}h2{font-size:18px;margin:24px 0 6px}h3{font-size:15px;margin:12px 0 4px}
p{color:var(--muted);margin:4px 0 12px;max-width:75ch}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin:10px 0;overflow-x:auto}
img{image-rendering:pixelated;vertical-align:bottom}
.row{display:flex;gap:18px;align-items:flex-end;flex-wrap:wrap}
.cap{font-size:13px;color:var(--muted)}
table{border-collapse:collapse;font-size:13px}td,th{padding:2px 12px 2px 0;text-align:left}
</style>
<h1>Sleep art: sleep, stir, wake</h1>
<p>Each pet in its real bed (the room with the bed, the baby's shadow at its in-bed spot, the rim
drawn over it), as the device draws a sleeping pet; night frames darkened as the device darkens
them. The flipbook plays three breaths of sleep, a stir (a touch), two more breaths, the wake and a
second of idle. Left: 1x (the device is smaller still, ~200 ppi); right: 3x. Below: today's asleep
look (idle0, eyes shut) beside the new sleep0, and the Zs' start point (magenta) on sleep0.</p>
<div id="pets"></div>
<h2>Every frame in the bed</h2>
<p>sleep0..5, stir0..2, wake0..4; day row, then night. 2x.</p>
<div class="card"><img src="sausage_dog_sleep_x2.png"></div>
<div class="card"><img src="husky_sleep_x2.png"></div>
<script>
const PAGE = __PAGE__;
const fmt = b => `(${b[0]}, ${b[1]}) to (${b[2]}, ${b[3]})`;
for (const [pet, d] of Object.entries(PAGE)) {
  const card = document.createElement("div"); card.className = "card";
  const [w, h] = d.size;
  let html = `<h2 style="margin-top:0">${pet.replace("_", " ")}</h2>`;
  for (const light of ["day", "night"]) {
    html += `<h3>${light}</h3><div class="row"><img id="${pet}-${light}-1" width="${w}" height="${h}">
      <img id="${pet}-${light}-3" width="${w * 3}" height="${h * 3}" style="max-width:100%;height:auto"></div>
      <div class="cap" id="${pet}-${light}-cap"></div>
      <div class="row" style="margin-top:8px">
      <figure><img src="${d.lights[light].before}" width="${w * 2}"><figcaption class="cap">before: idle0, eyes shut</figcaption></figure>
      <figure><img src="${d.lights[light].after}" width="${w * 2}"><figcaption class="cap">after: sleep0</figcaption></figure>
      <figure><img src="${d.lights[light].marked}" width="${w * 2}"><figcaption class="cap">@zz on sleep0</figcaption></figure></div>`;
  }
  const L = d.loops;
  html += `<table><tr><th>loop</th><th>frames</th><th>fps</th><th>box from the anchor (px), top-left to bottom-right (exclusive)</th></tr>`;
  for (const lp of ["sleep", "stir", "wake"]) html += `<tr><td>${lp}</td><td>${L[lp].frames}</td><td>${L[lp].fps}</td><td>${fmt(d.boxes[lp])}</td></tr>`;
  html += `</table><table style="margin-top:6px"><tr><th>point</th><th>from the anchor (px)</th></tr>`;
  for (const [k, v] of Object.entries(d.points)) html += `<tr><td>@${k}</td><td>(${v[0]}, ${v[1]})</td></tr>`;
  card.innerHTML = html + "</table>";
  document.getElementById("pets").appendChild(card);
  for (const light of ["day", "night"]) {
    const F = d.lights[light].frames, a = document.getElementById(`${pet}-${light}-1`),
          b = document.getElementById(`${pet}-${light}-3`), cap = document.getElementById(`${pet}-${light}-cap`);
    let i = 0;
    const tick = () => { const [src, ms, phase] = F[i]; a.src = b.src = src;
      cap.textContent = `${phase}: frame ${i + 1} of ${F.length}`; i = (i + 1) % F.length; setTimeout(tick, ms); };
    tick();
  }
}
</script>"""
    with open(os.path.join(OUT, "sleep_review.html"), "w") as f:
        f.write(html.replace("__PAGE__", json.dumps(page)))


main()
