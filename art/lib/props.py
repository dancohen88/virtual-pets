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


def lathe(profile, a0, a1, steps, radius, height, inner_from=None, seg_mats=None):
    """Sweep a (radius, height) profile from angle a0 to a1 round +Z. Faces wind outward: for each
    profile step the quad goes (here, next angle, next angle further along, here further along).
    Segments from `inner_from` on get material 1; or `seg_mats` gives each segment's material."""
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
            if seg_mats is not None:
                f.material_index = seg_mats[i]
            else:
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


def tube(name, points, radius, mat, ink=None, width=0.03, around=12, subsurf=1):
    """A round tube of `radius` along a polyline (open ends capped by pinching to a point), with
    an ink shell: handles, a jug's handle, a stream. radius may be a number or one per point."""
    radii = radius if isinstance(radius, (list, tuple)) else [radius] * len(points)
    pts = [Vector(p) for p in points]
    bm = bmesh.new()
    rings = []
    for i, (p, r) in enumerate(zip(pts, radii)):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        side = d.cross(Vector((0, 1, 0)))
        if side.length < 1e-6:
            side = d.cross(Vector((1, 0, 0)))
        side.normalize()
        up = side.cross(d)
        rings.append([bm.verts.new(p + (side * math.cos(t) + up * math.sin(t)) * r)
                      for t in (2 * math.pi * k / around for k in range(around))])
    for lo, hi in zip(rings, rings[1:]):
        for k in range(around):
            bm.faces.new((lo[k], lo[(k + 1) % around], hi[(k + 1) % around], hi[k]))
    for ring, end in ((rings[0], pts[0] - (pts[1] - pts[0]).normalized() * radii[0] * 0.8),
                      (rings[-1], pts[-1] + (pts[-1] - pts[-2]).normalized() * radii[-1] * 0.8)):
        cap = bm.verts.new(end)
        for k in range(around):
            bm.faces.new((ring[k], ring[(k + 1) % around], cap))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = outlined(name, bm, [mat], (0, 0, 0), ink, width, subsurf)
    bm.free()
    return obs


# Side profile of an oval washtub, (radius, height) for a tub 1 across at the rim's outer edge and
# 1 tall: a narrower foot, walls flaring out to a fat rolled rim, the inside wall and a floor. Each
# segment's material: 0 the enamel body, 1 the rim, 2 the inside, 3 a painted band round the body.
TUB_PROFILE = [
    (0.00, 0.00), (0.74, 0.00), (0.79, 0.03), (0.81, 0.10),          # foot
    (0.85, 0.45), (0.865, 0.53), (0.88, 0.61), (0.92, 0.84),          # wall, with a band round it
    (0.95, 0.88), (1.00, 0.91), (1.02, 0.97), (0.99, 1.02), (0.94, 1.02), (0.91, 0.97),   # rolled rim
    (0.89, 0.86), (0.80, 0.18), (0.00, 0.16),                          # inside wall down to the floor
]
TUB_SEG_MATS = [0, 0, 0, 0, 3, 3, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2]


# The bath's washtub colours (the tub prop and the ui/tub icon): pale aqua enamel with a cream rolled
# rim and a deeper band, so it stands out on both homes' floors and from both pets' fur.
TUB_COL = {"body": (0.42, 0.76, 0.80), "rim": (0.98, 0.95, 0.88), "inside": (0.86, 0.95, 0.96),
           "band": (0.20, 0.52, 0.62), "water": (0.58, 0.82, 0.96), "foam": (1.0, 1.0, 1.0)}


