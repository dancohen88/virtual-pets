"""UI icons (Stage 5, slice 6 "needs you can see"): the needs meters and the B strip's actions, in the
pets' cel style (lib/toon.py: three-band cel ramp, inverted-hull ink outlines), shared by both pets.

Run from the project root:
    blender --background --factory-startup --python art/models/ui.py

Outputs in art/models/renders/ui/: ui_frames.json for the asset pack (group "ui", sprites
"ui/<name>"), every icon on one canvas anchored at its centre (the firmware draws an icon centred
on its point), and ui_sheet.png, a review sheet at 1x and 4x on the strip's white and the meter
card's cream.

    meters  bowl (hunger), heart (affection), moon (energy), bubbles (hygiene), ~27 px tall, each
            with "<name>_grey": the same pixels desaturated to a light grey, the empty meter. The
            colour one is clipped from the bottom up over it, so the two share one alpha mask.
    strip   bowl (feed: the meter's), biscuit (treat), hand (pet), moon (sleep: the meter's), tub (bath), ~26 px.
    _sm     every icon again at ~20 px, for the strip's unselected slots and the thought bubble.

Techniques used (names worth looking up):
  * orthographic camera  - no perspective, so an icon's size is set by one number (ortho_scale)
  * silhouette first     - each icon is judged as a flat black shape at 1x before any detail
  * sweep / loft         - a circle swept along an arc, fat in the middle and pinched at the ends,
                           makes the puffy crescent moon
  * colour vs value      - the empty meter keeps the ink and the cel bands' values but loses its hue
"""
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import props  # noqa: E402
from lib import toon as tk  # noqa: E402

OUT = os.path.join(HERE, "renders", "ui")
CANVAS = 40                      # every icon's canvas (square); the anchor is its centre
INK = (48 / 255, 52 / 255, 74 / 255)   # the UI's ink (strip and card outlines, Icons.cpp kInk)
CARD = (252 / 255, 246 / 255, 236 / 255)
WHITE = (1.0, 1.0, 1.0)
KEY = (3.0, -8.5, 7.5)           # the pets' key light: upper right, in front


# ------------------------------------------------------------------ builders
# Each builds its icon round the origin, about 2 units across, facing -Y, with ink shells `ow` wide.
def tilt_xz(v, a):
    """Rotate (x, z) by a radians in the picture plane (positive: counter-clockwise on screen)."""
    x, z = v
    return (x * math.cos(a) - z * math.sin(a), x * math.sin(a) + z * math.cos(a))


def bone(ow):
    """A cartoon bone, lying diagonally: a bar with two round knobs at each end."""
    mat = tk.toon("Bone", (0.98, 0.86, 0.60), shade=(0.78, 0.66, 0.70))
    ink = tk.ink("UIInk", INK)
    a = math.radians(38)
    half, knob = 0.70, 0.30
    tk.blob("Bone.Bar", (0, 0, 0), (half, 0.20, 0.19), mat, rot=(0, -a, 0), blunt=0.8,
            outline=ink, outline_width=ow)
    for sx in (1, -1):
        for sz in (1, -1):
            x, z = tilt_xz((sx * half, sz * knob * 0.78), a)
            tk.blob(f"Bone.Knob{sx:+d}{sz:+d}", (x, 0, z), (knob, knob * 0.75, knob), mat,
                    outline=ink, outline_width=ow)


def heart(ow):
    props.heart("Heart", (0, 0, 0), 2.0, tk.toon("Heart", (0.93, 0.24, 0.32)), tk.ink("UIInk", INK), ow,
                glint_mat=tk.flat("HeartGlint", (1, 0.93, 0.93)))


