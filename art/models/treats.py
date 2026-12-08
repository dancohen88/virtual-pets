"""Art for giving bought treats (Stage 7, GitHub issue #21; docs/design.md Shop > "Giving a bought
treat"): the three shop treats small enough to lie on the floor and fly, and the treat tin that opens
in the middle of a dimmed room. Shared by both pets. (The favourite's excited action is per pet:
art/models/excited.py.)

Run from the project root:
    blender --background --factory-startup --python art/models/treats.py
    PREVIEW=<folder> blender ...   # everything at 3x into that folder only, nothing written here

Outputs in art/models/renders/treats/:
  treats_props_frames.json  the pack's "props" group: props/treat_cheese, props/treat_jerky,
            props/treat_cookie. Each ~20-22 px on a 32 x 32 canvas anchored at its centre (the firmware
            spins them about it in flight), lit and inked like props/biscuit (art/models/props.py) and
            seen from the same camera, so they sit on the floor beside it as one family. Redrawn for
            the size, not shrunk from the shop pictures (art/models/ui_icons_stage7.py): three flat holes
            and a notch instead of eight cut holes, two grain streaks instead of four, four peanuts not six.
  treats_tin_frames.json    the pack's "ui" group: ui/tin, the open tin body (304 x 116), and
            ui/tin_lid, the lifted lid (290 x 24), each centred on one 320 x 128 canvas anchored at
            its centre, in the UI's ink and key light as the shop icons are. Points ui/@tin_in0 and
            ui/@tin_in1: the corners of the widest stretch of clear cream lining at least 72 px tall
            (a picture and its count), measured from a render with the lining keyed green: 272 x 72,
            so four cells fit at 68 px apart (74 would need 296, wider than a tin that fits the
            320 px screen with its walls).
  Review page: art/models/treat_review.py.

Techniques used (names worth looking up):
  * sweep along a path (a generalised lathe) - the tin is one profile (foot, wall, rolled rim, the
            lining down the inside) swept round a rounded rectangle, so the wall, the rim and the
            inside are one mesh with a material per stretch of the profile
  * constructive solid geometry (boolean difference) - the cheese's holes, as on the shop picture
  * orthographic camera - the tin is a UI panel: no perspective, so its sides stay parallel and the
            firmware's grid of cells lines up with its inside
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

PREVIEW = os.environ.get("PREVIEW")
OUT = PREVIEW or os.path.join(HERE, "renders", "treats")
K = 3 if PREVIEW else 1   # PREVIEW renders everything 3x bigger for a close look

# ------------------------------------------------------------------ the floor treats
# The biscuit's camera, light and ink (art/models/props.py).
P_CAM = (0.0, -9.0, 4.2)
P_KEY = (3.0, -8.5, 7.5)
P_CANVAS = 32
# name -> (box it must fit (w, h) in px, ink width in model units)
TREATS = {"treat_cheese": ((22, 18), 0.17), "treat_jerky": ((24, 15), 0.16), "treat_cookie": ((20, 19), 0.19)}


def wedge_bm(tri, d):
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
    return bm


def cheese(ink, ow):
    """A chunky cheese wedge, the shop picture's yellow and orange, with three holes big enough
    to survive at 20 px: one bites a notch out of the slanted top edge (the cartoon cue), one sits
    on the front face and one on the rind end. Stood up facing the camera like the biscuit."""
    yel = tk.toon("Cheese", (1.0, 0.84, 0.28), shade=(0.90, 0.64, 0.52), bands=(0.0, 0.32, 0.82))
    rind = tk.toon("CheeseRind", (0.99, 0.72, 0.22), shade=(0.88, 0.60, 0.52))
    hole = tk.toon("CheeseHole", (0.86, 0.48, 0.10), shade=(0.80, 0.60, 0.62), bands=(0.0, 0.5, 0.95))
    bm = wedge_bm([(-1.0, -0.55), (0.95, -0.55), (0.95, 0.75)], 0.62)
    me = bpy.data.meshes.new("CheeseTmp")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(yel)
    me.materials.append(rind)
    body = bpy.data.objects.new("CheeseTmp", me)
    tk.scene().collection.objects.link(body)
    cutters = []
    for k, (x, y, z, r) in enumerate([(-0.18, -0.30, 0.20, 0.36),   # bites the top edge
                                      (0.98, 0.15, 0.30, 0.28)]):   # on the rind end
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=r, location=(x, y, z))
        c = bpy.context.active_object
        c.name = f"CheeseHole{k}"
        c.data.materials.append(hole)
        mod = body.modifiers.new(f"Hole{k}", "BOOLEAN")
        mod.operation, mod.object, mod.solver = "DIFFERENCE", c, "EXACT"
        cutters.append(c)
    dg = bpy.context.evaluated_depsgraph_get()
    mats = [m.original for m in body.evaluated_get(dg).data.materials]
    bm = bmesh.new()
    bm.from_object(body, dg)
    for c in cutters:
        bpy.data.objects.remove(c, do_unlink=True)
    bpy.data.objects.remove(body, do_unlink=True)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined("Cheese", bm, mats, (0, 0, 0), ink, ow, subsurf=0)
    bm.free()
    for p in obs[0].data.polygons:
        p.use_smooth = False
    # Holes on the front face drawn as flat dark-orange dents (a cut hole is mostly lit yellow at
    # 20 px, so it vanished): two, big enough to be 3-4 px across.
    dent = tk.flat("CheeseDent", (0.88, 0.50, 0.10))
    for k, (x, z, r) in enumerate([(0.42, -0.18, 0.21), (-0.24, -0.34, 0.14), (0.66, 0.36, 0.11)]):
        obs.append(tk.blob(f"Cheese.Dent{k}", (x, -0.625, z), (r, 0.01, r), dent, segs=(20, 6), subsurf=0))
    bpy.context.view_layer.update()
    m = Euler((math.radians(4), 0, math.radians(-34))).to_matrix().to_4x4()
    for ob in obs:  # turned about the world origin (the dents sit off their own origins)
        ob.matrix_world = m @ ob.matrix_world


def ribbon(name, path, left, right, thick, mat, ink, ow, skew=(0.0, 0.0), normal=(0, -1, 0), around=16):
    """A flat strip along `path` (as art/models/ui_icons_stage7.py's jerky): ragged edges, torn ends."""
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
    obs = props.outlined(name, bm, [mat], (0, 0, 0), ink, ow, subsurf=1)
    bm.free()
    return obs


def jerky(ink, ow):
    """A strip of chicken jerky, the shop picture's reddish brown: wider for its length than the
    shop's (at 22 px a long thin strip is a twig), a bend in it, ragged edges, slanted torn ends and
    two pale grain streaks. Dark and ragged where the biscuit is pale and smooth."""
    meat = tk.toon("Jerky", (0.68, 0.32, 0.18), shade=(0.70, 0.56, 0.66), bands=(0.0, 0.30, 0.80))
    streak = tk.toon("JerkyGrain", (0.93, 0.64, 0.44), shade=(0.80, 0.70, 0.72))
    n = 13
    rng = np.random.default_rng(7)
    path, left, right = [], [], []

    def mid(u):
        return 0.22 * math.sin(u * 2.6)

    for i in range(n):
        u = -1 + 2 * i / (n - 1)
        path.append((u * 1.0, 0, mid(u)))
        left.append(0.36 + rng.uniform(-0.06, 0.04) + 0.04 * math.sin(u * 7))
        right.append(0.36 + rng.uniform(-0.06, 0.04) + 0.04 * math.cos(u * 6))
    ribbon("Jerky", path, left, right, 0.12, meat, ink, ow, skew=(0.20, -0.16))
    for k, (off, a, b, w) in enumerate([(0.11, -0.78, 0.30, 0.06), (-0.12, -0.20, 0.78, 0.055)]):
        pts = []
        for i in range(10):
            u = a + (b - a) * i / 9
            pts.append(Vector((u, -0.075, mid(u) + off + 0.03 * math.sin(u * 7 + k))))
        props.tube(f"Jerky.Grain{k}", pts, [w * math.sin(math.pi * (0.1 + 0.8 * i / 9)) for i in range(10)],
                   streak, None, 0, around=6)
    bpy.context.view_layer.update()
    for ob in bpy.data.objects:
        if ob.parent is None and ob.type == "MESH":
            ob.matrix_world = Matrix.Rotation(math.radians(-18), 4, "Y") @ ob.matrix_world


def cookie(ink, ow):
    """A round peanut cookie, the shop picture's golden brown a step deeper (the biscuit is a pale
    tan), tipped up to face the camera so it reads round, with four big pale peanut halves."""
    dough = tk.toon("Cookie", (0.86, 0.54, 0.24), shade=(0.74, 0.58, 0.62), bands=(0.0, 0.30, 0.84))
    nut = tk.toon("Peanut", (1.0, 0.92, 0.70), shade=(0.84, 0.70, 0.62))
    tk.blob("Cookie", (0, 0, 0), (1.0, 1.0, 0.30), dough, outline=ink, outline_width=ow)
    for k, (x, y, a) in enumerate([(-0.40, -0.30, 0.5), (0.38, -0.36, -0.6), (0.05, 0.38, 1.3), (0.52, 0.30, 0.2)]):
        z = 0.30 * math.sqrt(max(0.0, 1 - x * x - y * y)) + 0.02
        tk.blob(f"Cookie.Nut{k}", (x, y, z), (0.25, 0.17, 0.10), nut, rot=(0, 0, a), outline=ink,
                outline_width=ow * 0.75, segs=(24, 12))
    bpy.context.view_layer.update()
    for ob in bpy.data.objects:
        if ob.parent is None and ob.type == "MESH":
            ob.matrix_world = Matrix.Rotation(math.radians(62), 4, "X") @ ob.matrix_world


BUILDERS = {"treat_cheese": cheese, "treat_jerky": jerky, "treat_cookie": cookie}


def alpha_box(px):
    ys, xs = np.where(px[..., 3] >= 0.5)
    return ys.min(), ys.max() + 1, xs.min(), xs.max() + 1


def centre_on(px, W, H):
    """Shift the drawn pixels to the middle of a W x H canvas (whole pixels, no resampling)."""
    y0, y1, x0, x1 = alpha_box(px)
    out = np.zeros((H, W, 4), dtype=np.float32)
    h, w = y1 - y0, x1 - x0
    oy, ox = (H - h) // 2, (W - w) // 2
    out[oy:oy + h, ox:ox + w] = px[y0:y1, x0:x1]
    return out


def render_treat(name):
    box, ow = TREATS[name]
    box = (box[0] * K, box[1] * K)
    tk.clear_scene()
    tk.setup_stage(P_CAM, (0, 0, 0), key_loc=P_KEY)
    BUILDERS[name](tk.ink(), ow)
    W = P_CANVAS * K
    tmp = os.path.join(OUT, "_fit.png")
    cam = tk.scene().camera
    for _ in range(4):  # coarse: scale the lens until it fills the box
        y0, y1, x0, x1 = alpha_box(tk.load_rgba(tk.render(tmp, W, W, samples=1)))
        cam.data.lens *= min(box[0] / (x1 - x0), box[1] / (y1 - y0))
    best, step, last = None, 0.02, 0
    for _ in range(20):  # fine: nudge until it fills the box exactly on one side
        px = tk.load_rgba(tk.render(tmp, W, W))
        y0, y1, x0, x1 = alpha_box(px)
        bw, bh = x1 - x0, y1 - y0
        fits = bw <= box[0] and bh <= box[1]
        if fits and (best is None or max(bw / box[0], bh / box[1]) > best[0]):
            best = (max(bw / box[0], bh / box[1]), px)
        if fits and (bw == box[0] or bh == box[1]):
            break
        d = -1 if not fits else 1  # -1: shorter lens, smaller
        if last and d != last:
            step /= 2
        last = d
        cam.data.lens *= 1 + d * step
    os.remove(tmp)
    px = best[1] if best else px
    return centre_on(px, W, W)


# ------------------------------------------------------------------ the treat tin
UI_INK = (48 / 255, 52 / 255, 74 / 255)   # the UI's ink (art/models/ui.py)
UI_KEY = (3.0, -8.5, 7.5)
TIN_CANVAS = (320, 128)
TIN_BOX = (306, 118)    # the body; its inside is measured and printed (INSIDE) for the firmware's cells
LID_BOX = (290, 24)
INSIDE_H = 72           # a cell: the ~52 px picture and its count under it
TIN_ELEV = 66           # looking down into it: the inside shows big and the front wall is a band
LID_SHRINK = 0.95      # the lid drawn a touch narrower than the tin: lifted, it sits back
LID_ELEV = 6            # the lid lifted and seen almost edge on, a bar above the tin
HX, HY, R = 1.60, 0.55, 0.30     # the tin's rounded-rectangle footprint: half sizes, corner radius
TIN_H = 0.42
ENAMEL = (0.86, 0.25, 0.25)
GOLD = (0.98, 0.76, 0.28)
CREAM = (1.0, 0.95, 0.83)


def rounded_rect(hx, hy, r, per_corner=10):
    """Points round a rounded rectangle (counter-clockwise from +X) with their outward normals."""
    pts = []
    for cx, cy, a0 in ((hx - r, hy - r, 0), (-hx + r, hy - r, 90), (-hx + r, -hy + r, 180), (hx - r, -hy + r, 270)):
        for k in range(per_corner + 1):
            a = math.radians(a0 + 90 * k / per_corner)
            n = Vector((math.cos(a), math.sin(a), 0))
            pts.append((Vector((cx, cy, 0)) + n * r, n))
    return pts


def sweep(name, path, profile, seg_mats, mats, ink, ow, cap=True, subsurf=0):
    """Sweep a profile [(out, z)] (out: along the path's outward normal) round a closed path; each
    profile segment takes seg_mats[i]. cap closes the last ring with a flat face (the tin's floor)."""
    bm = bmesh.new()
    rings = [[bm.verts.new(p + n * o + Vector((0, 0, z))) for p, n in path] for o, z in profile]
    m = len(path)
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        for k in range(m):
            j = (k + 1) % m
            f = bm.faces.new((a[k], a[j], b[j], b[k]))
            f.material_index = seg_mats[i]
    if cap:
        f = bm.faces.new(rings[-1])
        f.material_index = seg_mats[-1]
        f0 = bm.faces.new(rings[0][::-1])
        f0.material_index = seg_mats[0]
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, mats, (0, 0, 0), ink, ow, subsurf=subsurf)
    bm.free()
    for p in obs[0].data.polygons:
        p.use_smooth = True
    return obs


