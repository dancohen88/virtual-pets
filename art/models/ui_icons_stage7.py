"""UI icons (Stage 7, the shop and the care panel's new slots), in the same cel style as the Stage 5
icons (art/models/ui.py): the same three-band toon ramp, the UI's ink colour, the pets' key light,
an orthographic camera and the pack's 50% alpha cut. Shared by both pets.

Run from the project root:
    blender --background --factory-startup --python art/models/ui_icons_stage7.py

Outputs in art/models/renders/ui_stage7/: ui_stage7_frames.json (a second frames JSON for the pack's
"ui" group, so its sprites are "ui/<name>"), every icon on one 80 px canvas anchored at its centre,
and two review sheets: sheet_1x3x.png (every icon at 1x and 3x on the panel's white, its highlight,
and the shop's dark rows) and sheet_list.png (the shop list's 24 px: the hero shrunk the way the
firmware shrinks it, nearest-neighbour, beside the dedicated _sm).

    panel   medicine, more         ~26 px like the Stage 5 strip icons, plus _sm (~20 px)
    shop    shop_cheese, shop_jerky, shop_cookie, shop_squeaky, shop_rope
                                   68 px on their longest side: the check draws the sprite in a 68 px box,
                                   so at exactly 68 it is a plain copy, no resampling. Plus _sm at 24 px,
                                   the list row's box: shrinking the hero 68 -> 24 nearest-neighbour drops
                                   whole ink lines, so the rows want their own sprite.
    coin    coin (36 px), coin_sm (16 px)
    battery battery_low            ~20 x 11, drawn by its top-left corner in the room's corner

Techniques used (names worth looking up):
  * constructive solid geometry (boolean difference) - the cheese's holes are spheres cut out of
                           the wedge, so the holes bite notches out of its outline, the cartoon cue
  * lathe / surface of revolution - the bottle and the coins are one profile swept round an axis
  * nearest-neighbour downscaling - why a 68 px sprite can't simply be shrunk to 24 on the device
"""
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import props  # noqa: E402
from lib import toon as tk  # noqa: E402

OUT = os.path.join(HERE, "renders", "ui_stage7")
CANVAS = 112                     # every icon's canvas (square); the anchor is its centre
INK = (48 / 255, 52 / 255, 74 / 255)   # the UI's ink, as art/models/ui.py
KEY = (3.0, -8.5, 7.5)           # the pets' key light: upper right, in front
# Backdrops for the review sheet: the panel's white and highlight, the shop's background and selected row.
WHITE = (1.0, 1.0, 1.0)
HILITE = (255 / 255, 205 / 255, 120 / 255)
SHOP_BG = (29 / 255, 27 / 255, 43 / 255)
SHOP_SEL = (59 / 255, 56 / 255, 82 / 255)
ROOM = (0.78, 0.72, 0.66)        # a mid room tone, for the battery's corner


# ------------------------------------------------------------------ helpers
def ink():
    return bpy.data.materials.get("UIInk") or tk.ink("UIInk", INK)


def turn(angle, axis="Y"):
    """Turn every top-level object round the origin: about -Y (in the picture plane, positive is
    counter-clockwise on screen), or about Z (spin it to show a side)."""
    m = Euler((0, -angle, 0) if axis == "Y" else (0, 0, angle)).to_matrix().to_4x4()
    bpy.context.view_layer.update()  # matrix_world is stale until the scene updates after .location edits
    for ob in bpy.data.objects:
        if ob.parent is None and ob.type in ("MESH", "EMPTY") and ob.name != "Target":
            ob.matrix_world = m @ ob.matrix_world


def place(obs, rot=(0, 0, 0), loc=(0, 0, 0)):
    for ob in obs:
        ob.rotation_euler = rot
        ob.location = loc


