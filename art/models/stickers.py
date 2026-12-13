"""Award stickers (Stage 7, docs/design.md "Awards book"): 24 die-cut stickers of each pet, in the
order of firmware Awards.h (the save order), plus the sticker album the earned one flies into.

Run from the project root, once per pet (and once for the album, which both pets share):
    blender --background --factory-startup --python art/models/stickers.py -- husky
    blender --background --factory-startup --python art/models/stickers.py -- sausage_dog
    blender --background --factory-startup --python art/models/stickers.py -- album
Add `--only 3,12` to re-render a few stickers while working on them (the rest are kept).

Each pet's stickers are posed from its own finished model (renders/<pet>/<pet>.blend, saved by its
script), so they are the same pet as its frames; nothing is saved back. Outputs, in
renders/stickers/<pet>/: sticker_<i>_big.png (~150 px: the book's featured sticker and the earn
moment), sticker_<i>_thumb.png (~44 px: the book's thumbnails), both centred on their canvas (the
anchor); <pet>_stickers_big_frames.json and <pet>_stickers_thumb_frames.json for the pack (group
"sticker": "sticker/<i>_big", "sticker/<i>_thumb");
and contact sheets at 1x and 3x on the book's dark page and on white.

Techniques used (names worth looking up):
  * die-cut sticker     - the art's silhouette is closed (morphological closing: dilate then erode)
                          so loose bits join into one shape, holes filled, then grown by a white
                          rim and a thin dark line: one clean alpha mask, which the firmware can
                          also draw flat grey for a slot not yet earned
  * render at final size - each size is its own render, framed for that size (a thumbnail may
                          crop closer or drop small details), never a scaled-down copy
  * ink in pixels       - the inverted-hull shells are world-sized, so a Displace modifier
                          pushes them out (or in) until the ink is about the same number of
                          pixels at every framing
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
from lib import egg as eggs  # noqa: E402
from lib import props  # noqa: E402
from lib import rig  # noqa: E402
from lib import toon as tk  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["husky"]
PET = ARGS[0]
ONLY = None
if "--only" in ARGS:
    ONLY = {int(s) for s in ARGS[ARGS.index("--only") + 1].split(",")}
OUT = os.path.join(HERE, "renders", "stickers", PET)

# Final sizes. BIG: the canvas, the box the art is fitted into, the white rim and the dark line
# round it (both in pixels from the art's closed silhouette). The rim is about 4 px at the big
# size (docs/design.md), the line one to two; the thumbnail's are scaled to stay visible at 1x.
SIZES = {"big": dict(canvas=156, box=138, rim=4.0, line=5.6, close=7, ink=2.3),
         "thumb": dict(canvas=48, box=37, rim=2.0, line=3.2, close=3, ink=1.25)}
NAMES = ["Hello, world", "First breakfast", "Rub-a-dub", "Sweet dreams", "Nice catch", "Found the spot",
         "Breakfast club", "Squeaky clean", "Early to bed", "Best friends", "Perfect balance", "Old pals",
         "Ball chaser", "First squeak", "Squeak-a-thon", "Tug of war", "Tug champion", "Collector",
         "Bonk!", "Snack ninja", "Roly-poly", "Splash zone", "Grumpy pants", "Feeling better"]
PAGE_DARK = (0x1d / 255, 0x1b / 255, 0x2b / 255)  # the book page's background (the mockup's)


# ---------------------------------------------------------------- scene helpers
class Made:
    """Collects the objects a sticker adds, so they can all be removed after it."""

    def __init__(self):
        self.before = set()

    def __enter__(self):
        self.before = {o.name for o in bpy.data.objects}
        return self

    def __exit__(self, *exc):
        for o in list(bpy.data.objects):
            if o.name not in self.before:
                bpy.data.objects.remove(o, do_unlink=True)


def objs(prefix):
    """An object and its ink shell (and anything else named prefix.*), as a list."""
    return [o for o in bpy.data.objects if o.name == prefix or o.name.startswith(prefix + ".")]


def visible_meshes():
    return [o for o in bpy.data.objects if o.type == "MESH" and not o.hide_render]


def world_box(obs):
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for o in obs:
        ev = o.evaluated_get(dg)
        pts += [ev.matrix_world @ Vector(c) for c in ev.bound_box]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    return lo, hi


def alpha_box(px, cut=0.5):
    ys, xs = np.where(px[..., 3] >= cut)
    return (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1) if len(ys) else None


# ---------------------------------------------------------------- camera and ink
def sticker_camera():
    sc = tk.scene()
    cam = bpy.data.objects.get("StickerCam")
    if cam is None:
        data = bpy.data.cameras.new("StickerCam")
        cam = bpy.data.objects.new("StickerCam", data)
        sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.sensor_fit = "AUTO"
    cam.data.clip_start, cam.data.clip_end = 0.05, 200
    return cam


def aim(cam, target, az, el, dist, roll=0.0):
    """Camera `dist` from target, at azimuth az (degrees round from +X, toward -Y negative) and
    elevation el, looking at it, turned `roll` degrees in the picture plane."""
    a, e = math.radians(az), math.radians(el)
    d = Vector((math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)))
    cam.location = Vector(target) + d * dist
    q = (-d).to_track_quat("-Z", "Y")
    cam.rotation_mode = "QUATERNION"
    cam.rotation_quaternion = q @ Euler((0, 0, math.radians(roll))).to_quaternion()
    bpy.context.view_layer.update()


INK_MOD = "StickerInk"


def set_ink(extra):
    """Push every visible ink shell out by `extra` world units (in, if negative) along its normals."""
    for o in bpy.data.objects:
        if o.type != "MESH" or not o.name.endswith(".Outline"):
            continue
        m = o.modifiers.get(INK_MOD)
        if m is None:
            m = o.modifiers.new(INK_MOD, "DISPLACE")
            m.direction, m.mid_level = "NORMAL", 0.0
        m.strength = -extra  # the shells' faces are flipped, so their normals point inward


def fit_and_render(path, view, size):
    """Frame the visible objects from `view` (az, el, roll, lens) so their drawn pixels fill
    size["box"], centred on the canvas, with the ink about size["ink"] px; render to path."""
    s = SIZES[size]
    W = s["canvas"]
    cam = sticker_camera()
    lo, hi = world_box(visible_meshes())
    target = Vector(view.get("target", (lo + hi) / 2))
    radius = (hi - lo).length / 2
    lens = view.get("lens", 70)
    cam.data.lens = lens
    cam.data.shift_x = cam.data.shift_y = 0.0
    dist = view.get("dist", radius * 2.0 * lens / 36.0 * 1.3)
    aim(cam, target, view.get("az", -30), view.get("el", 15), dist, view.get("roll", 0.0))
    tmp = os.path.join(OUT, "_fit.png")
    base_w = view.get("base_ink", 0.035)
    for it in range(6):
        if it in (2, 4):  # ink sized for the framing found so far: px per world unit at the target
            ppu = W * cam.data.lens / (36.0 * dist)
            set_ink(max(-0.4 * base_w, s["ink"] * view.get("ink", 1.0) / ppu - base_w))
        px = tk.load_rgba(tk.render(tmp, W, W, samples=1))
        y0, y1, x0, x1 = alpha_box(px)
        bw, bh = x1 - x0, y1 - y0
        k = min(s["box"] / bw, s["box"] / bh)
        uc, vc = (x0 + x1) / 2 / W, (y0 + y1) / 2 / W  # rows are bottom first: v is up
        cam.data.shift_x = k * (uc + cam.data.shift_x - 0.5)
        cam.data.shift_y = k * (vc + cam.data.shift_y - 0.5)
        cam.data.lens *= k
    os.remove(tmp)
    tk.render(path, W, W)
    set_ink(0.0)
    return tk.load_rgba(path)


# ---------------------------------------------------------------- die-cut
def disk(r):
    n = int(math.ceil(r))
    return [(dy, dx) for dy in range(-n, n + 1) for dx in range(-n, n + 1) if dx * dx + dy * dy <= r * r + 1e-6]


def dilate(m, r):
    if r <= 0:
        return m.copy()
    n = int(math.ceil(r))
    p = np.pad(m, n)
    out = np.zeros_like(p)
    for dy, dx in disk(r):
        out |= np.roll(np.roll(p, dy, 0), dx, 1)
    return out[n:-n, n:-n]


def erode(m, r):
    return ~dilate(~m, r)


def fill_holes(m):
    """Everything not reachable from the border through empty pixels is inside."""
    out = np.zeros_like(m)
    out[0, :], out[-1, :], out[:, 0], out[:, -1] = ~m[0, :], ~m[-1, :], ~m[:, 0], ~m[:, -1]
    while True:
        grown = out | (dilate(out, 1) & ~m)
        if (grown == out).all():
            return ~out
        out = grown


def components(m):
    """Number of 8-connected shapes in a mask."""
    seen = np.zeros_like(m)
    n = 0
    for y, x in zip(*np.where(m)):
        if seen[y, x]:
            continue
        n += 1
        front = np.zeros_like(m)
        front[y, x] = True
        while True:
            grown = front | (dilate(front, 1.5) & m)
            if (grown == front).all():
                break
            front = grown
        seen |= front
    return n


def diecut(px, size, ink):
    """The finished sticker: the art over a white rim with a thin dark line round its closed
    silhouette. Returns (rgba, number of shapes before closing, after)."""
    s = SIZES[size]
    pad = int(s["line"]) + s["close"] + 2
    a = np.pad(px, ((pad, pad), (pad, pad), (0, 0)))
    m = a[..., 3] >= 0.5
    loose = components(m)
    r = s["close"]
    while True:
        shape = fill_holes(erode(dilate(m, r), r))
        if components(shape) == 1 or r > 3 * s["close"]:
            break
        r += 1
    rim, line = dilate(shape, s["rim"]), dilate(shape, s["line"])
    out = np.zeros_like(a)
    out[line] = (*ink, 1.0)
    out[rim] = (1.0, 1.0, 1.0, 1.0)
    al = a[..., 3:4]
    out[..., :3] = np.where(rim[..., None], a[..., :3] * al + out[..., :3] * (1 - al), out[..., :3])
    W = s["canvas"]
    y0, y1, x0, x1 = alpha_box(out)
    cy, cx = (y0 + y1) // 2, (x0 + x1) // 2
    out = out[cy - W // 2: cy - W // 2 + W, cx - W // 2: cx - W // 2 + W]
    out[..., 3] = (out[..., 3] >= 0.5).astype(np.float32)
    return out, loose, components(shape)


# ---------------------------------------------------------------- the pet
class Pet:
    """The loaded pet: its rig, its own parts (as its frames show them) and per-pet numbers."""

    def __init__(self, name):
        self.name = name
        self.arm = bpy.data.objects["Rig"]
        self.parts = [o for o in bpy.data.objects if o.type == "MESH" and o.parent == self.arm and not o.hide_render]
        self.extras = [o for o in bpy.data.objects if o.type == "MESH" and o.parent == self.arm and o.hide_render]
        husky = name == "husky"
        self.husky = husky
        self.ink_rgb = (0.16, 0.16, 0.22) if husky else (0.22, 0.13, 0.10)
        self.ink = bpy.data.materials["Ink"]
        self.rest = ({"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0, "Yawn": 0.0, "Plump": 0.0} if husky else
                     {"Breathe": 0.0, "Smug": 1.0, "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0, "Tongue": 0.0,
                      "Tummy": 0.0, "Legs": 0.0, "Snore": 0.0, "Yawn": 0.0})
        self.cam_az = -42.0 if husky else -60.0
        self.face_az = -22.0 if husky else -33.0   # where the head's face points (its yaw)
        self.hr3 = (0.78, 0.74, 0.70) if husky else tuple(0.865 * r for r in (0.70, 0.66, 0.62))  # head radii
        self.hr = self.hr3[0]                      # the unit props are sized in

    def reset(self):
        for o in bpy.data.objects:
            if o.type == "MESH":
                o.hide_render = o not in self.parts
        rig.pose(self.arm, keys=self.rest)

    def only(self, bones):
        """Show only the parts hanging off these bones (a close-up: the head and its ears)."""
        for o in self.parts:
            o.hide_render = o.parent_bone not in bones

    def face(self, eyes, mouth=None, yawn=0.5):
        """An expression on top of the sticker's pose (round 2: the builder asked for the sausage dog's
        faces to vary across the set, so thumbnails differ by face as well as by prop).
        eyes: smug (the sausage dog's half lids and cocked brow; the husky's usual wide eyes), wide,
        shut, half (heavy lids), wink (the near eye shut). mouth: None (as posed), tongue (lolling
        out), open (an open mouth: the husky's Yawn, the sausage dog's SnoreMouth), closed."""
        husky = self.husky
        keys = {"smug": {} if husky else {"Smug": 1.0, "BrowRaise": 1.0, "Blink": 0.0},
                "wide": {"Blink": 0.0} if husky else {"Smug": 0.0, "BrowRaise": 0.0, "Blink": 0.0},
                "shut": {"Blink": 1.0} if husky else {"Smug": 0.0, "BrowRaise": 0.0, "Blink": 1.0},
                "half": {"Blink": 0.42} if husky else {"Smug": 1.0, "BrowRaise": 0.0, "Blink": 0.0},
                "wink": {"Blink": 0.0} if husky else {"Smug": 0.0, "BrowRaise": 1.0, "Blink": 0.0}}[eyes]
        for k, v in keys.items():
            tk.set_key(k, v)
        if eyes == "wink":  # only the near eye's lid, lash line and glint: the R side faces the camera
            for n in ("Lid.R", "Lid.R.Outline", "Lash.R", "Lash.R.Outline", "Glint.R"):
                o = bpy.data.objects.get(n)
                if o is not None and o.data.shape_keys and "Blink" in o.data.shape_keys.key_blocks:
                    o.data.shape_keys.key_blocks["Blink"].value = 1.0
        if mouth == "tongue" and not husky:
            tk.set_key("Tongue", 1.0)
        elif mouth == "open":
            if husky:
                tk.set_key("Yawn", yawn)
            else:
                self.show(objs("SnoreMouth"))
                tk.set_key("Yawn", yawn)
                self.hide("Mouth")
        elif mouth == "closed" and husky:
            self.hide("Mouth", "Tongue")
        bpy.context.view_layer.update()

    def hide(self, *names):
        for n in names:
            for o in objs(n):
                o.hide_render = True

    def show(self, obs):
        for o in obs:
            o.hide_render = False

    def pose(self, rot=None, keys=None, loc=None):
        rig.pose(self.arm, rot, dict(self.rest, **(keys or {})), loc)

    def bone_point(self, bone, local=(0, 0, 0)):
        """A point in a posed bone's rest frame (e.g. a spot on the head), in world space."""
        pb = self.arm.pose.bones[bone]
        return self.arm.matrix_world @ pb.matrix @ pb.bone.matrix_local.inverted() @ Vector(local)

    def at(self, name):
        """A posed part's world centre (its object origin)."""
        return bpy.data.objects[name].matrix_world.translation.copy()


