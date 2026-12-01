"""Feeding props that aren't tied to a pet's camera: a single kibble piece (the device spawns it
as particles: pouring into the bowl, and the husky's spills) and a bone-shaped biscuit treat
(flicked up the screen and caught). The bowls are rendered in each pet's own script instead
(art/models/<pet>.py), from that pet's camera, so they line up with its eating frames.

Run from the project root:
    blender --background --factory-startup --python art/models/props.py

Outputs in art/models/renders/props/: props_frames.json lists the sprites for the asset pack, each
anchored at its middle (particles spin about their centre), plus a 4x review sheet.
"""
import json
import math
import os
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import props  # noqa: E402
from lib import toon as tk  # noqa: E402

OUT = os.path.join(HERE, "renders", "props")
CAM = (0.0, -9.0, 4.2)  # a little from above: a lying kibble shows its round top, the biscuit its face
TARGET = (0.0, 0.0, 0.0)

# Sprite name -> (target size in px: (w, h) box it must fit, canvas (w, h)).
# The hearts float out past a stroking finger (docs/design.md: feedback must spill past the
# finger), so the big one is ~28 px tall to read beside a fingertip; their canvases stay within the
# biscuit's 40x32, so the shared anchor (and every older sprite) is unchanged.
SIZES = {"kibble0": ((7, 6), (16, 16)), "kibble1": ((6, 6), (16, 16)), "biscuit": ((26, 16), (40, 32)),
         "heart": ((34, 28), (40, 32)), "heart_small": ((22, 18), (24, 24))}
KIBBLE = [(0.62, 0.36, 0.18), (0.74, 0.47, 0.24)]  # the same two tones as the heap in the bowls


def fit(tmp, w, h, box):
    """Scale the lens until the drawn pixels just fit `box` (perspective: refine a few times)."""
    cam = tk.scene().camera
    for _ in range(4):
        px = tk.load_rgba(tk.render(tmp, w, h, samples=1))
        ys, xs = np.where(px[..., 3] >= 0.5)
        bw, bh = xs.max() - xs.min() + 1, ys.max() - ys.min() + 1
        cam.data.lens *= min(box[0] / bw, box[1] / bh)
    os.remove(tmp)


def stage():
    tk.clear_scene()
    tk.setup_stage(CAM, TARGET, key_loc=(3.0, -8.5, 7.5))


os.makedirs(OUT, exist_ok=True)
files = {}
for name, (box, (w, h)) in SIZES.items():
    stage()
    ink = tk.ink()
    if name.startswith("kibble"):
        k = int(name[-1])
        # Tiny: the ink is relatively thick so it survives as a ~1 px ring; the second piece is
        # the lighter tone and rounder, so a shower of them doesn't look stamped.
        props.kibble(name, (0, 0, 0), 1.0, tk.toon(f"Kibble{k}", KIBBLE[k]), ink, 0.36,
                     rot=((0.3, 0.0, 0.5), (0.9, 0.2, -0.4))[k])
    elif name.startswith("heart"):
        # Toon red with a cherry shadow band; the same ink as the biscuit, a touch heavier on the
        # small one so its outline survives at 18 px. Turned to face the camera, which looks down.
        props.heart(name, (0, 0, 0), 2.0, tk.toon("Heart", (0.93, 0.24, 0.32)), ink,
                    0.10 if name == "heart" else 0.13, glint_mat=tk.flat("HeartGlint", (1, 0.93, 0.93)),
                    tilt=-math.atan2(CAM[2], -CAM[1]))
    else:
        props.biscuit(name, (0, 0, 0), 2.0, tk.toon("Biscuit", (0.90, 0.68, 0.40)),
                      tk.flat("BiscuitDot", (0.62, 0.40, 0.20)), ink, 0.10)
    fit(os.path.join(OUT, "_fit.png"), w, h, box)
    fn = f"props_{name}.png"
    tk.render(os.path.join(OUT, fn), w, h)
    files[name] = fn

# Every sprite has its own canvas, so each is anchored at its canvas centre; build_pack.py takes
# one anchor per JSON, so the canvases are padded to one size here before writing them out.
W = max(s[1][0] for s in SIZES.values())
H = max(s[1][1] for s in SIZES.values())
sheet = []
for name, fn in files.items():
    px = tk.load_rgba(os.path.join(OUT, fn))
    h, w = px.shape[:2]
    big = np.zeros((H, W, 4), dtype=np.float32)
    y0, x0 = (H - h) // 2, (W - w) // 2
    big[y0:y0 + h, x0:x0 + w] = px
    tk.save_rgba(big, os.path.join(OUT, fn))
    sheet.append(tk.over_backdrop(big))
tk.save_rgba(tk.upscale(np.concatenate(sheet, axis=1), 4), os.path.join(OUT, "props_sheet_x4.png"))
with open(os.path.join(OUT, "props_frames.json"), "w") as f:
    json.dump({"name": "props", "anchor": [W / 2, H / 2], "frames": files}, f, indent=2)
print("DONE ->", OUT)