def box_bm(sx, sy, sz, bevel=0.0, segs=3):
    """A box (half-sizes sx, sy, sz), its edges rounded by `bevel`."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2.0)
    bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=bm.verts[:])
    if bevel:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=segs, affect="EDGES", profile=0.5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def slab(name, center, sx, sy, sz, mat, ow=0.0, bevel=0.0):
    bm = box_bm(sx, sy, sz, bevel)
    obs = props.outlined(name, bm, [mat], center, ink() if ow else None, ow, subsurf=0)
    bm.free()
    for p in obs[0].data.polygons:
        p.use_smooth = False
    return obs


def star_bm(r_out, r_in, depth, points=5, puff=0.35):
    """A puffy five-pointed star facing -Y: the star outline, its middle raised `puff` x depth."""
    bm = bmesh.new()
    rim_f, rim_b = [], []
    for k in range(points * 2):
        a = math.pi / 2 + k * math.pi / points
        r = r_out if k % 2 == 0 else r_in
        x, z = r * math.cos(a), r * math.sin(a)
        rim_f.append(bm.verts.new((x, -depth / 2, z)))
        rim_b.append(bm.verts.new((x, depth / 2, z)))
    cf = bm.verts.new((0, -depth / 2 - depth * puff, 0))
    cb = bm.verts.new((0, depth / 2, 0))
    n = len(rim_f)
    for k in range(n):
        j = (k + 1) % n
        bm.faces.new((rim_f[j], rim_f[k], cf))
        bm.faces.new((rim_b[k], rim_b[j], cb))
        bm.faces.new((rim_f[k], rim_f[j], rim_b[j], rim_b[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


# The coin: a disc with a raised rim on both faces, lathed round +Z, then stood up to face -Y.
COIN_PROFILE = [(0.0, 0.07), (0.74, 0.07), (0.78, 0.10), (0.94, 0.11), (1.0, 0.07), (1.0, -0.07),
                (0.94, -0.11), (0.78, -0.10), (0.74, -0.07), (0.0, -0.07)]
COIN_SEGS = [0, 1, 1, 1, 1, 1, 1, 1, 0]  # 0 the face, 1 the rim and edge
GOLD = (0.98, 0.76, 0.26)
GOLD_RIM = (0.86, 0.56, 0.12)


def coin_obj(name, center, r, ow, spin=0.0, emboss_star=False):
    face = tk.toon(name + "Face", GOLD, shade=(0.86, 0.70, 0.62), bands=(0.0, 0.25, 0.86))
    rim = tk.toon(name + "Rim", GOLD_RIM, shade=(0.78, 0.62, 0.64))
    bm = props.lathe(list(reversed(COIN_PROFILE)), 0, 2 * math.pi, 48, r, r,
                     seg_mats=list(reversed(COIN_SEGS)))
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, [face, rim], (0, 0, 0), ink(), ow, subsurf=1)
    bm.free()
    if emboss_star:
        sm = tk.toon(name + "Star", (1.0, 0.95, 0.70), shade=(0.92, 0.78, 0.60), bands=(0.0, 0.2, 0.8))
        sb = star_bm(0.56 * r, 0.25 * r, 0.06 * r, puff=1.2)
        # the star sits on the face (+Z before standing the coin up); built facing -Y, so turn it to +Z
        bmesh.ops.rotate(sb, verts=sb.verts[:], cent=(0, 0, 0), matrix=Matrix.Rotation(-math.pi / 2, 3, "X"))
        bmesh.ops.translate(sb, verts=sb.verts[:], vec=(0, 0.04 * r, 0.10 * r))
        obs += props.outlined(name + ".Star", sb, [sm], (0, 0, 0), ink(), ow * 0.75, subsurf=0)
        sb.free()
    for ob in obs:
        ob.rotation_euler = (math.pi / 2, 0, spin)
        ob.location = center
    return obs


# ------------------------------------------------------------------ builders
# Each builds its icon round the origin, about 2 units across, facing -Y, with ink shells `ow` wide.
def medicine(ow):
    """A chubby medicine bottle: teal glass with a big white cross on the front and a red cap, so it
    reads as "medicine" before anything else at 1x; a glint down its left says glass."""
    glass = tk.toon("MedGlass", (0.30, 0.72, 0.62), shade=(0.62, 0.66, 0.80))
    cap = tk.toon("MedCap", (0.90, 0.26, 0.28))
    white = tk.flat("MedCross", (1.0, 1.0, 1.0))
    prof = [(0.0, 0.0), (0.82, 0.0), (0.92, 0.05), (0.96, 0.16), (0.96, 0.78), (0.90, 0.90), (0.66, 1.00),
            (0.44, 1.05), (0.42, 1.12), (0.0, 1.12)]
    bm = props.lathe(list(reversed(prof)), 0, 2 * math.pi, 48, 0.78, 1.0)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    props.outlined("Med.Body", bm, [glass], (0, 0, -0.80), ink(), ow, subsurf=1)
    bm.free()
    cprof = [(0.0, 0.0), (0.56, 0.0), (0.60, 0.04), (0.60, 0.40), (0.55, 0.45), (0.0, 0.45)]
    bm = props.lathe(list(reversed(cprof)), 0, 2 * math.pi, 40, 0.78, 1.0)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    props.outlined("Med.Cap", bm, [cap], (0, 0, 0.28), ink(), ow, subsurf=1)
    bm.free()
    # The cross, a little in front of the glass (the body's front is at y = -0.75)
    cz, arm, th = -0.36, 0.33, 0.12
    slab("Med.CrossV", (0, -0.80, cz), th, 0.05, arm, white)
    slab("Med.CrossH", (0, -0.80, cz), arm, 0.05, th, white)
    tk.blob("Med.Glint", (-0.56, -0.56, -0.12), (0.06, 0.03, 0.20), tk.flat("MedGlint", (0.86, 1.0, 0.96)),
            segs=(16, 8), subsurf=1)


def lid_bm(L, R, steps=24):
    """A half-cylinder chest lid along X: length 2L, radius R, its flat underside at z = 0 centred on
    the origin (the hinge is its back edge, y = +R)."""
    bm = bmesh.new()
    rings = []
    for x in (-L, L):
        rings.append([bm.verts.new((x, R * math.cos(math.pi * k / steps), R * math.sin(math.pi * k / steps)))
                      for k in range(steps + 1)])
    a, b = rings
    for k in range(steps):
        bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
    bm.faces.new(a[::-1])
    bm.faces.new(b)
    bm.faces.new((a[0], b[0], b[-1], a[-1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def chest(ow, open_deg=0.0, inside="none"):
    """A treasure chest (More: Shop, Book and Options are the treasure): a warm wooden box with a
    rounded lid, brass straps and a gold clasp, seen from the front corner and a little above.
    open_deg lifts the lid on its back hinge; inside: "none", "glow" (golden light in the gap, and a
    sparkle) or "loot" (a heap of coins and a book standing up)."""
    wood = tk.toon("ChestWood", (0.62, 0.32, 0.16), shade=(0.70, 0.56, 0.66), bands=(0.0, 0.32, 0.80))
    lidw = tk.toon("ChestLid", (0.70, 0.38, 0.19), shade=(0.70, 0.56, 0.66), bands=(0.0, 0.32, 0.80))
    brass = tk.toon("ChestBrass", (0.99, 0.78, 0.26), shade=(0.84, 0.62, 0.56), bands=(0.0, 0.30, 0.82))
    dark = tk.flat("ChestDark", (0.30, 0.15, 0.10))
    glow = tk.flat("ChestGlow", (1.0, 0.93, 0.52))
    top_mat = {"none": dark, "glow": glow, "loot": dark}[inside]
    W, D, Hb = 1.0, 0.58, 1.00           # body half-width, half-depth, height
    LH = 0.70                            # the lid's height as a share of its depth radius (a lower dome)
    z0 = -0.70
    zt = z0 + Hb
    # The body: a box whose top face (the inside, seen when the lid is up) has its own material.
    bm = box_bm(W, D, Hb / 2, bevel=0.05, segs=2)
    for f in bm.faces:
        f.material_index = 1 if f.normal.z > 0.9 else 0
    props.outlined("Chest.Body", bm, [wood, top_mat], (0, 0, z0 + Hb / 2), ink(), ow, subsurf=0)
    bm.free()
    for x in (-0.62, 0.62):  # brass straps down the front
        slab(f"Chest.Strap{x:+.1f}", (x, -D - 0.02, z0 + Hb / 2), 0.13, 0.04, Hb / 2 + 0.01, brass, ow * 0.8)
    slab("Chest.Foot", (0, -D - 0.01, z0 + 0.07), W + 0.01, 0.04, 0.07, brass, ow * 0.8)  # a brass band along the bottom
    # The lid, rotated about its back hinge (y = +D, z = zt).
    hinge = Vector((0, D, zt))
    rot = Matrix.Rotation(-math.radians(open_deg), 3, "X")

    def lid_part(name, bm, mats, ow_):
        for v in bm.verts:
            v.co = hinge + rot @ (Vector((v.co.x, v.co.y, v.co.z)) + Vector((0, 0, 0)) - Vector((0, D, 0)))
        obs = props.outlined(name, bm, mats, (0, 0, 0), ink(), ow_, subsurf=0)
        for pgn in obs[0].data.polygons:
            pgn.use_smooth = True
        bm.free()

    lb = lid_bm(W, D)
    bmesh.ops.scale(lb, vec=(1, 1, LH), verts=lb.verts[:])
    lid_part("Chest.Lid", lb, [lidw], ow)
    for x in (-0.62, 0.62):
        b2 = lid_bm(0.13, D * 1.06)
        bmesh.ops.scale(b2, vec=(1, 1, LH * 1.04), verts=b2.verts[:])
        bmesh.ops.translate(b2, verts=b2.verts[:], vec=(x, 0, 0))
        lid_part(f"Chest.LidStrap{x:+.1f}", b2, [brass], ow * 0.8)
    # The clasp: a gold plate on the front, under the lid's edge (it rides up with an open lid's edge
    # only when closed), with a dark keyhole.
    if open_deg < 1:
        slab("Chest.Clasp", (0, -D - 0.06, zt - 0.06), 0.21, 0.05, 0.25, brass, ow * 0.8, bevel=0.04)
        tk.blob("Chest.Keyhole", (0, -D - 0.12, zt - 0.10), (0.06, 0.02, 0.09), dark, segs=(12, 6), subsurf=1)
    else:
        slab("Chest.Clasp", (0, -D - 0.05, zt - 0.12), 0.15, 0.04, 0.12, brass, ow * 0.8, bevel=0.03)
    if inside == "glow":
        star = tk.flat("ChestSpark", (1.0, 1.0, 0.92))
        for k, (x, z, r) in enumerate([(0.30, zt + 0.62, 0.30), (-0.52, zt + 0.40, 0.18)]):
            sb = star_bm(r, r * 0.30, 0.02, points=4, puff=0.0)
            props.outlined(f"Chest.Spark{k}", sb, [star], (x, -D - 0.25, z), ink(), ow * 0.7, subsurf=0)
            sb.free()
    if inside == "loot":
        book_c = tk.toon("BookCover", (0.86, 0.24, 0.30))
        pages = tk.flat("BookPages", (0.99, 0.96, 0.88))
        # a book standing up at the back, tilted, spine toward the viewer's left
        slab("Chest.Book", (-0.30, 0.18, zt + 0.32), 0.30, 0.10, 0.42, book_c, ow, bevel=0.03)
        slab("Chest.BookPages", (-0.30, 0.18, zt + 0.35), 0.27, 0.075, 0.42, pages, 0.0)  # the page block, showing along the top
        for ob in bpy.data.objects:
            if ob.name.startswith("Chest.Book"):
                ob.rotation_euler = (0, math.radians(14), 0)
        # a heap of coins spilling over the front rim
        for k, (x, y, z, sp) in enumerate([(0.30, -0.18, zt + 0.12, 10), (0.58, 0.05, zt + 0.10, -20),
                                           (0.10, -0.42, zt + 0.06, 25), (0.45, -0.40, zt + 0.20, -8),
                                           (-0.05, 0.10, zt + 0.10, 15)]):
            for ob in coin_obj(f"Chest.Coin{k}", (x, y, z), 0.26, ow * 0.8, spin=math.radians(sp)):
                ob.rotation_euler = (math.radians(60), 0, math.radians(sp))
    bpy.context.view_layer.update()  # matrix_world is stale until the scene updates after .location edits
    for ob in bpy.data.objects:  # everything turned to show the front corner
        if ob.parent is None and ob.type == "MESH":
            ob.matrix_world = Matrix.Rotation(math.radians(-22), 4, "Z") @ ob.matrix_world


def more_a(ow):
    """Chest A: closed, a gold clasp and keyhole."""
    chest(ow)


def more_b(ow):
    """Chest B: the lid just open, golden light in the gap and a sparkle."""
    chest(ow, open_deg=15, inside="glow")


def more_c(ow):
    """Chest C: open, a heap of coins and a book (the shop and the sticker book) inside."""
    chest(ow, open_deg=100, inside="loot")


def coin(ow):
    """The currency: a gold coin with a darker raised rim, turned a little so its edge shows."""
    coin_obj("Coin", (0, 0, 0), 1.0, ow, spin=math.radians(16))
    tk.blob("Coin.Glint", (-0.40, -0.16, 0.36), (0.16, 0.02, 0.07), tk.flat("CoinGlint", (1.0, 0.98, 0.86)),
            rot=(0, math.radians(40), 0), segs=(16, 8), subsurf=1)


def cheese(ow):
    """A wedge of yellow cheese, holes cut through it (some biting notches out of its edges), seen
    from the front corner with its slanted top showing. The holes' insides take a deeper orange
    (the cutters' material), so they read at 24 px as well as the notches do."""
    yel = tk.toon("Cheese", (1.0, 0.84, 0.28), shade=(0.90, 0.64, 0.52), bands=(0.0, 0.32, 0.82))
    rind = tk.toon("CheeseRind", (0.99, 0.72, 0.22), shade=(0.88, 0.60, 0.52))
    hole = tk.toon("CheeseHole", (0.90, 0.54, 0.12), shade=(0.80, 0.60, 0.62), bands=(0.0, 0.5, 0.95))
    # The wedge: a triangle in the XZ plane (thick end on the right), extruded along Y.
    tri = [(-0.95, -0.55), (0.95, -0.55), (0.95, 0.80)]
    d = 0.70
    bm = bmesh.new()
    f = [bm.verts.new((x, -d, z)) for x, z in tri]
    b = [bm.verts.new((x, d, z)) for x, z in tri]
    bm.faces.new(f[::-1])
    bm.faces.new(b)
    for k in range(3):
        j = (k + 1) % 3
        face = bm.faces.new((f[k], f[j], b[j], b[k]))
        face.material_index = 1 if k == 1 else 0  # the thick end is the rind
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("CheeseTmp")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(yel)
    me.materials.append(rind)
    body = bpy.data.objects.new("CheeseTmp", me)
    tk.scene().collection.objects.link(body)
    cutters = []
    holes = [(-0.30, -0.60, -0.30, 0.20), (0.40, -0.58, 0.02, 0.24), (0.42, -0.60, -0.52, 0.17),
             (-0.06, -0.20, 0.10, 0.20),   # bites the top edge
             (0.95, -0.25, 0.10, 0.22), (0.95, 0.35, -0.30, 0.16),   # on the rind end
             (0.45, 0.30, 0.52, 0.18), (-0.66, -0.62, -0.56, 0.14)]
    for k, (x, y, z, r) in enumerate(holes):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=r, location=(x, y, z))
        c = bpy.context.active_object
        c.name = f"CheeseHole{k}"
        c.data.materials.append(hole)
        mod = body.modifiers.new(f"Hole{k}", "BOOLEAN")
        mod.operation, mod.object, mod.solver = "DIFFERENCE", c, "EXACT"
        cutters.append(c)
    dg = bpy.context.evaluated_depsgraph_get()
    mats = [m.original for m in body.evaluated_get(dg).data.materials]  # originals: evaluated copies crash
    bm = bmesh.new()
    bm.from_object(body, dg)
    for c in cutters:
        bpy.data.objects.remove(c, do_unlink=True)
    bpy.data.objects.remove(body, do_unlink=True)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined("Cheese", bm, mats, (0, 0, 0), ink(), ow, subsurf=0)
    bm.free()
    for p in obs[0].data.polygons:
        p.use_smooth = False
    for ob in obs:
        ob.rotation_euler = (0, 0, math.radians(-30))


