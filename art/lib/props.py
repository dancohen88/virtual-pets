"""Props for the care actions (Stage 5, feeding first): a dog bowl with a kibble heap, a single
kibble piece and a bone-shaped biscuit, in the pets' toon materials and ink outlines (lib/toon.py).
Imported by scripts running inside Blender.

The bowl is rendered inside each pet's own scene (art/models/<pet>.py, render_props below), with
the same fitted camera as the pet's frames, so its perspective and pixel scale match the pet
exactly and its offset from the pet's anchor comes out of the render instead of being tuned by eye.

Techniques used (names worth looking up):
  * lathe / surface of revolution - a 2D side profile swept round an axis makes the bowl
  * inverted hull                 - as in toon.py, but for any mesh (an offset copy, faces flipped)
  * layered sprites               - the bowl's front wall is also its own overlay, drawn over the
                                    pet, so a snout can dip *into* the bowl (like the nest's rim)
"""
import json
import math
import os
import random

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Euler, Vector

from . import rig
from . import toon as tk

# Side profile of the bowl, (radius, height) for a bowl 1 wide at the base and 1 tall, from the
# middle of the base outward, up the outside, over the rolled lip and down into the basin. The
# classic dog-bowl shape: a wide, heavy foot (it won't tip) and sides leaning in to the rim.
PROFILE = [
    (0.00, 0.00), (0.55, 0.00), (0.93, 0.00), (1.00, 0.10),   # base and its rounded edge
    (0.92, 0.55), (0.86, 0.86),                                # outer wall, leaning in
    (0.84, 1.00), (0.76, 1.02), (0.72, 0.90),                  # rolled lip
    (0.60, 0.55), (0.42, 0.40), (0.00, 0.38),                  # basin down to its floor
]
INNER_FROM = 7  # profile segments from this index on are the inside of the bowl (cream glaze)


def _mesh(name, bm, mats, center, subsurf):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    for p in me.polygons:
        p.use_smooth = True
    for m in mats:
        me.materials.append(m)
    ob = bpy.data.objects.new(name, me)
    ob.location = center
    tk.scene().collection.objects.link(ob)
    if subsurf:
        mod = ob.modifiers.new("Subsurf", "SUBSURF")
        mod.levels = 1
        mod.render_levels = subsurf
    return ob


def outlined(name, bm, mats, center, ink=None, width=0.03, subsurf=2):
    """Mesh object from a bmesh (faces carry material_index into `mats`) plus, with `ink`, an
    inverted-hull shell: the surface pushed out along its normals with the faces flipped, so
    backface culling leaves only the rim showing. Returns [object, shell]."""
    obs = [_mesh(name, bm, mats, center, subsurf)]
    if ink is not None:
        bm.normal_update()
        shell = bm.copy()
        shell.verts.ensure_lookup_table()
        for v, src in zip(shell.verts, bm.verts):
            v.co = src.co + src.normal * width
        for f in shell.faces:
            f.material_index = 0
        bmesh.ops.reverse_faces(shell, faces=shell.faces[:])
        ob = _mesh(name + ".Outline", shell, [ink], center, subsurf)
        ob.visible_shadow = False  # as in toon.blob: an enclosing shell would shadow the surface
        obs.append(ob)
        shell.free()
    return obs