class Tub:
    """An oval washtub on the floor at `center` (its base), rx by ry across the rim, `height` tall,
    split like the Bowl into a near half and a far half facing `cam` (the cut follows the oval's
    silhouette as the camera sees it), so the near wall can be drawn over a pet sitting in it.
    mats: (body, rim, inside, band). Two handles on the ends. `water(level)` fills it."""

    def __init__(self, name, center, rx, ry, height, mats, ink, cam, outline_width=0.03, steps=48,
                 handles=True, handle_out=0.14):
        self.name, self.c = name, Vector(center)
        self.rx, self.ry, self.height = rx, ry, height
        self.ink, self.width = ink, outline_width
        to_cam = Vector(cam) - self.c
        # The silhouette of a scaled circle: where the unit circle's normal is square to the view
        # direction squashed by the same scale.
        self.face = math.atan2(to_cam.y / ry, to_cam.x / rx)
        self.to_cam = Vector((to_cam.x, to_cam.y, 0)).normalized()

        def half(tag, a0, a1):
            bm = lathe(TUB_PROFILE, a0, a1, steps, 1.0, height, seg_mats=TUB_SEG_MATS)
            for v in bm.verts:
                v.co.x *= rx
                v.co.y *= ry
            obs = outlined(f"{name}.{tag}", bm, list(mats), center, ink, outline_width)
            bm.free()
            return obs

        f = self.face
        self.front = half("Front", f - math.pi / 2, f + math.pi / 2)
        self.back = half("Back", f + math.pi / 2, f + 3 * math.pi / 2)
        self.rim_z = 1.02 * height
        if handles:
            for sx in (1, -1):
                hz = 0.80 * height
                pts = [(sx * rx * (0.93 + handle_out * math.sin(t)), 0.0, hz + 0.16 * height * math.cos(t))
                       for t in (math.pi * k / 10 for k in range(11))]
                pts = [self.c + Vector(p) for p in pts]
                obs = tube(f"{name}.Handle{sx:+d}", pts, 0.035 * height + 0.01, mats[1], ink, outline_width)
                (self.front if self.near(pts[5]) else self.back).extend(obs)

    def near(self, p):
        """Is world point p on the camera's side of the cut?"""
        d = Vector(p) - self.c
        return d.x * self.to_cam.x + d.y * self.to_cam.y > 0

    def inner(self, z):
        """The inside wall's (rx, ry) at height z (the profile's inside, interpolated)."""
        prof = TUB_PROFILE[13:]
        u = z / self.height
        for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
            if min(z0, z1) <= u <= max(z0, z1):
                r = r0 + (r1 - r0) * (u - z0) / (z1 - z0)
                return r * self.rx, r * self.ry
        return prof[0][0] * self.rx, prof[0][0] * self.ry

    def water(self, level, mat, steps=48):
        """A flat water surface at `level` (0..1 of the height) filling the inside, as two halves
        (near, far) cut like the tub. Returns (near, far) object lists."""
        z = level * self.height
        rx, ry = self.inner(z)
        rx, ry = rx * 1.01, ry * 1.01  # just into the wall, so no gap shows at the waterline
        out = []
        for tag, a0 in (("Near", self.face - math.pi / 2), ("Far", self.face + math.pi / 2)):
            bm = lathe([(1.0, z), (0.0, z)], a0, a0 + math.pi, steps, 1.0, 1.0)
            for v in bm.verts:
                v.co.x *= rx
                v.co.y *= ry
            out.append(outlined(f"{self.name}.Water{tag}", bm, [mat], self.c, None, 0, subsurf=0))
            bm.free()
        self.water_z = z
        return out[0], out[1]

    @property
    def objects(self):
        return self.front + self.back


def foam(name, center, r, mat, ink, width, seed=0, n=1):
    """A puff of foam: `n` soap balls clustered round `center`, each outlined (they read as a heap of
    bubbles, not one blob). Returns the objects."""
    rnd = random.Random(seed)
    obs = []
    c = Vector(center)
    for k in range(n):
        rr = r * (1.0 if k == 0 else rnd.uniform(0.55, 0.85))
        off = Vector((0, 0, 0)) if k == 0 else Vector((rnd.uniform(-1, 1) * r * 0.9, rnd.uniform(-1, 1) * r * 0.5,
                                                         rnd.uniform(-0.2, 0.6) * r))
        ob = tk.blob(f"{name}.{k}", c + off, (rr, rr, rr * 0.9), mat, segs=(24, 12), outline=ink,
                     outline_width=width)
        obs.append(ob)
        obs += [o for o in bpy.data.objects if o.name == ob.name + ".Outline"]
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


