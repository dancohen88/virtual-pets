"""Shared helpers for the Stage 7 looks passes (art/models/husky_looks.py, sausage_dog_looks.py): the
pets' looks for daily-life states (sick, medicine, sulk, plump, wet), docs/design.md "Needs" and
"Sick and medicine".

Each pass opens the pet's saved .blend (written at the end of art/models/<pet>.py, so run that first)
and never saves it back: every earlier output stays exactly as it was. Frames are rendered with
rig.render_frames from the idle's fitted camera into art/models/renders/<pet>/looks/, one frames JSON
per loop, and each loop's anchor is checked against the idle's.

Techniques used (names worth looking up):
  * shape keys added at run time - rig.add_key on the loaded meshes (a slicked coat, a half lid) leaves
                                   the model script and its frames untouched
  * colour grading by ramp       - a toon material is a constant colour ramp, so a mood's tint (pale
                                   and washed out, dark and glossy) is a change of its three bands
  * per-frame props via swap     - a prop that moves (the spoon) is one copy per frame, each shown
                                   only in its own frame, so the camera fit never sees any of them
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import rig  # noqa: E402
from lib import stage  # noqa: E402
from lib import toon as tk  # noqa: E402

ONLY = set(filter(None, os.environ.get("ONLY", "").split(",")))  # e.g. ONLY=sick,wet to iterate on a loop


def wanted(loop):
    return not ONLY or loop in ONLY


def open_pet(pet):
    """The pet's saved scene: today's (the teen), or with STAGE=puppy the puppy's (lib/stage.py)."""
    bpy.ops.wm.open_mainfile(filepath=os.path.join(stage.out_root(HERE, pet), f"{pet}.blend"))
    return bpy.data.objects["Rig"]


def look(arm, key, default):
    """A number the pet script saved on its rig for these passes (the puppy's own look: its standing
    lids, its head's pitch, its scale), or today's value."""
    return arm.get(key, default)


def objs(*names):
    """Objects by name, with their ink shells if they have them."""
    out = []
    for n in names:
        out.append(bpy.data.objects[n])
        if n + ".Outline" in bpy.data.objects:
            out.append(bpy.data.objects[n + ".Outline"])
    return out


# ---------------------------------------------------------------- shape keys made here
def key_between(objects, name, a, b, f):
    """A new key on each object: its key `a` (or "Basis") blended a fraction f toward key `b`. For a
    half-shut lid (a part of the way from open to Blink) that brings no lash line with it."""
    for ob in objects:
        kbs = ob.data.shape_keys.key_blocks
        ka, kb_ = kbs[a], kbs[b]
        new = ob.shape_key_add(name=name, from_mix=False)
        for d, pa, pb in zip(new.data, ka.data, kb_.data):
            d.co = pa.co.lerp(pb.co, f)
        new.value = 0.0


# ---------------------------------------------------------------- ramps
def ramp_of(mat):
    return next(n for n in mat.node_tree.nodes if n.type == "VALTORGB").color_ramp


class Grade:
    """Re-tint toon materials' bands for a set of frames: grade(rgb, band) -> rgb (sRGB, 0..1), band
    0 shadow, 1 base, 2 highlight. Restores them after."""

    def __init__(self, mats, fn, positions=None):
        self.mats, self.fn, self.positions = mats, fn, positions
        self.saved = {}

    def __enter__(self):
        for m in self.mats:
            r = ramp_of(m)
            self.saved[m.name] = [(e.position, tuple(e.color)) for e in r.elements]
            for i, e in enumerate(r.elements):
                lin = e.color[:3]
                srgb = tuple(_lin_to_srgb(c) for c in lin)
                e.color = (*tk.srgb_to_linear(self.fn(srgb, i)), 1.0)
                if self.positions:
                    e.position = self.positions[i]
        return self

    def __exit__(self, *exc):
        for m in self.mats:
            for e, (p, c) in zip(ramp_of(m).elements, self.saved[m.name]):
                e.position, e.color = p, c


def _lin_to_srgb(c):
    return 1.055 * c ** (1 / 2.4) - 0.055 if c > 0.0031308 else c * 12.92


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def pale(amount=0.45, toward=(0.86, 0.87, 0.90)):
    """Poorly: washed out toward a cool pale grey (desaturated and a touch lighter)."""
    def fn(rgb, band):
        grey = sum(rgb) / 3.0
        des = mix(rgb, (grey,) * 3, amount * 0.8)
        return mix(des, toward, amount * 0.35)
    return fn


def sickly(tint, mix_of_256=108, ink_light=50, full_light=77):
    """Poorly, the way the firmware tints every other pose (Sprites.cpp sickColour, the pet's
    SickLook in Tuning.h): each band moves mix_of_256/256 of the way to `tint` (8-bit sRGB), with
    dark ink kept and the mix ramping in over the darkest tones. Same numbers, so the art's own
    sick loop and the code-tinted poses read as one colour."""
    target = tuple(c / 255.0 for c in tint)

    def fn(rgb, band):
        light = (max(rgb) + min(rgb)) / 2.0 * 255.0
        if light <= ink_light:
            return rgb
        t = mix_of_256 / 256.0
        if light < full_light:
            t *= (light - ink_light) / (full_light - ink_light)
        return mix(rgb, target, t)
    return fn


