"""Baby sausage dog: cheeky. Cel-shaded base model (placeholder until the moodboards land).

Run from the project root:
    blender --background --factory-startup --python art/models/sausage_dog.py

Outputs in art/models/renders/sausage_dog/. Shape keys in the .blend:
    Plump      - overfeeding (body swells and sags)
    Smug       - eyelids drop to half-mast
    BrowRaise  - one eyebrow up (the cheeky look)
    Blink      - eyelids close all the way (for idle blinks; set Smug to 0 with it)
    Breathe    - the body fills (idle breathing)

The rig (lib/rig.py) and the baby idle frames go to art/models/renders/sausage_dog/baby/:
sausage_dog_baby_frames.json lists them for the asset pack (group "baby").
"""
import json
import math
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import props  # noqa: E402
from lib import rig  # noqa: E402
from lib import toon as tk  # noqa: E402

OUT = os.path.join(HERE, "renders", "sausage_dog")

# Proportions. What makes a sausage dog read as one: a long, low body with a deep chest, legs
# barely showing under it, a long narrow snout, long ears hanging below the jaw, a tapering tail
# that carries on the line of the back, and a camera that sees its side, since a 3/4 view from
# the front hides the length. Chosen on 2026-11-26 from four looks (current, camera only,
# "dachshund", "cartoon"): halfway between the dachshund and the cartoon, then (seen in its bed)
# the tail tipped up and the camera swung back a little, so it is 211 px long, not 267.
L = dict(
    len=1.62, h=0.43, w=0.49, z=0.48,  # body half-length, half-height, half-width, centre height
    leg=(0.135, 0.14, 0.11, 0.71),     # radius, half-height, centre height, x as a fraction of len
    head=0.865,                        # head scale (still big: a baby)
    snout=(0.60, 0.245, 0.205),        # half-length, half-width, half-height
    ear=0.59, tail=0.49,               # ear half-length, tail half-length
    keel=True,                         # the deep chest
    az=-60, yaw=-0.58,                 # camera azimuth (degrees round from the front); head turned to it
)
_az = math.radians(L["az"])
CAM = (8.06 * math.cos(_az), 8.06 * math.sin(_az), 2.6)  # same distance, swung round to the side
TARGET = (0.32 * L["len"], 0.0, L["z"] + 0.10)

COL = {
    "fur": (0.80, 0.55, 0.33),     # caramel
    "dark": (0.50, 0.30, 0.18),    # cocoa ears/tail
    "muzzle": (0.96, 0.82, 0.64),
    "nose": (0.16, 0.10, 0.08),
    "eye": (0.06, 0.04, 0.04),
}

tk.clear_scene()
ink = tk.ink()
fur, dark, muzzle = (tk.toon(f"SD_{k}", COL[k]) for k in ("fur", "dark", "muzzle"))
nose_m, eye_m, white = tk.flat("SD_nose", COL["nose"]), tk.flat("SD_eye", COL["eye"]), tk.flat("Glint", (1, 1, 1))
stroke = tk.flat("SD_stroke", (0.24, 0.13, 0.08))
O = dict(outline=ink, outline_width=0.035)

# Body: long and low even as a baby. blunt<1 turns the ellipsoid into a sausage.
BODY_Z = L["z"]
BODY_R = (L["len"], L["w"], L["h"])
tk.blob("Body", (0, 0, BODY_Z), BODY_R, fur, blunt=0.6, segs=(64, 32),
        keys={"Plump": tk.k_inflate(0.30, BODY_R[0], BODY_R[2]),
              "Breathe": tk.k_inflate(0.03, BODY_R[0], BODY_R[2])}, **O)
if L["keel"]:  # the deep chest: a dachshund's "prow" under the front of the body
    tk.blob("Chest", (L["len"] * 0.52, 0, BODY_Z - L["h"] * 0.42), (L["len"] * 0.36, L["w"] * 0.82, L["h"] * 0.58),
            fur, keys={"Breathe": tk.k_inflate(0.03, L["len"] * 0.36, L["h"] * 0.58)}, **O)