def render_tub(arm, out_dir, name, tub, water, extra_near, extra_far, pet_anchor_world, height_px,
               expect_anchor, sink_px=4, rest_keys=None, points=None, pad=2):
    """The bath's washtub as two layers round the pet, from the pet's own device camera (fitted as
    rig.render_frames fits it), both anchored at the pet's anchor (its feet on the floor):

      back   the whole tub, its water and anything floating (drawn behind the pet)
      front  what is really in front of the pet as it sits in the tub (drawn over it): the near
             wall and rim, the near water, and the far water wherever it hides a sunk part of the
             pet. Measured with holdouts: the pet, sunk `sink_px` (BabyView kTubSinkPx) and
             invisible but still blocking, so a part of the pet above the water is never covered.

    water: (near, far) object lists from Tub.water; extra_near / extra_far: more objects (foam) in
    front of or behind the pet. points: {name: world point}, written as "points" in the frames JSON
    (absolute pixels, like the anchor). Writes <name>_frames.json; returns the spec.
    """
    os.makedirs(out_dir, exist_ok=True)
    sc = tk.scene()
    cam = sc.camera
    lens0 = cam.data.lens
    near = tub.front + water[0] + list(extra_near)
    far = tub.back + water[1] + list(extra_far)
    every = near + far
    pet = [ob for ob in bpy.data.objects if ob.parent == arm]
    static = [ob for ob in bpy.data.objects if ob.name.startswith(rig.STATIC)]
    for ob in every + static:
        ob.hide_render = True
    rig.pose(arm, keys=rest_keys)
    lens = rig.fit_camera(height_px, out_dir)
    W, H = 320 * pad, 240 * pad
    cam.data.lens = lens / pad
    bpy.context.view_layer.update()

    def px(p):
        v = world_to_camera_view(sc, cam, Vector(p))
        return (round(v.x * W, 2), round((1.0 - v.y) * H, 2))

    anchor = px(pet_anchor_world)
    if expect_anchor is not None and max(abs(a - b) for a, b in zip(anchor, expect_anchor)) > 0.01:
        raise RuntimeError(f"tub camera does not match the pet's: anchor {anchor} vs {expect_anchor}")
    # Sink the pet as the firmware does (a screen shift), as a world drop of the same size here.
    a = Vector(pet_anchor_world)
    per_unit = px(a)[1] - px(a + Vector((0, 0, 0.1)))[1]
    rig.pose(arm, keys=rest_keys, loc={"root": (0, 0, -0.1 * sink_px / per_unit)})

    def shot(fn, shown, holdout=()):
        for ob in every + pet:
            ob.hide_render = ob not in shown and ob not in holdout
            ob.is_holdout = ob in holdout
        path = os.path.join(out_dir, fn)
        tk.render(path, W, H)
        return tk.load_rgba(path)

    back = shot(f"{name}_back.png", every)
    front = shot("_front.png", near, holdout=pet)
    cover = shot("_cover.png", water[1], holdout=pet)
    alone = shot("_pet.png", pet)
    under = (cover[..., 3] >= 0.5) & (alone[..., 3] >= 0.5) & (front[..., 3] < 0.5)  # far water hiding the pet
    front[under] = cover[under]
    tk.save_rgba(front, os.path.join(out_dir, f"{name}_front.png"))
    for tmp in ("_front.png", "_cover.png", "_pet.png"):
        os.remove(os.path.join(out_dir, tmp))
    for ob in every + pet:
        ob.is_holdout = False
        ob.hide_render = ob in every
    for ob in static:
        ob.hide_render = False
    rig.pose(arm, keys=rest_keys)
    spec = {"name": name, "anchor": list(anchor), "pet_offset": [0, 0],
            "frames": {"back": f"{name}_back.png", "front": f"{name}_front.png"}}
    if points:
        spec["points"] = {k: list(px(p)) for k, p in points.items()}
    cam.data.lens = lens0
    with open(os.path.join(out_dir, f"{name}_frames.json"), "w") as f:
        json.dump(spec, f, indent=2)
    return spec


