"""Concept stills for the growth stages (Stage 8, GitHub issue #30): the teen (and puppy) looks,
rendered from the baby idle's own camera so every variant is at the same pixel scale.

A pet script run with TEEN=<variant> builds its model with that variant's proportions, then calls
`concept()` instead of rendering its frames, and stops. With no TEEN set, nothing here runs and the
script makes exactly the baby's outputs. Outputs: art/models/renders/<pet>/teen_concepts/.

    TEEN=baby  the model unchanged: fits the camera exactly as render_frames does for the idle (same
               geometry, same keys), saves that lens for the other variants, and its still must
               match the baby's idle0 pixel for pixel. Run it first.
    TEEN=A/B/C/P  read the saved lens, so their pixels are the baby's pixels.

Each variant writes <pet>_<variant>.png (the standing still, 640x480 canvas like the frames, so
its anchor is the frames' anchor), <pet>_<variant>_plump.png (Plump = 1) and <pet>_<variant>.json:
anchor, bounding boxes (from the anchor, alpha cut at 50% as the pack does) and measured points:
the mouth (front of the jaws), the head box (head and ear parts only, from a mask render).

Scale: `scale` (from the variant's dict) grows or shrinks the whole pet about its anchor with the
root bone's pose scale; build the ink shells `1/scale` thick so the line stays the baby's width.
"""
import json
import os

import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

from . import rig
from . import toon as tk

PAD = 2
W, H = 320 * PAD, 240 * PAD


def variant():
    """The TEEN env var, or None (the normal baby build)."""
    return os.environ.get("TEEN") or None


def _anchor(anchor_world):
    sc = tk.scene()
    sc.render.resolution_x, sc.render.resolution_y = W, H
    bpy.context.view_layer.update()
    v = world_to_camera_view(sc, sc.camera, Vector(anchor_world))
    return (round(v.x * W, 2), round((1.0 - v.y) * H, 2))


def _bbox(path):
    px = tk.load_rgba(path)
    b = rig._alpha_bbox(px)
    y0, y1, x0, x1 = (int(v) for v in b)
    return [x0, H - y1, x1, H - y0]  # screen rows, top first; x1/y1 exclusive


def concept(arm, pet, name, rot, keys, anchor_world, height_px, out_root, baby_json, scale=1.0,
            mouth=None, head_bones=("head", "ear.L", "ear.R"), extra=None):
    """Render the still and its plump twin, measure them, write the JSON. rot/keys: the standing
    pose (the idle's first frame). mouth: a world point (front of the jaws) in the rest pose,
    or an object name whose world position is used. Returns the JSON dict."""
    out = os.path.join(out_root, "teen_concepts")
    os.makedirs(out, exist_ok=True)
    sc = tk.scene()
    cam = sc.camera
    static = [ob for ob in bpy.data.objects if ob.name.startswith(rig.STATIC)]
    for ob in static:
        ob.hide_render = True
    with open(baby_json) as f:
        expect = json.load(f)["anchor"]
    lens_json = os.path.join(out, f"{pet}_lens.json")
    rig.pose(arm)
    if name == "baby":  # exactly render_frames' fit: same geometry, keys as the idle sees them
        lens = rig.fit_camera(height_px, out) / PAD
        rig.pose(arm, rot, keys)
        floor, _ = rig.contact(arm, {b.name for b in arm.pose.bones})  # how deep its feet sit
        with open(lens_json, "w") as f:
            json.dump({"lens": lens, "floor": floor}, f)
        rig.pose(arm)
    else:
        with open(lens_json) as f:
            saved = json.load(f)
        lens, floor = saved["lens"], saved["floor"]
    cam.data.lens = lens
    anchor = _anchor(anchor_world)
    if max(abs(a - b) for a, b in zip(anchor, expect)) > 0.01:
        raise RuntimeError(f"{pet} {name}: anchor {anchor} != the idle's {expect}")

    # The whole pet scaled about its anchor: root's pose scale, and a shift keeping the anchor put.
    root = arm.pose.bones["root"]
    root.scale = (scale, scale, scale)
    ax = anchor_world[0]
    loc = {"root": (ax * (1.0 - scale), 0.0, 0.0)}
    loc = dict(loc)
    rig.pose(arm, rot, keys, loc)
    # Sit it on the floor as the baby does (a longer leg or a slouch must not float or sink): its
    # lowest point as deep as the baby's feet (rig.settle's idea, measured against the baby).
    z0, _ = rig.contact(arm, {b.name for b in arm.pose.bones})
    shift = 0.0 if name == "baby" else floor - z0
    loc["root"] = (loc["root"][0], 0.0, shift)
    rig.pose(arm, rot, keys, loc)

    res = {"pet": pet, "variant": name, "anchor": anchor, "scale": scale, "lens": lens, "floor_shift": shift}
    still = tk.render(os.path.join(out, f"{pet}_{name}.png"), W, H)
    res["box"] = _bbox(still)
    # Points measured in this pose: the mouth's screen position (projected), the head box (a mask).
    def posed(v):  # an object's name, or a rest-pose world point on the head bone, as posed now
        if isinstance(v, str):
            return bpy.data.objects[v].matrix_world.translation
        pb = arm.pose.bones["head"]
        return arm.matrix_world @ pb.matrix @ pb.bone.matrix_local.inverted() @ Vector(v)
    for k, v in dict(extra or {}, **({"mouth": mouth} if mouth is not None else {})).items():
        q = world_to_camera_view(sc, cam, posed(v))
        res[k] = [round(q.x * W, 1), round((1.0 - q.y) * H, 1)]
    others = [ob for ob in bpy.data.objects
              if ob.type == "MESH" and ob.parent == arm and ob.parent_bone not in head_bones and not ob.hide_render]
    for ob in others:
        ob.hide_render = True
    tmp = os.path.join(out, "_mask.png")
    res["headbox"] = _bbox(tk.render(tmp, W, H, samples=8))
    os.remove(tmp)
    for ob in others:
        ob.hide_render = False

    rig.pose(arm, rot, dict(keys, Plump=1.0), loc)  # (feet where they were, as the game's Plump key does)
    plump = tk.render(os.path.join(out, f"{pet}_{name}_plump.png"), W, H)
    res["plump_box"] = _bbox(plump)
    rig.pose(arm, rot, keys)
    root.scale = (1.0, 1.0, 1.0)
    for ob in static:
        ob.hide_render = False

    def rel(b):
        return [b[0] - round(anchor[0]), b[1] - round(anchor[1]), b[2] - round(anchor[0]), b[3] - round(anchor[1])]
    res["box_from_anchor"] = rel(res["box"])
    res["plump_box_from_anchor"] = rel(res["plump_box"])
    res["size"] = [res["box"][2] - res["box"][0], res["box"][3] - res["box"][1]]
    res["plump_size"] = [res["plump_box"][2] - res["plump_box"][0], res["plump_box"][3] - res["plump_box"][1]]
    with open(os.path.join(out, f"{pet}_{name}.json"), "w") as f:
        json.dump(res, f, indent=2)
    print("TEEN", pet, name, "size", res["size"], "plump", res["plump_size"], "box", res["box_from_anchor"])
    return res
