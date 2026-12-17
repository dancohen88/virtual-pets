"""Baby husky looks for daily life (Stage 7): sick, medicine, sulk, plump and wet. docs/design.md
"Needs", "Sick and medicine" and "Sulking"; shared helpers in art/models/looks_common.py.

Run from the project root, after art/models/husky.py (it opens the .blend that writes, and never
saves it back, so no earlier output changes):
    blender --background --factory-startup --python art/models/husky_looks.py
    ONLY=sick,wet blender ...   # just those loops
    STAGE=puppy blender ...     # the puppy's (lib/stage.py), after STAGE=puppy <pet>.py

Outputs in art/models/renders/husky/looks/, one frames JSON per loop (all in the pack's "baby"
group, so the firmware finds baby/<loop><i>):
  sick      8 frames, 5 fps loop: lying low, chin on his paws, eyes half shut, ears down, an ice bag
            on his head, a sickly green tint; one slow heavy breath and a small shiver. Blinks:
            baby/sick<i>_blink.
  medicine  9 frames, 8 fps, played once from sick0: the spoon comes in, he lifts his head and takes
            it, a big "yuck" (eyes squeezed, tongue out), shakes it off, and lies back down (the
            last frame is a step from sick0). Point baby/@spoon: the spoon's tip in medicine0.
  sulk      8 frames, 6 fps loop: sitting with his back to you, chin up; frames 0-3 just breathe
            (a loop of their own), 4-5 peek over his shoulder, 6 a huff (a puff of breath, his
            shoulders up), 7 turns back.
  plump     8 frames, 8 fps: the idle with the Plump key well up (swap for idle<i>). Blinks.
  wet       8 frames, 8 fps: the idle after the bath: coat slicked flat and dark with a sheen, ears
            and tail drooping, sorry half-shut eyes (swap for idle<i>). Blinks.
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

PET = "husky"
CAM = (6.0, -5.4, 2.7)
# Sick: a sickly green, the same as the firmware's tint on his other poses (Tuning.h kHuskySick).
# A pale grade sat too close to his own blue-grey coat to read as poorly (decided 2026-12-17).
SICK_GRADE = lc.sickly((178, 196, 110), 108)
TARGET = (0.25, 0.0, 0.85)
ANCHOR = (TARGET[0], 0, 0)
HEIGHT = 108
OW = 0.035

arm = lc.open_pet(PET)  # (STAGE=puppy: the puppy's, lib/stage.py, writing renders/husky/puppy/looks/)
SC = lc.look(arm, "scale", 1.0)  # the puppy's scale (props placed off his parts in world units follow it)
ink = bpy.data.materials["Ink"]
GREY, WHITE = bpy.data.materials["HU_grey"], bpy.data.materials["HU_white"]
FUR = [GREY, WHITE, bpy.data.materials["HU_inner_ear"]]
REST = {"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0, "Yawn": 0.0, "Plump": 0.0}
MOUTH = lc.objs("Mouth", "Tongue")
FLOOR_BONES = {b.name for b in arm.pose.bones if not b.name.startswith("tail")}
_cam = Vector((CAM[0] - TARGET[0], CAM[1] - TARGET[1], 0)).normalized()
TO_CAM, SCREEN_R = _cam, Vector((-_cam.y, _cam.x, 0))

# Half-shut lids with no lash line (the Blink key brings its lash bar in as it closes).
LIDS = lc.objs("Lid.L", "Lid.R")
lc.key_between(LIDS, "Droop", "Basis", "Blink", 0.55)
REST["Droop"] = 0.0
rig.pose(arm, keys=REST)


# An eye turned onto the head's silhouette (fixed 2026-12-13): eyes, lids and catchlights carry no ink of
# their own (the line round them is the head's), so seen side-on an eye's dome stuck out past the head's
# outline, a blue speck (sulk4) or a grey lid tip with a catchlight on it (the yuck). In those frames
# that eye is out of sight round the head, so its parts are hidden (the frame's swap) and the head's ink
# line stays whole. (Sinking them into the head instead left the catchlight poking out.)
def eye_parts(side, brow=False):
    """brow: and the white brow dot above it, when that is on the silhouette too."""
    return lc.objs(*(f"{n}.{side}" for n in ("Eye", "Pupil", "Glint", "Lid", "Lash") + (("BrowDot",) if brow else ())))


def idle_rot(t):
    """husky.py's idle pose at loop time t (breathe, head lift, ears after it, two wags)."""
    b = rig.breath(t)
    return {
        "head": (0, -3.0 * b, 0),
        "ear.L": (-4.0 * rig.wave(t, lag=0.15), 0, 0),
        "ear.R": (4.0 * rig.wave(t, lag=0.15), 0, 0),
        "tail.0": (0, 0, 22.0 * rig.wave(t, 2)),
        "tail.1": (0, 0, 14.0 * rig.wave(t, 2, lag=0.12)),
        "tail.2": (0, 0, 10.0 * rig.wave(t, 2, lag=0.25)),
    }, b


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


