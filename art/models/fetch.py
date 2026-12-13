"""Fetch art for the free ball (Stage 7, GitHub issue #22; docs/design.md Shop > "The free ball and
fetch"), per pet, and the ball itself. The firmware moves the pet left and right and mirrors the
travelling poses about the anchor (scaleX -1) to go left, so every travelling pose faces screen
right and is centred on the idle's anchor.

Run from the project root, after art/models/<pet>.py (it opens the .blend that writes and never
saves it back, so no earlier output changes):
    blender --background --factory-startup --python art/models/fetch.py
    PETS=husky ONLY=run,carry blender ...     # one pet, some loops
    STAGE=puppy blender ...     # the puppy's (lib/stage.py), after STAGE=puppy <pet>.py

Outputs in art/models/renders/<pet>/fetch/: one frames JSON per loop (the pack's "baby" group, so
baby/<loop><i>), each with "loops" (frames, fps), and "points" / "events" where it has them:
  run        a dash, empty mouth. Sausage dog: 8 frames at 12 fps, two trotting strides (the short
             legs scurrying, ears streaming back). Husky: 6 at 12 fps, one bounding stride.
  carry      the run with the ball in its jaws (the same stride, chin up).
  turn       turn0: halfway from the idle facing to side-on, a first step; turn1: facing you,
             which looks the same mirrored, to turn round through (idle -> turn1 -> mirrored
             turn0 -> mirrored run). carryturn0/1: the same holding the ball.
  grab       4 frames at 12 fps, played once from the run: brakes, head down, bites (grab2, event
             "bite": the ball shows in the jaws from here), up with it. Point @grab: the ball's
             middle at the bite, resting on the floor.
  drop       5 frames at 10 fps, played once from the idle facing with the ball: chin up, head
             dips, lets go (drop2, event "release": no ball; point @drop is its middle there), and
             a step from idle0. The sausage dog's snatch can play it backwards.
  ready      4 frames at 8 fps, a loop with blinks (ready<i>_blink): a play bow facing you while
             you hold the ball.
  puffed     4 frames at 10 fps, a loop with blinks: played out, lying flat, tongue out, panting.
  skid       husky only, 5 frames at 12 fps, played once, carrying: front paws braced, leaning
             back, sliding to a stop.
and <pet>_ball_frames.json (the pack's "props" group): props/ball0..3, the tennis ball (lib/props.py
ball, the Ball chaser sticker's), 24 px across with its ink, rolling toward screen right (play them
backwards to roll left), anchored at its middle, no shadow. Each pet's from its own camera, so it
matches the ball in that pet's jaws exactly.

Techniques used (names worth looking up):
  * longer legs by moving the pivot - the Legs key (made for belly rubs) grows a shin and paw; the
                     leg bones are shifted up into the body so the paws stand where they did, and
                     swinging them from that high "shoulder" and "hip" gives a stride
  * held prop on a bone - the ball is hung off the head bone at rest, so it rides with every pose
  * bisection       - the bite's head pitch is solved so the held ball's bottom touches the floor
  * swap lists      - parts shown or hidden per frame (the ball, the far eye side-on, the mouths)
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import looks_common as lc  # noqa: E402
from lib import props  # noqa: E402
from lib import rig  # noqa: E402
from lib import stage  # noqa: E402
from lib import toon as tk  # noqa: E402

# STAGE=puppy (lib/stage.py): the puppy's .blend in, renders/<pet>/puppy/fetch/ out. Its ball is the same
# 24 px ball (the pack's one props/ball), so the ball in its jaws is today's size.

PETS = [p for p in os.environ.get("PETS", "sausage_dog,husky").split(",") if p]
ONLY = set(filter(None, os.environ.get("ONLY", "").split(",")))
BALL_PX = 24          # across, ink included, on the device (docs/design.md: "the ball (24 px...)")
W, H = 640, 480       # render_frames' canvas (pad 2: the same pixels per unit as the device, a bigger frame)


def wanted(loop):
    return not ONLY or loop in ONLY


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


class Pet:
    """The pet's scene, opened from its .blend (never saved back), and its camera's geometry."""

    def __init__(self, pet, target, height, rest):
        self.name, self.height = pet, height
        self.arm = lc.open_pet(pet)
        self.ink = bpy.data.materials["Ink"]
        self.anchor_w = Vector((target[0], 0, 0))
        self.rest = dict(rest)
        cam = tk.scene().camera
        c = Vector((cam.location.x - target[0], cam.location.y - target[1], 0)).normalized()
        self.to_cam, self.screen_r = c, Vector((-c.y, c.x, 0))
        self.side_yaw = math.degrees(math.atan2(self.screen_r.y, self.screen_r.x))  # +X to screen right
        with open(os.path.join(stage.out_root(HERE, pet), "baby", f"{pet}_baby_frames.json")) as f:
            self.idle_anchor = json.load(f)["anchor"]
        rig.pose(self.arm, keys=self.rest)
        self.cam = tk.scene().camera
        self.cam_h = H
        with lc.fitted_camera(self.arm, height, self.rest):
            self.lens = self.cam.data.lens  # the frames' lens (fitted, then halved for the 640x480 canvas)
            a = Vector(lc.project(self.anchor_w))
            b = Vector(lc.project(self.anchor_w + self.screen_r))
            self.ppu = (b - a).length  # pixels per world unit at the anchor
            if (a - Vector(self.idle_anchor)).length > 0.02:
                raise RuntimeError(f"{pet}: camera anchor {tuple(a)} != idle {self.idle_anchor}")
        print(f"{pet}: side yaw {self.side_yaw:.1f}, {self.ppu:.2f} px/unit")

    def pose(self, rot=None, keys=None, loc=None):
        rig.pose(self.arm, rot, dict(self.rest, **(keys or {})), loc)

    def project(self, p):
        """A world point -> absolute render pixel, through the frames' camera."""
        lens0 = self.cam.data.lens
        self.cam.data.lens = self.lens
        bpy.context.view_layer.update()
        q = lc.project(p)
        self.cam.data.lens = lens0
        bpy.context.view_layer.update()
        return q

    def screen_box(self, rot, keys, loc, extra=()):
        """Projected box (x0, y0, x1, y1) of the posed surfaces (ink not included: about 2 px more)
        in absolute render pixels, from the fitted camera."""
        lens0 = self.cam.data.lens
        self.cam.data.lens = self.lens
        self.pose(rot, keys, loc)
        dg = bpy.context.evaluated_depsgraph_get()
        xs, ys = [], []
        for ob in list(self.arm.children) + list(extra):
            if ob.type != "MESH" or ob.hide_render or ob.name.endswith(".Outline"):
                continue
            ev = ob.evaluated_get(dg)
            me = ev.to_mesh()
            mw = ev.matrix_world
            for v in me.vertices[::3]:
                x, y = lc.project(mw @ v.co)
                xs.append(x)
                ys.append(y)
            ev.to_mesh_clear()
        self.cam.data.lens = lens0
        self.pose()
        return min(xs), min(ys), max(xs), max(ys)