def ui_ink():
    return bpy.data.materials.get("UIInk") or tk.ink("UIInk", UI_INK)


def tin_mats():
    enamel = tk.toon("TinEnamel", ENAMEL, shade=(0.74, 0.62, 0.74), bands=(0.0, 0.30, 0.86))
    gold = tk.toon("TinGold", GOLD, shade=(0.84, 0.64, 0.58), bands=(0.0, 0.30, 0.80))
    # The lining stays light in every band: the firmware draws the treats and counts on it.
    cream = tk.toon("TinCream", CREAM, shade=(0.94, 0.90, 0.89), hi=1.0, bands=(0.0, 0.22, 0.99))
    if MASK:  # a second render with the lining keyed green, to measure the inside
        cream = tk.flat("TinMask", (0.0, 1.0, 0.0))
    return enamel, gold, cream


MASK = False


def widest_rect(m, min_h):
    """The widest axis-aligned rectangle at least min_h tall that is all True in a 2-D mask (rows
    top first): (y0, x0, y1, x1), exclusive ends. The cells sit along the tin's middle, where its
    rounded ends leave the most room, so width matters more than area."""
    h = np.zeros(m.shape[1], dtype=int)
    best = (0, None)
    for y in range(m.shape[0]):
        h = np.where(m[y], h + 1, 0)
        ok = np.concatenate([[False], h >= min_h, [False]])
        d = np.diff(ok.astype(int))
        for x0, x1 in zip(np.where(d == 1)[0], np.where(d == -1)[0]):
            if x1 - x0 > best[0]:
                best = (x1 - x0, (y - min_h + 1, int(x0), y + 1, int(x1)))
    return best[1]