# ================================================================ sick
# Lying low on the floor facing as he stands (so it reads as him, just poorly), legs tucked, front
# paws forward under his chin, the big head resting on them, ears flopped out, tail flat behind.
SICK_DROP = 0.30
SICK_LEGS = {"leg.FL": (0.30, 0.04, -0.20), "leg.FR": (0.34, -0.02, -0.20),
             "leg.HL": (0.05, 0.0, -0.22), "leg.HR": (0.05, 0.0, -0.22)}
SICK_KEYS = dict(REST, Droop=1.0)


def sick_pose(b=0.0, shiver=0.0, head=(0, 0, 0), head_at=(0, 0, 0), ears=None):
    rot = {"body": (shiver * 1.5, 3.0, 0),
           "head": add((4.0 + shiver, 20.0 - 2.5 * b, 6.0), head),
           "ear.L": ears[0] if ears else (-70.0 + 3.0 * shiver, 25.0, 0),
           "ear.R": ears[1] if ears else (66.0 - 3.0 * shiver, 25.0, 0),
           "tail.0": (0, -70.0, 20.0), "tail.1": (0, -30.0, 0), "tail.2": (0, -25.0, 0)}
    loc = dict(SICK_LEGS, body=(0, 0, -SICK_DROP + 0.035 * b), head=add((0.10, 0, -0.06), head_at))
    return rot, loc


def settled(rot, keys, loc):
    return rig.settle(arm, rot, keys, loc, bones=FLOOR_BONES)


def build_ice(rot, keys, loc):
    """The ice bag, sat on his head in this pose, hung off the head bone: toward his right, so his
    drooping left ear (the far one) still peeks out from under it (centred, it hid that ear)."""
    rig.pose(arm, rot, keys, loc)
    head = bpy.data.objects["Head"]
    m = head.matrix_world @ Matrix.Translation((0.14, -0.20, 0.62)) @ Euler((-0.32, 0.22, 0)).to_matrix().to_4x4()
    obs = lc.ice_pack("", ink, 0.46, OW / SC)  # (m carries the pet's scale)
    return lc.attach_to(arm, obs, "head", m)


SICK_N = 8
sick, sick_swap = [], {}
if lc.wanted("sick") or lc.wanted("medicine"):
    r0, l0 = sick_pose()
    l0 = settled(r0, SICK_KEYS, l0)
    ICE = build_ice(r0, SICK_KEYS, l0)
    rig.pose(arm, keys=REST)
    for ob in ICE:
        ob.hide_render = True
    for i in range(SICK_N):
        t = i / SICK_N
        b = rig.breath(t)
        shiver = (0, 0, 0, 0, 0, 1.0, -1.0, 0)[i]   # a small shiver at the end of the breath out
        rot, loc = sick_pose(b, shiver)
        loc["root"] = l0["root"]  # settled once: breathing doesn't lift him off the floor
        keys = dict(SICK_KEYS, Breathe=0.15 + 0.7 * b)
        sick.append((f"sick{i}", rot, keys, loc))
        sick_swap[f"sick{i}"] = (ICE, MOUTH)

