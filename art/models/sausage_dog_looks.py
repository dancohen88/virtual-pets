"""Baby sausage dog looks for daily life (Stage 7): sick, medicine, sulk, plump and wet. docs/design.md
"Needs", "Sick and medicine" and "Sulking"; shared helpers in art/models/looks_common.py.

Run from the project root, after art/models/sausage_dog.py (it opens the .blend that writes, and
never saves it back, so no earlier output changes):
    blender --background --factory-startup --python art/models/sausage_dog_looks.py
    ONLY=sick,wet blender ...   # just those loops
    STAGE=puppy blender ...     # the puppy's (lib/stage.py), after STAGE=puppy <pet>.py

Outputs in art/models/renders/sausage_dog/looks/, one frames JSON per loop (all in the pack's
"baby" group, so the firmware finds baby/<loop><i>):
  sick      8 frames, 5 fps loop: flat on its tummy, chin on the floor, long ears spread on the
            floor, droopy lids under sad brows, an ice bag on its head, washed-out colours; one slow
            heavy breath and a small shiver. Blinks: baby/sick<i>_blink.
  medicine  9 frames, 8 fps, played once from sick0: the spoon comes in, it lifts its head and takes
            it, a big "yuck" (eyes squeezed, mouth open, tongue out), shakes it off, ears flying, and
            flops back down (the last frame is a step from sick0). Point baby/@spoon: the spoon's tip
            in medicine0.
  sulk      8 frames, 6 fps loop: lying with its back to you, nose in the air; frames 0-3 just
            breathe (a loop of their own), 4-5 peek over its shoulder, 6 a huff, 7 turns back.
  plump     8 frames, 8 fps: the idle with the Plump key well up (swap for idle<i>). Blinks.
  wet       8 frames, 8 fps: the idle after the bath: coat slicked flat and dark with a sheen, ears
            hanging limp, tail down, sad brows and sorry lids (swap for idle<i>). Blinks.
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
from lib import toon as tk  # noqa: E402

PET = "sausage_dog"
_az = math.radians(-60)
CAM = (8.06 * math.cos(_az), 8.06 * math.sin(_az), 2.6)
TARGET = (0.32 * 1.62, 0.0, 0.48 + 0.10)
ANCHOR = (TARGET[0], 0, 0)
HEIGHT = 80
OW = 0.035
HEAD_YAW = -0.58   # sausage_dog.py's head turn toward the camera

arm = lc.open_pet(PET)
ink = bpy.data.materials["Ink"]
FUR = [bpy.data.materials[n] for n in ("SD_fur", "SD_dark", "SD_muzzle", "SD_paw")]
# STAGE=puppy (lib/stage.py) opens the puppy's .blend and writes renders/sausage_dog/puppy/looks/; the
# puppy's own standing lids, head pitch and scale come saved on its rig (today's values otherwise).
SMUG, PITCH, SC = lc.look(arm, "smug", 1.0), lc.look(arm, "head_pitch", -0.14), lc.look(arm, "scale", 1.0)
REST = {"Breathe": 0.0, "Smug": SMUG, "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0, "Tongue": 0.0,
        "Tummy": 0.0, "Legs": 0.0, "Snore": 0.0, "Yawn": 0.0}
SMIRK = lc.objs("Mouth")
OPEN = lc.objs("SnoreMouth")  # an open mouth only some frames show (hidden in the .blend)
TAIL_BONES = {"tail"}
# What rests on the floor: never the tail or the long ears. Counted, a limp ear's tip became the lowest
# point and the settle lifted the whole lying dog ~10 px off the floor to stand it on that ear.
FLOOR_BONES = {b.name for b in arm.pose.bones if b.name not in TAIL_BONES | {"ear.L", "ear.R"}}
_cam = Vector((CAM[0] - TARGET[0], CAM[1] - TARGET[1], 0)).normalized()
TO_CAM, SCREEN_R = _cam, Vector((-_cam.y, _cam.x, 0))

# Lids: droopy (sick) and sorry (wet), part of the way from open to shut with no lash line.
LIDS = lc.objs("Lid.L", "Lid.R")
lc.key_between(LIDS, "Droop", "Basis", "Blink", 0.62)
lc.key_between(LIDS, "Sorry", "Basis", "Blink", 0.45)
# Sad brows: each tipped about the head's forward axis so its inner end rises.
HEAD_M = Euler((0, PITCH, HEAD_YAW)).to_matrix()
FWD = HEAD_M @ Vector((1, 0, 0))
for side, name in ((1, "Brow.L"), (-1, "Brow.R")):
    m = Matrix.Rotation(math.radians(24 * side), 3, FWD)
    rig.add_key([bpy.data.objects[name]], "Sad", lambda co, m=m: m @ co + Vector((0, 0, -0.015)))
# A "yuck" tongue: the lolling Tongue key's shape, bigger and further out (used instead of Tongue).
for ob in lc.objs("Tongue"):
    kbs = ob.data.shape_keys.key_blocks
    out = [d.co.copy() for d in kbs["Tongue"].data]
    c = sum(out, Vector()) / len(out)
    yk = ob.shape_key_add(name="Yuck", from_mix=False)
    for d, co in zip(yk.data, out):
        d.co = c + (co - c) * 1.7 + Vector((0.03, -0.03, -0.06))
    yk.value = 0.0
REST.update(Droop=0.0, Sorry=0.0, Sad=0.0, Yuck=0.0)
rig.pose(arm, keys=REST)


def idle_rot(t):
    """sausage_dog.py's idle pose at loop time t (one slow breath, a smug tilt, one lazy wag)."""
    b = rig.breath(t)
    return {
        "head": (3.0 * rig.wave(t), -1.5 * b, 0),
        "ear.L": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
        "ear.R": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
        "tail": (0, 0, 18.0 * rig.wave(t)),
    }, b


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


