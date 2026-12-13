"""Rig and animation frames for the baby pets. Imported by art/models/<pet>.py.

The pets are built from separate blobs (lib/toon.py), each with its own ink-outline shell, so the
rig is rigid: every blob (and its ".Outline" shell) is parented to exactly one bone, like a
puppet's pieces hanging off its joints. There is no skinning or weight painting. Shape keys
(Blink, Breathe, Plump) still work on top, because they live on the meshes.

Techniques used (names worth looking up):
  * armature + bone parenting   - an object parented to a bone follows that bone's transform
  * rest pose vs. pose          - poses are written as rotations about world-aligned axes at each
                                  bone's pivot, then converted into the bone's own axes
  * follow-through / overlap    - ears and tail tips lag the motion that drives them
  * limited animation           - a few strong frames at 8-12 fps, not smooth in-betweens
  * face layers                 - an expression is a small overlay sprite: a second render of the
                                  frame with the face changed, keeping only the pixels that differ

Frames come out at final device size (docs/design.md: "render at final pixel size"): the camera
is fitted so the pet stands `height_px` tall, then the canvas is padded (and the lens widened to
match) so a flicked tail or ear is never clipped. The pack builder crops each frame and stores
its offset from the anchor, a floor point under the pet.
"""
import base64
import json
import math
import os
import re

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Euler, Vector

from . import toon as tk

STATIC = ("BlobShadow",)  # scene objects that never move with the pet


class Bone:
    """A joint: `head` is the pivot the parts rotate about. Bones point straight up (only the
    pivot matters for a rigid rig), so their rest axes are the same for every bone."""

    def __init__(self, name, head, parent=None, length=0.25):
        self.name, self.head, self.parent, self.length = name, Vector(head), parent, length