def ribbon(name, path, left, right, thick, mat, ow, skew=(0.0, 0.0), normal=(0, -1, 0), around=16):
    """A flat strip along `path` (points in the XZ plane): each cross-section a squashed oval,
    reaching `left[i]` and `right[i]` either side of the path (ragged edges), `thick` deep; the
    two end sections are slanted by `skew` (a torn, not a rounded, end), caps flat."""
    n = Vector(normal)
    pts = [Vector(p) for p in path]
    bm = bmesh.new()
    rings = []
    last = len(pts) - 1
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, last)] - pts[max(i - 1, 0)]).normalized()
        side = d.cross(n).normalized()
        sk = skew[0] if i == 0 else skew[1] if i == last else 0.0
        ring = []
        for k in range(around):
            t = 2 * math.pi * k / around
            c = math.cos(t)
            w = right[i] if c > 0 else left[i]
            ring.append(bm.verts.new(p + side * c * w + n * math.sin(t) * thick / 2 + d * sk * c))
        rings.append(ring)
    for lo, hi in zip(rings, rings[1:]):
        for k in range(around):
            bm.faces.new((lo[k], lo[(k + 1) % around], hi[(k + 1) % around], hi[k]))
    for ring, p in ((rings[0], pts[0]), (rings[-1], pts[-1])):
        c = bm.verts.new(p)
        for k in range(around):
            bm.faces.new((ring[k], ring[(k + 1) % around], c))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, [mat], (0, 0, 0), ink(), ow, subsurf=1)
    bm.free()
    return obs