def soaked(dark=0.78, sat=1.12, gloss=(0.97, 0.98, 1.0), gloss_t=0.55):
    """Wet fur: darker and a little richer, with a bright, narrow highlight band (a sheen)."""
    def fn(rgb, band):
        grey = sum(rgb) / 3.0
        rich = tuple(max(0.0, min(1.0, grey + (c - grey) * sat)) * dark for c in rgb)
        return mix(rich, gloss, gloss_t) if band == 2 else rich
    return fn


# ---------------------------------------------------------------- props (world space, not rigged)
def place(obs, m):
    """Put props built round the origin at the 4x4 world matrix m (each object keeps its own offset)."""
    bpy.context.view_layer.update()  # new objects' matrix_world is identity until an update
    for ob in obs:
        ob.matrix_world = m @ ob.matrix_world


def frame_matrix(origin, x_axis, up_hint=(0, 0, 1)):
    """A 4x4 with +X along x_axis and +Z as close to up_hint as it can be, at origin."""
    x = Vector(x_axis).normalized()
    y = Vector(up_hint).cross(x).normalized()
    z = x.cross(y)
    m = Matrix((x, y, z)).transposed().to_4x4()
    m.translation = Vector(origin)
    return m


def spoon(tag, ink, scale, ow):
    """A medicine spoon, tip at the origin, handle out along -X, bowl up (+Z): a silver bowl with a
    pink dose in it, a handle. Returns (objects, tip)."""
    steel = bpy.data.materials.get("Look_steel") or tk.toon("Look_steel", (0.80, 0.84, 0.90), shade=(0.70, 0.72, 0.82), hi=1.15)
    dose = bpy.data.materials.get("Look_dose") or tk.toon("Look_dose", (0.95, 0.36, 0.52), shade=(0.80, 0.62, 0.72))
    s = scale
    obs = []
    obs.append(tk.blob(f"Spoon{tag}", (-0.15 * s, 0, 0), (0.16 * s, 0.11 * s, 0.045 * s), steel, outline=ink, outline_width=ow))
    obs.append(tk.blob(f"SpoonDose{tag}", (-0.15 * s, 0, 0.022 * s), (0.12 * s, 0.08 * s, 0.03 * s), dose,
                       segs=(24, 12), subsurf=1))
    obs.append(tk.blob(f"SpoonHandle{tag}", (-0.62 * s, 0, 0.05 * s), (0.36 * s, 0.04 * s, 0.03 * s), steel, blunt=0.5,
                       rot=(0, -0.10, 0), outline=ink, outline_width=ow))
    obs += [bpy.data.objects[o.name + ".Outline"] for o in (obs[0], obs[2])]
    return obs, Vector((0, 0, 0))


def ice_pack(tag, ink, r, ow):
    """A cartoon ice bag for a poorly head: a soft pale-blue cushion, gathered at a red cap on top.
    Built round the origin (its underside at z = 0), r its half-width."""
    bag = bpy.data.materials.get("Look_icebag") or tk.toon("Look_icebag", (0.62, 0.84, 0.97), shade=(0.70, 0.76, 0.92))
    cap = bpy.data.materials.get("Look_icecap") or tk.toon("Look_icecap", (0.92, 0.30, 0.32))
    obs = [tk.blob(f"IceBag{tag}", (0, 0, 0.30 * r), (r, r * 0.92, 0.36 * r), bag, blunt=0.75, outline=ink, outline_width=ow),
           tk.blob(f"IceNeck{tag}", (0, 0, 0.66 * r), (0.30 * r, 0.30 * r, 0.16 * r), bag, taper=0.35, outline=ink,
                   outline_width=ow),
           tk.blob(f"IceCap{tag}", (0, 0, 0.86 * r), (0.26 * r, 0.26 * r, 0.12 * r), cap, outline=ink, outline_width=ow)]
    return obs + [bpy.data.objects[o.name + ".Outline"] for o in obs]


def puff(tag, ink, r, ow):
    """A little huff: three white puffs in a row, biggest first (+X)."""
    white = bpy.data.materials.get("Look_puff") or tk.toon("Look_puff", (1.0, 1.0, 1.0), shade=(0.82, 0.86, 0.95))
    obs = []
    for i, (x, k) in enumerate(((0.0, 1.0), (-0.9 * r, 0.72), (-1.55 * r, 0.5))):
        obs.append(tk.blob(f"Puff{tag}{i}", (x, 0, 0.1 * r * i), (r * k,) * 3, white, segs=(20, 10), outline=ink,
                           outline_width=ow))
    return obs + [bpy.data.objects[o.name + ".Outline"] for o in obs]