# ================================================================ sick
# Flat on its tummy, legs lost under it, chin down on the floor, the long ears hanging down onto the floor
# beside its cheeks (spread out sideways, the head hid them), tail flat behind. Facing as it stands, so it is still plainly the long dog.
SICK_DROP = 0.10
SICK_KEYS = dict(REST, Smug=0.0, BrowRaise=0.0, Droop=1.0, Sad=1.0)


def sick_pose(b=0.0, shiver=0.0, head=(0, 0, 0), head_at=(0, 0, 0), ears=None):
    rot = {"body": (shiver * 1.2, 2.0, 0),
           "head": add((3.0 + shiver, 16.0 - 2.0 * b, 4.0), head),
           # Ear rolls: bones turn about world axes, so a positive roll swings a hanging ear's tip toward
           # +Y. The near ear (ear.R, on the camera's -Y side) needs a NEGATIVE roll to hang clear of
           # the skull; a positive one sank its top half into the head (no ink, a dark patch on the
           # cheek), as found on the sleep pose (sausage_dog.py EAR_NEAR). Measured by rendering the ear
           # alone in a flat colour: -20 shows it whole with its outline, more than idle0 does.
           # Both swing out until their tips lie on the floor (measured with rig.contact), not through it.
           "ear.L": ears[0] if ears else (45.0 + 2.0 * shiver, -14.0, 0),
           "ear.R": ears[1] if ears else (-36.0 - 2.0 * shiver, -14.0, 0),
           "tail": (0, -38.0, 10.0)}
    loc = {"body": (0, 0, -SICK_DROP + 0.025 * b), "head": add((0.04, 0, -0.10), head_at)}
    return rot, loc


def build_ice(rot, keys, loc):
    rig.pose(arm, rot, keys, loc)
    head = bpy.data.objects["Head"]
    m = head.matrix_world @ Matrix.Translation((0.02, -0.02, 0.52)) @ Euler((-0.12, 0.18, 0)).to_matrix().to_4x4()
    return lc.attach_to(arm, lc.ice_pack("", ink, 0.38, OW / SC), "head", m)  # (m carries the pet's scale)