leg_r, leg_h, leg_z, leg_x = L["leg"]
for sx in (1, -1):
    for sy in (1, -1):
        tk.blob(f"Leg{sx:+d}{sy:+d}", (leg_x * L["len"] * sx, 0.32 * sy, leg_z), (leg_r, leg_r, leg_h), fur, **O)
# Tail: a tapering cone carrying on the line of the back, angled up (which also keeps the dog
# from getting too long for the screen).
TAIL_UP = 0.75  # radians above horizontal
TAIL_BASE = tk.Vector((-L["len"] * 0.94, 0, BODY_Z + 0.08))
_tail_dir = tk.Vector((-math.cos(TAIL_UP), 0, math.sin(TAIL_UP)))
tk.blob("Tail", TAIL_BASE + _tail_dir * L["tail"] * 0.8, (0.08, 0.08, L["tail"]), dark, taper=0.7,
        rot=(0, -(math.pi / 2 - TAIL_UP), 0), **O)

# Head: oversized (baby proportions) and turned toward the viewer.
# pitch < 0 lifts the chin a touch: smug, not sleepy.
hs = L["head"]
H = tk.HeadFrame((L["len"] * 0.98, 0.0, BODY_Z + L["h"] * 0.96), (0.70 * hs, 0.66 * hs, 0.62 * hs),
                 yaw=L["yaw"], pitch=-0.14)
tk.blob("Head", H.c, H.r, fur, rot=H.rot(), **O)
sn_len, sn_w, sn_h = L["snout"]
sn_fwd = H.r[0] * 0.6 + sn_len * 0.55
S = tk.HeadFrame(H.at(sn_fwd, 0, -0.20 * hs), (sn_len, sn_w * hs, sn_h * hs), yaw=H.yaw, pitch=H.pitch)
tk.blob("Snout", S.c, S.r, muzzle, rot=H.rot(), **O)
tk.blob("Nose", H.at(sn_fwd + sn_len * 0.97, 0, -0.10 * hs), (0.10, 0.13, 0.08), nose_m, rot=H.rot(), segs=(24, 12))
# Smirk: an ink stroke on the snout's surface, hitched up on the side facing the viewer.
tk.blob("Mouth", S.surface(0.85, -0.38, -0.38), (0.022, 0.13, 0.02), stroke, rot=H.rot(x=-0.5, z=0.6),
        segs=(16, 8))

EYE_R = 0.10
for side in (1, -1):
    s = "L" if side > 0 else "R"
    eye = H.surface(0.78, 0.46 * side, 0.22, depth=0.97)
    tk.blob(f"Eye.{s}", eye, (EYE_R,) * 3, eye_m, segs=(24, 12), subsurf=1)
    # Catchlight (as tk.glint, built here so it can shrink away when the eye shuts).
    look = (tk.Vector(CAM) - eye).normalized()
    tk.blob(f"Glint.{s}", eye + look * EYE_R * 0.9 + tk.Vector((0, 0, -EYE_R * 0.25)), (EYE_R * 0.3,) * 3,
            white, segs=(12, 6), subsurf=0, keys={"Blink": tk.k_override(radii=(1e-4,) * 3)})
    # Eyelid: a fur-coloured dome over the eye; clip_below sets where its lower edge sits.
    # Basis: clipped almost to nothing (open eye); Smug: lower edge at half-mast.
    tk.blob(f"Lid.{s}", eye, (EYE_R * 1.12,) * 3, fur, rot=H.rot(), clip_below=0.97, segs=(32, 16),
            keys={"Smug": tk.k_override(clip_below=0.2), "Blink": tk.k_override(clip_below=-0.95)}, **O)
    # Closed-eye lash line: a thin ink bar across the shut lid, a speck hidden in the eye until Blink.
    lash = eye + look * EYE_R * 1.18 + H.m @ tk.Vector((0, 0, -EYE_R * 0.15))
    tk.blob(f"Lash.{s}", lash, (0.004, 0.004, 0.004), stroke, rot=H.rot(x=0.12 * side), segs=(16, 8),
            keys={"Blink": tk.k_override(radii=(0.02, EYE_R * 1.1, 0.018))})
    # One brow (the side facing the viewer) hitches up for the cheeky look.
    brow_keys = {"BrowRaise": tk.k_override(rot=H.rot(x=0.35))} if side < 0 else {}
    brow_up = 0.62 if side < 0 else 0.48
    tk.blob(f"Brow.{s}", H.surface(0.66, 0.44 * side, brow_up, depth=1.0), (0.03, 0.12, 0.026), stroke,
            rot=H.rot(x=-0.2 * side), segs=(16, 8), keys=brow_keys)
    # Floppy ears hang beside the head.
    # Long ears hang below the jaw.
    tk.blob(f"Ear.{s}", H.at(0.02 * hs, 0.64 * hs * side, -0.14 * hs - (L["ear"] - 0.46) * 0.8),
            (0.26, 0.07, L["ear"]), dark, rot=H.rot(x=0.15 * side, y=0.22), **O)