def tin(ow):
    """The open tin: red enamel walls with a gold rolled rim and a gold foot band, lined in cream
    (the walls' insides and the floor), a cream label on the front with a little bone on it (it
    holds treats), and a white gleam down the front left."""
    enamel, gold, cream = tin_mats()
    ink = ui_ink()
    path = rounded_rect(HX, HY, R)
    t = 0.035   # wall thickness
    # (out, z): the foot, the wall up to the rim, the rolled rim (gold) and the lining down to the floor
    prof = [(-0.02, 0.0), (0.02, 0.02), (0.02, 0.07),          # foot band
            (0.0, 0.09), (0.0, TIN_H - 0.04),                     # wall
            (0.015, TIN_H - 0.02), (0.025, TIN_H + 0.005), (0.015, TIN_H + 0.03), (-0.015, TIN_H + 0.04),
            (-t - 0.005, TIN_H + 0.015), (-t, TIN_H - 0.02),         # the rim rolls over
            (-t, 0.14), (-t - 0.03, 0.10), (-t - 0.06, 0.095)]    # the lining down to the floor
    segs = [1, 1, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2]
    sweep("Tin", path, prof, segs, [enamel, gold, cream], ink, ow)
    # The label: a cream oval on the front wall with a small bone in the biscuit's tan.
    lab = tk.toon("TinLabel", CREAM, shade=(0.90, 0.84, 0.86), hi=1.02)
    zc = 0.20
    tk.blob("Tin.Label", (0.0, -HY - 0.005, zc), (0.40, 0.02, 0.11), lab, outline=ink, outline_width=ow * 0.7,
            segs=(48, 12))
    bone = tk.toon("TinBone", (0.90, 0.62, 0.32), shade=(0.80, 0.66, 0.66))
    props.biscuit("Tin.Bone", (0.0, -HY - 0.03, zc), 0.25, bone, tk.flat("TinBoneDot", (0.62, 0.40, 0.20)), ink,
                  ow * 0.55)
    for x in (-0.95, 0.95):  # two gold studs either side of the label
        tk.blob(f"Tin.Stud{x:+.1f}", (x, -HY - 0.01, zc), (0.05, 0.02, 0.05), gold, outline=ink,
                outline_width=ow * 0.6, segs=(16, 8))
    gleam = tk.flat("TinGleam", (1.0, 0.92, 0.90))
    tk.blob("Tin.Gleam", (-1.22, -HY - 0.012, 0.24), (0.035, 0.015, 0.10), gleam, segs=(16, 8), subsurf=1)
    tk.blob("Tin.Gleam2", (-1.10, -HY - 0.012, 0.30), (0.018, 0.012, 0.035), gleam, segs=(12, 6), subsurf=1)