HEAD = {"head", "ear.L", "ear.R"}


def mat(name, colour, **kw):
    return bpy.data.materials.get(name) or tk.toon(name, colour, **kw)


def flatmat(name, colour):
    return bpy.data.materials.get(name) or tk.flat(name, colour)


# ---------------------------------------------------------------- building blocks
W0 = 0.035  # ink shell width for everything added here, as the pets' own


class View:
    """A sticker's camera direction (az, el in degrees, as aim()) and the screen axes it gives,
    for placing props by where they should land in the picture: S(right, up, toward the camera)."""

    def __init__(self, az, el, roll=0.0, **extra):
        self.az, self.el, self.roll, self.extra = az, el, roll, extra
        a, e = math.radians(az), math.radians(el)
        self.toward = Vector((math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)))
        self.right = (-self.toward).cross(Vector((0, 0, 1))).normalized()
        self.up = self.right.cross(-self.toward).normalized()
        # Turns a shape built in the XZ plane facing -Y (like the UI icons) to face this camera.
        self.R = Euler((0, 0, a + math.pi / 2)).to_matrix() @ Euler((-e, 0, 0)).to_matrix()

    def S(self, x, y, z=0.0):
        return self.right * x + self.up * y + self.toward * z

    def spec(self, **more):
        return dict(az=self.az, el=self.el, roll=self.roll, **self.extra, **more)


def group(obs, at, R=None, spin=0.0, name="Group"):
    """Parent objects built round the origin to an Empty, then put it at `at`, turned by matrix R
    (e.g. View.R: facing the camera) and spun `spin` degrees in its own picture plane."""
    root = bpy.data.objects.new(name, None)
    tk.scene().collection.objects.link(root)
    for o in obs:
        if o.parent is None:
            o.parent = root
    m = (R or Euler((0, 0, 0)).to_matrix()) @ Euler((0, math.radians(-spin), 0)).to_matrix()
    root.matrix_world = m.to_4x4()
    root.location = Vector(at)
    bpy.context.view_layer.update()
    return root


def made(fn, *a, **kw):
    return props._made(fn, *a, **kw)


def ball_obs(name, c, r, m, w=W0, **kw):
    return made(tk.blob, name, c, r if isinstance(r, tuple) else (r, r, r), m, outline=P_INK[0], outline_width=w, **kw)


P_INK = [None]  # the loaded pet's ink material