def bath_tub(arm, out_dir, name, cam, ink, center, rx, ry, height, level, foam_spots, pet_anchor_world,
             height_px, expect_anchor, outline_width=0.03, rest_keys=None, jug_at=None):
    """Build a washtub round the pet (TUB_COL colours, water at `level` of its height, small foam
    puffs at `foam_spots`: [(x, y, r)] on the water) and render it with render_tub. Points: "water"
    (the water surface straight above the pet's anchor) and, with `jug_at`, "jug" (a floor spot for
    the jug beside the tub)."""
    mats = tuple(tk.toon(f"Tub_{k}", TUB_COL[k]) for k in ("body", "rim", "inside", "band"))
    tub = Tub(f"{name}.Tub", center, rx, ry, height, mats, ink, cam, outline_width)
    water = tub.water(level, tk.toon("Tub_water", TUB_COL["water"]))
    suds = tk.toon("Tub_foam", TUB_COL["foam"], shade=(0.76, 0.84, 0.96))
    near, far = [], []
    z = tub.c.z + tub.water_z
    for k, (x, y, r) in enumerate(foam_spots):
        obs = foam(f"{name}.Foam{k}", (x, y, z + 0.25 * r), r, suds, ink, outline_width, seed=k, n=3)
        (near if tub.near((x, y, z)) else far).extend(obs)
    a = Vector(pet_anchor_world)
    points = {"water": (a.x, a.y, z)}
    if jug_at is not None:
        points["jug"] = jug_at
    return render_tub(arm, out_dir, name, tub, water, near, far, pet_anchor_world, height_px, expect_anchor,
                      rest_keys=rest_keys, points=points)


# ---------------------------------------------------------------- toys
# Stage 7 (shop and awards): the ball (free), the squeaky toy and the rope tug toy. Made for the
# award stickers first and meant to be reused for the shop icons and for play: each builder makes
# its toy round its own origin, `size` across its longest side, in the toon materials with ink
# shells `width` wide, every part parented to one root Empty (named after the toy) so the caller
# places, turns and hides it as one thing. Returns (root, [every object]).
TOY_COL = {
    "ball": (0.83, 0.93, 0.22), "ball_seam": (0.99, 0.99, 0.96),       # a tennis ball: lime felt, white seam
    "chick": (1.00, 0.84, 0.28), "chick_red": (0.92, 0.22, 0.22),      # a rubber chicken: the classic squeaker
    "chick_beak": (1.00, 0.55, 0.14), "chick_eye": (0.10, 0.08, 0.12),
    "rope_a": (0.90, 0.24, 0.26), "rope_b": (0.98, 0.94, 0.84), "rope_c": (0.24, 0.50, 0.86),  # red, cream, blue
}


def _root(name, objects):
    root = bpy.data.objects.new(name, None)
    tk.scene().collection.objects.link(root)
    for ob in objects:
        ob.parent = root
    return root, objects


def _made(fn, *args, **kw):
    before = {o.name for o in bpy.data.objects}
    fn(*args, **kw)
    return [o for o in bpy.data.objects if o.name not in before]


def _mat(name, colour, **kw):
    return bpy.data.materials.get(name) or tk.toon(name, colour, **kw)