SICK_N = 8
sick, sick_swap = [], {}
if lc.wanted("sick") or lc.wanted("medicine"):
    r0, l0 = sick_pose()
    l0 = rig.settle(arm, r0, SICK_KEYS, l0, bones=FLOOR_BONES)
    ICE = build_ice(r0, SICK_KEYS, l0)
    rig.pose(arm, keys=REST)
    for ob in ICE:
        ob.hide_render = True
    for i in range(SICK_N):
        t = i / SICK_N
        b = rig.breath(t)
        shiver = (0, 0, 0, 0, 0, 1.0, -1.0, 0)[i]
        rot, loc = sick_pose(b, shiver)
        loc["root"] = l0["root"]
        sick.append((f"sick{i}", rot, dict(SICK_KEYS, Breathe=0.15 + 0.7 * b), loc))
        sick_swap[f"sick{i}"] = (ICE, SMIRK)

if lc.wanted("sick"):
    with lc.Grade(FUR, lc.pale(0.45)):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "sick", sick, {"blink": {"Droop": 0.0, "Blink": 1.0}}, HEIGHT, ANCHOR,
                       swap=sick_swap, fps=5, loops={"sick": {"frames": SICK_N, "fps": 5}})

# ================================================================ medicine
HANDLE = (SCREEN_R * 0.85 + TO_CAM * 0.35 + Vector((0, 0, 0.35))).normalized()
#      head change, head shift, ears (L, R), keys, spoon tip out along the handle (None: gone)
# (ears: L positive, R negative rolls swing them out, away from the skull; see sick_pose)
MED = [((0, 0, 0), (0, 0, 0), None, dict(Droop=1.0), 0.80),
       ((-2, -14, -4), (0, 0, 0.08), ((12, -6, 0), (-20, -6, 0)), dict(Sad=0.5, BrowRaise=1.0), 0.25),
       ((0, -10, -4), (0.04, 0, 0.08), ((12, -6, 0), (-20, -6, 0)), dict(Blink=1.0), -0.05),
       # (the yuck tipped further back read as a bear's head, as the builder found with the sleep pose)
       ((-4, -16, -12), (-0.04, 0, 0.10), ((10, -20, 0), (-22, -20, 0)), dict(Blink=1.0, Yawn=0.5, Yuck=1.0), 1.25),
       ((20, -12, 18), (0, 0, 0.10), ((70, -10, 0), (-14, -16, 0)), dict(Blink=1.0, Yawn=0.35, Yuck=1.0), None),
       ((-20, -12, -24), (0, 0, 0.10), ((6, -16, 0), (-75, -10, 0)), dict(Blink=1.0, Yawn=0.35, Yuck=0.8), None),
       ((10, -12, 8), (0, 0, 0.07), ((45, -8, 0), (-30, -8, 0)), dict(Blink=1.0, Tongue=0.4), None),
       ((-3, -4, 0), (0, 0, 0.02), ((14, -12, 0), (-26, -12, 0)), dict(Blink=1.0, Sad=1.0), None),
       ((0, 2, 0), (0, 0, 0), None, dict(Droop=1.0, Sad=1.0), None)]