def make_ball(P, name, diameter):
    """props.ball at `diameter` (felt, not ink), with the pet's ink and line weight, hidden."""
    root, obs = props.ball(name, diameter, P.ink, 0.035)
    for ob in obs:
        ob.hide_render = True
    return root, obs


def render_loop(P, loop, frames, swap=None, fps=12, loops=None, points=None, events=None, overlays=None):
    """Render one loop with the idle's camera into renders/<pet>/fetch/, check its anchor against
    the idle's, add loops, points (absolute render pixels) and events to its frames JSON, and write
    1x and 3x contact sheets on the backdrop."""
    out = os.path.join(stage.out_root(HERE, P.name), "fetch")
    name = f"{P.name}_baby_{loop}"
    P.pose()
    anchor = rig.render_frames(P.arm, out, name, frames, overlays or {}, anchor_world=tuple(P.anchor_w),
                               height_px=P.height, fps=fps, swap=swap)
    if max(abs(a - b) for a, b in zip(anchor, P.idle_anchor)) > 0.01:
        raise RuntimeError(f"{loop}: anchor {anchor} != the idle's {P.idle_anchor}")
    path = os.path.join(out, f"{name}_frames.json")
    with open(path) as f:
        spec = json.load(f)
    spec["loops"] = loops or {loop: {"frames": len(frames), "fps": fps}}
    if points:
        spec["points"] = {k: [round(v[0], 2), round(v[1], 2)] for k, v in points.items()}
    if events:
        spec["events"] = events
    with open(path, "w") as f:
        json.dump(spec, f, indent=2)
    lc.sheet(out, name, spec)
    return path


def ball_frame(P, axis_name, ang):
    """The ball's orientation: its seam's symmetry axis `axis_name` along the roll axis (-to_cam,
    horizontal), turned `ang` degrees about it (rolling toward screen right)."""
    roll = -P.to_cam
    a = {"x": Vector((1, 0, 0)), "y": Vector((0, 1, 0)), "z": Vector((0, 0, 1))}[axis_name]
    q = a.rotation_difference(roll)
    from mathutils import Quaternion
    return (Quaternion(roll, math.radians(ang)) @ q).to_matrix().to_4x4()


# ---------------------------------------------------------------- shared by both pets
def mouth_ball(P, name, centre, d):
    """A ball held in the jaws: built at `centre` (a world point with the pet at rest) and hung off
    the head bone, so it rides with the head in every pose. Hidden but in the frames that show it."""
    P.pose()
    root, obs = make_ball(P, name, d)
    bpy.context.view_layer.update()
    root.matrix_world = Matrix.Translation(centre) @ ball_frame(P, "z", 20)
    bpy.context.view_layer.update()
    w = root.matrix_world.copy()
    root.parent, root.parent_type, root.parent_bone = P.arm, "BONE", "head"
    bpy.context.view_layer.update()
    root.matrix_world = w
    bpy.context.view_layer.update()
    return root, obs


def ball_centre(P, root, rot, keys, loc):
    P.pose(rot, keys, loc)
    c = root.matrix_world.translation.copy()
    P.pose()
    return c


def solve(f, lo, hi, want, n=30):
    """x in [lo, hi] with f(x) = want, for f monotonic (bisection)."""
    flo = f(lo) - want
    for _ in range(n):
        mid = 0.5 * (lo + hi)
        fm = f(mid) - want
        if (fm < 0) == (flo < 0):
            lo, flo = mid, fm
        else:
            hi = mid
    return 0.5 * (lo + hi)


def ball_props(P, d):
    """The loose ball: props/ball0..3, rolling toward screen right (play them backwards to roll left).
    Its seam repeats every half turn, so the four frames step 45 degrees: one frame per eighth of the
    circumference travelled (24 px across: about 9.4 px a frame). Anchored at its middle; no shadow
    (the firmware draws one). From the pet's own camera, so it matches the ball in its mouth."""
    centre = P.anchor_w + Vector((0, 0, d / 2))
    layers = {}
    for k in range(4):
        root, obs = make_ball(P, f"Loose{k}", d)
        root.matrix_world = Matrix.Translation(centre) @ ball_frame(P, "z", 45 * k)
        layers[f"ball{k}"] = obs
    out = os.path.join(stage.out_root(HERE, P.name), "fetch")
    # render_props un-hides every part of the pet when it's done, including the parts only some
    # frames show (the husky's sleeping tail, the sausage dog's snoring mouth): put them back after.
    was = [(ob, ob.hide_render) for ob in bpy.data.objects]
    spec = props.render_props(P.arm, out, f"{P.name}_ball", layers, tuple(P.anchor_w), tuple(centre), P.height,
                              expect_anchor=P.idle_anchor, rest_keys=P.rest)
    for ob, h in was:
        ob.hide_render = h
    pxs = [tk.load_rgba(os.path.join(out, spec["frames"][f"ball{k}"])) for k in range(4)]
    ax, ay = round(spec["anchor"][0]), P.cam_h - round(spec["anchor"][1])
    row = np.concatenate([tk.over_backdrop(p[ay - 16:ay + 16, ax - 16:ax + 16]) for p in pxs], axis=1)
    tk.save_rgba(tk.upscale(row, 6), os.path.join(out, f"{P.name}_ball_sheet_x6.png"))
    for p in pxs:
        ys, xs = np.where(p[..., 3] >= 0.5)
        if xs.max() - xs.min() + 1 != BALL_PX or ys.max() - ys.min() + 1 != BALL_PX:
            raise RuntimeError(f"ball is {xs.max() - xs.min() + 1}x{ys.max() - ys.min() + 1} px, not {BALL_PX}")
    return spec