def ball(name, size, ink, width=0.035):
    """A tennis ball: lime felt with its white S-shaped seam (a closed curve on the sphere,
    x = a cos t + b cos 3t, y = a sin t - b sin 3t, z = c sin 2t, pushed onto the surface), the
    seam a tube without ink of its own so it reads as a painted line."""
    r = size / 2
    felt = _mat("Toy_ball", TOY_COL["ball"], shade=(0.70, 0.74, 0.62))
    seam = bpy.data.materials.get("Toy_ball_seam") or tk.flat("Toy_ball_seam", TOY_COL["ball_seam"])
    obs = _made(tk.blob, f"{name}.Felt", (0, 0, 0), (r, r, r), felt, outline=ink, outline_width=width)
    pts = []
    for k in range(73):
        t = 2 * math.pi * k / 72
        v = Vector((0.70 * math.cos(t) + 0.30 * math.cos(3 * t), 0.70 * math.sin(t) - 0.30 * math.sin(3 * t),
                    0.62 * math.sin(2 * t)))
        pts.append(v.normalized() * r * 1.0)
    obs += tube(f"{name}.Seam", pts, r * 0.07, seam, None, 0, around=8)
    return _root(name, obs)


def squeaky_chicken(name, size, ink, width=0.035, squeeze=0.0, beak_open=1.0):
    """The squeaky toy: a rubber chicken, side-on facing +X (its left side toward -Y), `size` from
    tail to beak. A plump body, long neck, red comb and wattle, an open orange beak (it squawks)
    and dot eyes, little wings and dangling legs. squeeze (0..1) pinches its middle, as when it
    is squeaked."""
    s = size / 2.1
    yel = _mat("Toy_chick", TOY_COL["chick"], shade=(0.92, 0.66, 0.56))
    red = _mat("Toy_chick_red", TOY_COL["chick_red"])
    beak = _mat("Toy_chick_beak", TOY_COL["chick_beak"])
    eye = bpy.data.materials.get("Toy_chick_eye") or tk.flat("Toy_chick_eye", TOY_COL["chick_eye"])
    O = dict(outline=ink, outline_width=width)
    sq = 1.0 - 0.28 * squeeze
    obs = []
    obs += _made(tk.blob, f"{name}.Body", (0, 0, 0), (0.56 * s / sq ** 0.5, 0.38 * s * sq, 0.40 * s * sq), yel,
                 rot=(0, 0.12, 0), **O)
    obs += _made(tk.blob, f"{name}.Tail", (-0.58 * s, 0, 0.22 * s), (0.15 * s, 0.12 * s, 0.24 * s), yel,
                 taper=0.65, rot=(0, -0.75, 0), **O)
    obs += tube(f"{name}.Neck", [Vector((0.38, 0, 0.12)) * s, Vector((0.62, 0, 0.42)) * s,
                                 Vector((0.74, 0, 0.70)) * s], [0.15 * s, 0.12 * s, 0.11 * s], yel, ink, width)
    head = Vector((0.80, 0, 0.86)) * s
    obs += _made(tk.blob, f"{name}.Head", head, (0.21 * s, 0.19 * s, 0.20 * s), yel, **O)
    for k, (dx, dz, r) in enumerate([(-0.10, 0.17, 0.075), (0.0, 0.21, 0.09), (0.10, 0.17, 0.075)]):
        obs += _made(tk.blob, f"{name}.Comb{k}", head + Vector((dx, 0, dz)) * s, (r * s, 0.05 * s, r * s), red, **O)
    obs += _made(tk.blob, f"{name}.Wattle", head + Vector((0.14, 0, -0.17)) * s, (0.05 * s, 0.04 * s, 0.08 * s), red, **O)
    a = 0.30 * beak_open
    obs += _made(tk.blob, f"{name}.BeakUp", head + Vector((0.24, 0, 0.02)) * s, (0.07 * s, 0.07 * s, 0.15 * s), beak,
                 taper=0.85, rot=(0, math.pi / 2 - a, 0), **O)
    obs += _made(tk.blob, f"{name}.BeakLo", head + Vector((0.21, 0, -0.07)) * s, (0.06 * s, 0.06 * s, 0.12 * s), beak,
                 taper=0.85, rot=(0, math.pi / 2 + a, 0), **O)
    for side in (1, -1):
        obs += _made(tk.blob, f"{name}.Eye{side:+d}", head + Vector((0.07, -0.17 * side, 0.05)) * s,
                     (0.045 * s, 0.03 * s, 0.05 * s), eye, segs=(12, 6), subsurf=1)
        obs += _made(tk.blob, f"{name}.Wing{side:+d}", Vector((-0.02, -0.36 * side * sq, 0.04)) * s,
                     (0.30 * s, 0.07 * s, 0.19 * s), yel, rot=(0, 0.35, 0), **O)
        y = -0.14 * side
        foot = Vector((0.10 + 0.06 * side, y, -0.78)) * s
        obs += tube(f"{name}.Leg{side:+d}", [Vector((0.0, y, -0.30)) * s, Vector((0.05 + 0.03 * side, y, -0.55)) * s, foot],
                    0.045 * s, beak, ink, width)
        for t, ang in enumerate((-0.6, 0.0, 0.6)):
            d = Vector((math.cos(ang), math.sin(ang) * 0.3, -0.1)) * 0.13 * s
            obs += _made(tk.blob, f"{name}.Toe{side:+d}{t}", foot + d, (0.07 * s, 0.035 * s, 0.03 * s), beak,
                         rot=(0, 0, ang * 0.3), **O)
    return _root(name, obs)