tk.setup_stage(CAM, TARGET, key_loc=(3.0, -8.5, 7.5), shadow=((0.15, 0.0), (L["len"] * 1.5, 0.75)))

# --- rig: pivots at the joints; every part hangs off one bone (see lib/rig.py)
arm = rig.build_rig(
    [rig.Bone("root", (0, 0, 0)),
     rig.Bone("body", (0, 0, BODY_Z), "root"),
     rig.Bone("head", (L["len"] * 0.68, 0, BODY_Z + 0.18), "body"),    # the neck
     rig.Bone("ear.L", H.at(0.02 * hs, 0.64 * hs, 0.24 * hs), "head"),  # where the floppy ears hang from
     rig.Bone("ear.R", H.at(0.02 * hs, -0.64 * hs, 0.24 * hs), "head"),
     rig.Bone("tail", TAIL_BASE, "body")],                             # tail root
    [(r"Body|Chest", "body"),
     (r"Leg.*", "root"),
     (r"Tail", "tail"),
     (r"Ear\.L", "ear.L"), (r"Ear\.R", "ear.R"),
     (r".*", "head")])  # the rest is face: head, snout, eyes, lids, brows, mouth...

tk.set_key("Smug", 1.0)
tk.set_key("BrowRaise", 1.0)
tk.standard_outputs(OUT, "sausage_dog")

# --- baby idle: cheeky and deadpan. One slow breath, one lazy wag, a smug little head tilt,
# ears swinging just after the head (follow-through).
FPS, N = 8, 8
frames = []
for i in range(N):
    t = i / N
    b = rig.breath(t)
    tilt = 3.0 * rig.wave(t)
    frames.append((f"idle{i}", {
        "head": (tilt, -1.5 * b, 0),
        "ear.L": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
        "ear.R": (-3.0 * rig.wave(t, lag=0.15), 0, 0),
        "tail": (0, 0, 18.0 * rig.wave(t)),          # one wag a loop
    }, {"Smug": 1.0, "BrowRaise": 1.0, "Breathe": b}))
rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby", frames,
                  {"blink": {"Smug": 0.0, "Blink": 1.0}},
                  anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS)  # long and low: 211 px long, a little longer than its bed
rig.pose(arm, keys={"Breathe": 0.0, "Smug": 1.0, "BrowRaise": 1.0})

# --- baby eat (Stage 5 feeding): greedy but lazy. One big gulp a loop (6 frames, ~0.75 s:
# Tuning.h's kSausageDogEating gulp): snout down and shovel, then the head comes up, eyes shut,
# and the belly swells as the gulp goes down; a smug sideways look at you, and back in. The long
# ears hang straight down (against the head's tilt), so they flop into the bowl.
# The bowl is built only now, after the idle frames, and rendered from the same fitted camera.
BOWL_AT = (2.34, -0.50, 0.0)  # under the snout tip when the head is down, so it dips into the opening
bowl_mats = (tk.toon("SD_bowl", (0.27, 0.55, 0.72)), tk.toon("SD_bowl_in", (0.98, 0.93, 0.84)))
kib = [tk.toon("Kibble", (0.62, 0.36, 0.18)), tk.toon("Kibble2", (0.74, 0.47, 0.24)),
       tk.toon("Kibble3", (0.50, 0.28, 0.14))]