if lc.wanted("sick"):
    with lc.Grade(FUR, SICK_GRADE):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "sick", sick, {"blink": {"Droop": 0.0, "Blink": 1.0}}, HEIGHT, ANCHOR, swap=sick_swap, fps=5,
                       loops={"sick": {"frames": SICK_N, "fps": 5}})


# ================================================================ medicine
# Played once from sick0: a spoonful arrives from your side, he lifts his head, wary, and takes it;
# a big "yuck" (head thrown back, eyes squeezed shut, mouth open and tongue right out), a shake of
# the head that sends his ears flying, and he lies back down, a step from sick0.
TONGUE = lc.objs("Tongue")
FWD = Vector((math.cos(-0.38), math.sin(-0.38), 0))
rig.add_key(TONGUE, "Yuck", lambda co: co * 1.45 + FWD * 0.10 + Vector((0, 0, -0.07)))
REST["Yuck"] = 0.0
HANDLE = (SCREEN_R * 0.85 + TO_CAM * 0.35 + Vector((0, 0, 0.35))).normalized()  # spoon handle: out to your side
#      head (world-ish change), head shift, ears (L, R), keys, spoon tip: how far out along the handle (None: gone)
MED = [((0, 0, 0), (0, 0, 0), None, dict(Droop=1.0), 0.80),
       ((-2, -16, -4), (0, 0, 0.06), ((-40, 0, 0), (36, 0, 0)), dict(), 0.30),        # up, wide-eyed, wary
       ((0, -12, -6), (0.04, 0, 0.06), ((-40, 0, 0), (36, 0, 0)), dict(Blink=1.0), -0.05),  # gulp
       ((-6, -34, 6), (-0.06, 0, 0.10), ((-20, -30, 0), (20, -30, 0)), dict(Blink=1.0, Yawn=0.45, Yuck=1.0), 1.25),  # YUCK
       ((22, -20, 24), (0, 0, 0.08), ((-95, -10, 0), (10, -20, 0)), dict(Blink=1.0, Yawn=0.3, Yuck=1.0), None),  # shake
       ((-22, -20, -22), (0, 0, 0.08), ((-10, -20, 0), (95, -10, 0)), dict(Blink=1.0, Yawn=0.3, Yuck=0.8), None),
       ((12, -14, 10), (0, 0, 0.06), ((-80, 0, 0), (30, 0, 0)), dict(Blink=1.0, Yawn=0.1, Yuck=0.4), None),
       ((-3, -4, 0), (0, 0, 0.02), ((-60, 15, 0), (50, 15, 0)), dict(Blink=1.0), None),   # settling, a shudder
       ((0, 2, 0), (0, 0, 0), None, dict(Droop=1.0), None)]
medicine, med_swap, spoon_tip0 = [], {}, None
MED_FAR_EYE_OUT = (3, 4, 6)  # the yuck and the shake: his left eye on the silhouette (eye_parts)
if lc.wanted("medicine"):
    for i, (dh, dl, ears, k, tip) in enumerate(MED):
        rot, loc = sick_pose(0.3 if i == len(MED) - 1 else 0.0, head=dh, head_at=dl, ears=ears)
        loc["root"] = l0["root"]
        keys = {**SICK_KEYS, "Droop": 0.0, "Breathe": 0.3, **k}
        shown, gone = list(ICE), ([] if k.get("Yawn") else MOUTH)
        if i in MED_FAR_EYE_OUT:
            gone = gone + eye_parts("L", brow=True)
        if tip is not None:
            rig.pose(arm, rot, keys, loc)
            mouth = bpy.data.objects["Mouth"].matrix_world.translation + (FWD * 0.12 + Vector((0, 0, 0.04))) * SC
            at = mouth + HANDLE * tip * SC  # (the spoon and its reach scale with the pet; the ink doesn't)
            obs, _ = lc.spoon(str(i), ink, 1.35 * SC, 0.03)
            lc.place(obs, lc.frame_matrix(at, -HANDLE, TO_CAM * 0.8 + Vector((0, 0, 1))))  # bowl tipped to you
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
    with lc.Grade(FUR, SICK_GRADE):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "medicine", medicine, {}, HEIGHT, ANCHOR, swap=med_swap, fps=8,
                       loops={"medicine": {"frames": len(MED), "fps": 8}}, points={"spoon": tip_px})
    print("SPOON", tip_px)