def lathe(profile, a0, a1, steps, radius, height, inner_from=None):
    """Sweep a (radius, height) profile from angle a0 to a1 round +Z. Faces wind outward: for each
    profile step the quad goes (here, next angle, next angle further along, here further along).
    Segments from `inner_from` on get material 1."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        if r == 0.0:  # a point on the axis is one shared vertex
            v = bm.verts.new((0.0, 0.0, z * height))
            rings.append([v] * (steps + 1))
            continue
        ring = []
        for j in range(steps + 1):
            a = a0 + (a1 - a0) * j / steps
            ring.append(bm.verts.new((r * radius * math.cos(a), r * radius * math.sin(a), z * height)))
        rings.append(ring)
    for i in range(len(profile) - 1):
        lo, hi = rings[i], rings[i + 1]
        for j in range(steps):
            vs = [lo[j], lo[j + 1], hi[j + 1], hi[j]]
            uniq = [v for k, v in enumerate(vs) if v not in vs[:k]]
            if len(uniq) < 3:
                continue
            f = bm.faces.new(uniq)
            f.material_index = 1 if inner_from is not None and i >= inner_from else 0
    return bm


class Bowl:
    """A dog bowl on the floor at `center` (its base), split into a back half and a front half
    facing `cam` so the front wall can be drawn as an overlay over the pet. `food(level)` adds a
    kibble heap (1 = full, heaped over the rim; 0.45 = half; 0.15 with a small spread = a few
    left) and returns its objects."""

    def __init__(self, name, center, radius, height, glaze, inner, ink, cam, outline_width=0.03, steps=32):
        self.name, self.c = name, Vector(center)
        self.radius, self.height = radius, height
        self.ink, self.width = ink, outline_width
        to_cam = Vector(cam) - self.c
        face = math.atan2(to_cam.y, to_cam.x)  # the cut is edge-on to the camera
        self.front = outlined(f"{name}.Front", lathe(PROFILE, face - math.pi / 2, face + math.pi / 2, steps,
                                                     radius, height, INNER_FROM), [glaze, inner], center, ink,
                              outline_width)
        self.back = outlined(f"{name}.Back", lathe(PROFILE, face + math.pi / 2, face + 3 * math.pi / 2, steps,
                                                   radius, height, INNER_FROM), [glaze, inner], center, ink,
                             outline_width)
        self.rim_top = self.c + Vector((0, 0, 1.02 * height))
        self.basin_r = 0.74 * radius  # inside radius at the lip

    def food(self, tag, level, mats, piece_r, seed=1, spread=1.0):
        """A kibble heap: a mound filling the basin, with loose pieces scattered over it (two
        tones, no outlines of their own: at device size they read as texture, not as ink)."""
        rise = (0.10 + 0.55 * level) * self.height  # how far the top of the heap rises over the lip
        top = self.rim_top - Vector((0, 0, 0.30 * self.height))  # the dome's base, down in the basin
        r = self.basin_r * (0.90 + 0.12 * level) * spread  # spread < 1: a small hump, not a heap
        rz = 0.30 * self.height + rise
        mound = tk.blob(f"{self.name}.Food{tag}", top, (r, r, rz),
                        mats[0], clip_below=0.0, segs=(32, 16), outline=self.ink, outline_width=self.width)
        obs = [mound]
        for o in bpy.data.objects:
            if o.name == mound.name + ".Outline":
                obs.append(o)
        rnd = random.Random(seed)
        n = int((10 + 16 * level) * spread)
        for k in range(n):
            a = rnd.uniform(0, 2 * math.pi)
            u = math.sqrt(rnd.uniform(0.0, 0.85))  # spread evenly over the disc of the heap
            x, y = u * math.cos(a), u * math.sin(a)
            z = math.sqrt(max(0.0, 1.0 - u * u))
            p = top + Vector((x * r, y * r, z * rz))
            obs.append(tk.blob(f"{self.name}.Food{tag}.Bit{k}", p,
                               (piece_r, piece_r * 0.85, piece_r * 0.6), mats[1 + k % (len(mats) - 1)],
                               rot=(rnd.uniform(-0.6, 0.6), rnd.uniform(-0.6, 0.6), a), segs=(12, 6),
                               subsurf=1))
        return obs

    @property
    def objects(self):
        return self.front + self.back


def kibble(name, center, r, mat, ink, width, rot=(0.3, 0.0, 0.5)):
    """One kibble piece: a little rounded puck."""
    return tk.blob(name, center, (r, r * 0.92, r * 0.62), mat, rot=rot, blunt=0.8, segs=(24, 12),
                   outline=ink, outline_width=width)


def biscuit(name, center, length, mat, dot_mat, ink, width):
    """A bone-shaped dog biscuit lying in the XZ plane (facing -Y): a bar with two round knobs at
    each end, and three docking dots baked in. Overlapping blobs keep their own ink, which leaves
    creases where the knobs meet the bar, like a stamped biscuit."""
    c = Vector(center)
    half = length / 2
    knob = length * 0.17
    tk.blob(f"{name}.Bar", c, (half * 0.78, knob * 0.70, knob * 0.95), mat, blunt=0.7, outline=ink,
            outline_width=width)
    for sx in (1, -1):
        for sz in (1, -1):
            tk.blob(f"{name}.Knob{sx:+d}{sz:+d}", c + Vector((sx * (half - knob), 0, sz * knob * 0.85)),
                    (knob, knob * 0.70, knob), mat, outline=ink, outline_width=width)
    for k in (-1, 0, 1):
        tk.blob(f"{name}.Dot{k:+d}", c + Vector((k * half * 0.32, -knob * 0.66, 0)),
                (knob * 0.16,) * 3, dot_mat, segs=(12, 6), subsurf=1)


def heart(name, center, size, mat, ink, width, glint_mat=None, tilt=0.0, segs=(48, 24)):
    """A puffy heart facing -Y (tilted back by `tilt` radians to face a camera above), `size` tall.
    One mesh, not overlapping blobs (whose ink would crease down the middle): a UV sphere whose
    poles point at the viewer, each ring pushed out onto the classic heart curve
    (x = 16 sin^3 t, z = 13 cos t - 5 cos 2t - 2 cos 3t - cos 4t), scaled by the ring's radius, so
    it swells like a cushion from a flat outline. A small painted glint on the upper left lobe."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs[0], v_segments=segs[1], radius=1.0)
    k = size / 2.05  # the curve spans about 2.05 units top to bottom (lobe tops to the point)
    rot = Euler((tilt, 0, 0)).to_matrix()
    for v in bm.verts:
        x, y, z = v.co  # sphere poles on Z: z becomes depth, the ring angle walks the heart curve
        rho = math.sqrt(x * x + y * y)
        t = math.atan2(x, y)
        hx = 16 * math.sin(t) ** 3 / 16
        hz = (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) / 16 + 0.2
        # Toward the middle of the face the rings fade to an oval, so the notch is a dip in the
        # rim only: carried all the way in, its valley made the ink shell poke through the front.
        b = rho ** 4
        hx = b * hx + (1 - b) * math.sin(t)
        hz = b * hz + (1 - b) * (0.8 * math.cos(t) - 0.05)
        v.co = rot @ Vector((hx * rho * k, -z * 0.42 * k, hz * rho * k))
    bm.normal_update()
    obs = outlined(name, bm, [mat], center, ink, width)
    bm.free()
    if glint_mat is not None:
        c = Vector(center) + rot @ Vector((-0.42 * k, -0.40 * k, 0.48 * k))
        obs.append(tk.blob(f"{name}.Glint", c, (0.16 * k, 0.05 * k, 0.11 * k), glint_mat,
                           rot=(tilt, 0.6, 0), segs=(16, 8), subsurf=1))
    return obs