def jerky(ow):
    """A strip of chicken jerky: long, flat and wide, with ragged torn edges and slanted torn ends,
    a kink where it was bent, reddish brown with paler marbled streaks. Flat and ragged is what
    tells it from a sausage."""
    meat = tk.toon("Jerky", (0.68, 0.32, 0.18), shade=(0.70, 0.56, 0.66), bands=(0.0, 0.30, 0.80))
    streak = tk.toon("JerkyGrain", (0.90, 0.60, 0.40), shade=(0.80, 0.70, 0.72))
    n = 17
    rng = np.random.default_rng(7)
    path, left, right = [], [], []
    for i in range(n):
        u = -1 + 2 * i / (n - 1)
        path.append((u * 1.10, 0, 0.16 * math.sin(u * 3.0) + 0.05 * (abs(u - 0.15) < 0.12)))
        left.append(0.30 + rng.uniform(-0.07, 0.05) + 0.04 * math.sin(u * 7))
        right.append(0.30 + rng.uniform(-0.07, 0.05) + 0.04 * math.cos(u * 6))
    ribbon("Jerky", path, left, right, 0.09, meat, ow, skew=(0.16, -0.12))
    for k, (off, a, b, w) in enumerate([(0.12, -0.80, 0.10, 0.045), (-0.10, -0.40, 0.70, 0.04),
                                        (0.02, 0.30, 0.85, 0.035), (-0.02, -0.95, -0.50, 0.03)]):
        pts = []
        for i in range(10):
            u = a + (b - a) * i / 9
            pts.append(Vector((u * 1.10, -0.055, 0.16 * math.sin(u * 3.0) + off + 0.03 * math.sin(u * 9 + k))))
        props.tube(f"Jerky.Grain{k}", pts, [w * math.sin(math.pi * (0.1 + 0.8 * i / 9)) for i in range(10)],
                   streak, None, 0, around=6)
    turn(math.radians(30))