bowl = props.Bowl("Bowl", BOWL_AT, 0.40, 0.28, *bowl_mats, ink, CAM, outline_width=0.03)  # ~51 px: an opening the long snout fits
food = {"full": bowl.food("Full", 1.0, kib, 0.042, seed=3), "half": bowl.food("Half", 0.45, kib, 0.042, seed=4),
        "low": bowl.food("Low", 0.15, kib, 0.042, seed=5, spread=0.55)}  # a few left
for ob in bowl.objects + [o for obs in food.values() for o in obs]:
    ob.hide_render = True

#        shovel  deeper  inhale  GULP    smug    back in
# pitch, yaw, eyes, belly swell (Plump). Deeper sinks the snout through the bowl's floor and its near wall.
POSE = [(16, 0, "smug", 0.0), (17.5, 0, "smug", 0.0), (14, 0, "shut", 0.15),
        (-4, -6, "shut", 0.6), (2, -16, "smug", 0.35), (13, -4, "smug", 0.1)]
eat = []
for i, (pitch, yaw, eyes, gulp) in enumerate(POSE):
    t = i / len(POSE)
    keys = {"Smug": 1.0, "BrowRaise": 1.0, "Blink": 0.0, "Breathe": 0.0, "Plump": gulp}
    if eyes == "shut":
        keys.update(Smug=0.0, Blink=1.0, BrowRaise=0.0)
    eat.append((f"eat{i}", {
        "body": (0, 2.0 * max(0.0, pitch) / 28, 0),   # leans in a touch when the head is down
        "head": (0, pitch, yaw),
        "ear.L": (0, -0.8 * pitch, 0),                # hang against the head's tilt
        # The near ear also rolls back as the head dips: hanging alone swung its root into the
        # skull, and the head covered a chunk of the ear's top edge (measured by rendering it).
        "ear.R": (-0.75 * max(0.0, pitch), -0.8 * pitch, 0),
        "tail": (0, 0, 14.0 * rig.wave(t)),           # one lazy wag a loop
    }, keys))
eat_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby_eat", eat, {},
                               anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS)
with open(os.path.join(OUT, "baby", "sausage_dog_baby_eat_frames.json")) as f:
    spec = json.load(f)
spec["events"] = {"gulp": ["eat3"]}  # the frame the gulp goes down (sound, hunger tick)
with open(os.path.join(OUT, "baby", "sausage_dog_baby_eat_frames.json"), "w") as f:
    json.dump(spec, f, indent=2)
rest = {"Breathe": 0.0, "Smug": 1.0, "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0}
props.render_props(arm, os.path.join(OUT, "props"), "sausage_dog_bowl",
                   {"empty": bowl.objects, "low": bowl.objects + food["low"], "half": bowl.objects + food["half"],
                    "full": bowl.objects + food["full"], "front": bowl.front},
                   pet_anchor_world=(TARGET[0], 0, 0), prop_anchor_world=BOWL_AT, height_px=80,
                   expect_anchor=eat_anchor, rest_keys=rest, extra={"rim": bowl.rim_top})
rig.pose(arm, keys=rest)
# Named points for the game ("baby/@<name>" in the pack, offsets from the anchor): where the bowl
# goes (from the render above, so it follows the bowl), and where a flicked treat is caught (the
# front of the jaws) or bonks (the top of the head). Mouth and head were measured in idle0 by
# projecting the head mesh (2026-11-29): re-measure them if the head or the camera changes.
MOUTH, HEAD = (95, -18), (51, -67)
eat_json = os.path.join(OUT, "baby", "sausage_dog_baby_eat_frames.json")
with open(os.path.join(OUT, "props", "sausage_dog_bowl_frames.json")) as f:
    bowl_off = json.load(f)["pet_offset"]
with open(eat_json) as f:
    spec = json.load(f)
ax, ay = spec["anchor"]
spec["points"] = {name: [ax + dx, ay + dy] for name, (dx, dy) in
                   {"bowl": bowl_off, "mouth": MOUTH, "head": HEAD}.items()}
with open(eat_json, "w") as f:
    json.dump(spec, f, indent=2)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "sausage_dog.blend"))
print("DONE ->", OUT)