# ---------------------------------------------------------------- rendering
def render_props(arm, out_dir, name, layers, pet_anchor_world, prop_anchor_world, height_px,
                 expect_anchor=None, rest_keys=None, extra=None, pad=2):
    """Render prop sprites from the pet's own device camera, with the pet hidden.

    The camera is fitted exactly as rig.render_frames fits it (the pet at rest, height_px tall),
    so the pixels line up with the pet's frames. layers: {frame name: [objects shown]}; every
    object in any layer is hidden otherwise. Writes <name>_frames.json with the prop's own anchor
    (`prop_anchor_world`, e.g. the middle of the bowl's base) and "pet_offset": where that anchor
    sits from the pet's anchor, in whole pixels (each anchor rounded as build_pack.py rounds it).
    """
    os.makedirs(out_dir, exist_ok=True)
    sc = tk.scene()
    cam = sc.camera
    lens0 = cam.data.lens
    props = {ob for obs in layers.values() for ob in obs}
    pet = [ob for ob in bpy.data.objects if ob.parent == arm]
    static = [ob for ob in bpy.data.objects if ob.name.startswith(rig.STATIC)]
    for ob in props | set(static):
        ob.hide_render = True
    rig.pose(arm, keys=rest_keys)
    lens = rig.fit_camera(height_px, out_dir)
    W, H = 320 * pad, 240 * pad
    cam.data.lens = lens / pad
    bpy.context.view_layer.update()

    def px(p):
        v = world_to_camera_view(sc, cam, Vector(p))
        return (round(v.x * W, 2), round((1.0 - v.y) * H, 2))

    pet_anchor, anchor = px(pet_anchor_world), px(prop_anchor_world)
    points = {}  # more named points, as whole pixels from the prop's anchor
    for k, p in (extra or {}).items():
        q = px(p)
        points[k] = [round(q[0]) - round(anchor[0]), round(q[1]) - round(anchor[1])]
    if expect_anchor is not None and max(abs(a - b) for a, b in zip(pet_anchor, expect_anchor)) > 0.01:
        raise RuntimeError(f"prop camera does not match the pet's: anchor {pet_anchor} vs {expect_anchor}")
    for ob in pet:
        ob.hide_render = True
    files = {}
    for fname, obs in layers.items():
        for ob in props:
            ob.hide_render = ob not in obs
        fn = f"{name}_{fname}.png"
        tk.render(os.path.join(out_dir, fn), W, H)
        files[fname] = fn
    for ob in pet + static:
        ob.hide_render = False
    for ob in props:
        ob.hide_render = True
    cam.data.lens = lens0
    offset = [round(anchor[0]) - round(pet_anchor[0]), round(anchor[1]) - round(pet_anchor[1])]
    spec = {"name": name, "anchor": list(anchor), "pet_offset": offset, "frames": files}
    spec.update(points)
    with open(os.path.join(out_dir, f"{name}_frames.json"), "w") as f:
        json.dump(spec, f, indent=2)
    return spec