def rope_toy(name, length, ink, width=0.035, sag=0.0, thick=None):
    """The tug toy: a braided rope of three coloured strands (red, cream, blue) twisting round
    each other, with a fat knot near each end and a frayed cream tassel past it. Lies along X,
    `length` from tassel to tassel; sag (0..1) droops its middle (a slack rope), 0 is pulled taut."""
    L = length
    r = thick or L * 0.055  # the rope's radius
    knot_r = r * 2.1
    half = L / 2 - knot_r * 1.4
    mats = [_mat("Toy_rope_a", TOY_COL["rope_a"]), _mat("Toy_rope_b", TOY_COL["rope_b"]),
            _mat("Toy_rope_c", TOY_COL["rope_c"])]

    def centre(u):  # u in -1..1 along the rope
        return Vector((u * half, 0, -sag * L * 0.25 * (1 - u * u)))

    obs = []
    turns = max(3, int(half * 2 / (r * 2.6)))
    n = turns * 10
    for k in range(3):
        pts = []
        for i in range(n + 1):
            u = -1 + 2 * i / n
            ph = 2 * math.pi * (turns * (u + 1) / 2) + k * 2 * math.pi / 3
            pts.append(centre(u) + Vector((0, math.cos(ph), math.sin(ph))) * r * 0.55)
        obs += tube(f"{name}.Strand{k}", pts, r * 0.62, mats[k], ink, width * 0.8, around=10)
    cream = mats[1]
    for side in (1, -1):
        c = centre(side) + Vector((side * knot_r * 0.55, 0, 0))
        obs += _made(tk.blob, f"{name}.Knot{side:+d}", c, (knot_r * 0.95, knot_r, knot_r), mats[0], outline=ink,
                     outline_width=width)
        # two bands of the other colours wrapped round the knot, so it reads as tied rope, not a ball
        for b, (dx, m) in enumerate(((-0.35, mats[2]), (0.35, mats[1]))):
            obs += _made(tk.blob, f"{name}.Band{side:+d}{b}", c + Vector((dx * knot_r * side, 0, 0)),
                         (knot_r * 0.22, knot_r * 1.03, knot_r * 1.03), m, outline=ink, outline_width=width * 0.8)
        for t in range(5):
            ang = (t - 2) * 0.32
            d = Vector((side * math.cos(ang), 0.25 * math.sin(ang * 2), math.sin(ang)))
            p0 = c + Vector((side * knot_r * 0.7, 0, 0))
            obs += _made(tk.blob, f"{name}.Tassel{side:+d}{t}", p0 + d * knot_r * 0.9,
                         (knot_r * 0.95, r * 0.42, r * 0.42), cream, taper=0.0,
                         rot=(0, -math.atan2(d.z, d.x), 0), outline=ink, outline_width=width * 0.8)
    return _root(name, obs)
