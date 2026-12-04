"""Bath props that aren't tied to a pet's camera (Stage 5 bath, docs/design.md "Bath (slice 5)"): the
rinsing jug and its pour, foam bubbles and a water droplet, in the pets' cel style. The washtubs are
rendered in each pet's own script (art/models/<pet>.py, props.bath_tub), from that pet's camera.

Run from the project root:
    blender --background --factory-startup --python art/models/bath.py

Outputs in art/models/renders/bath/ (both in the asset pack's "props" group):
  bath_jug_frames.json   props/jug0..jug5, all on one canvas from one camera, anchored where the
                         standing jug's base touches the floor. jug0 stands (beside the tub); then
                         lift (spout up, anticipation), tip, pour, pour (the stream wobbles; loop 3-4
                         while rinsing), tip back (last drips), and jug0 again. Points: props/@jugspout
                         (the spout tip while pouring, jug3/jug4: where droplets come from) and
                         props/@jugsplash (the bottom of the poured stream).
  bath_bits_frames.json  props/foam0..foam2 (soap bubbles, big to small) and props/drop (a falling
                         droplet), each anchored at its centre.
  bath_sheet_x4.png      everything at 4x on the backdrop.

Techniques used (names worth looking up):
  * lathe with a pulled lip - the jug is a turned profile, its rim drawn out on one side into a spout
  * anticipation            - the jug lifts and leans back before it tips forward to pour
  * one camera, one anchor  - every jug frame comes from the same orthographic camera, so the pack's
                              per-frame offsets keep the jug where it was without any tuning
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

OUT = os.path.join(HERE, "renders", "bath")
ELEV = 14                      # degrees: a little from above, so the jug's mouth shows as an oval
KEY = (3.0, -8.5, 7.5)
INK = (0.22, 0.13, 0.10)       # the props' ink (bowl, biscuit, heart)
JUG_COL = {"body": (0.95, 0.47, 0.36), "rim": (0.98, 0.95, 0.88), "inside": (0.98, 0.93, 0.84)}
WATER = (0.58, 0.82, 0.96)
WATER_HI = (0.86, 0.95, 1.0)
JUG_PX = 34                    # the standing jug is this tall
JUG_CANVAS = (88, 112)
JUG_ANCHOR = (58, 78)          # where the standing jug's base sits on the canvas (room to its left to pour)

# Side profile (radius, height) for a jug 1 tall: foot, round belly, waisted neck, flared lip, inside.
JUG_PROFILE = [(0.00, 0.00), (0.30, 0.00), (0.34, 0.03), (0.40, 0.22), (0.42, 0.40), (0.38, 0.62),
               (0.30, 0.78), (0.29, 0.88), (0.33, 0.97), (0.34, 1.00), (0.31, 1.00), (0.27, 0.90),
               (0.26, 0.80), (0.00, 0.70)]
JUG_SEG_MATS = [0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 2]
SPOUT_A = math.pi              # the spout points along -X (left, toward the tub)

# Frames: (lift of the pivot in jug heights, tilt in degrees: + tips the spout down to the left,
# stream: None, "pour" or "pour2", drips: how many drops trail from the spout).
FRAMES = [(0.0, 0, None, 0), (0.30, -10, None, 0), (0.55, 48, None, 0), (0.62, 104, "pour", 0),
          (0.62, 108, "pour2", 0), (0.45, 40, None, 2)]
PIVOT_Z = 0.50                 # the jug turns about the middle of its belly
STREAM_LEN = 1.05              # jug heights: how far the stream falls in the sprite


def stage():
    tk.clear_scene()
    e = math.radians(ELEV)
    tk.setup_stage((0, -10 * math.cos(e), 10 * math.sin(e)), (0, 0, 0), key_loc=KEY)
    cam = tk.scene().camera.data
    cam.type = "ORTHO"


def jug(ink, ow):
    """The jug, standing at the origin, 1 tall: body, lip pulled into a spout on the -X side, handle."""
    mats = [tk.toon(f"Jug_{k}", JUG_COL[k]) for k in ("body", "rim", "inside")]
    bm = props.lathe(JUG_PROFILE, 0, 2 * math.pi, 48, 1.0, 1.0, seg_mats=JUG_SEG_MATS)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)  # close the seam at 0 / 2 pi
    for v in bm.verts:
        if v.co.z < 0.84:
            continue
        a = math.atan2(v.co.y, v.co.x)
        d = math.cos(a - SPOUT_A)
        if d > 0.55:  # the front of the lip: drawn out and up into a pouring spout
            k = ((d - 0.55) / 0.45) ** 1.5 * (v.co.z - 0.84) / 0.16
            v.co.x += math.cos(SPOUT_A) * 0.20 * k
            v.co.y += math.sin(SPOUT_A) * 0.20 * k
            v.co.z += 0.07 * k
    obs = props.outlined("Jug", bm, mats, (0, 0, 0), ink, ow)
    bm.free()
    # The handle: a loop on the back (+X), from under the lip down to the belly.
    pts = [(0.30 + 0.24 * math.sin(t), 0.0, 0.58 + 0.24 * math.cos(t)) for t in (math.pi * k / 12 for k in range(13))]
    pts = [(0.27, 0, 0.84)] + pts[1:-1] + [(0.38, 0, 0.36)]
    obs += props.tube("Jug.Handle", pts, 0.050, mats[0], ink, ow)
    water = tk.toon("JugWater", WATER)
    obs.append(tk.blob("Jug.Water", (0, 0, 0.86), (0.26, 0.26, 0.012), water, segs=(32, 8), subsurf=1))
    # The spout's tip: the lip vertex furthest out along the spout (measured, so the stream meets it).
    tip = max((v.co for v in obs[0].data.vertices if v.co.z > 0.9),
              key=lambda c: c.x * math.cos(SPOUT_A) + c.y * math.sin(SPOUT_A))
    return obs, Vector(tip)


def stream(tip, length, wobble, ink, ow, tag):
    """Water falling from `tip`: a slightly wavering tube, thinning as it falls, with a pale stripe."""
    water, hi = tk.toon("Stream" + tag, WATER), tk.flat("StreamHi" + tag, WATER_HI)
    n = 10
    # It leaves the spout moving sideways, then falls: a short arc into a nearly straight drop.
    pts = []
    for i in range(n + 1):
        u = i / n
        pts.append(tip + Vector((-0.16 * math.sqrt(u) + 0.015 * wobble * math.sin(math.pi * u), 0, -length * u * u ** 0.15)))
    radii = [0.075 - 0.020 * i / n for i in range(n + 1)]
    obs = props.tube("Stream" + tag, pts, radii, water, ink, ow)
    obs += props.tube("StreamHi" + tag, [p + Vector((-0.02 + 0.012 * wobble, -0.08, 0)) for p in pts[2:-1]],
                      [r * 0.30 for r in radii[2:-1]], hi, None, 0)
    return obs, pts[-1]


def turn(obs, lift, tilt):
    """Lift the jug and tip it about its pivot (positive tilt: spout down, to the left on screen)."""
    m = Euler((0, -math.radians(tilt), 0)).to_matrix()
    piv = Vector((0, 0, PIVOT_Z))
    for ob in obs:
        ob.location = piv + m @ (ob.location - piv) + Vector((0, 0, lift))
        ob.rotation_euler = (m @ ob.rotation_euler.to_matrix()).to_euler()

    def point(p):
        return piv + m @ (Vector(p) - piv) + Vector((0, 0, lift))
    return point


def to_px(p, scale):
    """World point -> canvas pixel (x right, y down), for the fixed ortho camera: the camera looks
    along +Y tipped down by ELEV, centred on the origin, then the canvas is shifted so the origin
    lands on JUG_ANCHOR."""
    e = math.radians(ELEV)
    up = Vector((0, -math.sin(e), math.cos(e)))  # the camera's up vector
    W, H = JUG_CANVAS
    ppu = max(W, H) / scale  # ortho_scale spans the canvas's longer side
    return (JUG_ANCHOR[0] + p[0] * ppu, JUG_ANCHOR[1] - Vector(p).dot(up) * ppu)


def render_jug():
    """Every jug frame from one camera: fit the standing jug to JUG_PX, then shift the camera so the
    base lands on JUG_ANCHOR, then render each frame."""
    stage()
    ink = tk.ink("PropInk", INK)
    obs, _ = jug(ink, 0.03)
    cam = tk.scene().camera
    W, H = JUG_CANVAS
    cam.data.ortho_scale = 3.0
    tmp = os.path.join(OUT, "_fit.png")
    for _ in range(4):
        px = tk.load_rgba(tk.render(tmp, W, H, samples=4))
        ys, _x = np.where(px[..., 3] >= 0.5)
        cam.data.ortho_scale *= (ys.max() - ys.min() + 1) / JUG_PX
    os.remove(tmp)
    scale = cam.data.ortho_scale
    L = max(W, H)  # ortho_scale and the lens shifts are both measured on the canvas's longer side
    ppu = L / scale
    ow = 1.5 / ppu  # about 1.5 px of ink
    # shift the camera (in its own plane) so the world origin projects onto JUG_ANCHOR
    cam.data.shift_x = (W / 2 - JUG_ANCHOR[0]) / L
    cam.data.shift_y = (JUG_ANCHOR[1] - H / 2) / L
    files, points = {}, {}
    for i, (lift, tilt, pour, drips) in enumerate(FRAMES):
        for ob in list(bpy.data.objects):
            if ob.type == "MESH":
                bpy.data.objects.remove(ob, do_unlink=True)
        obs, tip = jug(ink, ow)
        point = turn(obs, lift, tilt)
        spout = point(tip)
        if pour:
            _, end = stream(spout, STREAM_LEN, 1.0 if pour == "pour" else -1.0, ink, ow, str(i))
            points["jugspout"] = spout
            points["jugsplash"] = end
        for k in range(drips):
            props.tube(f"Drip{i}{k}", [spout + Vector((-0.02, 0, -0.16 - 0.30 * k)),
                                      spout + Vector((-0.02, 0, -0.26 - 0.30 * k))], 0.045,
                       tk.toon(f"Drip{i}{k}", WATER), ink, ow)
        fn = f"bath_jug{i}.png"
        tk.render(os.path.join(OUT, fn), W, H)
        files[f"jug{i}"] = fn
    pts = {k: [round(c, 2) for c in to_px(p, scale)] for k, p in points.items()}
    with open(os.path.join(OUT, "bath_jug_frames.json"), "w") as f:
        json.dump({"name": "bath_jug", "anchor": list(JUG_ANCHOR), "fps": 8, "frames": files,
                   "loops": {"pour": {"frames": [3, 4], "fps": 8}}, "points": pts}, f, indent=2)
    return files, pts


BITS_CANVAS = 24
BITS = {"foam0": 14, "foam1": 10, "foam2": 7, "drop": 8}  # target height in px


def render_bits():
    files = {}
    for name, size in BITS.items():
        stage()
        cam = tk.scene().camera
        ink = tk.ink("PropInk", INK)
        cam.data.ortho_scale = 3.0
        if name.startswith("foam"):
            # Soap foam: white, shaded toward pale blue, a white catchlight. Ink sized to stay ~1 px.
            ow = 1.3 / (size / 2.0)  # the ball is 2 units across, `size` px when fitted: ~1.3 px of ink
            tk.blob(name, (0, 0, 0), (1, 1, 1), tk.toon("Foam", (1.0, 1.0, 1.0), shade=(0.74, 0.84, 0.97)),
                    outline=ink, outline_width=ow)
            tk.blob(name + ".Glint", (-0.38, -0.92, 0.40), (0.24, 0.06, 0.18), tk.flat("FoamGlint", (0.80, 0.92, 1.0)),
                    rot=(0, 0.7, 0), segs=(16, 8), subsurf=1)
        else:
            # A droplet: a teardrop, round at the bottom, pointed on top (a tapered blob).
            tk.blob(name, (0, 0, 0), (0.7, 0.7, 1.0), tk.toon("Drop", WATER), taper=0.85, outline=ink,
                    outline_width=1.2 / (size / 2.0))
            tk.blob(name + ".Glint", (-0.22, -0.62, -0.10), (0.14, 0.05, 0.20), tk.flat("DropGlint", WATER_HI),
                    segs=(12, 6), subsurf=1)
        tmp = os.path.join(OUT, "_fit.png")
        for _ in range(4):
            px = tk.load_rgba(tk.render(tmp, BITS_CANVAS, BITS_CANVAS, samples=4))
            ys, _x = np.where(px[..., 3] >= 0.5)
            cam.data.ortho_scale *= (ys.max() - ys.min() + 1) / size
        os.remove(tmp)
        fn = f"bath_{name}.png"
        tk.render(os.path.join(OUT, fn), BITS_CANVAS, BITS_CANVAS)
        files[name] = fn
    with open(os.path.join(OUT, "bath_bits_frames.json"), "w") as f:
        json.dump({"name": "bath_bits", "anchor": [BITS_CANVAS / 2, BITS_CANVAS / 2], "frames": files}, f, indent=2)
    return files


def sheet(jug_files, bit_files):
    cells = [tk.over_backdrop(tk.load_rgba(os.path.join(OUT, fn))) for fn in jug_files.values()]
    row = np.concatenate(cells, axis=1)
    bits = np.concatenate([tk.over_backdrop(tk.load_rgba(os.path.join(OUT, fn))) for fn in bit_files.values()], axis=1)
    pad = np.ones((bits.shape[0], row.shape[1] - bits.shape[1], 4), dtype=np.float32)
    pad[..., :3] = (0.98, 0.90, 0.84)
    tk.save_rgba(tk.upscale(np.concatenate([np.concatenate([bits, pad], axis=1), row], axis=0), 4),
                 os.path.join(OUT, "bath_sheet_x4.png"))


os.makedirs(OUT, exist_ok=True)
jf, pts = render_jug()
bf = render_bits()
sheet(jf, bf)
print("POINTS", pts)
print("DONE ->", OUT)
