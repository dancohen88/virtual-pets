"""The favourite treat's excited action, per pet (Stage 7, GitHub issue #21; docs/design.md Shop >
"Giving a bought treat"): played once when the pet catches its secret favourite (sausage dog: the
cheese cube; husky: the chicken jerky), with its bark and "Yum yum!". It starts and ends a step
from idle0's pose and footing, so it cuts in and out of the idle cleanly.

Run from the project root, after art/models/<pet>.py (it opens the .blend that writes and never
saves it back, so no earlier output changes):
    blender --background --factory-startup --python art/models/excited.py
    PETS=husky blender ...      # one pet
    STAGE=puppy blender ...     # the puppy's (lib/stage.py), after STAGE=puppy <pet>.py

Outputs in art/models/renders/<pet>/looks/<pet>_baby_excited_frames.json, the pack's "baby" group
(baby/excited0..N), with a "loops" entry {"excited": {"frames": N, "fps": 10}}:
  sausage dog  10 frames, 10 fps: lazy and smug, so delight from him is funny. His eyes pop open
               ("cheese?!"), then a happy wiggle: eyes squeezed shut, tongue out, a hump that
               ripples down his long back from the shoulders to the rump while the tail wags flat
               out and the long ears flap; then he settles back to smug.
  husky        10 frames, 10 fps: boisterous. A crouch, a hop with a full spin in the air (ears and
               tail flying out), a squashy landing and a bounce, back to his idle stance.

Techniques used (names worth looking up):
  * travelling wave by shape keys - a rigid rig can't bend the long body, so one shape key per frame
                     raises a bump on the top of the back a little further along; played in order
                     the bump runs down him (the bottom stays put, so the legs stay attached)
  * anticipation / squash and stretch - the crouch before the hop, the squash on landing
  * rotation about a point - the spin pivots round the anchor (root's shift = A - R A), so he spins
                     on the spot over the firmware's shadow instead of swinging round his origin
"""
import math
import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import looks_common as lc  # noqa: E402
from lib import rig  # noqa: E402

PETS = [p for p in os.environ.get("PETS", "sausage_dog,husky").split(",") if p]
FPS = 10


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def hump_keys(names, n, amp, width, top_only=True, start=0.0):
    """n shape keys Hump0..Hump<n-1> on the meshes `names` (and their ink): each raises a smooth
    bump on the top of the back, centred a fraction c of the way from the head end (c = 0) to the
    tail end (c = 1) of the body, from c = start (key 0) to 1 (the last key). World units, measured on the rest pose."""
    obs = lc.objs(*names)
    body = bpy.data.objects[names[0]]
    pts = [body.matrix_world @ v.co for v in body.data.vertices]
    x0, x1 = min(p.x for p in pts), max(p.x for p in pts)
    zc = sum(p.z for p in pts) / len(pts)
    rz = max(p.z for p in pts) - zc
    for k in range(n):
        c = start + (1.0 - start) * k / (n - 1)
        for ob in obs:
            M = ob.matrix_world.copy()
            Mi = M.inverted()

            def fn(co, M=M, Mi=Mi, c=c):
                w = M @ co
                u = (x1 - w.x) / (x1 - x0)   # 0 at the head end, 1 at the tail end
                bump = math.exp(-((u - c) / width) ** 2)
                up = max(0.0, (w.z - zc) / rz) if top_only else 1.0
                return Mi @ (w + Vector((0, 0, amp * bump * up)))
            rig.add_key([ob], f"Hump{k}", fn)
    return [f"Hump{k}" for k in range(n)]