def lid(ow):
    """The lid, lifted: a shallow red dome with a gold rim round its edge and a gold knob-free top
    (a plain red band: the firmware can letter "TREAT TIN" on it), a gleam at the left."""
    enamel, gold, cream = tin_mats()
    ink = ui_ink()
    k = LID_SHRINK
    path = rounded_rect(HX * k, HY * k, R * k)
    prof = [(-0.02, -0.025), (0.015, -0.02), (0.022, 0.0), (0.015, 0.02), (0.0, 0.028),   # gold lip
            (0.0, 0.07)] + [(-0.24 * (1 - math.cos(math.pi / 2 * i / 6)), 0.07 + 0.05 * math.sin(math.pi / 2 * i / 6))
                            for i in range(1, 7)]
    segs = [1, 1, 1, 1, 0] + [0] * 7
    sweep("Lid", path, prof, segs, [enamel, gold, cream], ink, ow)
    gleam = tk.flat("TinGleam", (1.0, 0.92, 0.90))
    tk.blob("Lid.Gleam", (-1.15 * LID_SHRINK, -HY * LID_SHRINK - 0.01, 0.05), (0.10, 0.012, 0.012), gleam, segs=(16, 8), subsurf=1)


def ui_stage(elev):
    tk.clear_scene()
    e = math.radians(elev)
    tk.setup_stage((0, -10 * math.cos(e), 10 * math.sin(e)), (0, 0, 0.2), key_loc=UI_KEY)
    cam = tk.scene().camera.data
    cam.type = "ORTHO"
    cam.ortho_scale = 3.6