def sweep(name, centre, radius, a0, a1, thick, mat, ink, ow, depth=0.8, steps=40, around=20, y=0.0):
    """A tube swept along a circular arc (in the XZ plane) from angle a0 to a1, its cross-section
    swelling to `thick` in the middle and pinching to a point at both ends: a puffy crescent."""
    bm = bmesh.new()
    rings = []
    for i in range(steps + 1):
        u = i / steps
        a = a0 + (a1 - a0) * u
        r = thick * math.sin(math.pi * u) ** 0.75
        c = Vector((centre[0] + radius * math.cos(a), y, centre[1] + radius * math.sin(a)))
        out = Vector((math.cos(a), 0, math.sin(a)))
        if r < 1e-4:
            rings.append([bm.verts.new(c)])
            continue
        rings.append([bm.verts.new(c + out * r * math.cos(t) + Vector((0, -depth * r * math.sin(t), 0)))
                      for t in (2 * math.pi * k / around for k in range(around))])
    for lo, hi in zip(rings, rings[1:]):
        if len(lo) == 1:
            for k in range(around):
                bm.faces.new((lo[0], hi[(k + 1) % around], hi[k]))
        elif len(hi) == 1:
            for k in range(around):
                bm.faces.new((lo[k], lo[(k + 1) % around], hi[0]))
        else:
            for k in range(around):
                bm.faces.new((lo[k], lo[(k + 1) % around], hi[(k + 1) % around], hi[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, [mat], (0, 0, 0), ink, ow)
    bm.free()
    return obs


def moon(ow):
    """A fat crescent moon opening to the upper right, as in a picture book."""
    mat = tk.toon("Moon", (0.99, 0.82, 0.30), shade=(0.86, 0.66, 0.62))
    ink = tk.ink("UIInk", INK)
    sweep("Moon", (0.10, -0.05), 0.62, math.radians(75), math.radians(330), 0.42, mat, ink, ow)


def bubbles(ow):
    """Three soap bubbles: pale, nearly flat-lit (a bubble isn't a ball), each with a big white
    curved catchlight and a speck, which is what says "bubble" rather than "blue balls"."""
    # Bluer than a real bubble: the empty meter is a light grey, and the fill must stand out from it.
    mat = tk.toon("Bubble", (0.52, 0.78, 0.98), shade=(0.78, 0.82, 0.94), bands=(0.0, 0.18, 0.80))
    ink = tk.ink("UIInk", INK)
    glint = tk.flat("BubbleGlint", (1, 1, 1))
    for i, (x, z, r) in enumerate([(-0.30, -0.26, 0.64), (0.54, 0.42, 0.44), (0.64, -0.52, 0.28)]):
        tk.blob(f"Bubble{i}", (x, 0, z), (r, r, r), mat, outline=ink, outline_width=ow)
        sweep(f"Bubble{i}.Shine", (x, z), r * 0.62, math.radians(105), math.radians(175), r * 0.16,
              glint, None, 0, depth=0.3, y=-r * 1.02)
        if r > 0.4:
            tk.blob(f"Bubble{i}.Speck", (x + 0.42 * r, -r * 0.98, z + 0.34 * r), (0.09 * r, 0.03, 0.09 * r), glint,
                    segs=(12, 6), subsurf=1)


def turn_all(angle):
    """Turn everything in the scene by `angle` radians in the picture plane (about -Y: positive
    is counter-clockwise on screen)."""
    m = Euler((0, -angle, 0)).to_matrix()
    for ob in bpy.data.objects:
        if ob.type == "MESH":
            ob.location = m @ ob.location
            ob.rotation_euler = (m @ ob.rotation_euler.to_matrix()).to_euler()


def bowl(ow):
    """The feed action: a red dog bowl heaped with kibble, like the husky's (seen from above, so the
    heap shows)."""
    ink = tk.ink("UIInk", INK)
    glaze, inner = tk.toon("Bowl", (0.86, 0.22, 0.24)), tk.toon("BowlIn", (0.98, 0.93, 0.84))
    kib = [tk.toon("Kibble", (0.62, 0.36, 0.18)), tk.toon("Kibble2", (0.74, 0.47, 0.24)),
           tk.toon("Kibble3", (0.50, 0.28, 0.14))]
    b = props.Bowl("Bowl", (0, 0, -0.40), 1.0, 0.62, glaze, inner, ink, tk.scene().camera.location, ow)
    b.food("Full", 0.50, kib, 0.17, seed=3, spread=0.95)


def biscuit(ow):
    """The treat action: the bone-shaped treat biscuit (props/biscuit), tilted up to fill the slot."""
    props.biscuit("Biscuit", (0, 0, 0), 2.0, tk.toon("Biscuit", (0.90, 0.68, 0.40)),
                  tk.flat("BiscuitDot", (0.62, 0.40, 0.20)), tk.ink("UIInk", INK), ow)
    turn_all(math.radians(24))


def hand(ow):
    """The pet action: an open hand seen from the back, fingers apart (each gets its own ink, so it
    reads as a hand at 1x, not a mitten), leaning into a stroke, with two motion arcs beside the
    fingertips (the hand is sweeping: stroking, not waving)."""
    ink = tk.ink("UIInk", INK)
    skin = tk.toon("Skin", (0.98, 0.79, 0.64), shade=(0.84, 0.66, 0.70))
    sleeve = tk.toon("Sleeve", (0.40, 0.60, 0.90))
    tk.blob("Hand.Palm", (0, 0, -0.22), (0.50, 0.22, 0.42), skin, outline=ink, outline_width=ow)
    # Fingers spaced so their surfaces just miss each other: the ink shells fill the gap, one clean
    # ink line between each pair.
    fingers = [(-0.37, 0.36, 8), (-0.125, 0.45, 2), (0.125, 0.44, -2), (0.37, 0.34, -8)]
    for i, (x, length, a) in enumerate(fingers):
        ra = math.radians(a)
        cx, cz = x - math.sin(ra) * length * 0.8, 0.02 + math.cos(ra) * length * 0.8
        tk.blob(f"Hand.Finger{i}", (cx, -0.03, cz), (0.112, 0.12, length), skin, rot=(0, ra, 0),
                outline=ink, outline_width=ow)
    tk.blob("Hand.Thumb", (-0.62, -0.05, -0.28), (0.12, 0.13, 0.27), skin, rot=(0, math.radians(-52), 0),
            outline=ink, outline_width=ow)
    tk.blob("Hand.Cuff", (0, 0.05, -0.76), (0.46, 0.26, 0.20), sleeve, outline=ink, outline_width=ow)
    turn_all(math.radians(-14))
    arc = tk.flat("Arc", INK)
    for k, (r, a0, a1) in enumerate([(0.98, 12, 62), (1.22, 16, 56)]):
        sweep(f"Hand.Arc{k}", (0.0, -0.20), r, math.radians(a0), math.radians(a1), ow * 0.8, arc, None, 0,
              depth=0.3, y=-0.8)


def tub(ow):
    """The bath action: a low oval washtub with loop handles (what says "washtub", not "bowl"),
    blue water showing at the front, a heap of big foam balls and two bubbles floating up."""
    ink = tk.ink("UIInk", INK)
    mats = (tk.toon("TubBody", props.TUB_COL["body"]), tk.toon("TubRim", props.TUB_COL["rim"]),
            tk.toon("TubIn", props.TUB_COL["inside"]), tk.toon("TubBand", props.TUB_COL["band"]))
    base = -0.50
    t = props.Tub("Tub", (0, 0, base), 1.0, 0.56, 0.74, mats, ink, tk.scene().camera.location, ow,
                  handles=False)  # at icon size loop handles flattened into a saucer's brim
    t.water(0.86, tk.toon("Water", props.TUB_COL["water"]))
    suds = tk.toon("Foam", (1.0, 1.0, 1.0), shade=(0.76, 0.84, 0.96))
    top = base + 0.64
    for k, (x, y, z, r) in enumerate([(-0.56, 0.16, 0.06, 0.26), (-0.22, 0.26, 0.10, 0.28), (-0.42, 0.30, 0.34, 0.20)]):
        tk.blob(f"Tub.Foam{k}", (x, y, top + z), (r, r, r * 0.92), suds, outline=ink, outline_width=ow)
    duck("Tub.Duck", (0.34, -0.05, top - 0.02), 0.90, ink, ow)
    bub = tk.toon("Bubble", (0.72, 0.89, 1.0), shade=(0.80, 0.84, 0.95), bands=(0.0, 0.18, 0.80))
    for k, (x, z, r) in enumerate([(-0.08, 0.80, 0.16), (-0.40, 1.04, 0.11)]):
        tk.blob(f"Tub.Bubble{k}", (x, 0, top + z), (r, r, r), bub, outline=ink, outline_width=ow)


def duck(name, base, size, ink, ow):
    """A rubber duck floating at `base` (its waterline), facing left, `size` tall: what makes a tub a
    bath to a small child."""
    yellow = tk.toon(name + "Yellow", (1.0, 0.84, 0.22), shade=(0.92, 0.64, 0.50))
    beak = tk.toon(name + "Beak", (0.98, 0.50, 0.18))
    eye = tk.flat(name + "Eye", INK)
    b = Vector(base)
    k = size
    tk.blob(f"{name}.Body", b + Vector((0, 0, 0.16 * k)), (0.42 * k, 0.30 * k, 0.24 * k), yellow,
            rot=(0, 0.25, 0), outline=ink, outline_width=ow)
    tk.blob(f"{name}.Tail", b + Vector((0.36 * k, 0, 0.30 * k)), (0.12 * k, 0.14 * k, 0.12 * k), yellow,
            outline=ink, outline_width=ow)
    head = b + Vector((-0.16 * k, -0.04 * k, 0.56 * k))
    tk.blob(f"{name}.Head", head, (0.24 * k, 0.24 * k, 0.24 * k), yellow, outline=ink, outline_width=ow)
    tk.blob(f"{name}.Beak", head + Vector((-0.26 * k, -0.04 * k, -0.05 * k)), (0.14 * k, 0.11 * k, 0.07 * k), beak,
            outline=ink, outline_width=ow)
    tk.blob(f"{name}.Eye", head + Vector((-0.10 * k, -0.22 * k, 0.06 * k)), (0.05 * k, 0.03 * k, 0.06 * k), eye,
            segs=(12, 6), subsurf=1)





ICONS = {"bone": bone, "heart": heart, "moon": moon, "bubbles": bubbles,
         "bowl": bowl, "biscuit": biscuit, "hand": hand, "tub": tub}
METERS = ("bowl", "heart", "moon", "bubbles")  # the bowl, not a bone: a bone read as the treat
# Greys for meters that need their own (luminance weights for r, g, b; lowest grey; span). With the
# usual weights and range the bowl's red glaze and brown kibble are one grey and it reads as a pebble;
# weighting green, the glaze goes darker than the kibble and the heap shows.
GREY_MIX = {"bowl": ((0.0, 1.0, 0.0), 0.58, 0.62)}
# name -> (box it must fit at full size, box for _sm, camera elevation in degrees)
SIZES = {"bone": ((28, 27), (20, 20), 0), "heart": ((28, 26), (21, 19), 0),
         "moon": ((27, 27), (20, 20), 0), "bubbles": ((28, 27), (20, 20), 0),
         "bowl": ((32, 26), (24, 19), 40), "biscuit": ((32, 24), (24, 18), 0),
         "hand": ((28, 28), (21, 21), 0), "tub": ((32, 28), (24, 21), 22)}
OUTLINE_PX = (1.6, 1.4)  # ink shell width in pixels, full size and _sm


# ---------------------------------------------------------------- rendering
def stage(elev):
    tk.clear_scene()
    e = math.radians(elev)
    tk.setup_stage((0, -10 * math.cos(e), 10 * math.sin(e)), (0, 0, 0), key_loc=KEY)
    cam = tk.scene().camera.data
    cam.type = "ORTHO"
    cam.ortho_scale = 3.0


def alpha_box(px):
    ys, xs = np.where(px[..., 3] >= 0.5)
    return ys.min(), ys.max() + 1, xs.min(), xs.max() + 1


def fit(tmp, box):
    cam = tk.scene().camera.data
    for _ in range(4):
        y0, y1, x0, x1 = alpha_box(tk.load_rgba(tk.render(tmp, CANVAS, CANVAS, samples=4)))
        cam.ortho_scale *= max((x1 - x0) / box[0], (y1 - y0) / box[1])
    os.remove(tmp)


def centred(px):
    """Shift the drawn pixels so their box sits in the middle of the canvas (the anchor)."""
    y0, y1, x0, x1 = alpha_box(px)
    dy = (CANVAS - (y1 - y0)) // 2 - y0
    dx = (CANVAS - (x1 - x0)) // 2 - x0
    return np.roll(np.roll(px, dy, axis=0), dx, axis=1)


def greyed(px, weights=(0.30, 0.59, 0.11), lo=0.70, span=0.22):
    """The empty meter: the same pixels (same alpha, so it lines up with the colour one), every
    colour turned to a light grey that keeps the cel bands' order. Dark pixels (the ink and its
    anti-aliased edge) blend back to their own colour, so the outline stays whole and the colour
    fill clipped over it doesn't jump at the boundary."""
    out = px.copy()
    lum = px[..., 0] * weights[0] + px[..., 1] * weights[1] + px[..., 2] * weights[2]
    g = lo + span * lum
    dist = np.abs(px[..., :3] - np.array(INK, dtype=np.float32)).max(axis=2)
    w = np.clip((dist - 0.10) / 0.25, 0.0, 1.0)  # 0 for ink (and its anti-aliased edge), 1 for paint
    for c, tint in enumerate((0.98, 0.98, 1.02)):  # a mix of ink and grey, never of ink and hue
        out[..., c] = w * np.clip(g * tint, 0, 1) + (1 - w) * INK[c]
    return out


def render_icon(name, box, ow_px, elev):
    stage(elev)
    builder = ICONS[name]
    # The ink shells are sized in world units; a first build at a guessed width sets the scale.
    builder(0.10)
    fit(os.path.join(OUT, "_fit.png"), box)
    ppu = CANVAS / tk.scene().camera.data.ortho_scale  # pixels per unit
    scale = tk.scene().camera.data.ortho_scale
    stage(elev)
    tk.scene().camera.data.ortho_scale = scale
    builder(ow_px / ppu)
    fit(os.path.join(OUT, "_fit.png"), box)
    tmp = os.path.join(OUT, "_icon.png")
    px = tk.load_rgba(tk.render(tmp, CANVAS, CANVAS))
    os.remove(tmp)
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)  # the pack's 50% cut, so the sheet shows it
    return centred(px)


def sheet(icons, path):
    """Rows: on white and on cream; columns: every icon. 1x on top, 4x below (Blender rows are
    bottom first, so the list is built bottom up)."""
    def row(bg):
        return np.concatenate([tk.over_backdrop(icons[n], bg) for n in icons], axis=1)
    one = np.concatenate([row(CARD), row(WHITE)], axis=0)
    big = tk.upscale(one, 4)
    pad = np.ones((one.shape[0], big.shape[1] - one.shape[1], 4), dtype=np.float32) * 0.9
    tk.save_rgba(np.concatenate([big, np.concatenate([one, pad], axis=1)], axis=0), path)


os.makedirs(OUT, exist_ok=True)
icons = {}
for name in ICONS:
    big, small, elev = SIZES[name]
    icons[name] = render_icon(name, big, OUTLINE_PX[0], elev)
    icons[f"{name}_sm"] = render_icon(name, small, OUTLINE_PX[1], elev)
for name in METERS:
    icons[f"{name}_grey"] = greyed(icons[name], *GREY_MIX.get(name, ()))
files = {}
for name, px in icons.items():
    fn = f"ui_{name}.png"
    tk.save_rgba(px, os.path.join(OUT, fn))
    files[name] = fn
sheet(icons, os.path.join(OUT, "ui_sheet.png"))
with open(os.path.join(OUT, "ui_frames.json"), "w") as f:
    json.dump({"name": "ui", "anchor": [CANVAS / 2, CANVAS / 2], "frames": files}, f, indent=2)
print("DONE ->", OUT)
