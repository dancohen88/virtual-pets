"""Growth stages of the art (Stage 8, GitHub issue #32; docs/design.md "a new, smaller puppy").

The baby is a new, smaller puppy (the teen concepts' "P", lib/teen.py); the art made through Stage 7
carries on unchanged as the teen. Every pet script makes today's art (the teen) when STAGE is unset,
exactly as before, into art/models/renders/<pet>/. With STAGE=puppy it makes the puppy instead, with
the same file and frame names, into art/models/renders/<pet>/puppy/ (its own .blend there too, which
the later passes open). The pack lists the puppy's frames JSONs as "baby" and today's as "teen"
(art/pack/packs.json), so the launch firmware draws the puppy under the sprite names it already knows.

    STAGE=puppy blender --background --factory-startup --python art/models/sausage_dog.py
    STAGE=puppy blender ... --python art/models/sausage_dog_looks.py   (then excited.py, fetch.py)

How the puppy is made smaller (docs/design.md: today's camera and anchor, not a new fit, so it
really is smaller on screen):
  * the armature OBJECT is scaled about the anchor (scale_about_anchor), so every pose, loc and
    shape key of the scripts works as written and the whole pet comes out smaller; its ink shells
    are built 1/scale thick so the line stays the teen's width.
  * the camera keeps the teen's lens: a "fixed_lens" property on it, which rig.fit_camera returns
    instead of fitting (saved in the .blend, so the later passes get it too).
  * rig.settle measures in the world and converts its shift into the scaled armature's units.
"""
import os

import bpy
from mathutils import Vector

PUPPY = "puppy"


def stage():
    """The STAGE env var: "puppy", or None for today's art (the teen)."""
    s = os.environ.get("STAGE") or None
    if s not in (None, PUPPY):
        raise ValueError(f"STAGE={s}: only STAGE=puppy (or unset, for today's art)")
    return s


def puppy():
    return stage() == PUPPY


def out_root(models_dir, pet):
    """Where a pet's renders go: art/models/renders/<pet>/ (today's), or its puppy/ subfolder."""
    root = os.path.join(models_dir, "renders", pet)
    return os.path.join(root, PUPPY) if puppy() else root


def fix_lens(lens_320):
    """Pin the camera's lens (the 320-wide lens rig.fit_camera would return) instead of fitting."""
    bpy.context.scene.camera.data["fixed_lens"] = lens_320


def scale_about_anchor(arm, scale, anchor_world, z_shift=0.0):
    """Scale the whole rig about the anchor (a floor point): the anchor stays where it is on screen.
    z_shift lifts or sinks it so its feet stand as deep as the teen's do."""
    ax = Vector(anchor_world)
    arm.scale = (scale, scale, scale)
    arm.location = (ax.x * (1.0 - scale), ax.y * (1.0 - scale), z_shift)
    bpy.context.view_layer.update()


class unscaled:
    """The rig at full size for a while: parts built late, in the teen's world coordinates (as the
    scripts compute them from the model's measurements), are hung on their bones (rig.attach) inside
    this, so scaling the rig back takes them along with the rest of the pet."""

    def __init__(self, arm):
        self.arm = arm

    def __enter__(self):
        self.saved = (tuple(self.arm.scale), tuple(self.arm.location))
        self.arm.scale, self.arm.location = (1.0, 1.0, 1.0), (0.0, 0.0, 0.0)
        bpy.context.view_layer.update()
        return self.arm

    def __exit__(self, *exc):
        self.arm.scale, self.arm.location = self.saved
        bpy.context.view_layer.update()


def project(arm, bone, rest_world, rot, keys, anchor):
    """A point on `bone` (given in the rest pose's world coordinates, as the scripts build parts),
    posed with rot/keys, in render_frames' canvas (640x480, the fixed lens / 2), as an offset from
    the rounded anchor (whole pixels, as the pack stores points)."""
    from bpy_extras.object_utils import world_to_camera_view
    from . import rig
    sc = bpy.context.scene
    cam = sc.camera
    lens0, res0 = cam.data.lens, (sc.render.resolution_x, sc.render.resolution_y)
    cam.data.lens = cam.data["fixed_lens"] / 2
    sc.render.resolution_x, sc.render.resolution_y = 640, 480
    rig.pose(arm, rot, keys)
    pb = arm.pose.bones[bone]
    p = arm.matrix_world @ pb.matrix @ pb.bone.matrix_local.inverted() @ Vector(rest_world)
    v = world_to_camera_view(sc, cam, p)
    cam.data.lens = lens0
    sc.render.resolution_x, sc.render.resolution_y = res0
    rig.pose(arm)
    return (round(v.x * 640 - round(anchor[0])), round((1.0 - v.y) * 480 - round(anchor[1])))