def render_ui(builder, elev, box, ow_px, scale=None):
    """Render a builder on the orthographic UI camera, fitted so it fills `box` on one side (or at
    a given ortho scale), ink ow_px wide. Returns (pixels, ortho scale)."""
    W, H = TIN_CANVAS[0] * K, TIN_CANVAS[1] * K
    box = (box[0] * K, box[1] * K)
    tmp = os.path.join(OUT, "_fit.png")
    if scale is None:
        ui_stage(elev)
        builder(0.03)
        for _ in range(4):
            y0, y1, x0, x1 = alpha_box(tk.load_rgba(tk.render(tmp, W, H, samples=1)))
            tk.scene().camera.data.ortho_scale *= max((x1 - x0) / box[0], (y1 - y0) / box[1])
        scale = tk.scene().camera.data.ortho_scale
    ui_stage(elev)
    tk.scene().camera.data.ortho_scale = scale
    builder(ow_px * K * scale / W)
    px = tk.load_rgba(tk.render(tmp, W, H))
    os.remove(tmp)
    px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
    px[px[..., 3] == 0] = 0.0
    return centre_on(px, W, H), scale


# ------------------------------------------------------------------ run
os.makedirs(OUT, exist_ok=True)
treats = {name: render_treat(name) for name in TREATS}
tin_px, tin_scale = render_ui(tin, TIN_ELEV, TIN_BOX, 2.0)
lid_px, _ = render_ui(lid, LID_ELEV, LID_BOX, 2.0, scale=tin_scale)
MASK = True
mask_px, _ = render_ui(tin, TIN_ELEV, TIN_BOX, 2.0, scale=tin_scale)
MASK = False
green = (mask_px[..., 1] > 0.8) & (mask_px[..., 0] < 0.3) & (mask_px[..., 2] < 0.3) & (mask_px[..., 3] > 0)
gy0, gx0, gy1, gx1 = widest_rect(green[::-1], INSIDE_H * K)   # rows flipped: Blender images are bottom row first
INSIDE = [[float(gx0 / K), float(gy0 / K)], [float(gx1 / K), float(gy1 / K)]]  # canvas pixels, top-left and bottom-right (exclusive)
cx, cy = TIN_CANVAS[0] / 2, TIN_CANVAS[1] / 2
print("INSIDE", INSIDE, "from the anchor", [[x - cx, y - cy] for x, y in INSIDE],
      "size", (gx1 - gx0) / K, "x", (gy1 - gy0) / K)