def puffy(name, outline, size, m, w=W0, depth=0.42, segs=64):
    """A cushion-like shape facing -Y whose rim follows outline(t) -> (x, z) (t in 0..2pi, about
    1 unit across), `size` across: the heart's method (props.heart) for any outline, e.g. stars."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=segs // 2, radius=1.0)
    k = size / 2
    for v in bm.verts:
        x, y, z = v.co
        rho = math.sqrt(x * x + y * y)
        t = math.atan2(x, y)
        hx, hz = outline(t % (2 * math.pi))
        b = rho ** 3
        hx = b * hx + (1 - b) * 0.45 * math.sin(t)
        hz = b * hz + (1 - b) * 0.45 * math.cos(t)
        v.co = Vector((hx * rho * k, -z * depth * k, hz * rho * k))
    bm.normal_update()
    obs = props.outlined(name, bm, [m], (0, 0, 0), P_INK[0], w, subsurf=1)
    bm.free()
    return obs


def star_outline(n, inner=0.45, turn=0.0):
    """A star with n points, as a polygon walked by angle (straight edges, sharp tips)."""
    verts = [((1.0 if i % 2 == 0 else inner), turn + i * math.pi / n) for i in range(2 * n)]
    pts = [(r * math.sin(a), r * math.cos(a)) for r, a in verts]

    def f(t):
        # the polygon edge crossed by the ray at angle t (angles measured as atan2(x, z))
        for i in range(2 * n):
            (x0, z0), (x1, z1) = pts[i], pts[(i + 1) % (2 * n)]
            a0 = math.atan2(x0, z0) % (2 * math.pi)
            a1 = math.atan2(x1, z1) % (2 * math.pi)
            span = (a1 - a0) % (2 * math.pi)
            d = (t - a0) % (2 * math.pi)
            if d <= span + 1e-9:
                dx, dz = math.sin(t), math.cos(t)  # ray direction; intersect with the edge
                ex, ez = x1 - x0, z1 - z0
                den = dx * ez - dz * ex
                s = (x0 * ez - z0 * ex) / den if abs(den) > 1e-9 else 1.0
                return dx * s, dz * s
        return math.sin(t), math.cos(t)
    return f


def sparkle(name, size, m=None, points=4, inner=0.32, w=W0):
    m = m or mat("St_sparkle", (1.0, 0.90, 0.36), shade=(0.95, 0.75, 0.55))
    return puffy(name, star_outline(points, inner), size, m, w, depth=0.3, segs=points * 16)


def slab(name, pts, depth, m, w=W0):
    """A flat shape facing -Y: the polygon pts [(x, z)] extruded `depth` (letters, a bolt)."""
    import bmesh
    bm = bmesh.new()
    front = [bm.verts.new((x, -depth / 2, z)) for x, z in pts]
    back = [bm.verts.new((x, depth / 2, z)) for x, z in pts]
    bm.faces.new(front[::-1])
    bm.faces.new(back)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((front[i], front[j], back[j], back[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, [m], (0, 0, 0), P_INK[0], w, subsurf=0)
    bm.free()
    return obs


def letter_z(name, h, m, w=W0):
    """A chunky Z, h tall."""
    t = 0.26
    pts = [(-0.5, 0.5), (0.5, 0.5), (0.5, 0.5 - t), (-0.5 + 0.62, -0.5 + t), (0.5, -0.5 + t), (0.5, -0.5),
           (-0.5, -0.5), (-0.5, -0.5 + t), (0.5 - 0.62, 0.5 - t), (-0.5, 0.5 - t)]
    return slab(name, [(x * h * 0.85, z * h) for x, z in pts], h * 0.22, m, w)


def bolt(name, h, m, w=W0):
    pts = [(0.10, 0.5), (-0.28, -0.04), (-0.02, -0.04), (-0.16, -0.5), (0.30, 0.10), (0.04, 0.10), (0.24, 0.5)]
    return slab(name, [(x * h, z * h) for x, z in pts], h * 0.16, m, w)


def lines(name, pts_list, r, m=None):
    """Ink strokes (speed lines, squeak lines): tubes with no ink of their own."""
    m = m or flatmat("St_stroke", P_INK_RGB[0])
    obs = []
    for k, pts in enumerate(pts_list):
        obs += props.tube(f"{name}{k}", [Vector(p) for p in pts], r, m, None, 0, around=8)
    return obs


P_INK_RGB = [(0.2, 0.2, 0.2)]


def burst_lines(name, centre, view, r0, r1, angles, width):
    """Short strokes radiating from a point in the picture plane (squeaks, impacts)."""
    c = Vector(centre)
    pts = []
    for a in angles:
        d = view.S(math.cos(math.radians(a)), math.sin(math.radians(a)))
        pts.append([c + d * r0, c + d * r1])
    return lines(name, pts, width)


def arc_pts(c, rad, a0, a1, view, n=10):
    c = Vector(c)
    return [c + view.S(rad * math.cos(math.radians(a0 + (a1 - a0) * i / n)), rad * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def heart(name, size, w=W0):
    return props.heart(name, (0, 0, 0), size, mat("Heart", (0.93, 0.24, 0.32)), P_INK[0], w,
                       glint_mat=flatmat("HeartGlint", (1, 0.93, 0.93)))


def bubble(name, r, w=W0):
    m = mat("St_bubble", (0.60, 0.82, 0.99), shade=(0.78, 0.82, 0.94), bands=(0.0, 0.18, 0.80))
    g = flatmat("St_glint", (1, 1, 1))
    obs = made(tk.blob, name, (0, 0, 0), (r, r, r), m, outline=P_INK[0], outline_width=w)
    obs += made(tk.blob, name + ".Shine", (-0.38 * r, -0.92 * r, 0.38 * r), (0.22 * r, 0.06 * r, 0.16 * r), g,
                rot=(0, 0.7, 0), segs=(16, 8), subsurf=1)
    return obs


def drop(name, r, m=None, w=W0):
    """A water drop, point up (turn it with group's spin to fly outward)."""
    m = m or mat("St_water", (0.48, 0.76, 0.98), shade=(0.70, 0.78, 0.94))
    g = flatmat("St_glint", (1, 1, 1))
    obs = made(tk.blob, name, (0, 0, 0), (r, r, r * 1.5), m, taper=0.85, outline=P_INK[0], outline_width=w)
    obs += made(tk.blob, name + ".Shine", (-0.35 * r, -0.85 * r, -0.2 * r), (0.15 * r, 0.05 * r, 0.25 * r), g,
                segs=(12, 6), subsurf=1)
    return obs


def cloud(name, size, m, w=W0, puffs=((-0.55, -0.1, 0.42), (0.0, 0.12, 0.55), (0.55, -0.05, 0.45), (0.25, -0.30, 0.38),
                                       (-0.25, -0.30, 0.40))):
    obs = []
    for k, (x, z, r) in enumerate(puffs):
        obs += made(tk.blob, f"{name}.{k}", (x * size, 0.0, z * size), (r * size, r * size * 0.7, r * size), m,
                    outline=P_INK[0], outline_width=w)
    return obs


def sweep(name, centre, radius, a0, a1, thick, m, w=W0, depth=0.8, steps=40, around=20, ink=True, pinch=0.75):
    """A tube swept along a circular arc in the XZ plane, swelling to `thick` in the middle and
    pinched at both ends (pinch=0: an even band): the UI's crescent moon (models/ui.py)."""
    import bmesh
    bm = bmesh.new()
    rings = []
    for i in range(steps + 1):
        u = i / steps
        a = a0 + (a1 - a0) * u
        r = thick * (math.sin(math.pi * u) ** pinch if pinch else 1.0)
        c = Vector((centre[0] + radius * math.cos(a), 0, centre[1] + radius * math.sin(a)))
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
    if len(rings[0]) > 1:  # an even band: cap the ends
        for ring in (rings[0], rings[-1]):
            bm.faces.new(ring)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs = props.outlined(name, bm, [m], (0, 0, 0), P_INK[0] if ink else None, w)
    bm.free()
    return obs


def moon(name, size, w=W0):
    m = mat("St_moon", (0.99, 0.82, 0.30), shade=(0.86, 0.66, 0.62))
    k = size / 2
    return sweep(name, (0.10 * k, -0.05 * k), 0.62 * k, math.radians(75), math.radians(330), 0.42 * k, m, w)


RAINBOW = [(0.93, 0.27, 0.30), (0.98, 0.58, 0.20), (0.99, 0.86, 0.28), (0.40, 0.80, 0.40), (0.30, 0.62, 0.95),
           (0.60, 0.42, 0.86)]


def rainbow(name, size, w=W0):
    """Six even bands in a half circle, `size` across, each with its own ink (lines between the
    colours), and a white cloud at each foot."""
    obs = []
    band = size / 2 * 0.075
    outer = size / 2 - band
    for k, c in enumerate(RAINBOW):
        r = outer - 2 * band * k
        obs += sweep(f"{name}.Band{k}", (0, 0), r, math.radians(0), math.radians(180), band, mat(f"St_rb{k}", c), w * 0.8,
                     depth=0.6, pinch=0, steps=48, around=12)
    white = mat("St_cloud", (0.99, 0.99, 1.0), shade=(0.80, 0.84, 0.95))
    mid = outer - band * 5
    for side in (1, -1):
        obs += [group(cloud(f"{name}.Cloud{side:+d}", size * 0.15, white, w), (side * mid, -size * 0.06, size * 0.02))]
    return obs


def sun(name, size, w=W0, rays=10):
    """A morning sun: a fat disc with stubby rays round it, facing -Y."""
    core = mat("St_sun", (1.0, 0.80, 0.24), shade=(0.96, 0.66, 0.50))
    ray = mat("St_sunray", (1.0, 0.60, 0.20), shade=(0.92, 0.62, 0.56))
    r = size / 2
    obs = made(tk.blob, f"{name}.Core", (0, 0, 0), (r * 0.66, r * 0.25, r * 0.66), core, outline=P_INK[0], outline_width=w)
    for k in range(rays):
        a = 2 * math.pi * k / rays
        c = Vector((math.cos(a), 0.12, math.sin(a))) * r * 0.80
        obs += made(tk.blob, f"{name}.Ray{k}", c, (r * 0.13, r * 0.10, r * 0.22), ray, taper=0.85,
                    rot=(0, math.pi / 2 - a, 0), outline=P_INK[0], outline_width=w)
    return obs


def duck(name, size, w=W0):
    """A rubber duck facing left (from models/ui.py, the bath icon's)."""
    yellow = mat("St_duck", (1.0, 0.84, 0.22), shade=(0.92, 0.64, 0.50))
    beak = mat("St_duckbeak", (0.98, 0.50, 0.18))
    eye = flatmat("St_duckeye", (0.12, 0.10, 0.14))
    k = size
    O = dict(outline=P_INK[0], outline_width=w)
    obs = made(tk.blob, f"{name}.Body", (0, 0, 0.16 * k), (0.42 * k, 0.30 * k, 0.24 * k), yellow, rot=(0, 0.25, 0), **O)
    obs += made(tk.blob, f"{name}.Tail", (0.36 * k, 0, 0.30 * k), (0.12 * k, 0.14 * k, 0.12 * k), yellow, **O)
    head = Vector((-0.16 * k, -0.04 * k, 0.56 * k))
    obs += made(tk.blob, f"{name}.Head", head, (0.24 * k,) * 3, yellow, **O)
    obs += made(tk.blob, f"{name}.Beak", head + Vector((-0.26 * k, -0.04 * k, -0.05 * k)), (0.14 * k, 0.11 * k, 0.07 * k),
                beak, **O)
    obs += made(tk.blob, f"{name}.Eye", head + Vector((-0.10 * k, -0.22 * k, 0.06 * k)), (0.05 * k, 0.03 * k, 0.06 * k),
                eye, segs=(12, 6), subsurf=1)
    return obs


def hand(name, size, w=W0):
    """An open hand seen from the back, fingers up (models/ui.py's pet icon), `size` tall."""
    k = size / 2.0
    skin = mat("St_skin", (0.98, 0.79, 0.64), shade=(0.84, 0.66, 0.70))
    sleeve = mat("St_sleeve", (0.40, 0.60, 0.90))
    O = dict(outline=P_INK[0], outline_width=w)
    obs = made(tk.blob, f"{name}.Palm", (0, 0, -0.22 * k), (0.50 * k, 0.22 * k, 0.42 * k), skin, **O)
    for i, (x, length, a) in enumerate([(-0.37, 0.36, 8), (-0.125, 0.45, 2), (0.125, 0.44, -2), (0.37, 0.34, -8)]):
        ra = math.radians(a)
        cx, cz = x - math.sin(ra) * length * 0.8, 0.02 + math.cos(ra) * length * 0.8
        obs += made(tk.blob, f"{name}.Finger{i}", (cx * k, -0.03 * k, cz * k), (0.112 * k, 0.12 * k, length * k), skin,
                    rot=(0, ra, 0), **O)
    obs += made(tk.blob, f"{name}.Thumb", (-0.62 * k, -0.05 * k, -0.28 * k), (0.12 * k, 0.13 * k, 0.27 * k), skin,
                rot=(0, math.radians(-52), 0), **O)
    obs += made(tk.blob, f"{name}.Cuff", (0, 0.05 * k, -0.76 * k), (0.46 * k, 0.26 * k, 0.20 * k), sleeve, **O)
    return obs


def biscuit(name, length, w=W0):
    before = {o.name for o in bpy.data.objects}
    props.biscuit(name, (0, 0, 0), length, mat("Biscuit", (0.90, 0.68, 0.40)), flatmat("BiscuitDot", (0.62, 0.40, 0.20)),
                  P_INK[0], w)
    return [o for o in bpy.data.objects if o.name not in before]


def ring(name, centre, radius, r, m, axis_R, n=40, w=W0, a0=0.0, a1=360.0):
    """A tube loop (a band round a head or neck) in the plane turned by axis_R (XY plane by default)."""
    pts = [Vector(centre) + axis_R @ Vector((radius[0] * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
                                             radius[1] * math.sin(math.radians(a0 + (a1 - a0) * i / n)), 0))
           for i in range(n + 1)]
    return props.tube(name, pts, r, m, P_INK[0], w, around=12)


def surface_point(names, origin, toward):
    """Where a ray from `origin` toward `toward` first meets one of these parts (posed, keys and
    subdivision applied): (point, normal), for sticking mud or a plaster on the fur."""
    dg = bpy.context.evaluated_depsgraph_get()
    best = None
    for n in names:
        ob = bpy.data.objects[n]
        mw = ob.matrix_world
        inv = mw.inverted()
        o, d = inv @ Vector(origin), (inv.to_3x3() @ (Vector(toward) - Vector(origin))).normalized()
        hit, loc, nor, _ = ob.evaluated_get(dg).ray_cast(o, d, depsgraph=dg)
        if hit:
            p = mw @ loc
            dist = (p - Vector(origin)).length
            if best is None or dist < best[0]:
                best = (dist, p, (mw.to_3x3().inverted().transposed() @ nor).normalized())
    return (best[1], best[2]) if best else (Vector(toward), Vector((0, 0, 1)))


def decal(name, names, origin, toward, radii, m, spin=0.0, sink=0.35, w=W0):
    """A flattened blob stuck on the fur where the ray hits (mud, a plaster), lying along the surface."""
    p, n = surface_point(names, origin, toward)
    q = Vector((0, 0, 1)).rotation_difference(n) @ Euler((0, 0, math.radians(spin))).to_quaternion()
    return made(tk.blob, name, p + n * radii[2] * (1 - sink), radii, m, rot=tuple(q.to_euler("XYZ")),
                outline=P_INK[0], outline_width=w)


# ---------------------------------------------------------------- the stickers
# One function per sticker, in Awards.h order: it poses the pet, adds its props and returns the
# camera (View.spec()). Called once per size; `thumb` drops details too small to read at 44 px.
# Most are head close-ups (only the head and ears shown: a whole pet is ~20 px tall in a thumbnail
# and its face is lost); the whole pet only where the body is the joke (Roly-poly).
# Round 2 faces, by sticker index: (eyes, mouth[, yawn]) for Pet.face, applied after the sticker's
# own pose. Stickers not listed keep the face their builder gives them (grumpy, determined, asleep...).
FACES = {
    "sausage_dog": {0: ("wide", "open", 0.35), 2: ("wide", "tongue"), 3: ("shut", "open", 0.0), 6: ("smug", "tongue"),
                    7: ("wink", None), 9: ("wink", "tongue"), 10: ("wide", None), 11: ("wide", "tongue"),
                    12: ("wide", "open", 0.6), 17: ("wink", None), 18: ("shut", "open", 0.5), 20: ("smug", None),
                    23: ("wide", "tongue")},
    "husky": {0: ("wide", "open", 0.7), 2: ("wink", None), 12: ("wide", "open", 0.6), 17: ("wink", None),
              20: ("half", None), 10: ("shut", None)},
}


def head_view(P, el=10, daz=-6, **kw):
    return View(P.face_az + daz, el, **kw)


def happy(P):
    """Eyes shut in contentment (the lash line), the sausage dog's cheeky brow down."""
    return {"Blink": 1.0} if P.husky else {"Blink": 1.0, "Smug": 0.0, "BrowRaise": 0.0}


def closed_mouth(P):
    if P.husky:
        P.hide("Mouth", "Tongue")


def mud_mat(P):
    return mat("St_mud", (0.40, 0.25, 0.14) if P.husky else (0.30, 0.17, 0.09), shade=(0.70, 0.62, 0.70))


def brows(P, V, slant, lift=0.30, length=0.30, r=0.045):
    """Two ink bars over the eyes, inner ends down by `slant` (degrees): cross or determined."""
    k = P.hr
    hd = P.at("Head")
    obs = []
    for side in ("L", "R"):
        e = P.at(f"Eye.{side}")
        c = e + V.up * lift * k + V.toward * 0.12 * k
        inward = 1 if (hd - e).dot(V.right) > 0 else -1  # toward the face's middle, on screen
        a = math.radians(slant)
        d = V.S(math.cos(a) * inward, -math.sin(a))
        obs += lines(f"Brow{side}", [[c - d * length * k / 2, c + d * length * k / 2]], r * k)
    if not P.husky:
        P.hide("Brow.L", "Brow.R")
    return obs


def s_hello(P, size):
    """Hello, world: popping out of its egg, the top of the shell worn as a hat."""
    P.only(HEAD)
    V = head_view(P, el=20)
    P.pose(keys={} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    # (the eggs are white and caramel in the game; cream here, so the shell parts from the fur)
    shell_c, inside_c = ((0.98, 0.92, 0.78), (0.42, 0.44, 0.54)) if P.husky else ((0.99, 0.90, 0.74), (0.48, 0.32, 0.22))
    shell = mat("St_shell", shell_c)
    inside = flatmat("St_shell_in", inside_c)
    E = eggs.EggShape(hd + Vector((0, 0, -0.80 * k)), (1.12 * k, 1.12 * k, 1.0 * k), 0.10)
    crack = eggs.Crack(0.06, 0.14, 9, phase=0.15)
    made(eggs.shell, "EggBottom", E, shell, part="bottom", crack=crack, interior=inside, outline=P.ink, outline_width=W0)
    front = math.atan2(V.toward.y, V.toward.x)
    if True:
        spot = mat("St_eggspot", (0.50, 0.30, 0.18) if not P.husky else (0.56, 0.60, 0.68))
        for n, (dt, z, r) in enumerate([(-0.55, -0.45, 0.16), (0.35, -0.62, 0.12), (0.75, -0.25, 0.10)]):
            made(eggs.patch, f"EggSpot{n}", E, front + dt, z, (r * k, r * k * 0.9, 0.05 * k), spot, outline=P.ink, width=W0)
    # the hat: the cap of a smaller egg, its cut edge sat on the head, tipped to one side
    Eh = eggs.EggShape(Vector((0, 0, 0)), (0.62 * k, 0.62 * k, 0.72 * k), 0.14)
    hc = eggs.Crack(0.30, 0.12, 7, phase=0.3)
    cap = made(eggs.shell, "EggTop", Eh, shell, part="top",
               crack=hc, interior=inside, outline=P.ink, outline_width=W0)
    for o in cap:
        o.location -= Vector((0, 0, hc.c0 * Eh.r[2]))
    top = hd + Vector((0, 0, P.hr3[2] * 0.80)) + V.right * 0.10 * k
    hat = group(cap, top, name="Hat")
    hat.matrix_world = Matrix.Translation(top) @ Matrix.Rotation(math.radians(-20), 4, V.toward)
    paw_m = bpy.data.materials["HU_white" if P.husky else "SD_paw"]
    for n, dt in enumerate((-0.55, 0.55)):
        th = front + dt
        p = E.point(th, crack(th)) + E.normal(th, crack(th)) * 0.04 * k + Vector((0, 0, 0.05 * k))
        made(tk.blob, f"EggPaw{n}", p, (0.21 * k, 0.17 * k, 0.15 * k), paw_m, outline=P.ink, outline_width=W0)
    if size == "big":
        for n, (x, y, s) in enumerate([(-1.25, 0.9, 0.38), (1.3, 0.55, 0.28)]):
            group(sparkle(f"Spark{n}", s * k), hd + V.S(x * k, y * k, 0.3 * k), V.R)
    return V.spec()


def bowl_at(P, base, radius, height, V, level=1.0):
    glaze, inner = (bpy.data.materials["HU_bowl"], bpy.data.materials["HU_bowl_in"]) if P.husky else \
        (bpy.data.materials["SD_bowl"], bpy.data.materials["SD_bowl_in"])
    kib = [bpy.data.materials[n] for n in ("Kibble", "Kibble2", "Kibble3")]
    b = props.Bowl("StBowl", base, radius, height, glaze, inner, P.ink, Vector(base) + V.toward * 20, outline_width=W0)
    b.food("Full", level, kib, 0.11 * radius, seed=7)
    return b


def s_breakfast(P, size):
    """First breakfast: nose-deep in a heaped bowl of kibble, a piece flying."""
    P.only(HEAD)
    V = head_view(P, el=26)
    P.pose({"head": (0, 14, 0)}, {} if P.husky else happy(P))
    k = P.hr
    ns = P.at("Nose")
    base = ns + Vector((0, 0, -(0.95 if P.husky else 0.80) * k)) + V.toward * 0.15 * k - V.right * 0.1 * k
    bowl_at(P, base, 0.78 * k * P.b, 0.48 * k * P.b, V)
    if size == "big":
        kib = bpy.data.materials["Kibble2"]
        for n, (x, y, r) in enumerate([(0.85, 0.55, 0.10), (1.10, 0.20, 0.08), (-0.9, 0.35, 0.09)]):
            made(props.kibble, f"Kib{n}", ns + V.S(x * k, y * k, 0.3 * k), r * k, kib, P.ink, W0 * 0.8)
    return V.spec()


def s_rubadub(P, size):
    """Rub-a-dub: caked in mud before its first bath, a rubber duck already waiting on its head."""
    P.only(HEAD)
    V = head_view(P, el=12)
    P.pose({"head": (6, 0, 0)}, {} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    mud = mud_mat(P)
    names = [n for n in ("Head", "Mask", "Snout", "Cheek.L", "Cheek.R", "Ear.L", "Ear.R") if n in bpy.data.objects]
    spots = [(-0.45, 0.30, 0.24, 20), (0.42, -0.18, 0.20, -30), (0.05, 0.62, 0.16, 60), (-0.15, -0.45, 0.15, 0),
             (0.60, 0.28, 0.13, 45)]
    if size == "thumb":
        spots = spots[:3]
    for n, (x, y, r, sp) in enumerate(spots):
        p = hd + V.S(x * k, y * k)
        decal(f"Mud{n}", names, p + V.toward * 4, p, (r * k, r * k * 0.8, 0.06 * k), mud, spin=sp)
        if n < 2:  # drips under the biggest splats
            q = p + V.S(0.02 * k, -r * 0.95 * k)
            decal(f"Drip{n}", names, q + V.toward * 4, q, (0.06 * k, 0.12 * k, 0.04 * k), mud, spin=0)
    top = hd + V.up * (0.78 if P.husky else 0.62) * k - V.toward * 0.05 * k
    group(duck("Duck", 0.62 * k * P.b), top, V.R, spin=-8)
    if size == "big":
        for n, (x, y, r) in enumerate([(-1.15, -0.25, 0.09), (1.15, -0.55, 0.07), (-1.05, 0.25, 0.06)]):
            made(tk.blob, f"Fling{n}", hd + V.S(x * k, y * k, 0.2 * k), (r * k, r * k, r * k * 0.8), mud,
                 outline=P.ink, outline_width=W0)
    return V.spec()


def s_dreams(P, size):
    """Sweet dreams: fast asleep on a fat pillow, Zs floating up."""
    P.only(HEAD)
    V = head_view(P, el=14)
    P.pose({"head": (16, 6, 0)}, happy(P))
    closed_mouth(P)
    k, hd = P.hr, P.at("Head")
    pil = mat("St_pillow", (0.72, 0.82, 0.99), shade=(0.70, 0.66, 0.82))
    yaw = math.atan2(V.right.y, V.right.x)
    made(tk.blob, "Pillow", hd + Vector((0, 0, -0.78 * k)) - V.toward * 0.15 * k, (1.35 * k, 0.85 * k, 0.34 * k), pil,
         blunt=0.55, rot=(0, 0, yaw), outline=P.ink, outline_width=W0)
    zm = mat("St_z", (0.60, 0.64, 0.98), shade=(0.72, 0.70, 0.86))
    zs = [(0.95, 0.75, 0.58), (1.40, 1.25, 0.44), (1.72, 1.68, 0.32)] if size == "big" else [(1.0, 0.8, 0.72), (1.55, 1.45, 0.52)]
    for n, (x, y, h) in enumerate(zs):
        group(letter_z(f"Z{n}", h * k, zm), hd + V.S(x * k, y * k, 0.2 * k), V.R, spin=-12)
    return V.spec()


def mouth_point(P, V):
    k = P.hr
    if P.husky:
        return P.at("Mouth") + V.toward * 0.22 * k
    return P.at("Mouth") + V.toward * 0.12 * k + V.up * -0.12 * k


def s_catch(P, size):
    """Nice catch: snapped a flicked biscuit out of the air, the arc it fell on still showing."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (0, -8, 0)})
    k, hd = P.hr, P.at("Head")
    m = mouth_point(P, V)
    group(biscuit("Bisc", 1.05 * k * P.b), m, V.R, spin=12)
    if size == "big":
        group(sparkle("Spark0", 0.42 * k), m + V.S(0.85 * k, 0.45 * k, 0.2 * k), V.R)
    return V.spec()


def s_spot(P, size):
    """Found the spot: eyes shut in bliss, leaning into a hand that scratches just there."""
    P.only(HEAD)
    V = head_view(P, el=10)
    keys = happy(P)
    if not P.husky:
        keys["Tongue"] = 1.0
    P.pose({"head": (-14, -6, 0)}, keys)
    k, hd = P.hr, P.at("Head")
    group(hand("Hand", 1.25 * k * P.b), hd + V.S(-0.70 * k, 0.80 * k, 0.35 * k), V.R, spin=38)
    group(heart("Heart0", 0.55 * k * P.b), hd + V.S(0.98 * k, 0.55 * k, 0.3 * k), V.R, spin=-12)
    if size == "big":
        group(heart("Heart1", 0.36 * k), hd + V.S(1.30 * k, 1.05 * k, 0.3 * k), V.R, spin=10)
        lines("Scr", [arc_pts(hd + V.S(-0.95 * k, 1.35 * k), 0.35 * k, 100, 170, V, 6)], 0.03 * k)
    return V.spec()


def s_club(P, size):
    """Breakfast club: a napkin tucked in, licking its chops, the morning sun behind it."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (6, -4, 0)}, {} if P.husky else {"Tongue": 1.0, "Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    group(sun("Sun", 2.9 * k), hd + V.S(0.1 * k, 0.35 * k, -1.4 * k), V.R, spin=8)
    nap = mat("St_napkin", (0.99, 0.99, 0.98), shade=(0.78, 0.80, 0.92))
    chk = mat("St_napkin_red", (0.92, 0.26, 0.28))
    tri = star_outline(3, 0.5, turn=math.pi)  # an equilateral-ish triangle, point down
    group(puffy("Napkin", lambda t: tuple(0.85 * v for v in tri(t)), 1.25 * k, nap, depth=0.18, segs=96),
          hd + V.S(0.08 * k, -0.62 * k, 0.55 * k), V.R)
    for side in (1, -1):
        made(tk.blob, f"NapkinTie{side:+d}", hd + V.S((0.08 + side * 0.22) * k, -0.42 * k, 0.62 * k), (0.15 * k, 0.12 * k, 0.12 * k),
             chk, outline=P.ink, outline_width=W0)
    return V.spec()


def s_clean(P, size):
    """Squeaky clean: a crown of foam, bubbles floating off, a sparkle."""
    P.only(HEAD)
    V = head_view(P, el=12)
    P.pose({"head": (-6, -4, 0)}, happy(P))
    k, hd = P.hr, P.at("Head")
    suds = mat("St_foam", (1.0, 1.0, 1.0), shade=(0.76, 0.84, 0.96))
    top = hd + V.up * (0.62 if P.husky else 0.50) * k
    for n, (x, y, z, r) in enumerate([(-0.35, 0.0, 0.0, 0.30), (0.05, 0.12, -0.1, 0.36), (0.42, 0.0, 0.05, 0.28),
                                      (-0.12, 0.38, 0.0, 0.26), (0.22, 0.36, 0.05, 0.22)]):
        made(tk.blob, f"Foam{n}", top + V.S(x * k, y * k, z * k), (r * k, r * k, r * k * 0.92), suds,
             outline=P.ink, outline_width=W0)
    bubs = [(1.05, 0.25, 0.26), (1.30, 0.80, 0.18), (-1.05, -0.35, 0.20)] if size == "big" else [(1.1, 0.35, 0.30)]
    for n, (x, y, r) in enumerate(bubs):
        group(bubble(f"Bub{n}", r * k), hd + V.S(x * k, y * k, 0.3 * k), V.R)
    group(sparkle("Spark0", (0.45 if size == "big" else 0.55) * k), hd + V.S(-0.95 * k, 0.75 * k, 0.3 * k), V.R)
    return V.spec()


def s_bed(P, size):
    """Early to bed: nightcap on, eyes shut, a crescent moon and stars behind."""
    P.only(HEAD)
    V = head_view(P, el=12)
    P.pose({"head": (10, 4, 0)}, happy(P))
    closed_mouth(P)
    k, hd = P.hr, P.at("Head")
    group(moon("Moon", 2.5 * k), hd + V.S(-0.55 * k, 0.15 * k, -1.2 * k), V.R, spin=-10)
    cap = mat("St_cap", (0.34, 0.48, 0.92))
    white = mat("St_capwhite", (0.99, 0.99, 1.0), shade=(0.78, 0.82, 0.94))
    base = hd + V.up * (0.50 if P.husky else 0.42) * k
    path = [base, base + V.S(0.10 * k, 0.45 * k), base + V.S(0.45 * k, 0.75 * k), base + V.S(0.95 * k, 0.62 * k),
            base + V.S(1.15 * k, 0.30 * k)]
    pts = rig.bead_path(path, 6)
    radii = [0.48 * k * (1 - 0.85 * i / (len(pts) - 1)) for i in range(len(pts))]
    props.tube("Cap", pts, radii, cap, P.ink, W0, around=16)
    up = Vector((0, 0, 1))
    R = Matrix.Rotation(math.radians(-10), 3, V.toward)
    ring("Brim", base + V.up * 0.02 * k, (0.50 * k, 0.48 * k), 0.12 * k, white, R)
    made(tk.blob, "Pom", pts[-1] + V.S(0, -0.1 * k), (0.18 * k,) * 3, white, outline=P.ink, outline_width=W0)
    if size == "big":
        for n, (x, y, s) in enumerate([(-1.45, 1.0, 0.32), (-0.95, 1.45, 0.24)]):
            group(sparkle(f"Star{n}", s * k, points=5, inner=0.45), hd + V.S(x * k, y * k, -0.6 * k), V.R)
    return V.spec()


def s_friends(P, size):
    """Best friends: a big heart behind it, eyes shut, leaning in for more."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (-12, -4, 0)}, happy(P))
    k, hd = P.hr, P.at("Head")
    group(heart("BigHeart", 2.7 * k, w=W0), hd + V.S(0.0, 0.25 * k, -1.3 * k), V.R, spin=-6)
    if size == "big":
        group(heart("Small0", 0.42 * k), hd + V.S(1.15 * k, -0.45 * k, 0.4 * k), V.R, spin=-15)
    return V.spec()


def s_balance(P, size):
    """Perfect balance: every need met, a rainbow over it."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (0, -6, 0)}, {} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    group(rainbow("Rainbow", 3.6 * k), hd + V.S(0.0, -0.35 * k, -1.2 * k), V.R)
    return V.spec()


def s_pals(P, size):
    """Old pals: thirty days together; hugging a calendar page torn to 30 (round 2: the scarf didn't
    say "a month" to the builder). A spiral-bound page, red header, a big 30 in ink, paws over its top."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (-10, 4, 0)}, happy(P))
    k, hd = P.hr, P.at("Head")
    white = mat("St_card", (0.99, 0.98, 0.95), shade=(0.80, 0.80, 0.90))
    red = mat("St_card_red", (0.88, 0.24, 0.28))
    num = flatmat("St_card_num", (0.20, 0.17, 0.26))
    metal = mat("St_card_ring", (0.78, 0.80, 0.86))
    cw, ch = 1.45 * k * P.b, 1.45 * k * P.b
    obs = rounded_box("Card", (cw, 0.07 * k, ch), [white], (0, 0, 0), 0.05 * k, P.ink, W0)
    obs += rounded_box("CardTop", (cw, 0.09 * k, 0.34 * ch), [red], (0, -0.02 * k, 0.36 * ch), 0.05 * k, P.ink, W0)
    for side in (-1, 1):  # the binding rings over the top edge
        x = side * 0.25 * cw
        pts = [Vector((x, 0.05 * k, 0.40 * ch)), Vector((x, 0.0, 0.58 * ch)), Vector((x, -0.10 * k, 0.40 * ch))]
        obs += props.tube(f"Ring{side:+d}", rig.bead_path(pts, 4), 0.035 * k * P.b, metal, P.ink, W0 * 0.8)
    h, r = 0.62 * ch, 0.055 * ch  # the digits: ink strokes on the page
    y = -0.06 * k
    c3, c0 = Vector((-0.20 * cw, y, -0.12 * ch)), Vector((0.21 * cw, y, -0.12 * ch))

    def arc(c, rx, rz, a0, a1, n=14):
        return [c + Vector((rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), 0, rz * math.sin(math.radians(a0 + (a1 - a0) * i / n))))
                for i in range(n + 1)]
    obs += props.tube("Num3a", arc(c3 + Vector((0, 0, 0.24 * h)), 0.20 * h, 0.24 * h, 150, -90), r, num, None, 0, around=8)
    obs += props.tube("Num3b", arc(c3 + Vector((0, 0, -0.24 * h)), 0.22 * h, 0.26 * h, 90, -150), r, num, None, 0, around=8)
    obs += props.tube("Num0", arc(c0, 0.20 * h, 0.48 * h, 0, 360, 28), r, num, None, 0, around=8)
    group(obs, hd + V.S(-0.50 * k, -0.78 * k, 0.75 * k), V.R, spin=10)
    paw_m = bpy.data.materials["HU_white" if P.husky else "SD_paw"]
    top = hd + V.S(-0.50 * k, -0.78 * k + 0.62 * ch, 0.85 * k)
    for n, dx in enumerate((-0.32, 0.20)):
        made(tk.blob, f"Paw{n}", top + V.S(dx * cw, 0), (0.20 * k, 0.17 * k, 0.15 * k), paw_m, outline=P.ink, outline_width=W0)
    if size == "big":
        group(heart("Heart0", 0.40 * k), hd + V.S(1.05 * k, 0.55 * k, 0.3 * k), V.R, spin=-12)
    return V.spec()


def s_ball(P, size):
    """Ball chaser: the tennis ball bounding along, its eager chaser right behind."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (-6, 8, 0)}, {} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    root, _ = props.ball("Ball", 1.0 * k * P.b, P.ink, W0)
    root.location = hd + V.S(-0.95 * k, -0.62 * k, 0.75 * k)
    root.rotation_euler = (0.4, 0.3, 0.2)
    c = root.location
    pts = [[c + V.S(0.55 * k + 0.0, (0.25 - 0.25 * j) * k), c + V.S(0.95 * k, (0.40 - 0.25 * j) * k)] for j in range(3)]
    if size == "big":
        lines("Speed", pts, 0.035 * k)
    return V.spec()


def chicken_head(root, size):
    s = size / 2.1
    return root.matrix_world @ Vector((1.05 * s, 0, 0.88 * s))


def s_squeak(P, size):
    """First squeak: the rubber chicken clamped in its jaws (round 2: it must read as held). The
    mouth open wide round the chicken's middle, the chicken pushed back so the muzzle overlaps its
    top, a lower jaw in front of it and two little teeth over it; head and tail stick out either side."""
    P.only(HEAD)
    V = head_view(P, el=8)
    P.pose({"head": (6, 2, 0)}, {"Blink": 0.0} if P.husky else {"Smug": 1.0, "BrowRaise": 1.0})
    P.face("smug" if not P.husky else "wide", "open", 0.55)
    k, hd = P.hr, P.at("Head")
    muzzle = bpy.data.materials["HU_white" if P.husky else "SD_muzzle"]
    sn = P.at("Snout")
    if P.husky:
        m = P.at("Mouth") + V.toward * 0.05 * k
    else:
        m = bpy.data.objects["SnoreMouth"].matrix_world.translation + V.toward * 0.0 * k
    sz = 2.05 * k * P.b
    root, _ = props.squeaky_chicken("Chick", sz, P.ink, W0, squeeze=0.8)
    s = sz / 2.1
    # body just under the muzzle (which overlaps its top) and in front of the open mouth; side-on to
    # the camera, head to screen right
    body = m - V.toward * 0.05 * k - V.up * 0.16 * s
    root.matrix_world = Matrix.Translation(body) @ (V.R @ Euler((0, math.radians(8), 0)).to_matrix()).to_4x4()
    bpy.context.view_layer.update()
    # the lower jaw in front of the chicken, under it: what makes it clamped, not floating
    jaw = body + V.toward * 0.30 * k - V.up * 0.36 * s
    yaw = math.atan2(V.right.y, V.right.x)
    made(tk.blob, "Jaw", jaw, (0.26 * k, 0.20 * k, 0.11 * k), muzzle, rot=(0, 0, yaw), outline=P.ink, outline_width=W0)
    tooth = flatmat("St_tooth", (1.0, 1.0, 1.0))
    for n, dx in enumerate((-0.14, 0.14)):  # two little canines biting down over the chicken
        made(tk.blob, f"Tooth{n}", body + V.S(dx * k, 0.22 * s, 0.40 * k), (0.05 * k, 0.04 * k, 0.085 * k), tooth,
             taper=0.8, rot=(math.pi, 0, 0), outline=P.ink, outline_width=W0 * 0.7)
    bh = chicken_head(root, sz)
    n = 3 if size == "big" else 2
    burst_lines("Sq", bh, V, 0.40 * k, 0.70 * k, [15 + 30 * i for i in range(n)], 0.04 * k)
    return V.spec()


def s_squeakathon(P, size):
    """Squeak-a-thon: fifty squeaks; the chicken squashed flat, squawking, squeaks bursting off all round
    (First squeak's chicken is in its jaws: this one is the toy alone, on a burst)."""
    V = View(-90, 18)
    P.only(set())
    k = P.hr
    c = Vector((0, -6.0, 1.0))
    sz = 2.3 * k
    root, _ = props.squeaky_chicken("Chick", sz, P.ink, W0, squeeze=1.0)
    root.matrix_world = Matrix.Translation(c) @ (V.R @ Euler((0, math.radians(-12), 0)).to_matrix()).to_4x4()
    bpy.context.view_layer.update()
    burst = mat("St_burst", (0.62, 0.82, 1.0), shade=(0.80, 0.80, 0.92))  # sky blue: the yellow chicken stands off it
    group(puffy("Burst", star_outline(12, 0.72), 3.3 * k, burst, depth=0.15, segs=96), c + V.S(0.1 * k, 0.1 * k, -1.2 * k), V.R)
    bh = chicken_head(root, sz)
    n = 7 if size == "big" else 4
    burst_lines("Sq", bh, V, 0.45 * k, 0.85 * k, [-30 + 22 * i for i in range(n)], 0.05 * k)
    tail = root.matrix_world @ Vector((-0.75 * sz / 2.1, 0, 0.30 * sz / 2.1))
    burst_lines("SqT", tail, V, 0.40 * k, 0.70 * k, [150 + 25 * i for i in range(3 if size == "big" else 2)], 0.05 * k)
    return V.spec()


def s_tug(P, size):
    """Tug of war: gripping the rope toy, braced and pulling."""
    P.only(HEAD)
    V = head_view(P, el=10)
    keys = {"Blink": 0.3} if P.husky else {"Smug": 1.0, "BrowRaise": 0.0}
    P.pose({"head": (-10, 2, 0), "ear.L": (0, -25, 0), "ear.R": (0, -25, 0)}, keys)
    k, hd = P.hr, P.at("Head")
    m = mouth_point(P, V)
    root, _ = props.rope_toy("Rope", 2.3 * k * P.b, P.ink, W0, sag=0.0, thick=0.15 * k * P.b)
    root.matrix_world = Matrix.Translation(m + V.S(0.1 * k, -0.05 * k, 0.1 * k)) @ \
        (V.R @ Euler((0, math.radians(14), 0)).to_matrix()).to_4x4()
    brows(P, V, 22)
    if size == "big":
        burst_lines("Eff", hd + V.S(0.2 * k, 0.1 * k), V, 1.0 * k, 1.3 * k, [40, 60, 80], 0.04 * k)
    return V.spec()


def trophy(name, height, k):
    gold = mat("St_gold", (1.0, 0.78, 0.22), shade=(0.86, 0.60, 0.50), hi=1.18)
    prof = [(0.0, 0.0), (0.55, 0.0), (0.58, 0.08), (0.40, 0.14), (0.16, 0.22), (0.13, 0.40), (0.20, 0.48),
            (0.62, 0.62), (0.80, 0.85), (0.86, 1.0), (0.78, 1.0), (0.70, 0.86), (0.0, 0.70)]
    bm = props.lathe(prof, 0, 2 * math.pi, 40, height, height, inner_from=10)
    obs = props.outlined(name, bm, [gold, mat("St_gold_in", (0.80, 0.56, 0.18))], (0, 0, 0), P_INK[0], W0)
    bm.free()
    for side in (1, -1):
        pts = [Vector((side * 0.70 * height, 0, 0.88 * height)), Vector((side * 1.05 * height, 0, 0.88 * height)),
               Vector((side * 1.02 * height, 0, 0.62 * height)), Vector((side * 0.62 * height, 0, 0.55 * height))]
        obs += props.tube(f"{name}.Handle{side:+d}", rig.bead_path(pts, 4), 0.075 * height, gold, P_INK[0], W0)
    return obs


def s_champion(P, size):
    """Tug champion: ten wins; proudly up on a gold cup, the rope toy draped over its rim."""
    P.only(HEAD)
    V = head_view(P, el=12)
    P.pose({"head": (0, -10, 0)})
    k, hd = P.hr, P.at("Head")
    h = 1.35 * k
    base = hd + Vector((0, 0, -0.55 * k - h)) + V.toward * 0.45 * k
    obs = trophy("Cup", h, k)
    group(obs, base, Euler((0, 0, math.atan2(V.right.y, V.right.x))).to_matrix())
    root, _ = props.rope_toy("Rope", 2.3 * k, P.ink, W0, sag=0.6, thick=0.12 * k)
    root.matrix_world = Matrix.Translation(base + Vector((0, 0, 0.62 * h)) + V.toward * 0.95 * h) @ \
        (V.R @ Euler((0, math.radians(-8), 0)).to_matrix()).to_4x4()
    if size == "big":
        group(sparkle("Spark0", 0.40 * k), base + Vector((0, 0, 0.5 * h)) + V.S(0.65 * k, 0, 1.0 * k), V.R)
        group(sparkle("Spark1", 0.30 * k), hd + V.S(-1.05 * k, 0.55 * k, 0.4 * k), V.R)
    return V.spec()


def s_collector(P, size):
    """Collector: both toys owned; a toy tub with the chicken and the rope spilling out, peeked over."""
    P.only(HEAD)
    V = head_view(P, el=16)
    P.pose({"head": (0, 6, 0)}, {} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    box = mat("St_toybox", (0.36, 0.70, 0.60))
    rim = mat("St_toybox_rim", (0.99, 0.94, 0.80))
    prof = [(0.0, 0.0), (0.85, 0.0), (0.95, 0.08), (1.0, 0.92), (1.04, 1.0), (0.96, 1.04), (0.92, 0.95), (0.85, 0.20),
            (0.0, 0.18)]
    bm = props.lathe(prof, 0, 2 * math.pi, 40, 1.0 * k, 0.85 * k, seg_mats=[0, 0, 0, 1, 1, 1, 1, 1])
    base = hd + Vector((0, 0, -1.5 * k)) + V.toward * 0.65 * k
    props.outlined("Box", bm, [box, rim], base, P.ink, W0)
    bm.free()
    top = base + Vector((0, 0, 0.85 * k))
    ch, _ = props.squeaky_chicken("Chick", 1.35 * k, P.ink, W0)
    ch.matrix_world = Matrix.Translation(top + V.S(-0.55 * k, 0.15 * k, 0.15 * k)) @ \
        (V.R @ Euler((0, math.radians(50), 0)).to_matrix() @ Euler((0, 0, math.pi)).to_matrix()).to_4x4()
    rp, _ = props.rope_toy("Rope", 2.0 * k, P.ink, W0, thick=0.10 * k)
    rp.matrix_world = Matrix.Translation(top + V.S(0.55 * k, 0.05 * k, 0.3 * k)) @ \
        (V.R @ Euler((0, math.radians(-55), 0)).to_matrix()).to_4x4()
    return V.spec()


def s_bonk(P, size):
    """Bonk!: a flicked biscuit off the top of its head; a bump, stars going round."""
    P.only(HEAD)
    V = head_view(P, el=12)
    P.pose({"head": (12, 4, 0), "ear.L": (-15, 0, 0), "ear.R": (15, 0, 0)}, happy(P))
    k, hd = P.hr, P.at("Head")
    top = hd + V.up * 1.4 * k
    p, n = surface_point(["Head"], top, hd)
    bumpm = mat("St_bump", (0.94, 0.56, 0.62))  # a sore pink lump
    made(tk.blob, "Bump", p + n * 0.05 * k, (0.26 * k, 0.26 * k, 0.24 * k), bumpm, outline=P.ink, outline_width=W0)
    group(biscuit("Bisc", 0.85 * k * P.b), p + V.S(0.75 * k, 0.55 * k, 0.2 * k), V.R, spin=-35)
    burst_lines("Hit", p + V.S(0.30 * k, 0.32 * k), V, 0.1 * k, 0.3 * k, [100, 150, 200] if size == "big" else [130], 0.04 * k)
    if size == "big":
        for i, (x, y) in enumerate([(-0.75, 0.55), (-0.25, 0.85)]):
            group(sparkle(f"Star{i}", 0.28 * k, points=5, inner=0.45), hd + V.S(x * k, y * k, 0.6 * k), V.R)
    return V.spec()


def s_ninja(P, size):
    """Snack ninja: five catches in a row; a red headband on, a biscuit snapped out of the air."""
    P.only(HEAD)
    V = head_view(P, el=10)
    keys = {"Blink": 0.25} if P.husky else {"Smug": 1.0, "BrowRaise": 0.0}
    P.pose({"head": (-6, -4, 0)}, keys)
    k, hd = P.hr, P.at("Head")
    headob = bpy.data.objects["Head"]
    Rh = headob.matrix_world.to_3x3().normalized()
    rx, ry, rz = P.hr3
    band = mat("St_band", (0.90, 0.18, 0.22))
    hb = 0.28 if P.husky else 0.58  # forehead height: the sausage dog's eyes sit high
    c = hd + Rh @ Vector((0, 0, hb * rz))
    f = math.sqrt(1 - hb * hb) * 1.03
    ring("Band", c, (rx * f, ry * f), 0.10 * k, band, Rh @ Euler((0, 0.12, 0)).to_matrix())
    knot = hd + Rh @ Vector((-0.95 * rx * f, 0, hb * rz))
    made(tk.blob, "Knot", knot, (0.13 * k,) * 3, band, outline=P.ink, outline_width=W0)
    for j, (dy, dz) in enumerate(((0.25, 0.1), (-0.25, -0.15))):
        pts = [knot, knot + Rh @ Vector((-0.35 * k, dy * k, dz * k)), knot + Rh @ Vector((-0.75 * k, dy * 1.5 * k, (dz - 0.15) * k))]
        pts = [p + (0 if i == 0 else 0) * V.toward for i, p in enumerate(pts)]
        props.tube(f"Tail{j}", rig.bead_path(pts, 4), [0.09 * k] * 8 + [0.07 * k] * 4 + [0.03 * k], band, P.ink, W0)
    brows(P, V, 20, lift=0.26)
    m = mouth_point(P, V)
    group(biscuit("Bisc", 0.95 * k * P.b), m, V.R, spin=-8)
    if size == "big":
        lines("Speed", [[m + V.S(0.6 * k, (0.25 - 0.18 * j) * k), m + V.S(1.0 * k, (0.25 - 0.18 * j) * k)] for j in range(3)],
              0.035 * k)
    return V.spec()


def s_plump(P, size):
    """Roly-poly: plump, and then some; the whole pet, round as a ball but still a pet: stubby legs
    poking out under the belly (the Legs key grows them a little, the hips spread so they clear
    it) and the tail tip up behind (round 2: as a plain ball it read as weird)."""
    for kb in (kb for o in bpy.data.objects if getattr(o.data, "shape_keys", None)
               for kb in o.data.shape_keys.key_blocks if kb.name == "Plump"):
        kb.slider_max = 2.5
    if P.husky:
        V = View(-62, 8)
        legs = {"leg.FL": (0.22, 0.30, -0.30), "leg.FR": (0.22, -0.30, -0.30),
                "leg.HL": (-0.22, 0.30, -0.30), "leg.HR": (-0.22, -0.30, -0.30)}
        rot = {"head": (0, -4, 0), "tail.0": (0, -35, 15), "tail.1": (0, -10, 0)}
        P.pose(rot, {"Plump": 2.1, "Breathe": 1.0, "Legs": 0.3}, legs)
    else:
        V = View(-40, 12)  # from the front: side-on, even plump, it still read as a long thin sausage
        legs = {"leg.FL": (0.15, 0.30, -0.24), "leg.FR": (0.15, -0.42, -0.24),
                "leg.HL": (-0.10, 0.30, -0.24), "leg.HR": (-0.10, -0.42, -0.24)}
        rot = {"head": (0, -4, 0), "tail": (0, -45, 25)}  # tail up and swung out, so its tip shows past the rump
        P.pose(rot, {"Plump": 2.2, "Breathe": 1.0, "Legs": 0.35}, legs)
    return V.spec()


def s_splash(P, size):
    """Splash zone: shaken dry by you; ears flying, water spraying off. An irregular spray, as from a
    shake (round 2: an even ring of drops read as a pattern): most drops fly off one side at
    varied sizes, angles and distances, a few smaller ones the other way."""
    import random
    P.only(HEAD)
    V = head_view(P, el=10)
    ears = {"ear.L": (-40, 0, 0), "ear.R": (40, 0, 0)} if P.husky else {"ear.L": (-55, -20, 0), "ear.R": (55, -20, 0)}
    P.pose(dict({"head": (18, 0, 0)}, **ears), happy(P))
    k, hd = P.hr, P.at("Head")
    rnd = random.Random(7)
    drops = []  # (angle on screen, distance, size): the shake throws them right and up
    for a in (-48, -22, -5, 12, 30, 52, 74, 96):
        drops.append((a + rnd.uniform(-9, 9), rnd.uniform(1.08, 1.75), rnd.uniform(0.09, 0.19)))
    for a in (150, 185, 222):
        drops.append((a + rnd.uniform(-12, 12), rnd.uniform(1.02, 1.30), rnd.uniform(0.06, 0.11)))
    if size == "thumb":
        drops = sorted(drops, key=lambda d: -d[2])[:6]
    grow = 1.0 if size == "big" else 1.3
    for n, (a, r, sz) in enumerate(drops):
        ra = math.radians(a)
        group(drop(f"Drop{n}", sz * grow * k), hd + V.S(math.cos(ra) * r * k, math.sin(ra) * r * k * 0.9, 0.3 * k),
              V.R, spin=a - 90 + rnd.uniform(-15, 15))
    if size == "big":  # flung-off specks and the swish of the shake on the trailing side
        for n in range(4):
            a, r = rnd.uniform(-40, 80), rnd.uniform(1.85, 2.05)
            made(tk.blob, f"Speck{n}", hd + V.S(math.cos(math.radians(a)) * r * k, math.sin(math.radians(a)) * r * k * 0.9, 0.3 * k),
                 (0.045 * k,) * 3, mat("St_water", (0.48, 0.76, 0.98)), outline=P.ink, outline_width=W0)
        lines("Swish", [arc_pts(hd, 1.0 * k, 140, 200, V, 8), arc_pts(hd, 1.15 * k, 150, 190, V, 6)], 0.035 * k)
    return V.spec()


def s_grumpy(P, size):
    """Grumpy pants: shaken awake. Heavy lids, a cross brow, a frown, bed hair and a raincloud."""
    P.only(HEAD)
    V = head_view(P, el=10)
    keys = {"Blink": 0.42} if P.husky else {"Smug": 1.0, "BrowRaise": 0.0}
    P.pose({"head": (0, 6, 0), "ear.L": (20, 0, 0), "ear.R": (-20, 0, 0)}, keys)
    k, hd = P.hr, P.at("Head")
    brows(P, V, 28, lift=0.24 if P.husky else 0.30, length=0.36)
    P.hide("Mouth", "Tongue")
    sn = P.at("Snout")
    c = (sn + V.S(0.05 * k, -0.25 * k, 0.35 * k)) if P.husky else (P.at("Mouth") + V.S(-0.02 * k, -0.04 * k, 0.08 * k))
    lines("Frown", [arc_pts(c + V.S(0, -0.16 * k), 0.20 * k, 40, 140, V, 8)], 0.04 * k)
    fur = bpy.data.materials["HU_grey" if P.husky else "SD_fur"]
    top = hd + V.up * (0.62 if P.husky else 0.50) * k
    for n, (x, a) in enumerate([(-0.15, 25), (0.05, -5), (0.22, -30)]):
        made(tk.blob, f"Tuft{n}", top + V.S(x * k, 0.12 * k), (0.08 * k, 0.08 * k, 0.24 * k), fur, taper=0.85,
             rot=tuple((V.R @ Euler((0, math.radians(a), 0)).to_matrix()).to_euler()), outline=P.ink, outline_width=W0)
    grey = mat("St_storm", (0.36, 0.38, 0.52))
    cl = hd + V.S(0.80 * k, 1.30 * k, 0.2 * k)
    group(cloud("Cloud", 0.62 * k * P.b, grey), cl, V.R)
    group(bolt("Bolt", 0.85 * k * P.b, mat("St_bolt", (1.0, 0.85, 0.20), shade=(0.95, 0.70, 0.55))),
          cl + V.S(0.0, -0.55 * k * P.b, 0.25 * k), V.R, spin=-10)
    return V.spec()


def s_better(P, size):
    """Feeling better: nursed back to health; the plaster flies off, all sparkles."""
    P.only(HEAD)
    V = head_view(P, el=10)
    P.pose({"head": (-8, -6, 0)}, {} if P.husky else {"Smug": 0.0})
    k, hd = P.hr, P.at("Head")
    tan = mat("St_plaster", (0.97, 0.80, 0.60))
    pad = mat("St_plaster_pad", (0.99, 0.93, 0.88))
    dot = flatmat("St_plaster_dot", (0.85, 0.64, 0.46))
    obs = made(tk.blob, "Plaster", (0, 0, 0), (0.48 * k, 0.06 * k, 0.17 * k), tan, blunt=0.45, outline=P.ink, outline_width=W0)
    obs += made(tk.blob, "PlasterPad", (0, -0.03 * k, 0), (0.16 * k, 0.05 * k, 0.13 * k), pad, blunt=0.6, outline=P.ink,
                outline_width=W0 * 0.8)
    for sx in (1, -1):
        for j, (dx, dz) in enumerate(((0.30, 0.06), (0.36, -0.06), (0.24, -0.05))):
            obs += made(tk.blob, f"PlDot{sx:+d}{j}", (sx * dx * k, -0.06 * k, dz * k), (0.022 * k, 0.01 * k, 0.022 * k), dot,
                        segs=(8, 4), subsurf=0)
    pl = hd + V.S(1.05 * k, 0.85 * k, 0.4 * k)
    group(obs, pl, V.R, spin=35)
    obs[0].parent.scale = (P.b,) * 3
    lines("Fly", [arc_pts(pl + V.S(-0.9 * k, -0.2 * k), 0.7 * k, 200, 250, V, 6)], 0.035 * k)
    spk = [(-1.0, 0.55, 0.42), (0.95, -0.35, 0.32), (-0.55, 1.05, 0.28)] if size == "big" else [(-1.0, 0.55, 0.55)]
    for n, (x, y, s) in enumerate(spk):
        group(sparkle(f"Spark{n}", s * k), hd + V.S(x * k, y * k, 0.4 * k), V.R)
    return V.spec()


STICKERS = [s_hello, s_breakfast, s_rubadub, s_dreams, s_catch, s_spot,
            s_club, s_clean, s_bed, s_friends, s_balance, s_pals,
            s_ball, s_squeak, s_squeakathon, s_tug, s_champion, s_collector,
            s_bonk, s_ninja, s_plump, s_splash, s_grumpy, s_better]
assert len(STICKERS) == len(NAMES)


# ---------------------------------------------------------------- run
def run_pet():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(HERE, "renders", PET, f"{PET}.blend"))
    os.makedirs(os.path.join(OUT, "raw"), exist_ok=True)
    P = Pet(PET)
    P_INK[0], P_INK_RGB[0] = P.ink, P.ink_rgb
    log = {}
    for i, build in enumerate(STICKERS):
        if ONLY is not None and i not in ONLY:
            continue
        for size in ("big", "thumb"):
            P.reset()
            P.b = 1.0 if size == "big" else 1.25  # props a size up in thumbnails, where the head would swamp them
            try:
                with Made():
                    view = build(P, size)
                    if i in FACES.get(PET, {}):
                        P.face(*FACES[PET][i])
                    raw = fit_and_render(os.path.join(OUT, "raw", f"raw_{i}_{size}.png"), view, size)
            except Exception:
                import traceback
                traceback.print_exc()
                print(f"STICKER {i} {size}: FAILED")
                continue
            P.reset()
            final, loose, n = diecut(raw, size, P.ink_rgb)
            tk.save_rgba(final, os.path.join(OUT, f"sticker_{i}_{size}.png"))
            y0, y1, x0, x1 = alpha_box(final)
            log[f"{i}_{size}"] = dict(w=int(x1 - x0), h=int(y1 - y0), loose=loose, shapes=n)
            print(f"STICKER {i} {size}: {x1 - x0}x{y1 - y0}, {loose} loose -> {n} shape(s)")
    # Frames JSONs for the pack, one per size (each canvas centred on its own anchor): group
    # "sticker", sprites "sticker/<i>_big" and "sticker/<i>_thumb" (i: Awards.h order).
    for size in ("big", "thumb"):
        W = SIZES[size]["canvas"]
        frames = {f"{i}_{size}": f"sticker_{i}_{size}.png" for i in range(len(STICKERS))
                  if os.path.exists(os.path.join(OUT, f"sticker_{i}_{size}.png"))}
        with open(os.path.join(OUT, f"{PET}_stickers_{size}_frames.json"), "w") as f:
            json.dump({"name": f"{PET}_stickers_{size}", "anchor": [W / 2, W / 2], "frames": frames}, f, indent=2)
    sheets()


def sheets():
    """Contact sheets of every finished sticker: big ones and thumbnails, at 1x and 3x, on the
    book's dark page and on white (Blender rows are bottom first, so rows are stacked reversed)."""
    files = sorted((int(f.split("_")[1]), f) for f in os.listdir(OUT) if f.startswith("sticker_") and f.endswith("_big.png"))
    if not files:
        return
    for bg, tag in ((PAGE_DARK, "dark"), ((1.0, 1.0, 1.0), "white")):
        rows = []
        for size in ("big", "thumb"):
            W = SIZES[size]["canvas"]
            cells = []
            for i, _ in files:
                p = os.path.join(OUT, f"sticker_{i}_{size}.png")
                cells.append(tk.over_backdrop(tk.load_rgba(p), bg) if os.path.exists(p) else
                             tk.over_backdrop(np.zeros((W, W, 4), np.float32), bg))
            per = 6 if size == "big" else 8
            lines = [np.concatenate(cells[k:k + per] + [tk.over_backdrop(np.zeros((W, W, 4), np.float32), bg)] *
                                    (per - len(cells[k:k + per])), axis=1) for k in range(0, len(cells), per)]
            rows.append((size, np.concatenate(lines[::-1], axis=0)))
        for size, img in rows:
            tk.save_rgba(img, os.path.join(OUT, f"sheet_{size}_{tag}_x1.png"))
            tk.save_rgba(tk.upscale(img, 3), os.path.join(OUT, f"sheet_{size}_{tag}_x3.png"))


# ---------------------------------------------------------------- the album
# The sticker album the earned sticker flies into (bottom right of the screen during the moment),
# one for both pets. It must read as an album at 1x, ~40 x 30 px: wider than tall, a stitched cloth
# spine down the cover's left, the page block showing along the top and fore-edge, and a sticker
# on the cover. Seen from a little above and to the right, so the top and fore-edge show. Rendered
# orthographic (no perspective: a tiny icon reads flatter and cleaner) at 1x and 2x.
ALBUM = {"album": dict(box=(40, 30), ink=1.35), "album_2x": dict(box=(80, 60), ink=2.0)}
ALBUM_CANVAS = (100, 80)  # one canvas for both, so they share the anchor (its centre)


def rounded_box(name, size, mats, centre, bevel, ink, w, mat_of=None):
    """A box `size` (x, y, z) with bevelled edges and an ink shell; mat_of(face centre) -> index."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=3, affect="EDGES", profile=0.5)
    if mat_of:
        for f in bm.faces:
            f.material_index = mat_of(f.calc_center_median())
    obs = props.outlined(name, bm, mats, centre, ink, w, subsurf=0)
    bm.free()
    return obs


def run_album():
    out = os.path.join(HERE, "renders", "stickers", "album")
    os.makedirs(out, exist_ok=True)
    files = {}
    for fname, spec in ALBUM.items():
        tk.clear_scene()
        tk.setup_stage((4.2, -9.4, 5.0), (0, 0, 0), key_loc=(3.0, -8.5, 7.5))
        cam = tk.scene().camera
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = 2.4
        ink = tk.ink("AlbumInk", (0.16, 0.13, 0.20))
        P_INK[0] = ink
        cover = tk.toon("Album_cover", (0.86, 0.28, 0.30), shade=(0.70, 0.56, 0.72))
        spine = tk.toon("Album_spine", (0.52, 0.16, 0.24), shade=(0.70, 0.56, 0.72))
        pages = tk.toon("Album_pages", (0.99, 0.95, 0.86), shade=(0.84, 0.76, 0.80))
        thread = tk.flat("Album_thread", (1.0, 0.92, 0.70))
        Wd, Ht, T, c = 1.80, 1.04, 0.46, 0.06  # width, height, thickness, cover board
        # back board, page block (inset from the top, bottom and fore-edge), front board
        rounded_box("Back", (Wd, c, Ht), [cover], (0, T / 2 - c / 2, 0), 0.02, ink, W0)
        rounded_box("Pages", (Wd - 0.05, T - 2 * c + 0.01, Ht - 0.04), [pages], (0.0, 0, 0), 0.02, ink, W0)
        rounded_box("Front", (Wd, c, Ht), [cover], (0, -T / 2 + c / 2, 0), 0.02, ink, W0)
        # the cloth spine: wraps round the left edge, a darker band on the front cover
        rounded_box("Spine", (0.34, T + 0.02, Ht + 0.02), [spine], (-Wd / 2 + 0.15, 0, 0), 0.05, ink, W0)
        # page lines along the fore-edge and the top (a couple of strokes: it's a stack of pages)
        tan = tk.flat("Album_pageline", (0.78, 0.66, 0.56))
        for j, y in enumerate((-0.09, 0.0, 0.09)):
            props.tube(f"LineR{j}", [Vector((Wd / 2 - 0.02, y, -Ht / 2 + 0.10)), Vector((Wd / 2 - 0.02, y, Ht / 2 - 0.10))],
                       0.011, tan, None, 0, around=6)
            props.tube(f"LineT{j}", [Vector((-Wd / 2 + 0.36, y, Ht / 2 - 0.015)), Vector((Wd / 2 - 0.08, y, Ht / 2 - 0.015))],
                       0.011, tan, None, 0, around=6)
        # stitches down the spine band's edge on the front
        x = -Wd / 2 + 0.33
        for j in range(5):
            z = -Ht / 2 + 0.17 + j * (Ht - 0.34) / 4
            props.tube(f"Stitch{j}", [Vector((x, -T / 2 - 0.015, z - 0.06)), Vector((x, -T / 2 - 0.015, z + 0.06))],
                       0.022, thread, None, 0, around=6)
        # a die-cut star sticker on the cover: a white rim disc, a gold star on it
        rim = tk.toon("Album_rim", (1.0, 1.0, 1.0), shade=(0.80, 0.82, 0.92))
        star_m = tk.toon("Album_star", (1.0, 0.80, 0.22), shade=(0.92, 0.66, 0.52))
        sc = Vector((0.16, -T / 2, 0.02))
        group(puffy("StarRim", star_outline(5, 0.56), 0.74, rim, W0, depth=0.10, segs=80), sc + Vector((0, -0.02, 0)))
        group(puffy("Star", star_outline(5, 0.50), 0.56, star_m, W0, depth=0.16, segs=80), sc + Vector((0, -0.06, 0.0)))
        cw, ch = ALBUM_CANVAS
        tmp = os.path.join(out, "_fit.png")
        for it in range(6):
            if it in (2, 4):
                set_ink(spec["ink"] * cam.data.ortho_scale / cw - W0)
            px = tk.load_rgba(tk.render(tmp, cw, ch, samples=4))
            y0, y1, x0, x1 = alpha_box(px)
            kx, ky = (x1 - x0) / spec["box"][0], (y1 - y0) / spec["box"][1]
            k = max(kx, ky)
            cam.data.shift_x = (cam.data.shift_x + ((x0 + x1) / 2 / cw - 0.5)) / k
            cam.data.shift_y = (cam.data.shift_y + ((y0 + y1) / 2 / cw - 0.5 * ch / cw)) / k
            cam.data.ortho_scale *= k
        os.remove(tmp)
        path = os.path.join(out, f"ui_{fname}.png")
        px = tk.load_rgba(tk.render(path, cw, ch))
        px[..., 3] = (px[..., 3] >= 0.5).astype(np.float32)
        tk.save_rgba(px, path)
        files[fname] = f"ui_{fname}.png"
        y0, y1, x0, x1 = alpha_box(px)
        print(f"ALBUM {fname}: {x1 - x0}x{y1 - y0}")
    with open(os.path.join(out, "ui_album_frames.json"), "w") as f:
        json.dump({"name": "ui_album", "anchor": [ALBUM_CANVAS[0] / 2, ALBUM_CANVAS[1] / 2], "frames": files}, f, indent=2)
    # review: both sizes at 1x and 4x on a dimmed room colour and on white
    a1, a2 = (tk.load_rgba(os.path.join(out, files[n])) for n in ("album", "album_2x"))
    rows = []
    for bg in ((0.20, 0.18, 0.28), (1.0, 1.0, 1.0), (0.80, 0.86, 0.92)):
        rows.append(np.concatenate([tk.over_backdrop(a1, bg), tk.over_backdrop(a2, bg)], axis=1))
    sheet = np.concatenate(rows[::-1], axis=0)
    tk.save_rgba(sheet, os.path.join(out, "album_sheet_x1.png"))
    tk.save_rgba(tk.upscale(sheet, 4), os.path.join(out, "album_sheet_x4.png"))


if PET in ("husky", "sausage_dog"):
    run_pet()
elif PET == "album":
    run_album()
print("DONE ->", OUT)