if lc.wanted("medicine"):
    medicine, med_swap, spoon_tip0 = [], {}, None
    for i, (dh, dl, ears, k, tip) in enumerate(MED):
        rot, loc = sick_pose(0.3 if i == len(MED) - 1 else 0.0, head=dh, head_at=dl, ears=ears)
        loc["root"] = l0["root"]
        keys = {**SICK_KEYS, "Droop": 0.0, "Sad": 0.0, "Breathe": 0.3, **k}
        opened = k.get("Yawn", 0) > 0
        shown, gone = list(ICE) + (OPEN if opened else []), SMIRK
        if tip is not None:
            rig.pose(arm, rot, keys, loc)
            nose = bpy.data.objects["Nose"].matrix_world.translation
            mouth = bpy.data.objects["Mouth"].matrix_world.translation
            # (the spoon and its reach scale with the pet: the puppy's is its size, not the teen's; the ink
            # stays the teen's width)
            at = mouth.lerp(nose, 0.4) + Vector((0, 0, -0.02 * SC)) + HANDLE * tip * SC
            obs, _ = lc.spoon(str(i), ink, 1.2 * SC, 0.03)
            lc.place(obs, lc.frame_matrix(at, -HANDLE, TO_CAM * 0.8 + Vector((0, 0, 1))))
            for ob in obs:
                ob.hide_render = True
            shown += obs
            if i == 0:
                spoon_tip0 = at.copy()
        medicine.append((f"medicine{i}", rot, keys, loc))
        med_swap[f"medicine{i}"] = (shown, gone)
    rig.pose(arm, keys=REST)
    every = [ob for sh, _ in med_swap.values() for ob in sh]
    with lc.fitted_camera(arm, HEIGHT, REST, hide=every):
        tip_px = lc.project(spoon_tip0)
    with lc.Grade(FUR, lc.pale(0.45)):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "medicine", medicine, {}, HEIGHT, ANCHOR, swap=med_swap, fps=8,
                       loops={"medicine": {"frames": len(MED), "fps": 8}}, points={"spoon": tip_px})
    print("SPOON", tip_px)

# ================================================================ sulk
# Lying with its back to you, the long back and rump to the camera, nose in the air. (Sitting was
# tried: its stub legs can't prop a long body up, so the front paws floated under a tilted log.) Frames 0-3
# breathe; 4-5 it peeks over its shoulder (smug lids, cheeky brow: it knows you're there), 6 turns
# away again with a huff, 7 settles.
SULK_YAW = 165
SIT = 0


def sulk_pose(b=0.0, head_yaw=0.0, chin=-14.0, lift=0.0):
    body = (0, -SIT - 2.0 * lift, 0)  # (no shoulder turn: the stub legs stay put and showed under it)
    rot = {"root": (0, 0, SULK_YAW), "body": body,
           "head": rig.local_rot((0, body[1], SULK_YAW + body[2]), (0, chin, SULK_YAW + head_yaw)),
           # out: turned round, L faces us; in a peek R comes round to face us, so it swings out further
           "ear.L": (14.0 + 6.0 * lift, 10.0, 0), "ear.R": (-8.0 - 6.0 * lift - min(30.0, 0.4 * abs(head_yaw)), 10.0, 0),
           "tail": (0, -30.0, 12.0 - 22.0 * lift)}  # tail down, flicked on the huff
    loc = {"body": (-0.05, 0, -0.07 + 0.02 * b + 0.03 * lift)}  # low on the floor, legs tucked
    return rot, loc


def build_puff(rot, keys, loc, side_sign):
    rig.pose(arm, rot, keys, loc)
    head = bpy.data.objects["Head"].matrix_world.translation
    side = (SCREEN_R * side_sign + Vector((0, 0, 0.35))).normalized()
    obs = lc.puff("", ink, 0.15 * SC, 0.03)
    lc.place(obs, lc.frame_matrix(head + side * 0.85 * SC + Vector((0, 0, -0.05 * SC)), side))
    for ob in obs:
        ob.hide_render = True
    return obs


PEEK = -1
SULK = [(0.0, 0, -14, 0), (0.5, 0, -14, 0), (1.0, 0, -14, 0), (0.5, 0, -14, 0),
        (0.2, 70, -6, 0), (0.3, 125, -4, 0), (1.0, -8, -26, 1.0), (0.4, 0, -16, 0.3)]