for name, px in treats.items():
    tk.save_rgba(px, os.path.join(OUT, f"props_{name}.png"))
    y0, y1, x0, x1 = alpha_box(px)
    print("TREAT", name, x1 - x0, "x", y1 - y0)
for name, px in (("tin", tin_px), ("tin_lid", lid_px)):
    tk.save_rgba(px, os.path.join(OUT, f"ui_{name}.png"))
    y0, y1, x0, x1 = alpha_box(px)
    print("UI", name, x1 - x0, "x", y1 - y0)
if not PREVIEW:
    with open(os.path.join(OUT, "treats_props_frames.json"), "w") as f:
        json.dump({"name": "props", "anchor": [P_CANVAS / 2, P_CANVAS / 2],
                   "frames": {n: f"props_{n}.png" for n in TREATS}}, f, indent=2)
    with open(os.path.join(OUT, "treats_tin_frames.json"), "w") as f:
        # points: the biggest rectangle of clear lining, for laying out the cells (ui/@tin_in0, ui/@tin_in1)
        json.dump({"name": "ui", "anchor": [TIN_CANVAS[0] / 2, TIN_CANVAS[1] / 2],
                   "frames": {"tin": "ui_tin.png", "tin_lid": "ui_tin_lid.png"},
                   "points": {"tin_in0": INSIDE[0], "tin_in1": INSIDE[1]}}, f, indent=2)
print("DONE ->", OUT)