def cookie(ow):
    """A round peanut cookie seen from above at a slant: golden, slightly lumpy, studded with pale
    peanut halves (each with its own ink so they read as bits, not spots)."""
    dough = tk.toon("Cookie", (0.90, 0.62, 0.30), shade=(0.74, 0.58, 0.62), bands=(0.0, 0.30, 0.84))
    nut = tk.toon("Peanut", (0.99, 0.88, 0.64), shade=(0.84, 0.70, 0.62))
    crack = tk.flat("CookieCrack", (0.66, 0.40, 0.16))
    tk.blob("Cookie", (0, 0, 0), (1.0, 1.0, 0.26), dough, outline=ink(), outline_width=ow)
    rng = np.random.default_rng(4)
    for k, (x, y, a) in enumerate([(-0.42, -0.30, 0.4), (0.36, -0.44, -0.6), (0.10, 0.10, 1.2),
                                   (-0.30, 0.46, -0.2), (0.56, 0.24, 0.9), (-0.66, 0.06, 1.6)]):
        z = 0.26 * math.sqrt(max(0.0, 1 - x * x - y * y)) + 0.02
        tk.blob(f"Cookie.Nut{k}", (x, y, z), (0.17, 0.12, 0.08), nut, rot=(0, 0, a + rng.uniform(-0.2, 0.2)),
                outline=ink(), outline_width=ow * 0.8, segs=(24, 12))
    for k, (x0, y0, x1, y1) in enumerate([(-0.10, -0.62, 0.12, -0.30), (0.20, 0.50, 0.42, 0.66)]):
        pts = [Vector((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 0.0)) for t in (0, 0.5, 1)]
        for p in pts:
            p.z = 0.26 * math.sqrt(max(0.0, 1 - p.x * p.x - p.y * p.y)) + 0.005
        props.tube(f"Cookie.Crack{k}", pts, 0.025, crack, None, 0, around=6)