def attach_to(arm, obs, bone, world_m):
    """Place props built round the origin at world_m in the CURRENT pose and hang them off `bone`
    there, so they ride with it in that pose (and only that pose: rest them by hiding)."""
    place(obs, world_m)
    bpy.context.view_layer.update()
    pb = arm.pose.bones[bone]
    for ob in obs:
        w = ob.matrix_world.copy()
        ob.parent, ob.parent_type, ob.parent_bone = arm, "BONE", bone
        bpy.context.view_layer.update()
        ob.matrix_world = w
    return obs


# ---------------------------------------------------------------- render + JSON
def render_loop(arm, pet, loop, frames, overlays, height_px, anchor_world, swap=None, fps=8, loops=None,
                points=None):
    """Render one loop with the idle's camera, check its anchor against the idle's and add loops and
    points (absolute render pixels) to its frames JSON. Writes art/models/renders/<pet>/looks/."""
    out = os.path.join(stage.out_root(HERE, pet), "looks")
    name = f"{pet}_baby_{loop}"
    with open(os.path.join(stage.out_root(HERE, pet), "baby", f"{pet}_baby_frames.json")) as f:
        idle_anchor = json.load(f)["anchor"]
    anchor = rig.render_frames(arm, out, name, frames, overlays, anchor_world=anchor_world, height_px=height_px,
                               fps=fps, swap=swap)
    if max(abs(a - b) for a, b in zip(anchor, idle_anchor)) > 0.01:
        raise RuntimeError(f"{loop}: anchor {anchor} != the idle's {idle_anchor}")
    path = os.path.join(out, f"{name}_frames.json")
    with open(path) as f:
        spec = json.load(f)
    if loops:
        spec["loops"] = loops
    if points:
        spec["points"] = {k: [round(v[0], 2), round(v[1], 2)] for k, v in points.items()}
    with open(path, "w") as f:
        json.dump(spec, f, indent=2)
    sheet(out, name, spec)
    return anchor, path


def sheet(out, name, spec):
    """Contact sheets of the loop's frames (no overlays) at 1x and 3x on the backdrop, cropped to the
    union of the frames, plus each frame's box from the anchor (printed)."""
    pxs = [tk.load_rgba(os.path.join(out, spec["frames"][k])) for k in spec["frames"] if "_" not in k]
    H = pxs[0].shape[0]
    boxes = []
    for p in pxs:
        ys, xs = np.where(p[..., 3] >= 0.5)
        boxes.append((ys.min(), ys.max() + 1, xs.min(), xs.max() + 1))
    y0, y1 = min(b[0] for b in boxes) - 3, max(b[1] for b in boxes) + 3
    x0, x1 = min(b[2] for b in boxes) - 6, max(b[3] for b in boxes) + 6
    row = np.concatenate([tk.over_backdrop(p[y0:y1, x0:x1]) for p in pxs], axis=1)
    tk.save_rgba(row, os.path.join(out, f"{name}_sheet_x1.png"))
    tk.save_rgba(tk.upscale(row, 3), os.path.join(out, f"{name}_sheet_x3.png"))
    ax, ay = round(spec["anchor"][0]), round(spec["anchor"][1])
    # Blender rows are bottom first: screen y = H - row.
    ux0, uy0 = min(b[2] for b in boxes) - ax, H - max(b[1] for b in boxes) - ay
    ux1, uy1 = max(b[3] for b in boxes) - ax, H - min(b[0] for b in boxes) - ay
    print(f"BOX {name}: ({ux0}, {uy0}) to ({ux1}, {uy1}) from the anchor")


def project(p_world):
    """A world point -> absolute pixel in render_frames' canvas (pad 2), with the camera as fitted:
    call between fit and restore (use measure via render_loop's camera: see fitted_camera)."""
    from bpy_extras.object_utils import world_to_camera_view
    sc = tk.scene()
    v = world_to_camera_view(sc, sc.camera, Vector(p_world))
    return (v.x * 640, (1.0 - v.y) * 480)


class fitted_camera:
    """The frames' camera (fitted to height_px at rest, lens / 2 on the 640x480 canvas), for projecting
    points exactly as render_frames sees them. Restores the lens and pose after."""

    def __init__(self, arm, height_px, rest_keys, hide=()):
        self.arm, self.h, self.rest, self.hide = arm, height_px, rest_keys, hide

    def __enter__(self):
        sc = tk.scene()
        self.lens0 = sc.camera.data.lens
        static = [ob for ob in bpy.data.objects if ob.name.startswith(rig.STATIC)] + list(self.hide)
        self.was = [(ob, ob.hide_render) for ob in static]
        for ob in static:
            ob.hide_render = True
        rig.pose(self.arm, keys=self.rest)
        lens = rig.fit_camera(self.h, os.path.join(HERE, "renders"))
        sc.camera.data.lens = lens / 2
        bpy.context.view_layer.update()
        return self

    def __exit__(self, *exc):
        tk.scene().camera.data.lens = self.lens0
        for ob, h in self.was:
            ob.hide_render = h
        rig.pose(self.arm, keys=self.rest)