# ================================================================ sausage dog
def sausage_dog():
    PET = "sausage_dog"
    TARGET = (0.32 * 1.62, 0.0, 0.48 + 0.10)
    ANCHOR = (TARGET[0], 0, 0)
    HEIGHT = 80
    arm = lc.open_pet(PET)  # (STAGE=puppy: the puppy's, lib/stage.py; its scale and lids saved on its rig)
    SC = lc.look(arm, "scale", 1.0)
    REST = {"Breathe": 0.0, "Smug": lc.look(arm, "smug", 1.0), "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0, "Tongue": 0.0,
            "Tummy": 0.0, "Legs": 0.0, "Snore": 0.0, "Yawn": 0.0}
    TAIL_BONES = {"tail"}
    FLOOR_BONES = {b.name for b in arm.pose.bones if b.name not in TAIL_BONES | {"ear.L", "ear.R"}}
    rig.pose(arm, keys=REST)
    HUMPS = hump_keys(["Body", "Chest", "Tummy"], 7, amp=0.22 * SC, width=0.15, start=0.14)  # (nearer the head, it hides under the neck)
    for h in HUMPS:
        REST[h] = 0.0
    rig.pose(arm, keys=REST)

    def idle_rot(t):
        b = rig.breath(t)
        return {"head": (3.0 * rig.wave(t), -1.5 * b, 0),
                "ear.L": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
                "ear.R": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
                "tail": (0, 0, 18.0 * rig.wave(t))}, b

    # Ears: bones turn about world axes. A positive roll swings a hanging ear's tip toward +Y: the
    # near ear (ear.R, on the camera's -Y side) only ever gets NEGATIVE rolls here, or its top half
    # sinks into the skull (the known miss, sausage_dog_looks.py sick_pose). The far ear flaps by
    # pitch; the near one barely pitches (a pitch of 15+ either way buried its top in the head or
    # swung it under the jaw, checked on 5x crops) and flaps by swinging out toward us instead.
    #   head (roll, pitch, yaw), ear flap pitch, ear.R roll, tail yaw, body (roll, yaw), hump index
    #   or None, keys
    happy = dict(Smug=0.0, Blink=1.0, BrowRaise=1.0, Tongue=1.0)
    F = [((0, -9, 0), -14, -4, 10, (0, 0), None, dict(Smug=0.0, BrowRaise=1.0)),   # eyes pop: cheese?!
         ((6, -13, 2), 16, -18, 34, (3, 2), 0, happy),
         ((0, -4, -5), -16, -5, -34, (-3, -2), 1, happy),
         ((6, -7, 2), 18, -20, 34, (3, 2), 2, happy),
         ((0, -3, -5), -16, -5, -34, (-3, -2), 3, happy),
         ((5, -6, 2), 14, -16, 34, (3, 2), 4, happy),
         ((0, -3, -4), -12, -5, -34, (-2, -1), 5, happy),
         ((3, -4, 0), 8, -6, 28, (1, 0), 6, dict(happy, Tongue=0.6)),
         ((2, -3, 0), -4, -3, -12, (0, 0), None, dict(Smug=0.6, Blink=0.0, BrowRaise=1.0, Tongue=0.0)),
         (None, 0, 0, 0, (0, 0), None, {})]                                       # a step from idle0
    frames = []
    for i, (head, flap, near, tail, body, hump, k) in enumerate(F):
        if head is None:
            rot, b = idle_rot(0.94)   # the idle's last breath out, so idle0 follows on
            keys = dict(REST, Breathe=b)
        else:
            rot = {"body": (body[0], 0, body[1]), "head": head,
                   "ear.L": (6.0 + 0.3 * abs(flap), flap, 0), "ear.R": (near, 0.15 * flap, 0),
                   "tail": (0, -6.0 if abs(tail) > 20 else 0, tail)}
            keys = dict(REST, Breathe=0.4, **k)
            if hump is not None:
                keys[HUMPS[hump]] = 1.0
        frames.append((f"excited{i}", rot, keys, rig.settle(arm, rot, keys, {}, bones=FLOOR_BONES)))
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "excited", frames, {}, HEIGHT, ANCHOR, fps=FPS,
                   loops={"excited": {"frames": len(frames), "fps": FPS}})