def squeaky(ow):
    """The squeaky toy: the sticker run's rubber chicken (props.squeaky_chicken), squawking, tipped
    forward a little as if mid-squeak."""
    root, _ = props.squeaky_chicken("Squeaky", 2.0, ink(), ow, squeeze=0.25, beak_open=1.0)
    root.rotation_euler = (0, math.radians(8), math.radians(-18))


STRANDS = (1, 1, 2)  # cream, cream, blue: red-and-white stripes read as a candy cane


def rope(ow):
    """The tug rope, in the sticker run's rope colours (props.TOY_COL: red, cream and blue strands)
    but built for the icon. props.rope_toy's knots are separate striped balls with fanned tassels,
    which at 24-68 px read as a sweet in its wrapper; here the three strands twist along the whole
    rope and simply swell into a knot near each end (the braid runs through the knot, so it stays
    rope), and each end frays into a few short cream strands. Slack, on the diagonal."""
    mats = [props._mat("Toy_rope_a", props.TOY_COL["rope_a"]), props._mat("Toy_rope_b", props.TOY_COL["rope_b"]),
            props._mat("Toy_rope_c", props.TOY_COL["rope_c"])]
    r, half, sag = 0.14, 0.92, 0.42
    knot_u, knot_w, knot_k = 0.70, 0.13, 1.25

    def centre(u):
        return Vector((u * half, 0, -sag * (1 - u * u)))

    def radius(u):
        return r * (1 + knot_k * sum(math.exp(-((u - c) / knot_w) ** 2) for c in (-knot_u, knot_u)))

    n, turns = 90, 6.5
    for k in range(3):
        pts, rad = [], []
        for i in range(n + 1):
            u = -0.90 + 1.80 * i / n
            ph = 2 * math.pi * turns * (u + 1) / 2 + k * 2 * math.pi / 3
            R = radius(u)
            pts.append(centre(u) + Vector((0, math.cos(ph), math.sin(ph))) * R * 0.62)
            rad.append(R * 0.50)
        props.tube(f"Rope.Strand{k}", pts, rad, mats[STRANDS[k]], ink(), ow * 0.8, around=10)
    for side in (1, -1):  # a turn of rope wrapped slantwise round each knot: it's tied, not a bead
        c = centre(side * knot_u)
        Rk = radius(side * knot_u) * 0.98
        tilt = Matrix.Rotation(side * math.radians(38), 3, "Y")
        pts = [c + tilt @ Vector((0, math.cos(t) * Rk, math.sin(t) * Rk))
               for t in (2 * math.pi * i / 24 - math.pi / 2 for i in range(25))]
        props.tube(f"Rope.Wrap{side:+d}", pts, r * 0.46, mats[0], ink(), ow * 0.8, around=8)
    for side in (1, -1):
        end = centre(side * 0.90)
        for t in range(5):
            ang = (t - 2) * 0.30
            dvec = Vector((side * math.cos(ang), 0.2 * math.sin(ang * 3), math.sin(ang)))
            pts = [end + dvec * r * 0.3, end + dvec * r * 1.4 + Vector((0, 0, -0.02 * t)), end + dvec * r * 2.3]
            props.tube(f"Rope.Fray{side:+d}{t}", pts, [r * 0.30, r * 0.26, r * 0.18], mats[1], ink(), ow * 0.7,
                       around=8)
    turn(math.radians(22))