if lc.wanted("sulk"):
    sulk, sulk_swap = [], {}
    r0s, l0s = sulk_pose()
    root = rig.settle(arm, r0s, REST, l0s, bones=FLOOR_BONES)["root"]
    for i, (b, yaw, chin, lift) in enumerate(SULK):
        rot, loc = sulk_pose(b, PEEK * yaw, chin, lift)
        loc["root"] = root
        keys = dict(REST, Breathe=b, Blink=1.0 if i == 6 else 0.0, Smug=0.0 if i == 6 else 1.0)
        shown = build_puff(rot, keys, loc, 1.0) if i == 6 else []
        sulk.append((f"sulk{i}", rot, keys, loc))
        sulk_swap[f"sulk{i}"] = (shown, [])
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "sulk", sulk, {}, HEIGHT, ANCHOR, swap=sulk_swap, fps=6,
                   loops={"sulk": {"frames": len(SULK), "fps": 6}, "sulkbreathe": {"frames": [0, 1, 2, 3], "fps": 6}})

# ================================================================ plump
PLUMP = 0.85
IDLE_N = 8
if lc.wanted("plump"):
    plump = []
    for i in range(IDLE_N):
        rot, b = idle_rot(i / IDLE_N)
        keys = dict(REST, Breathe=b, Plump=PLUMP)
        plump.append((f"plump{i}", rot, keys, rig.settle(arm, rot, keys, {})))
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "plump", plump, {"blink": {"Smug": 0.0, "Blink": 1.0}}, HEIGHT, ANCHOR, fps=8,
                   loops={"plump": {"frames": IDLE_N, "fps": 8}})

# ================================================================ wet
# The idle after the bath: coat slicked flat (Slick: body and chest pulled in), darker with a sheen,
# ears hanging limp and close, tail down, head low, sad brows and sorry lids, no smirk.
SLICK = lc.objs("Body", "Chest")
rig.add_key(SLICK, "Slick", lambda co: Vector((co.x, co.y * 0.90, co.z * 0.92)))
REST["Slick"] = 0.0
if lc.wanted("wet"):
    wet, wet_swap = [], {}
    for i in range(IDLE_N):
        t = i / IDLE_N
        rot, b = idle_rot(t)
        rot["head"] = (1.5 * rig.wave(t), 8.0 - 1.5 * b, 0)
        rot["ear.L"] = (8.0 - 2.0 * rig.wave(t, lag=0.15), -8.0, 0)     # hanging limp, close to the head
        rot["ear.R"] = (-16.0 - 2.0 * rig.wave(t, lag=0.15), -8.0, 0)
        rot["tail"] = (0, -42.0, 5.0 * rig.wave(t))
        keys = dict(REST, Breathe=b, Slick=1.0, Smug=0.0, BrowRaise=0.0, Sorry=1.0, Sad=1.0)
        wet.append((f"wet{i}", rot, keys, rig.settle(arm, rot, keys, {}, bones=FLOOR_BONES)))
        wet_swap[f"wet{i}"] = ((), SMIRK)
    # (the sheen stays off the dark ears: on a hanging ear it read as a pale stripe)
    # (the puppy's round head took the sheen as a pale disc round its eye, like a mask: a narrower,
    # fainter band)
    SHEEN, GLOSS = (0.94, 0.45) if SC == 1.0 else (0.96, 0.22)
    with lc.Grade([m for m in FUR if m.name != "SD_dark"], lc.soaked(dark=0.74, gloss_t=GLOSS), positions=(0.0, 0.30, SHEEN)), \
            lc.Grade([bpy.data.materials["SD_dark"]], lc.soaked(dark=0.74, gloss_t=0.0)):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "wet", wet, {"blink": {"Sorry": 0.0, "Blink": 1.0}}, HEIGHT, ANCHOR, swap=wet_swap,
                       fps=8, loops={"wet": {"frames": IDLE_N, "fps": 8}})

print("DONE sausage_dog looks")