# ================================================================ husky
def husky():
    REST = {"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0, "Yawn": 0.0, "Plump": 0.0}
    P = Pet("husky", (0.25, 0.0, 0.85), 108, REST)
    arm = P.arm
    FLOOR = {b.name for b in arm.pose.bones if not b.name.startswith("tail")}
    LEGS = ("FL", "FR", "HL", "HR")
    HIP_UP = 0.16   # with the Legs key out, the leg pivots move up into the body: a shoulder and a hip
    D = (BALL_PX - 2 * 0.035 * P.ppu) / P.ppu   # the ball's felt across, world units: 24 px with its ink

    # Half-shut lids with no lash line, for puffed (as husky_looks.py makes them), and a tongue that
    # lolls right out and down for panting.
    lc.key_between(lc.objs("Lid.L", "Lid.R"), "Droop", "Basis", "Blink", 0.5)
    FWD = Vector((math.cos(-0.38), math.sin(-0.38), 0))
    rig.add_key(lc.objs("Tongue"), "Pant", lambda co: co * 1.5 + FWD * 0.06 + Vector((0, 0, -0.12)))
    P.rest.update(Droop=0.0, Pant=0.0)
    REST = P.rest

    def idle_rot(t):
        b = rig.breath(t)
        return {"head": (0, -3.0 * b, 0), "ear.L": (-4.0 * rig.wave(t, lag=0.15), 0, 0),
                "ear.R": (4.0 * rig.wave(t, lag=0.15), 0, 0), "tail.0": (0, 0, 22.0 * rig.wave(t, 2)),
                "tail.1": (0, 0, 14.0 * rig.wave(t, 2, lag=0.12)), "tail.2": (0, 0, 10.0 * rig.wave(t, 2, lag=0.25))}, b

    def side_pose(yaw, pitch, lift, legs, wrist, head, ears, tail, keys, head_yaw=-32, body=None):
        """A travelling pose: the Legs key out, legs swung (pitch, + back) about pivots high in the
        body; settled on the floor, then lifted `lift`. head: (roll, pitch, yaw) on top of a turn
        toward the camera (head_yaw), so the face isn't lost in profile."""
        rot = {"root": (0, pitch, yaw), "head": add(head, (0, 0, head_yaw)),
               "ear.L": (-ears[0], ears[1], 0), "ear.R": (ears[0], ears[1], 0),
               "tail.0": (0, tail[0], tail[1]), "tail.1": (0, tail[0] * 0.5, tail[1] * 0.6),
               "tail.2": (0, tail[0] * 0.4, tail[1] * 0.4)}
        for leg, a in zip(LEGS, legs):
            rot[f"leg.{leg}"] = (0, a, 0)
            rot[f"paw.{leg}"] = (0, wrist.get(leg, 0.0), 0)
        loc = {f"leg.{leg}": (0, 0, HIP_UP) for leg in LEGS}
        if body:
            loc["body"] = body
        k = dict(REST, **keys, Legs=1.0)
        loc = rig.settle(arm, rot, k, loc, bones=FLOOR)
        loc["root"] = (loc["root"][0], loc["root"][1], loc["root"][2] + lift)
        return rot, k, loc

    # Side-on, the far eye (built to face the camera from the 3/4 view) sits on the head's outline
    # as a blue speck, and its brow dot pokes out above it: hidden in side-on frames (one eye, a profile).
    FAR = lc.objs("Eye.L", "Pupil.L", "Glint.L", "Lid.L", "Lash.L", "BrowDot.L")
    TONGUE = lc.objs("Tongue")
    # The ball in his jaws: under the front of the snout, its top inside the muzzle so the jaws read
    # as closed round it.
    P.pose()
    sn = bpy.data.objects["Snout"].matrix_world
    s_fwd, s_up = sn.col[0].xyz.normalized(), sn.col[2].xyz.normalized()
    fwd, down = 0.14, 0.20
    if lc.look(arm, "scale", 1.0) != 1.0:  # the puppy's shorter snout: the same spots on it, measured
        co = [v.co for v in bpy.data.objects["Snout"].data.vertices]
        fwd = 0.14 / 0.36 * (max(c.x for c in co) - min(c.x for c in co)) / 2 * sn.col[0].xyz.length
        down = 0.20 / 0.25 * (max(c.z for c in co) - min(c.z for c in co)) / 2 * sn.col[2].xyz.length
        print(f"puppy held ball: {fwd:.3f} along the snout, {down:.3f} under it")
    held, held_obs = mouth_ball(P, "Held", sn.translation + s_fwd * fwd - s_up * down, D)

    # ---- run: a bounding gallop, one stride a loop, 6 frames at 12 fps (0.5 s a stride).
    Y = P.side_yaw - 6   # a touch toward the camera: his chest and the white of his front show
    # pitch, lift, legs (FL, FR, HL, HR), wrists, head, ears (roll, pitch), tail (pitch, yaw)
    RUN = [(-6, 0.30, (-72, -64, 70, 78), {"FL": -10, "FR": -10, "HL": -30, "HR": -30}, (0, 8, 0), (6, -48), (-55, 0)),   # flying
           (7, 0.04, (-30, -20, 52, 60), {"HL": -20, "HR": -20}, (0, 14, 0), (2, -30), (-48, 8)),                       # front paws down
           (4, 0.0, (18, 28, 0, 10), {"FL": 45, "FR": 35}, (0, 12, 0), (4, -18), (-36, 12)),                              # gathering
           (-2, 0.0, (42, 50, -42, -34), {"FL": 80, "FR": 70, "HL": 10, "HR": 10}, (0, 6, 0), (8, -24), (-40, 4)),        # hind paws down
           (-10, 0.12, (-8, 4, 18, 28), {"FL": 40, "FR": 30}, (0, 0, 0), (10, -36), (-50, -6)),                           # push off
           (-9, 0.26, (-50, -42, 52, 60), {"FL": 10, "HL": -20, "HR": -20}, (0, 2, 0), (8, -46), (-56, -8))]              # up
    run, carry, run_swap, carry_swap = [], [], {}, {}
    for i, (pitch, lift, legs, wrist, head, ears, tail) in enumerate(RUN):
        keys = {"Breathe": 0.6}
        run.append((f"run{i}",) + side_pose(Y, pitch, lift, legs, wrist, head, ears, tail, keys))
        run_swap[f"run{i}"] = ((), FAR)
        # carrying: the same stride, chin up a touch to hold the ball clear, tongue away behind it
        carry.append((f"carry{i}",) + side_pose(Y, pitch, lift, legs, wrist, add(head, (0, -6, 0)), ears, tail,
                                                dict(keys, Yawn=0.25)))
        carry_swap[f"carry{i}"] = (held_obs, FAR + TONGUE)

    # ---- turn: idle facing <-> side-on (turn0), and a front-on frame (turn1) to turn round
    # through: front-on he looks the same mirrored, so the firmware can go idle -> turn1 ->
    # mirrored turn0 -> mirrored run. carryturn0/1: the same with the ball in his jaws.
    turn, turn_swap = [], {}
    for tag, hold in (("turn", False), ("carryturn", True)):
        keys = dict(Yawn=0.25) if hold else {}
        pitch = (0, -4, 0) if hold else (0, 0, 0)
        # turn0: halfway round, the first step: near front paw lifting, hind legs pushing
        r, k, l = side_pose(Y * 0.5, -3, 0.0, (-20, 8, 12, 4), {"FR": 30}, pitch, (4, -14), (-20, 10),
                            dict(keys, Breathe=0.5), head_yaw=-12)
        turn.append((f"{tag}0", r, k, l))
        # turn1: facing you, standing (the idle's legs), head straight on
        r1 = {"root": (0, 0, P.side_yaw - 90), "head": add(pitch, (0, -2, 22)), "ear.L": (-6, 0, 0), "ear.R": (6, 0, 0),
              "tail.0": (0, 0, 20), "tail.1": (0, 0, 12), "tail.2": (0, 0, 8)}
        k1 = dict(REST, Breathe=0.5, **keys)
        turn.append((f"{tag}1", r1, k1, rig.settle(arm, r1, k1, {}, bones=FLOOR)))
        turn_swap[f"{tag}0"] = (held_obs if hold else (), FAR + (TONGUE if hold else []))
        turn_swap[f"{tag}1"] = (held_obs if hold else (), TONGUE if hold else [])

    # ---- grab: played once at 12 fps from the run: brakes, head down to the ball, bites (grab2: the
    # ball in his jaws from here; @grab is its middle, on the floor), and up with it.
    r_ball = D / 2 + 0.035   # the ball's middle sits this high when it rests on the floor (ink included)

    def grab_pose(pitch, legs, wrist, ears, tail, head_pitch, keys, lift=0.0):
        return side_pose(Y, pitch, lift, legs, wrist, (0, head_pitch, 0), ears, tail, keys, head_yaw=-26)

    def bite_pitch(pitch, legs, wrist, ears, tail, keys):
        """The head pitch that puts the held ball's middle on the floor (its bottom touching it)."""
        def z(hp):
            r, k, l = grab_pose(pitch, legs, wrist, ears, tail, hp, keys)
            return ball_centre(P, held, r, k, l).z
        return solve(z, 0.0, 80.0, r_ball)

    GRAB_BODY = (16, (-34, -26, 34, 42), {"FL": -20, "FR": -20}, (6, -56), (-16, 24))  # front end down, braced
    bite = bite_pitch(*GRAB_BODY, {"Breathe": 0.3, "Yawn": 0.25})
    print(f"husky bite head pitch {bite:.1f}")
    grab, grab_swap = [], {}
    G = [((4, (-45, -36, 40, 48), {"FL": -10, "FR": -10}, (8, -26), (-40, 10)), 16, {"Breathe": 0.5, "Yawn": 0.45}, False),  # brakes, eyes on it
         (GRAB_BODY, bite - 7, {"Breathe": 0.3, "Yawn": 0.7}, False),                               # mouth open over it
         (GRAB_BODY, bite, {"Breathe": 0.3, "Yawn": 0.25}, True),                                   # chomp
         ((2, (-20, -12, 20, 26), {}, (4, -16), (-30, 20)), 6, {"Breathe": 0.6, "Yawn": 0.25}, True)]  # up with it
    for i, (body, hp, keys, has) in enumerate(G):
        pitch, legs, wrist, ears, tail = body
        grab.append((f"grab{i}",) + grab_pose(pitch, legs, wrist, ears, tail, hp, keys))
        grab_swap[f"grab{i}"] = (held_obs if has else (), FAR + (TONGUE if has else []))
    grab_pt = P.project(ball_centre(P, held, *grab[2][1:]))

    # ---- skid (coming back too fast): played once at 12 fps, carrying, facing right. Front paws
    # braced out ahead, leaning right back, bum down, ears and tail thrown forward; a wobble; stopped.
    SK = [(-12, (-58, -50, -10, 0), {"FL": -25, "FR": -25}, (0, -6, 0), (4, 30), (5, 0), 0.0, -0.02),
          (-16, (-62, -55, -28, -20), {"FL": -30, "FR": -30}, (0, -10, 0), (6, 38), (14, 0), 0.0, -0.08),
          (-13, (-56, -48, -24, -16), {"FL": -25, "FR": -25}, (0, -4, 0), (4, 26), (8, 10), 0.0, -0.06),
          (-7, (-36, -30, -14, -8), {"FL": -15, "FR": -15}, (0, 2, 0), (2, 6), (-6, -10), 0.0, -0.03),
          (-2, (-12, -6, 0, 6), {}, (0, -2, 0), (4, -10), (-14, 12), 0.0, 0.0)]
    skid, skid_swap = [], {}
    for i, (pitch, legs, wrist, head, ears, tail, lift, sink) in enumerate(SK):
        skid.append((f"skid{i}",) + side_pose(Y, pitch, lift, legs, wrist, head, ears, tail,
                                              {"Breathe": 0.7, "Yawn": 0.25}, body=(0, 0, sink)))
        skid_swap[f"skid{i}"] = (held_obs, FAR + TONGUE)

    # ---- drop: played once at 10 fps from his idle facing, the ball in his jaws: a proud chin-up,
    # head dips, lets go (drop2: no ball, mouth open; @drop is where the ball's middle was), and up
    # bright-eyed, a step from idle0.
    D_ = [((0, -6, 0), (-6, -6), 0.25, 0.6, True, None),
          ((0, 14, 0), (-10, 8), 0.25, 0.4, True, None),
          ((0, 20, 0), (-14, 14), 0.7, 0.3, False, None),
          ((0, -8, 0), (-6, -14), 0.35, 0.8, False, None)]
    drop, drop_swap = [], {}
    for i, (head, ears, yawn, b, has, _) in enumerate(D_):
        t = i / len(D_)
        r = {"body": (0, head[1] * 0.15, 0), "head": head, "ear.L": (-ears[0], ears[1], 0), "ear.R": (ears[0], ears[1], 0),
             "tail.0": (0, 0, 26.0 * rig.wave(t, 2)), "tail.1": (0, 0, 16.0 * rig.wave(t, 2, lag=0.12)),
             "tail.2": (0, 0, 12.0 * rig.wave(t, 2, lag=0.25))}
        k = dict(REST, Breathe=b, Yawn=yawn)
        drop.append((f"drop{i}", r, k, rig.settle(arm, r, k, {}, bones=FLOOR)))
        drop_swap[f"drop{i}"] = (held_obs if has else (), TONGUE if has else [])
    rot, b = idle_rot(0.94)
    drop.append(("drop4", rot, dict(REST, Breathe=b), {}))
    drop_pt = P.project(ball_centre(P, held, drop[2][1], dict(drop[2][2]), drop[2][3]))

    # ---- ready: while you hold the ball. A play bow facing you: front end down, paws out in front,
    # bum and tail up, eyes on you, mouth open; the bum wiggles and the tail goes. 4 frames at 8 fps.
    ready = []
    for i in range(4):
        t = i / 4
        w = rig.wave(t)
        r = {"body": (3.0 * w, 26 + 1.5 * rig.wave(t, 2), 0), "head": (-3.0 * w, -24, 0),
             "ear.L": (-4, 12 + 4 * rig.wave(t, 2, lag=0.2), 0), "ear.R": (4, 12 + 4 * rig.wave(t, 2, lag=0.2), 0),
             "tail.0": (0, -14, 34.0 * w), "tail.1": (0, 0, 20.0 * rig.wave(t, lag=0.12)),
             "tail.2": (0, 0, 14.0 * rig.wave(t, lag=0.25))}
        l = {"leg.FL": (0.32, 0, 0), "leg.FR": (0.32, 0, 0), "body": (0.05, 0, -0.07)}
        k = dict(REST, Breathe=0.6 + 0.3 * rig.wave(t, 2), Yawn=0.15)
        ready.append((f"ready{i}", r, k, l))
    # settled once (frame 0's footing), then only the height per frame: re-centring each frame on
    # its contact slid the wiggling bum's frames back and forth in depth
    l0 = rig.settle(arm, ready[0][1], ready[0][2], dict(ready[0][3]), x=0.0, x_bones={"body"})
    for name, r, k, l in ready:
        z0, _ = (rig.pose(arm, r, k, dict(l, root=l0["root"])), rig.contact(arm, FLOOR))[1]
        l["root"] = (l0["root"][0], l0["root"][1], l0["root"][2] - z0)

    # ---- puffed (played out): flopped down on his tummy, legs out, head up, eyes half shut, mouth
    # open and tongue right out, panting fast. 4 frames at 10 fps (one pant), heavy breaths.
    puffed = []
    for i in range(4):
        t = i / 4
        b = rig.breath(t)
        r = {"body": (0, 2.0, 0), "head": (2, 6.0 - 6.0 * b, -4),
             "ear.L": (-34, 18, 0), "ear.R": (30, 18, 0),
             "tail.0": (0, -70.0, 18.0 + 6.0 * rig.wave(t)), "tail.1": (0, -30.0, 0), "tail.2": (0, -25.0, 0)}
        l = {"leg.FL": (0.34, 0.06, -0.20), "leg.FR": (0.40, -0.04, -0.20),
             "leg.HL": (-0.04, 0.06, -0.22), "leg.HR": (-0.02, -0.04, -0.22),
             "body": (0, 0, -0.30 + 0.05 * b), "head": (0.06, 0, -0.10 + 0.03 * b)}
        k = dict(REST, Breathe=0.2 + 0.8 * b, Yawn=0.25 + 0.35 * b, Pant=0.75 + 0.25 * b, Droop=1.0)
        puffed.append((f"puffed{i}", r, k, rig.settle(arm, r, k, l, bones=FLOOR)))
    puffed_root = puffed[0][3]["root"]
    for f in puffed:
        f[3]["root"] = puffed_root   # settled once: panting doesn't lift him off the floor

    P.pose()
    tk.set_key("Legs", 0.0)
    if wanted("grab"):
        render_loop(P, "grab", grab, swap=grab_swap, fps=12, points={"grab": grab_pt}, events={"bite": ["grab2"]})
    if wanted("skid"):
        render_loop(P, "skid", skid, swap=skid_swap, fps=12)
    if wanted("drop"):
        render_loop(P, "drop", drop, swap=drop_swap, fps=10, points={"drop": drop_pt}, events={"release": ["drop2"]})
    if wanted("ready"):
        render_loop(P, "ready", ready, fps=8, overlays={"blink": {"Blink": 1.0}})
    if wanted("puffed"):
        render_loop(P, "puffed", puffed, fps=10, overlays={"blink": {"Droop": 0.0, "Blink": 1.0}})
    print("POINTS husky grab", grab_pt, "drop", drop_pt)
    if wanted("ball"):
        ball_props(P, D)
    if wanted("run"):
        render_loop(P, "run", run, swap=run_swap, fps=12)
    if wanted("carry"):
        render_loop(P, "carry", carry, swap=carry_swap, fps=12)
    if wanted("turn"):
        render_loop(P, "turn", turn, swap=turn_swap, fps=12,
                    loops={"turn": {"frames": 2, "fps": 12}, "carryturn": {"frames": 2, "fps": 12}})


# ================================================================ sausage dog
def sausage_dog():
    REST = {"Breathe": 0.0, "Smug": 1.0, "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0, "Tongue": 0.0,
            "Tummy": 0.0, "Legs": 0.0, "Snore": 0.0, "Yawn": 0.0}
    P = Pet("sausage_dog", (0.32 * 1.62, 0.0, 0.58), 80, REST)
    SC = lc.look(P.arm, "scale", 1.0)
    P.rest["Smug"] = REST["Smug"] = lc.look(P.arm, "smug", 1.0)  # (the puppy's standing lids)
    arm = P.arm
    FLOOR = {b.name for b in arm.pose.bones if b.name not in {"tail", "ear.L", "ear.R"}}
    LEGS = ("FL", "FR", "HL", "HR")
    HIP_UP = float(os.environ.get("SD_HIP", "0.22"))
    NEAR_PITCH = float(os.environ.get("SD_NP", "0.8"))
    D = (BALL_PX - 2 * 0.035 * P.ppu) / P.ppu

    def side_pose(yaw, pitch, lift, legs, wrist, head, ears, tail, keys, head_yaw=-14, body=None):
        rot = {"root": (0, pitch, yaw), "head": add(head, (0, 0, head_yaw)),
               "ear.L": (6.0, ears[0], 0), "ear.R": (ears[1], ears[0] * NEAR_PITCH, 0),
               "tail": (0, tail[0], tail[1])}
        for leg, a in zip(LEGS, legs):
            rot[f"leg.{leg}"] = (0, a, 0)
            rot[f"paw.{leg}"] = (0, wrist.get(leg, 0.0), 0)
        loc = {f"leg.{leg}": (0, 0, HIP_UP) for leg in LEGS}
        if body:
            loc["body"] = body
        k = dict(REST, **keys, Legs=1.0)
        loc = rig.settle(arm, rot, k, loc, bones=FLOOR)
        loc["root"] = (loc["root"][0], loc["root"][1], loc["root"][2] + lift)
        return rot, k, loc

    FAR = lc.objs("Eye.L", "Glint.L", "Lid.L", "Lash.L", "Brow.L")
    SNORE, SMIRK = lc.objs("SnoreMouth"), lc.objs("Mouth")
    # The ball in its jaws: under the front half of the long snout, its top inside the muzzle, with
    # the snoring mouth (a dark open mouth only some frames show) round it, the smirk hidden.
    P.pose()
    sn = bpy.data.objects["Snout"].matrix_world
    s_fwd, s_up = sn.col[0].xyz.normalized(), sn.col[2].xyz.normalized()
    fwd, down = 0.30, 0.17
    if SC != 1.0:  # the puppy's shorter snout: the same spots on it (half way to its tip, just under its middle)
        co = [v.co for v in bpy.data.objects["Snout"].data.vertices]
        fwd = 0.5 * (max(c.x for c in co) - min(c.x for c in co)) / 2 * sn.col[0].xyz.length
        down = 0.96 * (max(c.z for c in co) - min(c.z for c in co)) / 2 * sn.col[2].xyz.length
        print(f"puppy held ball: {fwd:.3f} along the snout, {down:.3f} under it")
    held, held_obs = mouth_ball(P, "Held", sn.translation + s_fwd * fwd - s_up * down, D)
    HOLD = (held_obs + SNORE, SMIRK)
    Y = P.side_yaw - 4
    SHIFT = P.screen_r * float(os.environ.get("SD_SHIFT", "0.27"))  # the long side-on loop centred on the anchor

    def travel(yaw, *a, shift=SHIFT, **kw):
        r, k, l = side_pose(yaw, *a, **kw)
        l["root"] = tuple(Vector(l["root"]) + shift)
        return r, k, l

    # ---- run: a scurry, the short legs a blur. Two trotting strides a loop (diagonal pairs
    # together), 8 frames at 12 fps (0.67 s): bobbing on each pass, the long body rocking a little,
    # ears streaming back and flapping, tail up and wagging.
    run, carry = [], []
    A = 34
    for i in range(8):
        t = i / 8
        ph = 2 * math.pi * (2 * t) + math.pi / 2       # legs spread on 0, 2, 4, 6; passing between
        sw = math.sin(ph)
        up = abs(math.cos(ph))
        fl, hr, fr, hl = -A * sw, -A * sw * 0.9, A * sw, A * sw * 0.9
        fold = {"FL": 30 * max(0, math.cos(ph)), "HR": -25 * max(0, math.cos(ph)),
                "FR": 30 * max(0, -math.cos(ph)), "HL": -25 * max(0, -math.cos(ph))}
        ears = (48 + 14 * rig.wave(t, 2, lag=0.2), -28 - 6 * rig.wave(t, 2, lag=0.2))
        args = (Y, 2.5 * rig.wave(t, 2, lag=0.25), 0.035 * up, (fl, fr, hl, hr), fold)
        keys = {"Breathe": 0.5, "Smug": 0.0, "BrowRaise": 1.0}
        run.append((f"run{i}",) + travel(*args, (0, -8 + 3 * up, 0), ears, (-6, 14 * rig.wave(t)), keys))
        # carrying: chin up, smug again (it's got the ball), tail higher
        carry.append((f"carry{i}",) + travel(*args, (0, -13 + 3 * up, 0), ears, (4, 18 * rig.wave(t)),
                                             dict(keys, Smug=1.0, Yawn=0.3)))
    run_swap = {f[0]: ((), FAR) for f in run}
    carry_swap = {f[0]: (HOLD[0], FAR + HOLD[1]) for f in carry}

    # ---- turn0 (idle facing <-> side-on, a first step) and turn1 (facing you, to turn round
    # through: it looks the same mirrored); carryturn0/1 with the ball.
    turn, turn_swap = [], {}
    for tag, hold in (("turn", False), ("carryturn", True)):
        keys = dict(Smug=1.0, Yawn=0.3) if hold else dict(Smug=0.0)
        hp = (0, -10, 0) if hold else (0, -4, 0)
        r, k, l = travel(Y * 0.45, 1.5, 0.0, (-22, 10, 14, 0), {"FR": 30}, hp, (24, -14), (2, 12),
                         dict(keys, Breathe=0.5, BrowRaise=1.0), head_yaw=-6, shift=SHIFT * 0.45)
        turn.append((f"{tag}0", r, k, l))
        r1 = {"root": (0, 0, P.side_yaw - 90), "head": add(hp, (0, 2, 33)), "ear.L": (6, 0, 0), "ear.R": (-6, 0, 0),
              "tail": (0, 0, 16)}
        k1 = dict(REST, Breathe=0.5, BrowRaise=1.0, **keys)
        turn.append((f"{tag}1", r1, k1, rig.settle(arm, r1, k1, {}, bones=FLOOR)))
        turn_swap[f"{tag}0"] = (HOLD[0] if hold else (), FAR + (HOLD[1] if hold else []))
        turn_swap[f"{tag}1"] = (HOLD[0] if hold else (), HOLD[1] if hold else [])

    # ---- grab: played once at 12 fps from the run: stops short, nose down to the ball, bites (grab2:
    # the ball in its jaws from here; @grab is its middle, on the floor), and up with it, smug.
    r_ball = D / 2 + 0.035

    def grab_pose(pitch, legs, wrist, ears, tail, hp, keys):
        return travel(Y, pitch, 0.0, legs, wrist, (0, hp, 0), ears, tail, keys, head_yaw=-10)

    GB = (5, (-26, -18, 18, 24), {}, (30, -34), (2, 20))   # front end down, front paws braced
    def z(hp):
        return ball_centre(P, held, *grab_pose(*GB, hp, {"Smug": 0.0, "Yawn": 0.3})).z
    bite = solve(z, -10.0, 60.0, r_ball)
    print(f"sausage dog bite head pitch {bite:.1f}")
    G = [((1, (-36, -28, 30, 36), {}, (44, -30), (-4, 10)), 6, {"Smug": 0.0, "BrowRaise": 1.0}, "none"),
         (GB, bite - 5, {"Smug": 0.0, "BrowRaise": 1.0, "Snore": 1.0}, "open"),
         (GB, bite, {"Smug": 0.4, "Yawn": 0.3}, "ball"),
         ((1, (-14, -8, 8, 12), {}, (34, -30), (6, 20)), -10, {"Smug": 1.0, "Yawn": 0.3}, "ball")]
    grab, grab_swap = [], {}
    for i, (body, hp, keys, mouth) in enumerate(G):
        pitch, legs, wrist, ears, tail = body
        grab.append((f"grab{i}",) + grab_pose(pitch, legs, wrist, ears, tail, hp, keys))
        grab_swap[f"grab{i}"] = {"none": ((), FAR), "open": (SNORE, FAR + SMIRK), "ball": (HOLD[0], FAR + HOLD[1])}[mouth]
    grab_pt = P.project(ball_centre(P, held, *grab[2][1:]))

    # ---- drop: played once at 10 fps from its idle facing with the ball: a smug chin-up, nose down,
    # lets go (drop2: no ball, mouth open; @drop is where the ball's middle was), then the smug look
    # back at you with the cheeky brow, a step from idle0. (The snatch, "Mine!", is drop played
    # backwards from drop2: the firmware puts the ball at @drop as drop1 shows it back in its jaws.)
    def ears_for(p):  # the long ears hang against the head's dip (as in its eat loop); the near one out
        return {"ear.L": (0, -0.8 * p, 0), "ear.R": (-0.75 * max(0.0, p), -1.0 * p, 0)}

    DR = [(-6, dict(Smug=1.0, Yawn=0.3), "ball", 0.0), (16, dict(Smug=1.0, Yawn=0.3), "ball", 0.10),
          (22, dict(Smug=0.0, BrowRaise=0.0, Snore=1.0), "open", 0.14), (-4, dict(Smug=1.0), "none", 0.0)]
    drop, drop_swap = [], {}
    for i, (hp, keys, mouth, lift) in enumerate(DR):
        t = i / len(DR)
        r = dict({"body": (0, 1.5 * max(0, hp) / 20, 0), "head": (3.0, hp, 0), "tail": (0, 0, 18.0 * rig.wave(t))},
                 **ears_for(hp))
        k = dict(REST, Breathe=0.3, **keys)
        l = {"head": (lift / 6, 0, lift), "ear.R": (0, -0.13 * min(1.0, lift / 0.3), 0)}
        drop.append((f"drop{i}", r, k, rig.settle(arm, r, k, l, bones=FLOOR)))
        drop_swap[f"drop{i}"] = {"none": ((), []), "open": (SNORE, SMIRK), "ball": HOLD}[mouth]
    b = rig.breath(0.94)
    drop.append(("drop4", {"head": (3.0 * rig.wave(0.94), -1.5 * b, 0), "ear.L": (-3.0 * rig.wave(0.94, lag=0.15), 0, 0),
                           "ear.R": (-3.0 * rig.wave(0.94, lag=0.15), 0, 0), "tail": (0, 0, 18.0 * rig.wave(0.94))},
                 dict(REST, Breathe=b), {}))
    drop_pt = P.project(ball_centre(P, held, *drop[2][1:]))

    # ---- ready: a play bow facing you, front end down, rump and tail up, eyes wide on you, the
    # cheeky brow up; the rump wiggles and the tail wags. 4 frames at 8 fps.
    ready = []
    for i in range(4):
        t = i / 4
        w = rig.wave(t)
        r = {"root": (0, 7 + 0.8 * rig.wave(t, 2), 2.0 * w), "body": (2.5 * w, 0, 0), "head": (-2.0 * w, -14, 0),
             "ear.L": (0, -8, 0), "ear.R": (-4, -6, 0), "tail": (0, 10, 30.0 * w)}
        l = {"leg.FL": (0.16, 0, 0), "leg.FR": (0.16, 0, 0)}
        k = dict(REST, Breathe=0.6 + 0.3 * rig.wave(t, 2), Smug=0.0, BrowRaise=1.0)
        ready.append((f"ready{i}", r, k, l))
    l0 = rig.settle(arm, ready[0][1], ready[0][2], dict(ready[0][3]), bones=FLOOR)
    for name, r, k, l in ready:
        rig.pose(arm, r, k, dict(l, root=l0["root"]))
        z0, _ = rig.contact(arm, FLOOR)
        l["root"] = (l0["root"][0], l0["root"][1], l0["root"][2] - z0)

    # ---- puffed (played out): flopped flat in a sploot, front paws out ahead, hind legs stretched out
    # behind, chin up, smug lids heavy, tongue out, panting. 4 frames at 10 fps (one pant).
    puffed = []
    HIPS = -0.13
    for i in range(4):
        t = i / 4
        b = rig.breath(t)
        r = {"head": (4, 4.0 - 5.0 * b, -4), "ear.L": (8, 4, 0), "ear.R": (-22, 0, 0), "tail": (0, -30, 10.0 * rig.wave(t)),
             "leg.FL": (0, -84, 0), "leg.FR": (0, -80, 0), "leg.HL": (0, 86, 0), "leg.HR": (0, 82, 0),
             "paw.FL": (0, 20, 0), "paw.FR": (0, 20, 0), "paw.HL": (0, -10, 0), "paw.HR": (0, -10, 0)}
        l = {f"leg.{leg}": (0, 0, HIPS) for leg in LEGS}
        l["body"] = (0, 0, -0.07 + 0.03 * b)
        l["head"] = (0, 0, -0.06 + 0.02 * b)
        k = dict(REST, Breathe=0.2 + 0.8 * b, Smug=1.0, BrowRaise=0.0, Tongue=1.0, Snore=0.4 + 0.6 * b, Legs=1.0)
        puffed.append((f"puffed{i}", r, k, l))
    l0 = rig.settle(arm, puffed[0][1], puffed[0][2], dict(puffed[0][3]), bones=FLOOR)
    for f in puffed:
        f[3]["root"] = l0["root"]
    puffed_swap = {f[0]: (SNORE, SMIRK) for f in puffed}

    P.pose()
    tk.set_key("Legs", 0.0)
    if wanted("ball"):
        ball_props(P, D)
    if wanted("run"):
        render_loop(P, "run", run, swap=run_swap, fps=12)
    if wanted("carry"):
        render_loop(P, "carry", carry, swap=carry_swap, fps=12)
    if wanted("turn"):
        render_loop(P, "turn", turn, swap=turn_swap, fps=12,
                    loops={"turn": {"frames": 2, "fps": 12}, "carryturn": {"frames": 2, "fps": 12}})
    if wanted("grab"):
        render_loop(P, "grab", grab, swap=grab_swap, fps=12, points={"grab": grab_pt}, events={"bite": ["grab2"]})
    if wanted("drop"):
        render_loop(P, "drop", drop, swap=drop_swap, fps=10, points={"drop": drop_pt}, events={"release": ["drop2"]})
    if wanted("ready"):
        render_loop(P, "ready", ready, fps=8, overlays={"blink": {"Smug": 0.0, "Blink": 1.0}})
    if wanted("puffed"):
        tk.set_key("Legs", 0.0)
        render_loop(P, "puffed", puffed, swap=puffed_swap, fps=10, overlays={"blink": {"Smug": 0.0, "Blink": 1.0}})
    print("POINTS sausage_dog grab", grab_pt, "drop", drop_pt)


for pet in PETS:
    {"husky": husky, "sausage_dog": sausage_dog}[pet]()
print("DONE fetch")