def battery(ow):
    """Low battery: a battery outline (white inside, ink case, a nub on the right) with one red bar."""
    case = tk.flat("BattCase", INK)
    inside = tk.flat("BattIn", (1.0, 1.0, 1.0))
    red = tk.toon("BattRed", (0.90, 0.20, 0.18), shade=(0.80, 0.70, 0.70))
    slab("Batt.Case", (0, 0.05, 0), 1.0, 0.10, 0.54, case, bevel=0.14)
    slab("Batt.In", (0, -0.06, 0), 0.82, 0.04, 0.37, inside, bevel=0.06)
    slab("Batt.Nub", (1.08, 0.05, 0), 0.12, 0.08, 0.24, case, bevel=0.05)
    slab("Batt.Bar", (-0.60, -0.12, 0), 0.17, 0.04, 0.26, red)


ICONS = {"medicine": medicine, "more": more_b, "shop_cheese": cheese, "shop_jerky": jerky,
         "shop_cookie": cookie, "shop_squeaky": squeaky, "shop_rope": rope, "coin": coin,
         "battery_low": battery}
# name -> [(suffix, box it must fit (w, h), ink width in px)], camera elevation in degrees
# Shop (layout A): the big picture beside the grid (~104 px box), the grid cells (54 x 52, drawn 1:1),
# and the check (a 68 px box, drawn 1:1).
BIG, MD, CHK = ((96, 96), 2.6), ((40, 40), 1.6), ((68, 68), 2.2)


def shop(elev):
    return ([("", *BIG), ("_md", *MD), ("_chk", *CHK)], elev)


SIZES = {
    "medicine": ([("", (27, 30), 1.7), ("_sm", (20, 22), 1.4)], 12),
    "more": ([("", (30, 29), 1.7), ("_sm", (22, 21), 1.4)], 22),  # chest B, the builder's pick
    "shop_cheese": shop(24),
    "shop_jerky": shop(10),
    "shop_cookie": shop(48),
    "shop_squeaky": shop(10),
    "shop_rope": shop(16),
    "coin": ([("", (36, 36), 1.8), ("_sm", (16, 16), 1.2)], 0),
    "battery_low": ([("", (28, 14), 1.3)], 0),
}


# ---------------------------------------------------------------- rendering (as art/models/ui.py)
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
    for _ in range(5):
        y0, y1, x0, x1 = alpha_box(tk.load_rgba(tk.render(tmp, CANVAS, CANVAS, samples=4)))
        cam.ortho_scale *= max((x1 - x0) / box[0], (y1 - y0) / box[1])
    os.remove(tmp)


def centred(px):
    y0, y1, x0, x1 = alpha_box(px)
    dy = (CANVAS - (y1 - y0)) // 2 - y0
    dx = (CANVAS - (x1 - x0)) // 2 - x0
    return np.roll(np.roll(px, dy, axis=0), dx, axis=1)


def render_icon(name, box, ow_px, elev):
    builder = ICONS[name]
    stage(elev)
    builder(0.08)
    fit(os.path.join(OUT, "_fit.png"), box)
    scale = tk.scene().camera.data.ortho_scale
    stage(elev)
    tk.scene().camera.data.ortho_scale = scale
    builder(ow_px * scale / CANVAS)
    fit(os.path.join(OUT, "_fit.png"), box)
    tmp = os.path.join(OUT, "_icon.png")
    cam = tk.scene().camera.data
    best, step, last = None, 0.012, 0
    for _ in range(24):  # nudge until it fills the box exactly on one side (drawn 1:1 by the firmware)
        px = tk.load_rgba(tk.render(tmp, CANVAS, CANVAS))
        y0, y1, x0, x1 = alpha_box(px)
        w, h = x1 - x0, y1 - y0
        fits = w <= box[0] and h <= box[1]
        if fits and (best is None or max(w / box[0], h / box[1]) > best[0]):
            best = (max(w / box[0], h / box[1]), px)
        if fits and (w == box[0] or h == box[1]):
            break
        d = 1 if not fits else -1  # +1: zoom out (bigger ortho scale)
        if last and d != last:
            step /= 2
        last = d
        cam.ortho_scale *= 1 + d * step
    px = best[1] if best else px
    os.remove(tmp)
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    px[px[..., 3] == 0] = 0.0
    return centred(px)