def build_rig(bones, parts):
    """Create the armature and parent every mesh to a bone.

    parts: [(regex, bone name)], tested in order against each mesh's name (without ".Outline");
    the first match wins. Every mesh must match: an unrigged part would stay put while the rest
    of the pet moves, so a miss is an error, not a silent float.
    """
    data = bpy.data.armatures.new("Rig")
    arm = bpy.data.objects.new("Rig", data)
    tk.scene().collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for b in bones:
        eb = data.edit_bones.new(b.name)
        eb.head = b.head
        eb.tail = b.head + Vector((0, 0, b.length))
        eb.roll = 0.0
        if b.parent:
            eb.parent = data.edit_bones[b.parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.update()

    unrigged = []
    for ob in list(bpy.data.objects):
        if ob.type != "MESH" or ob.name.startswith(STATIC):
            continue
        base = ob.name[: -len(".Outline")] if ob.name.endswith(".Outline") else ob.name
        bone = next((b for pat, b in parts if re.fullmatch(pat, base)), None)
        if bone is None:
            unrigged.append(ob.name)
            continue
        world = ob.matrix_world.copy()
        ob.parent, ob.parent_type, ob.parent_bone = arm, "BONE", bone
        bpy.context.view_layer.update()
        ob.matrix_world = world  # keep it where it was (bone parenting measures from the bone's tail)
    if unrigged:
        raise ValueError(f"parts with no bone: {', '.join(sorted(unrigged))}")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


def pose(arm, rot=None, keys=None, loc=None):
    """Pose the rig. rot: {bone: (roll, pitch, yaw)} in degrees about world axes at the bone's
    pivot, for a pet facing +X: pitch > 0 dips the nose, yaw > 0 turns toward the pet's left,
    roll > 0 tips it toward its right. A child's rotation adds to its parent's. loc: {bone:
    (x, y, z)}, a shift in the same axes (world axes for root; for a child, the pet's own axes as
    its parents have turned them), applied before the bone's own rotation. Bones not listed go
    back to rest. keys: {shape key: value}."""
    rot, loc = rot or {}, loc or {}
    for pb in arm.pose.bones:
        r = Euler([math.radians(a) for a in rot.get(pb.name, (0.0, 0.0, 0.0))], "XYZ").to_matrix()
        b = pb.bone.matrix_local.to_3x3()
        pb.rotation_quaternion = (b.inverted() @ r @ b).to_quaternion()  # world axes -> bone axes
        pb.location = b.inverted() @ Vector(loc.get(pb.name, (0.0, 0.0, 0.0)))
    for k, v in (keys or {}).items():
        tk.set_key(k, v)
    bpy.context.view_layer.update()


def wave(t, cycles=1.0, lag=0.0):
    """sin over a looping frame time t in [0, 1): `cycles` per loop, delayed by `lag` (a fraction
    of one cycle). Whole cycles keep the loop seamless."""
    return math.sin(2.0 * math.pi * (cycles * t - lag))


def breath(t):
    """0 (out) .. 1 (in) once per loop, eased at both ends."""
    return 0.5 - 0.5 * math.cos(2.0 * math.pi * t)


def contact(arm, bones):
    """Where the posed pet meets the floor: (lowest z, (x, y) of the points within a hair of it),
    over the surfaces (not ink shells) of the meshes hanging off `bones`, with shape keys and
    subdivision applied. settle() shifts root by (0, -y, -z) to sit those points on the floor under
    the anchor, so a rolled-over pet's back touches the floor instead of floating or sinking."""
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for ob in bpy.data.objects:
        if ob.type != "MESH" or ob.parent != arm or ob.parent_bone not in bones or ob.name.endswith(".Outline"):
            continue  # (not an Empty hung off a bone, e.g. a held prop's root)
        ev = ob.evaluated_get(dg)
        me = ev.to_mesh()
        mw = ev.matrix_world
        pts += [mw @ v.co for v in me.vertices]
        ev.to_mesh_clear()
    z0 = min(p.z for p in pts)
    low = [p for p in pts if p.z < z0 + 0.03]
    return z0, (sum(p.x for p in low) / len(low), sum(p.y for p in low) / len(low))


def settle(arm, rot, keys=None, loc=None, bones=None, x=None, x_bones=None):
    """The pose's `loc` with root shifted so the pet rests on the floor (z = 0) with its contact
    under the anchor (y = 0): rolling over, it rolls on the spot along the floor, whatever touches
    down (feet, side, back), neither floating nor sinking. bones: only these parts count
    (default: all of them). x: also slide it along the floor so the lowest points of `x_bones`
    (default: the same parts) sit at this x; a pet turned side-on as it rolls otherwise drifts
    off its shadow, which the firmware draws under the anchor."""
    loc = dict(loc or {})
    loc.pop("root", None)
    pose(arm, rot, keys, loc)
    every = {b.name for b in arm.pose.bones}
    z0, (_, cy) = contact(arm, set(bones) if bones else every)
    loc["root"] = _to_arm(arm, (0.0, -cy, -z0))
    if x is not None:
        pose(arm, rot, keys, loc)
        _, (cx, _) = contact(arm, set(x_bones or bones or every))
        loc["root"] = _to_arm(arm, (x - cx, -cy, -z0))
    return loc


def _to_arm(arm, shift):
    """A world-axes shift as root's loc. The same numbers unless the armature object itself is
    scaled (lib/stage.py: the puppy is the rig scaled about its anchor), when root's loc is in the
    armature's smaller units. contact() measures in the world, with root at its given loc."""
    if tuple(arm.matrix_world.to_3x3()) == tuple(Euler().to_matrix()):
        return shift
    m = arm.matrix_world.to_3x3().inverted()
    return tuple(m @ Vector(shift))


def local_rot(parent_rot, want):
    """The (roll, pitch, yaw) to give a child bone so it ends up turned `want` in the world, under
    a parent turned `parent_rot` (both in pose()'s degrees). For counter-rotation: a head that stays
    upright while the body rolls over under it."""
    m = _euler(parent_rot).inverted() @ _euler(want)
    return tuple(math.degrees(a) for a in m.to_euler("XYZ"))


def local_shift(parent_rot, vec):
    """A world-axes shift `vec` as a child bone's loc (which is in its turned parent's axes)."""
    return tuple(_euler(parent_rot).inverted() @ Vector(vec))


def _euler(rot):
    return Euler([math.radians(a) for a in rot], "XYZ").to_matrix()


def measure_box(arm, bones, rot, keys, anchor_world, height_px, tmp_dir, expect_anchor=None, pad=2, loc=None):
    """On-screen box of only the meshes (and their ink) hanging off `bones`, in the given pose, in
    the absolute pixels of render_frames' canvas: (x0, y0, x1, y1), x1/y1 exclusive. The camera
    is fitted exactly as render_frames fits it, and its anchor must match `expect_anchor`. A real
    render of just those parts (alpha cut at 50%, like the pack), so it is measured, not guessed.
    loc: the pose's loc (pose()'s), e.g. a settled root, as the frame was rendered with it."""
    sc = tk.scene()
    cam = sc.camera
    lens0 = cam.data.lens
    static = [ob for ob in bpy.data.objects if ob.name.startswith(STATIC)]
    for ob in static:
        ob.hide_render = True
    saved = {k.name: k.value for ob in bpy.data.objects if getattr(ob.data, "shape_keys", None)
             for k in ob.data.shape_keys.key_blocks}
    pose(arm)
    lens = fit_camera(height_px, tmp_dir)
    W, H = 320 * pad, 240 * pad
    cam.data.lens = lens / pad
    bpy.context.view_layer.update()
    v = world_to_camera_view(sc, cam, Vector(anchor_world))
    anchor = (round(v.x * W, 2), round((1.0 - v.y) * H, 2))
    if expect_anchor is not None and max(abs(a - b) for a, b in zip(anchor, expect_anchor)) > 0.01:
        raise RuntimeError(f"mask camera does not match the frames': anchor {anchor} vs {expect_anchor}")
    pose(arm, rot, keys, loc)
    others = [ob for ob in bpy.data.objects
              if ob.type == "MESH" and ob.parent == arm and ob.parent_bone not in bones and not ob.hide_render]
    for ob in others:
        ob.hide_render = True
    tmp = os.path.join(tmp_dir, "_mask.png")
    box = _alpha_bbox(tk.load_rgba(tk.render(tmp, W, H)))
    os.remove(tmp)
    for ob in others + static:
        ob.hide_render = False
    pose(arm)
    for name, val in saved.items():
        tk.set_key(name, val)
    cam.data.lens = lens0
    y0, y1, x0, x1 = (int(b) for b in box)
    # Blender images are stored bottom row first: flip the rows to screen rows (top first).
    return (x0, H - y1, x1, H - y0), anchor


# ---------------------------------------------------------------- rendering
def _alpha_bbox(px, cut=0.5):
    ys, xs = np.where(px[..., 3] >= cut)
    return (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1) if len(ys) else None


def fit_camera(height_px, tmp_dir):
    """Scale the lens so the pet (as currently posed) stands height_px tall on a 320x240 frame.
    Perspective makes size not quite proportional to focal length, so it refines twice.

    A camera carrying a "fixed_lens" property (lib/stage.py: the puppy, which keeps the teen's lens
    so it really is smaller on screen) is not fitted: it gets that lens, as if fitted."""
    cam = tk.scene().camera
    if cam.data.get("fixed_lens"):
        cam.data.lens = cam.data["fixed_lens"]
        return cam.data.lens
    tmp = os.path.join(tmp_dir, "_fit.png")
    for _ in range(3):
        box = _alpha_bbox(tk.load_rgba(tk.render(tmp, 320, 240, samples=1)))
        cam.data.lens *= height_px / (box[1] - box[0])
    os.remove(tmp)
    return cam.data.lens


def render_frames(arm, out_dir, name, frames, overlays, anchor_world, height_px, fps, pad=2, swap=None):
    """Render each (frame name, rot, keys[, loc]) at device size, plus each overlay per frame.

    overlays: {overlay name: {shape key: value}}, e.g. {"blink": {"Blink": 1.0}}. For each frame
    the overlay is rendered with those keys set; only the region that changed is kept, saved as
    "<frame>_<overlay>". Writes <name>_frames.json for art/pack/build_pack.py.

    swap: {frame name: (shown, hidden)}, parts that only some frames have (e.g. a sleeping pose's
    own tail): every object in any `shown` list stays hidden (the camera fit included, so the
    anchor is the idle's) except in its frames, and each `hidden` list is hidden in its frame.
    """
    os.makedirs(out_dir, exist_ok=True)
    sc = tk.scene()
    cam = sc.camera
    lens0 = cam.data.lens
    hidden = [ob for ob in bpy.data.objects if ob.name.startswith(STATIC)]
    swap = swap or {}
    extras = {ob for shown, _ in swap.values() for ob in shown}
    for ob in hidden + list(extras):
        ob.hide_render = True
    pose(arm)
    lens = fit_camera(height_px, out_dir)
    W, H = 320 * pad, 240 * pad
    cam.data.lens = lens / pad  # wider view on a bigger canvas: same pixels per unit
    bpy.context.view_layer.update()
    v = world_to_camera_view(sc, cam, Vector(anchor_world))
    anchor = (round(v.x * W, 2), round((1.0 - v.y) * H, 2))

    files, comps = {}, []
    for fname, rot, keys, *loc in frames:  # an optional 4th item: pose()'s loc
        shown, gone = swap.get(fname, ((), ()))
        for ob in extras:
            ob.hide_render = ob not in shown
        was = [(ob, ob.hide_render) for ob in gone]
        for ob in gone:
            ob.hide_render = True
        for okeys in overlays.values():
            for k in okeys:
                tk.set_key(k, 0.0)
        pose(arm, rot, keys, loc[0] if loc else None)
        fn = f"{name}_{fname}.png"
        base = tk.load_rgba(tk.render(os.path.join(out_dir, fn), W, H))
        files[fname] = fn
        layers = []
        for oname, okeys in overlays.items():
            for k, val in okeys.items():
                tk.set_key(k, val)
            tmp = os.path.join(out_dir, "_overlay.png")
            changed = tk.load_rgba(tk.render(tmp, W, H))
            os.remove(tmp)
            for k in okeys:
                tk.set_key(k, 0.0)
            diff = np.abs(changed - base).max(axis=2) > 0.06
            ys, xs = np.where(diff)
            if not len(ys):
                continue
            y0, y1 = max(0, ys.min() - 2), min(H, ys.max() + 3)
            x0, x1 = max(0, xs.min() - 2), min(W, xs.max() + 3)
            layer = np.zeros_like(changed)
            layer[y0:y1, x0:x1] = changed[y0:y1, x0:x1]
            ofn = f"{name}_{fname}_{oname}.png"
            tk.save_rgba(layer, os.path.join(out_dir, ofn))
            files[f"{fname}_{oname}"] = ofn
            layers.append(changed)
        comps.append((fname, base, layers))
        for ob, h in was:
            ob.hide_render = h
    pose(arm)
    for ob in hidden:
        ob.hide_render = False
    for ob in extras:  # parts only some frames have go back to hidden
        ob.hide_render = True
    cam.data.lens = lens0

    with open(os.path.join(out_dir, f"{name}_frames.json"), "w") as f:
        json.dump({"name": name, "anchor": list(anchor), "fps": fps, "frames": files}, f, indent=2)
    _review(out_dir, name, comps, anchor, fps)
    return anchor


def _review(out_dir, name, comps, anchor, fps):
    """A sheet of every frame (top: as rendered, bottom: with the first overlay) at 2x, and a
    flipbook page that plays the loop at true device size and 3x, blinking now and then."""
    boxes = [_alpha_bbox(c) for _, b, ls in comps for c in [b, *ls]]
    y0, y1 = min(b[0] for b in boxes) - 4, max(b[1] for b in boxes) + 4
    x0, x1 = max(0, min(b[2] for b in boxes) - 14), max(b[3] for b in boxes) + 14  # gaps between cells
    crop = lambda px: tk.over_backdrop(px[y0:y1, x0:x1])  # noqa: E731
    top = np.concatenate([crop(b) for _, b, _ in comps], axis=1)
    rows = [top]
    if comps[0][2]:
        rows.append(np.concatenate([crop(ls[0]) for _, _, ls in comps], axis=1))
    # Blender images are stored bottom row first: stack so the first row ends up on top.
    tk.save_rgba(tk.upscale(np.concatenate(rows[::-1], axis=0), 2), os.path.join(out_dir, f"{name}_sheet_x2.png"))

    def uri(px):
        tmp = os.path.join(out_dir, "_flip.png")
        tk.save_rgba(crop(px), tmp)
        with open(tmp, "rb") as f:
            data = base64.b64encode(f.read()).decode()
        os.remove(tmp)
        return "data:image/png;base64," + data

    frames = [uri(b) for _, b, _ in comps]
    blinks = [uri(ls[0]) if ls else uri(b) for _, b, ls in comps]
    w, h = x1 - x0, y1 - y0
    html = f"""<!doctype html><meta charset="utf-8"><title>{name} idle</title>
<style>body{{font:15px system-ui;margin:24px;background:#eee}}img{{image-rendering:pixelated;
margin-right:24px;vertical-align:bottom}}</style>
<h1>{name}: idle loop</h1><p>{len(frames)} frames at {fps} fps, with a blink every few seconds.
Left: true device size on a ~200 ppi screen is smaller still; right: 3x.</p>
<img id="a" width="{w}" height="{h}"><img id="b" width="{w * 3}" height="{h * 3}">
<script>
const F = {json.dumps(frames)}, B = {json.dumps(blinks)};
let i = 0, blinkUntil = 0, nextBlink = Date.now() + 1500;
setInterval(() => {{
  const now = Date.now();
  if (now > nextBlink) {{ blinkUntil = now + 150; nextBlink = now + 2000 + Math.random() * 3000; }}
  const src = (now < blinkUntil ? B : F)[i];
  a.src = b.src = src; i = (i + 1) % F.length;
}}, {round(1000 / fps)});
</script>"""
    with open(os.path.join(out_dir, f"{name}_flipbook.html"), "w") as f:
        f.write(html)


# ---------------------------------------------------------------- parts added after the rig
def attach(arm, objects, bone):
    """Parent parts made after build_rig (e.g. a sleeping pose's own tail) to `bone`, as build_rig
    does: built with the rig at rest, they keep their place."""
    pose(arm)
    for ob in objects:
        world = ob.matrix_world.copy()
        ob.parent, ob.parent_type, ob.parent_bone = arm, "BONE", bone
        bpy.context.view_layer.update()
        ob.matrix_world = world


def add_key(objects, name, fn):
    """A shape key added to finished meshes (and their ink shells) after their own frames are
    rendered, so those stay as they were: fn(local vertex position) -> new position. A mesh with no
    keys yet gets its Basis first. The key starts at 0."""
    for ob in objects:
        if ob.data.shape_keys is None:
            ob.shape_key_add(name="Basis")
        kb = ob.shape_key_add(name=name, from_mix=False)
        for v, d in zip(ob.data.vertices, kb.data):
            d.co = fn(v.co.copy())
        kb.value = 0.0


def to_rest(arm, bone, p_world):
    """Where a posed world point sits in `bone`'s rest frame: to build a part that, hung off that
    bone, lands on the point in this pose (a tail tip over the nose)."""
    pb = arm.pose.bones[bone]
    p = Vector(p_world)
    if tuple(arm.matrix_world) != tuple(Euler().to_matrix().to_4x4()):  # (a scaled rig: lib/stage.py)
        p = arm.matrix_world.inverted() @ p
    return pb.bone.matrix_local @ pb.matrix.inverted() @ p


def bead_path(points, n=12):
    """A smooth curve through points (Catmull-Rom), as a dense list of positions."""
    pts = [Vector(p) for p in points]
    P = [pts[0] * 2 - pts[1]] + pts + [pts[-1] * 2 - pts[-2]]
    out = []
    for i in range(1, len(P) - 2):
        a, b, c, d = P[i - 1], P[i], P[i + 1], P[i + 2]
        for k in range(n):
            t = k / n
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(pts[-1])
    return out


def along(path, u):
    """The point a fraction u (0..1) of the way along a bead_path, by length."""
    lens = [0.0]
    for a, b in zip(path, path[1:]):
        lens.append(lens[-1] + (b - a).length)
    s = u * lens[-1]
    for i in range(1, len(lens)):
        if lens[i] >= s:
            f = (s - lens[i - 1]) / max(1e-9, lens[i] - lens[i - 1])
            return path[i - 1].lerp(path[i], f)
    return path[-1]