# ================================================================ sulk
# Sitting with his back to you (turned away from the camera), chin up. Frames 0-3 just breathe;
# 4-5 he peeks over his shoulder with heavy lids, 6 he turns away again with a huff (a puff of
# breath, shoulders up, chin higher), 7 settles.
SULK_YAW = 150          # root: facing away from the camera (which looks from about -43 degrees)
SIT = 28                # body pitched back: sitting on his haunches
PEEK_SIDE = -1          # turns toward his right to peek (his face is already turned that way a touch)


def sulk_pose(b=0.0, head_yaw=0.0, chin=-12.0, lift=0.0, ears=(0, 0)):
    body = (0, -SIT - 3.0 * lift, 0.15 * head_yaw)  # shoulders turn a little with a peek
    rot = {"root": (0, 0, SULK_YAW),
           "body": body,
           # the head kept upright in the world (a counter-rotation), turned by head_yaw in all
           "head": rig.local_rot((0, body[1], SULK_YAW + body[2]), (0, chin, SULK_YAW + head_yaw)),
           "ear.L": (-6.0 + ears[0], -12.0, 0), "ear.R": (6.0 - ears[0], -12.0, 0),
           "tail.0": (0, 30.0, 25.0 + ears[1]), "tail.1": (0, 0, 10.0), "tail.2": (0, 0, 6.0)}
    loc = {"body": (-0.10, 0, -0.02 + 0.03 * b + 0.04 * lift),
           "leg.HL": (-0.05, 0.08, 0), "leg.HR": (-0.05, -0.08, 0)}
    return rot, loc


def build_puff(rot, keys, loc):
    rig.pose(arm, rot, keys, loc)
    # Out past his far cheek on screen (the side he peeked from): the nose itself points away from us.
    head = bpy.data.objects["Head"].matrix_world.translation
    side = (SCREEN_R + Vector((0, 0, 0.35))).normalized()
    obs = lc.puff("", ink, 0.19 * SC, 0.03)
    lc.place(obs, lc.frame_matrix(head + (side * 1.05 + Vector((0, 0, -0.15))) * SC, side))
    for ob in obs:
        ob.hide_render = True
    return obs


SULK = [(0.0, 0, -12, 0), (0.5, 0, -12, 0), (1.0, 0, -12, 0), (0.5, 0, -12, 0),
        (0.2, 70, -4, 0), (0.3, 120, 0, 0), (1.0, -8, -24, 1.0), (0.4, 0, -14, 0.3)]
SULK_PEAK_OUT = (4, 5, 6)
if lc.wanted("sulk"):
    sulk, sulk_swap = [], {}
    keys0 = dict(REST)
    r0s, l0s = sulk_pose()
    root = rig.settle(arm, r0s, keys0, l0s, bones=FLOOR_BONES)["root"]
    for i, (b, yaw, chin, lift) in enumerate(SULK):
        rot, loc = sulk_pose(b, PEEK_SIDE * yaw, chin, lift, ears=(8.0 * lift, -10.0 * lift))
        loc["root"] = root
        peek = abs(yaw) > 30
        keys = dict(REST, Breathe=b, Droop=1.0 if peek else 0.0, Blink=1.0 if i == 6 else 0.0)
        shown = build_puff(rot, keys, loc) if i == 6 else []
        sulk.append((f"sulk{i}", rot, keys, loc))
        # turning to peek (4), his right eye is on the head's silhouette (eye_parts); and in the peek and
        # the huff (4-6) the widow's peak (no ink either) stood out past the crown's outline, a grey tip: on
        # his grey cap, away from the white mask, it can't be seen anyway (the puppy's is trimmed at the
        # source, husky.py)
        sulk_swap[f"sulk{i}"] = (shown, MOUTH + (eye_parts("R") if i == 4 else []) + (lc.objs("Peak") if i in SULK_PEAK_OUT else []))
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "sulk", sulk, {}, HEIGHT, ANCHOR, swap=sulk_swap, fps=6,
                   loops={"sulk": {"frames": len(SULK), "fps": 6}, "sulkbreathe": {"frames": [0, 1, 2, 3], "fps": 6}})