# ================================================================ husky
def husky():
    PET = "husky"
    TARGET = (0.25, 0.0, 0.85)
    ANCHOR = (TARGET[0], 0, 0)
    HEIGHT = 108
    arm = lc.open_pet(PET)
    REST = {"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0, "Yawn": 0.0, "Plump": 0.0}
    FLOOR_BONES = {b.name for b in arm.pose.bones if not b.name.startswith("tail")}
    rig.pose(arm, keys=REST)
    PIVOT = Vector((TARGET[0], 0, 0))   # spin about the anchor

    def idle_rot(t):
        b = rig.breath(t)
        return {"head": (0, -3.0 * b, 0),
                "ear.L": (-4.0 * rig.wave(t, lag=0.15), 0, 0),
                "ear.R": (4.0 * rig.wave(t, lag=0.15), 0, 0),
                "tail.0": (0, 0, 22.0 * rig.wave(t, 2)),
                "tail.1": (0, 0, 14.0 * rig.wave(t, 2, lag=0.12)),
                "tail.2": (0, 0, 10.0 * rig.wave(t, 2, lag=0.25))}, b

    LEGS = ("leg.FL", "leg.FR", "leg.HL", "leg.HR")

    #  spin (deg, about the anchor), lift off the floor (world units, None: settled on the floor),
    #  body drop (crouch / squash), body pitch, head (roll, pitch, yaw), ears (L, R), tail (pitch, yaw),
    #  leg tuck (deg: front legs swing forward, hind back), keys
    F = [(0, None, 0.00, 0, (0, -8, 0), ((-10, -8, 0), (10, -8, 0)), (0, 30), 0, dict(Breathe=0.8)),   # perk up
         (0, None, -0.10, 6, (0, 8, 0), ((-24, 10, 0), (24, 10, 0)), (-10, -20), 0, {}),               # crouch
         (40, 0.32, 0.04, -10, (0, -8, 0), ((-30, -30, 0), (30, -30, 0)), (-30, 0), 22, {}),           # up!
         (130, 0.60, 0.04, -4, (0, -10, 0), ((-40, -20, 0), (40, -20, 0)), (-40, 0), 30, dict(Blink=1.0)),
         (230, 0.60, 0.04, 2, (0, -8, 0), ((-40, -10, 0), (40, -10, 0)), (-40, 0), 30, dict(Blink=1.0)),
         (320, 0.32, 0.02, 6, (0, -4, 0), ((-35, 10, 0), (35, 10, 0)), (-20, 0), 16, {}),
         (360, None, -0.12, 4, (0, 10, 0), ((-30, 25, 0), (30, 25, 0)), (10, 20), 0, dict(Blink=1.0)),  # squash
         (360, 0.14, 0.03, -4, (0, -10, 0), ((-14, -12, 0), (14, -12, 0)), (0, -30), 8, {}),            # bounce
         (360, None, -0.03, 0, (0, -4, 0), ((-8, 6, 0), (8, 6, 0)), (0, 30), 0, {}),
         (None, None, 0, 0, None, None, None, 0, {})]                                                # a step from idle0
    # Mid-spin, the far eye (its iris, pupil and catchlight, built to face the camera at rest) pokes
    # out past the head's outline as blue, dark and white specks: hidden in those frames (from behind,
    # in excited3, both, lash bars too), and in excited2 the forehead's grey peak, which has no
    # ink of its own and showed past the skull as an outline gap.
    eye = lambda s: lc.objs(f"Eye.{s}", f"Pupil.{s}", f"Glint.{s}", f"Lid.{s}", f"Lash.{s}")  # noqa: E731
    far = {2: eye("L") + lc.objs("Peak"), 3: eye("L") + eye("R"), 4: lc.objs("Pupil.R", "Glint.R")}
    swap = {f"excited{i}": ((), obs) for i, obs in far.items()}
    frames = []
    for i, (spin, lift, drop, pitch, head, ears, tail, tuck, k) in enumerate(F):
        if spin is None:
            rot, b = idle_rot(0.94)
            keys = dict(REST, Breathe=b)
            frames.append((f"excited{i}", rot, keys, rig.settle(arm, rot, keys, {}, bones=FLOOR_BONES)))
            continue
        spin = spin % 360
        rot = {"root": (0, 0, spin), "body": (0, pitch, 0), "head": head,
               "ear.L": ears[0], "ear.R": ears[1],
               "tail.0": (0, tail[0], tail[1]), "tail.1": (0, tail[0] * 0.4, tail[1] * 0.6),
               "tail.2": (0, tail[0] * 0.3, tail[1] * 0.4)}
        for leg in LEGS:
            rot[leg] = (0, -tuck if leg.startswith("leg.F") else tuck, 0)
        loc = {"body": (0, 0, drop)}
        keys = {**REST, "Breathe": 0.5, **k}
        R = Euler((0, 0, math.radians(spin))).to_matrix()
        shift = PIVOT - R @ PIVOT
        settled = rig.settle(arm, rot, keys, loc, bones=FLOOR_BONES)
        if lift is None:
            # on the floor: settled height, but the spin pivots about the anchor
            sx, sy, sz = settled["root"]
            loc["root"] = (shift.x, shift.y, sz)
        else:
            loc["root"] = (shift.x, shift.y, settled["root"][2] + lift)
        frames.append((f"excited{i}", rot, keys, loc))
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "excited", frames, {}, HEIGHT, ANCHOR, fps=FPS, swap=swap,
                   loops={"excited": {"frames": len(frames), "fps": FPS}})


for pet in PETS:
    {"sausage_dog": sausage_dog, "husky": husky}[pet]()
print("DONE excited")