def crop(px):
    y0, y1, x0, x1 = alpha_box(px)
    return px[y0:y1, x0:x1]


def shrink_nearest(px, size):
    """What pushImageRotateZoom does to the hero in a list row: nearest-neighbour to `size`."""
    c = crop(px)
    h, w = c.shape[:2]
    k = size / max(w, h)
    nw, nh = max(1, round(w * k)), max(1, round(h * k))
    ys = np.minimum((np.arange(nh) + 0.5) / k, h - 1).astype(int)
    xs = np.minimum((np.arange(nw) + 0.5) / k, w - 1).astype(int)
    return c[ys][:, xs]


def tile(px, bg, size):
    """px (cropped or canvas) centred on a size x size square of bg."""
    out = np.zeros((size, size, 4), dtype=np.float32)
    out[...] = (*bg, 1.0)
    c = crop(px)
    h, w = c.shape[:2]
    y, x = (size - h) // 2, (size - w) // 2
    a = c[..., 3:4]
    out[y:y + h, x:x + w, :3] = c[..., :3] * a + out[y:y + h, x:x + w, :3] * (1 - a)
    return out


def sheet(icons, names, cell, bgs, path, k=3):
    one = np.concatenate([np.concatenate([tile(icons[n], bg, cell) for n in names], axis=1) for bg in bgs], axis=0)
    big = tk.upscale(one, k)
    pad = np.ones((one.shape[0], big.shape[1] - one.shape[1], 4), dtype=np.float32) * 0.9
    # Blender images are bottom row first: the 1x strip goes below the 3x one so it shows on top.
    tk.save_rgba(np.concatenate([big, np.concatenate([one, pad], axis=1)], axis=0), path)


def sheets(icons):
    panel = [n for n in icons if not n.startswith("shop_")]
    sheet(icons, panel, 48, [WHITE, HILITE, SHOP_BG, ROOM], os.path.join(OUT, "sheet_panel.png"))
    shop_ = [n for n in icons if n.startswith("shop_")]
    sheet(icons, shop_, 104, [SHOP_SEL, SHOP_BG], os.path.join(OUT, "sheet_shop.png"), k=2)


os.makedirs(OUT, exist_ok=True)
PREVIEW = os.environ.get("PREVIEW")  # a folder: render ONLY's icons at 3x there and stop
only = os.environ.get("ONLY", "").split(",") if os.environ.get("ONLY") else None
icons = {}
for name in ICONS:
    variants, elev = SIZES[name]
    for suffix, box, ow_px in variants:
        key = name + suffix
        fn = os.path.join(OUT, f"ui_{key}.png")
        if only and name not in only and os.path.exists(fn):
            icons[key] = tk.load_rgba(fn)
            continue
        if PREVIEW:  # a close look at a builder: 3x the box, written to the scratch folder only
            tk.save_rgba(render_icon(name, (box[0] * 3, box[1] * 3), ow_px * 2, elev), os.path.join(PREVIEW, f"{key}.png"))
            continue
        icons[key] = render_icon(name, box, ow_px, elev)
        tk.save_rgba(icons[key], fn)
        print("ICON", key, "box", tuple(int(v) for v in (lambda b: (b[3] - b[2], b[1] - b[0]))(alpha_box(icons[key]))))
if PREVIEW:
    sys.exit(0)
for fn in os.listdir(OUT):  # drop renders of retired variants (the coin "more", the list's _sm)
    if fn.startswith("ui_") and fn.endswith(".png") and fn[3:-4] not in icons:
        os.remove(os.path.join(OUT, fn))
for fn in ("sheet_1x3x.png", "sheet_list.png"):
    if os.path.exists(os.path.join(OUT, fn)):
        os.remove(os.path.join(OUT, fn))
sheets(icons)
with open(os.path.join(OUT, "ui_stage7_frames.json"), "w") as f:
    json.dump({"name": "ui", "anchor": [CANVAS / 2, CANVAS / 2],
               "frames": {k: f"ui_{k}.png" for k in icons}}, f, indent=2)
print("DONE ->", OUT)