# ================================================================ plump
# The idle (breathe, blink, two wags) with the Plump key well up: "too many treats" at 1x. Settled so
# the rounder belly rests on the floor; same 8 frames as the idle, so the firmware can swap them.
PLUMP = 0.85
IDLE_N = 8
if lc.wanted("plump"):
    plump = []
    for i in range(IDLE_N):
        rot, b = idle_rot(i / IDLE_N)
        keys = dict(REST, Breathe=b, Plump=PLUMP)
        plump.append((f"plump{i}", rot, keys, rig.settle(arm, rot, keys, {})))
    rig.pose(arm, keys=REST)
    lc.render_loop(arm, PET, "plump", plump, {"blink": {"Blink": 1.0}}, HEIGHT, ANCHOR, fps=8,
                   loops={"plump": {"frames": IDLE_N, "fps": 8}})

# ================================================================ wet
# The idle after the bath, before he shakes dry: the coat slicked flat (a Slick key: body, belly and
# chest pulled in), darker with a glossy sheen (wet fur gathered into points was tried: under the
# belly they read as claws, under the cheeks as fangs), ears drooping out to the sides, the tail hanging straight down, head low, sorry lids and
# his mouth shut. Drips are the firmware's.
SLICK = lc.objs("Body", "Belly", "Chest")
rig.add_key(SLICK, "Slick", lambda co: Vector((co.x * 0.97, co.y * 0.90, co.z * 0.93)))
REST["Slick"] = 0.0
lc.key_between(LIDS, "Sorry", "Basis", "Blink", 0.38)
REST["Sorry"] = 0.0


if lc.wanted("wet"):
    wet, wet_swap = [], {}
    for i in range(IDLE_N):
        t = i / IDLE_N
        rot, b = idle_rot(t)
        rot["head"] = (0, 8.0 - 2.0 * b, 0)                                  # head low, a sorry look
        rot["ear.L"] = (-58.0 - 3.0 * rig.wave(t, lag=0.15), 14.0, 0)       # drooping out to the sides
        rot["ear.R"] = (55.0 + 3.0 * rig.wave(t, lag=0.15), 14.0, 0)
        rot["tail.0"] = (0, -55.0, 6.0 * rig.wave(t))                         # hanging, a feeble sway
        rot["tail.1"] = (0, -30.0, 4.0 * rig.wave(t, lag=0.15))
        rot["tail.2"] = (0, -30.0, 3.0 * rig.wave(t, lag=0.3))
        keys = dict(REST, Breathe=b, Slick=1.0, Sorry=1.0)
        wet.append((f"wet{i}", rot, keys, rig.settle(arm, rot, keys, {}, bones=FLOOR_BONES)))
        wet_swap[f"wet{i}"] = ((), MOUTH)
    with lc.Grade(FUR, lc.soaked(dark=0.74, gloss_t=0.45), positions=(0.0, 0.30, 0.94)):
        rig.pose(arm, keys=REST)
        lc.render_loop(arm, PET, "wet", wet, {"blink": {"Sorry": 0.0, "Blink": 1.0}}, HEIGHT, ANCHOR, swap=wet_swap,
                       fps=8, loops={"wet": {"frames": IDLE_N, "fps": 8}})

print("DONE husky looks")
