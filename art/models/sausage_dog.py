"""Baby sausage dog: cheeky. Cel-shaded base model (placeholder until the moodboards land).

Run from the project root:
    blender --background --factory-startup --python art/models/sausage_dog.py
    STAGE=puppy blender ...   # the baby's new puppy look instead (lib/stage.py): renders/sausage_dog/puppy/

Stage 8: the launch baby is the puppy (the teen concepts' P, below), and the art this script makes
with STAGE unset carries on unchanged as the teen (art/pack/packs.json lists both).

Outputs in art/models/renders/sausage_dog/. Shape keys in the .blend:
    Plump      - overfeeding (body swells and sags)
    Smug       - eyelids drop to half-mast
    BrowRaise  - one eyebrow up (the cheeky look)
    Blink      - eyelids close all the way (for idle blinks; set Smug to 0 with it)
    Breathe    - the body fills (idle breathing)
    Tummy      - the cream tummy comes out (on its back)
    Tongue     - the tongue lolls out (on its back)
    Legs       - the leg stubs stretch into shins with cream paws (legs in the air, on its back)
    Snore/Yawn - SnoreMouth (only the sleep frames show it) opens wider (added after the other frames)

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
from lib import stage  # noqa: E402
from lib import teen  # noqa: E402
from lib import toon as tk  # noqa: E402

OUT = stage.out_root(HERE, "sausage_dog")  # STAGE=puppy: renders/sausage_dog/puppy/ (lib/stage.py)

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
# The rest of the look, as the teen concepts vary it (baby values): eye radius, legs' distance out
# from the middle, head pitch (< 0 chin up) and height on the body (fraction of h), ear width, the
# lids' lower edge at Smug = 1, standing paws (None: hidden specks), a scruffy tuft, Smug/BrowRaise
# as worn standing, and the whole pet's scale about its anchor.
X = dict(eye=0.10, leg_y=0.32, pitch=-0.14, head_up=0.96, head_fwd=0.98, ear_w=0.26, ear_drop=0.8,
         lid_smug=0.2, paw=None, tuft=False, smug=1.0, brow=1.0, scale=1.0)
# Concept stills for the growth stages (Stage 8, GitHub issue #30; lib/teen.py). TEEN=<variant> builds
# the model with these changes and renders stills only (renders/sausage_dog/teen_concepts/); unset,
# this script makes the baby exactly as before. The camera stays the baby's (CAM and TARGET from its L).
TEENS = {
    # A "growth spurt": growing into its ears and paws. Smaller head, longer snout and ears, leggier
    # (body up on longer legs), a leaner body a touch longer, big cream paws, smaller eyes.
    "A": (dict(len=1.68, h=0.37, w=0.43, z=0.57, leg=(0.12, 0.19, 0.16, 0.62), head=0.74,
               snout=(0.74, 0.215, 0.18), ear=0.68, tail=0.56),
          dict(eye=0.085, leg_y=0.29, ear_w=0.33, paw=(0.19, 0.14, 0.075))),
    # B "just older": the baby with a smaller head and a longer snout, 10% bigger on screen.
    "B": (dict(head=0.78, snout=(0.68, 0.235, 0.195), ear=0.63, tail=0.52),
          dict(eye=0.09, scale=1.10)),
    # C "lazy teen": A's body plus attitude. Heavy half-lids, head carried low and level on a
    # slouch, ears so long they nearly brush the floor, and a scruffy tuft on top.
    "C": (dict(len=1.68, h=0.37, w=0.43, z=0.57, leg=(0.12, 0.19, 0.16, 0.62), head=0.74,
               snout=(0.74, 0.215, 0.18), ear=0.80, tail=0.56),
          dict(eye=0.085, leg_y=0.29, ear_w=0.33, paw=(0.19, 0.14, 0.075), head_up=0.76, pitch=0.0,
               lid_smug=-0.05, tuft=True)),
    # P "puppy" (the other framing: today's art becomes the teen): smaller on screen, a bigger head,
    # a shorter body, snout and legs, bigger eyes, softer wider ears; still long enough to be a sausage.
    "P": (dict(len=1.44, h=0.42, w=0.50, z=0.46, leg=(0.14, 0.13, 0.10, 0.66), head=1.0,
               snout=(0.44, 0.25, 0.21), ear=0.50, tail=0.36),
          dict(eye=0.13, ear_w=0.31, scale=0.74, smug=0.55, pitch=-0.10)),
}
TEEN = teen.variant()
BABY_L = dict(L)
if TEEN and TEEN != "baby":
    L.update(TEENS[TEEN][0])
    X.update(TEENS[TEEN][1])
# The baby is the puppy, concept P as approved (Stage 8, #32); today's art (STAGE unset) is the teen.
PUPPY = stage.puppy()
if PUPPY:
    if TEEN:
        raise ValueError("STAGE=puppy and TEEN= are separate runs")
    L.update(TEENS["P"][0])
    X.update(TEENS["P"][1])
_az = math.radians(L["az"])
CAM = (8.06 * math.cos(_az), 8.06 * math.sin(_az), 2.6)  # same distance, swung round to the side
TARGET = (0.32 * BABY_L["len"], 0.0, BABY_L["z"] + 0.10)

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
O = dict(outline=ink, outline_width=0.035 / X["scale"])  # (scaled pets keep the line)

# Body: long and low even as a baby. blunt<1 turns the ellipsoid into a sausage.
BODY_Z = L["z"]
BODY_R = (L["len"], L["w"], L["h"])
tk.blob("Body", (0, 0, BODY_Z), BODY_R, fur, blunt=0.6, segs=(64, 32),
        keys={"Plump": tk.k_inflate(0.30, BODY_R[0], BODY_R[2]),
              "Breathe": tk.k_inflate(0.03, BODY_R[0], BODY_R[2])}, **O)
if L["keel"]:  # the deep chest: a dachshund's "prow" under the front of the body
    tk.blob("Chest", (L["len"] * 0.52, 0, BODY_Z - L["h"] * 0.42), (L["len"] * 0.36, L["w"] * 0.82, L["h"] * 0.58),
            fur, keys={"Breathe": tk.k_inflate(0.03, L["len"] * 0.36, L["h"] * 0.58)}, **O)
# Paler tummy (Stage 5 stroking: it reads as a belly when it flops over): a cream ellipsoid hidden
# inside the body until the Tummy key slides it down through the underside. Always breaking
# through, it covered the body's ink along the bottom edge, which the idle camera does see.
TUMMY_R = (L["len"] * 0.80, L["w"] * 0.80, L["h"] * 0.70)
tk.blob("Tummy", (0.05, 0, BODY_Z - 0.06), TUMMY_R, muzzle, blunt=0.6, segs=(64, 32),
        keys={"Plump": tk.k_inflate(0.30, TUMMY_R[0], TUMMY_R[2]),
              "Breathe": tk.k_inflate(0.03, TUMMY_R[0], TUMMY_R[2]),
              "Tummy": tk.k_shift((0, 0, -0.10))})
leg_r, leg_h, leg_z, leg_x = L["leg"]
# Legs on its back (Stage 5 stroking, second pass): standing, a leg is a short caramel stub under the
# body, but on its back four stubs read as buttons on the tummy's rim, not legs. So the Legs key
# stretches each stub into a short shin, and a paw (a speck inside the stub until then) grows at its
# end, a cream paw like its muzzle and tummy. Legs = 0 everywhere else.
LEG_TOP, LEG_LEN = leg_z + leg_h, 0.50   # hip/shoulder pivot height; pivot to paw centre with the Legs key
SHIN_R = 0.095
# Per leg (front, hind): the paw's radii and its wrist (how far up from the paw's centre it folds,
# where the shin ends). Front paws are little ovals, so a folded wrist shows at 1x.
PAW = {1: ((0.105, 0.105, 0.15), 0.10), -1: ((0.12, 0.12, 0.13), 0.08)}
paw_m = tk.toon("SD_paw", COL["muzzle"])


def k_paw(radii, drop):
    def spec(shape, params, coords, normals):
        return [c + tk.Vector((0, 0, -drop)) for c in shape(dict(params, radii=radii))]
    return spec


def k_shin(centre_z, wrist):
    top, bottom = LEG_TOP + 0.02, LEG_TOP - LEG_LEN + wrist - 0.03  # from inside the hip to the wrist
    # thicker at the hip: a negative taper widens toward +Z (the hip) from 0.75 x SHIN_R at the wrist. Not
    # a flipped positive taper: keys blend vertex positions from the stub, and flipped ones would cross
    # mid-way, flattening the shin in the roll's in-betweens.
    over = dict(radii=(0.75 * SHIN_R, 0.75 * SHIN_R, (top - bottom) / 2), taper=-1 / 3)

    def spec(shape, params, coords, normals):
        return [c + tk.Vector((0, 0, (top + bottom) / 2 - centre_z)) for c in shape(dict(params, **over))]
    return spec


for sx in (1, -1):
    for sy in (1, -1):
        tk.blob(f"Leg{sx:+d}{sy:+d}", (leg_x * L["len"] * sx, X["leg_y"] * sy, leg_z), (leg_r, leg_r, leg_h), fur,
                keys={"Legs": k_shin(leg_z, PAW[sx][1])}, **O)
        if X["paw"]:  # (teen concepts) big standing paws, a little forward of the leg
            tk.blob(f"Paw{sx:+d}{sy:+d}", (leg_x * L["len"] * sx + 0.08, X["leg_y"] * sy, X["paw"][2] - 0.02),
                    X["paw"], paw_m, segs=(24, 12), **O)
            continue
        tk.blob(f"Paw{sx:+d}{sy:+d}", (leg_x * L["len"] * sx, 0.32 * sy, leg_z), (0.003,) * 3, paw_m, segs=(24, 12),
                keys={"Legs": k_paw(PAW[sx][0], leg_z - (LEG_TOP - LEG_LEN))}, **O)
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
H = tk.HeadFrame((L["len"] * X["head_fwd"], 0.0, BODY_Z + L["h"] * X["head_up"]), (0.70 * hs, 0.66 * hs, 0.62 * hs),
                 yaw=L["yaw"], pitch=X["pitch"])
tk.blob("Head", H.c, H.r, fur, rot=H.rot(), **O)
sn_len, sn_w, sn_h = L["snout"]
sn_fwd = H.r[0] * 0.6 + sn_len * 0.55
S = tk.HeadFrame(H.at(sn_fwd, 0, -0.20 * hs), (sn_len, sn_w * hs, sn_h * hs), yaw=H.yaw, pitch=H.pitch)
tk.blob("Snout", S.c, S.r, muzzle, rot=H.rot(), **O)
tk.blob("Nose", H.at(sn_fwd + sn_len * 0.97, 0, -0.10 * hs), (0.10, 0.13, 0.08), nose_m, rot=H.rot(), segs=(24, 12))
# Smirk: an ink stroke on the snout's surface, hitched up on the side facing the viewer.
tk.blob("Mouth", S.surface(0.85, -0.38, -0.38), (0.022, 0.13, 0.02), stroke, rot=H.rot(x=-0.5, z=0.6),
        segs=(16, 8))

# Tongue (Stage 5 stroking: lolling out on its back): a speck buried deep in the snout, ink shell
# and all, until the Tongue key swells it and slides it out of the corner of the smirk.
TONGUE_IN = S.surface(0.85, -0.38, -0.38, depth=0.45)
TONGUE_OUT = S.surface(0.88, -0.50, -0.55, depth=1.0)


def k_tongue(radii, rot):
    def spec(shape, params, coords, normals):
        p = dict(params, radii=radii, rot=rot)
        return [c + (TONGUE_OUT - TONGUE_IN) for c in shape(p)]
    return spec


tk.blob("Tongue", TONGUE_IN, (0.004,) * 3, tk.toon("SD_tongue", (0.96, 0.52, 0.58)), segs=(24, 12),
        keys={"Tongue": k_tongue((0.075, 0.05, 0.12), H.rot(x=-0.3))}, **O)

EYE_R = X["eye"]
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
            keys={"Smug": tk.k_override(clip_below=X["lid_smug"]), "Blink": tk.k_override(clip_below=-0.95)}, **O)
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
    tk.blob(f"Ear.{s}", H.at(0.02 * hs, 0.64 * hs * side, -0.14 * hs - (L["ear"] - 0.46) * X["ear_drop"]),
            (X["ear_w"], 0.07, L["ear"]), dark, rot=H.rot(x=0.15 * side, y=0.22), **O)
if X["tuft"]:  # (teen concepts) a scruffy tuft: three little flicks of cocoa fur on the crown
    for i, (f, sd, tilt) in enumerate(((0.10, 0.06, -0.5), (-0.06, -0.10, 0.35), (-0.18, 0.12, 0.9))):
        tk.blob(f"Tuft{i}", H.surface(f, sd, 1.0, depth=0.93), (0.05, 0.05, 0.15), dark, taper=0.85,
                rot=H.rot(x=tilt, y=-0.35 + 0.25 * i), segs=(16, 12), **O)

tk.setup_stage(CAM, TARGET, key_loc=(3.0, -8.5, 7.5), shadow=((0.15, 0.0), (L["len"] * 1.5, 0.75)))

# --- rig: pivots at the joints; every part hangs off one bone (see lib/rig.py)
arm = rig.build_rig(
    [rig.Bone("root", (0, 0, 0)),
     rig.Bone("body", (0, 0, BODY_Z), "root"),
     rig.Bone("head", (L["len"] * 0.68, 0, BODY_Z + 0.18), "body"),    # the neck
     rig.Bone("ear.L", H.at(0.02 * hs, 0.64 * hs, 0.24 * hs), "head"),  # where the floppy ears hang from
     rig.Bone("ear.R", H.at(0.02 * hs, -0.64 * hs, 0.24 * hs), "head"),
     rig.Bone("tail", TAIL_BASE, "body")]                              # tail root
    # Legs (Stage 5 stroking: paddling on its back): one bone per leg at its top, off root so the
    # feet stay planted when the body leans. F/H front/hind, L/R the pet's own left/right.
    + [rig.Bone(f"leg.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}",
                (leg_x * L["len"] * sx, X["leg_y"] * sy, LEG_TOP), "root") for sx in (1, -1) for sy in (1, -1)]
    # and a wrist per leg, where the paw folds when the Legs key has grown it at the shin's end
    + [rig.Bone(f"paw.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}",
                (leg_x * L["len"] * sx, X["leg_y"] * sy, LEG_TOP - LEG_LEN + PAW[sx][1]),
                f"leg.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}") for sx in (1, -1) for sy in (1, -1)],
    [(r"Body|Chest|Tummy", "body"),
     (r"Leg\+1\+1", "leg.FL"), (r"Leg\+1-1", "leg.FR"), (r"Leg-1\+1", "leg.HL"), (r"Leg-1-1", "leg.HR"),
     (r"Paw\+1\+1", "paw.FL"), (r"Paw\+1-1", "paw.FR"), (r"Paw-1\+1", "paw.HL"), (r"Paw-1-1", "paw.HR"),
     (r"Tail", "tail"),
     (r"Ear\.L", "ear.L"), (r"Ear\.R", "ear.R"),
     (r".*", "head")])  # the rest is face: head, snout, eyes, lids, brows, mouth...

SMUG = X["smug"]  # the standing lids: today's half-mast; the puppy's bigger eyes only half that
if PUPPY:
    # Today's camera and anchor, not a new fit, so the puppy really is smaller on screen: the teen's
    # lens (fitted to 80 px; renders/sausage_dog/teen_concepts/sausage_dog_lens.json x 2, as the
    # anchor check against the teen's idle below confirms), and the rig scaled about the anchor with
    # its feet as deep as the teen's (TEEN_FLOOR: the teen's lowest point in idle0).
    TEEN_FLOOR = -0.029894381761550903
    stage.fix_lens(44.44444274902344)
    stage.scale_about_anchor(arm, X["scale"], (TARGET[0], 0, 0))
    _ear = (-3.0 * rig.wave(0.0, lag=0.15), 0, 0)
    rig.pose(arm, {"ear.L": _ear, "ear.R": _ear}, {"Smug": SMUG, "BrowRaise": 1.0, "Breathe": 0.0})
    _z0, _ = rig.contact(arm, {b.name for b in arm.pose.bones})
    stage.scale_about_anchor(arm, X["scale"], (TARGET[0], 0, 0), TEEN_FLOOR - _z0)
    rig.pose(arm)
    # for the later passes (looks_common.look): its own lids, head pitch and scale
    arm["smug"], arm["head_pitch"], arm["scale"] = X["smug"], X["pitch"], X["scale"]
tk.set_key("Smug", SMUG)
tk.set_key("BrowRaise", 1.0)
if TEEN:  # concept stills only (lib/teen.py): standing as in idle0, from the idle's camera
    _ear = (-3.0 * rig.wave(0.0, lag=0.15), 0, 0)  # idle0's pose: the ears a step behind the head
    teen.concept(arm, "sausage_dog", TEEN, {"ear.L": _ear, "ear.R": _ear}, {"Smug": X["smug"], "BrowRaise": X["brow"], "Breathe": 0.0},
                 (TARGET[0], 0, 0), 80, OUT, os.path.join(OUT, "baby", "sausage_dog_baby_frames.json"),
                 scale=X["scale"], mouth=S.at(sn_len * 0.92, 0, -0.55 * S.r[2]),
                 extra={"nose": "Nose", "headc": "Head"})
    sys.exit(0)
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
    }, {"Smug": SMUG, "BrowRaise": 1.0, "Breathe": b}))
idle_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby", frames,
                                {"blink": {"Smug": 0.0, "Blink": 1.0}},
                                anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS)  # long and low: 211 px long, a little longer than its bed
if PUPPY:  # the puppy's camera is the teen's: same anchor, same floor line
    with open(os.path.join(HERE, "renders", "sausage_dog", "baby", "sausage_dog_baby_frames.json")) as f:
        _teen = json.load(f)["anchor"]
    if max(abs(a - b) for a, b in zip(idle_anchor, _teen)) > 0.01:
        raise RuntimeError(f"puppy idle anchor {idle_anchor} != the teen's {_teen}")


def stop(section):  # STOP=<section>: end the run after it (iterating on one loop)
    if os.environ.get("STOP") == section:
        print("STOP after", section)
        sys.exit(0)


stop("idle")
rig.pose(arm, keys={"Breathe": 0.0, "Smug": SMUG, "BrowRaise": 1.0})

# --- baby eat (Stage 5 feeding): greedy but lazy. One big gulp a loop (6 frames, ~0.75 s:
# Tuning.h's kSausageDogEating gulp): snout down and shovel, then the head comes up, eyes shut,
# and the belly swells as the gulp goes down; a smug sideways look at you, and back in. The long
# ears hang straight down (against the head's tilt), so they flop into the bowl.
# The bowl is built only now, after the idle frames, and rendered from the same fitted camera.
# Second pass (2026-12-08): the head used to dip only 16-17 degrees, so the long snout lay level
# over the bowl, the nose out past its far rim (sniffing over it, not eating). Now the head comes
# up and forward off the neck (LIFT) and tips down steeply, so the snout plunges into the bowl's
# opening with the front rim drawn over the muzzle, the head over the bowl; the bowl sits under it.
BOWL_AT = (2.32, -0.57, 0.0)  # where the dipped snout meets the opening, the nose behind the front rim
if PUPPY:  # today's bowl (the pack has one bowl for every stage), as far from the dipped nose (eat1) as the teen's
    rig.pose(arm, {"body": (0, 2.0 * 41 / 28, 0), "head": (0, 41, 0)}, {}, {"head": (0.05, 0, 0.30)})
    _n = bpy.data.objects["Nose"].matrix_world.translation
    BOWL_AT = (round(_n.x + 2.32 - 2.518, 3), round(_n.y - 0.57 + 0.699, 3), 0.0)  # (2.518, -0.699): the teen's nose
    rig.pose(arm)
bowl_mats = (tk.toon("SD_bowl", (0.27, 0.55, 0.72)), tk.toon("SD_bowl_in", (0.98, 0.93, 0.84)))
kib = [tk.toon("Kibble", (0.62, 0.36, 0.18)), tk.toon("Kibble2", (0.74, 0.47, 0.24)),
       tk.toon("Kibble3", (0.50, 0.28, 0.14))]
bowl = props.Bowl("Bowl", BOWL_AT, 0.40, 0.28, *bowl_mats, ink, CAM, outline_width=0.03)  # ~51 px: an opening the long snout fits
food = {"full": bowl.food("Full", 1.0, kib, 0.042, seed=3), "half": bowl.food("Half", 0.45, kib, 0.042, seed=4),
        "low": bowl.food("Low", 0.15, kib, 0.042, seed=5, spread=0.55)}  # a few left
for ob in bowl.objects + [o for obs in food.values() for o in obs]:
    ob.hide_render = True

#        shovel  deeper  inhale  GULP    smug    back in
# pitch, yaw, eyes, belly swell (Plump), lift (how far the head rises off the neck, world units:
# without it a pitch this steep sinks the nose through the floor; it also comes forward a sixth of that).
POSE = [(38, 0, "smug", 0.0, 0.30), (41, 0, "smug", 0.0, 0.30), (35, 0, "shut", 0.15, 0.28),
        (-4, -6, "shut", 0.6, 0.0), (2, -16, "smug", 0.35, 0.0), (35, -4, "smug", 0.1, 0.27)]
EAR_OUT = 0.13  # the near ear moves out toward the camera with the dip: tipped this far, its root sank into the skull
far_glint = [bpy.data.objects["Glint.L"]]  # the far eye's catchlight pokes out past the dipped head: a white speck
eat, eat_swap = [], {}
for i, (pitch, yaw, eyes, gulp, lift) in enumerate(POSE):
    t = i / len(POSE)
    keys = {"Smug": SMUG, "BrowRaise": 1.0, "Blink": 0.0, "Breathe": 0.0, "Plump": gulp}
    if eyes == "shut":
        keys.update(Smug=0.0, Blink=1.0, BrowRaise=0.0)
    eat.append((f"eat{i}", {
        "body": (0, 2.0 * max(0.0, pitch) / 28, 0),   # leans in a touch when the head is down
        "head": (0, pitch, yaw),
        "ear.L": (0, -0.8 * pitch, 0),                # hang against the head's tilt
        # The near ear hangs straight down and rolls back as the head dips (hanging alone swung its
        # root into the skull), and moves out a little (measured on 6x crops of its ink).
        "ear.R": (-0.75 * max(0.0, pitch), -1.0 * pitch, 0),
        "tail": (0, 0, 14.0 * rig.wave(t)),           # one lazy wag a loop
    }, keys, {"head": (lift / 6, 0, lift), "ear.R": (0, -EAR_OUT * min(1.0, lift / 0.3), 0)}))
    if lift:
        eat_swap[f"eat{i}"] = ((), far_glint)
eat_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby_eat", eat, {},
                               anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS, swap=eat_swap)
with open(os.path.join(OUT, "baby", "sausage_dog_baby_eat_frames.json")) as f:
    spec = json.load(f)
spec["events"] = {"gulp": ["eat3"]}  # the frame the gulp goes down (sound, hunger tick)
with open(os.path.join(OUT, "baby", "sausage_dog_baby_eat_frames.json"), "w") as f:
    json.dump(spec, f, indent=2)
rest = {"Breathe": 0.0, "Smug": SMUG, "BrowRaise": 1.0, "Blink": 0.0, "Plump": 0.0}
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
if PUPPY:  # measured on the puppy's idle0 (lib/stage.py project, rig.measure_box): the front of the jaws, the crown
    MOUTH = stage.project(arm, "head", S.at(sn_len * 0.92, 0, -0.55 * S.r[2]), frames[0][1], frames[0][2], eat_anchor)
    _top, _ = rig.measure_box(arm, {"head"}, frames[0][1], frames[0][2], (TARGET[0], 0, 0), 80,
                              os.path.join(OUT, "baby"), expect_anchor=eat_anchor)
    HEAD = (stage.project(arm, "head", H.c, frames[0][1], frames[0][2], eat_anchor)[0], _top[1] - round(eat_anchor[1]))
    print("PUPPY MOUTH", MOUTH, "HEAD", HEAD)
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
stop("eat")

# --- baby stroke (Stage 5 stroking: docs/design.md "Stroking (slice 3)"), from the idle's camera.
# Belly rubs are its favourite: it flops onto its back, legs paddling, eyes shut in bliss, tongue
# out. A head pat it takes politely: a small smug tilt up into the hand, eyes closing, one slow
# wag. The roll is played forwards to go over and backwards to get up, so roll0 sits next to idle0
# and roll3 next to belly0.
rig.pose(arm, keys=rest)
stroke = []
for i in range(N):  # head pat: 8 frames at 8 fps
    t = i / N
    b = rig.breath(t)
    stroke.append((f"pat{i}", {
        "body": (0, -1.5, 0),
        "head": (5.0 * rig.wave(t), -7.0 - 2.0 * b, 0),   # chin up into the hand, a smug tilt
        "ear.L": (-3.0 * rig.wave(t, lag=0.15), 6.0, 0),  # ears hang on as the head tips up
        "ear.R": (-3.0 * rig.wave(t, lag=0.15), 6.0, 0),
        "tail": (0, 0, 18.0 * rig.wave(t)),               # one slow wag a loop
    }, {"Smug": 0.0, "Blink": 1.0, "BrowRaise": 1.0, "Breathe": b, "Plump": 0.0, "Tongue": 0.0, "Legs": 0.0},
        {"body": (0, 0, 0.02)}))

# Found by searching the pose numerically (the face side-on to the camera as in idle; ears and tail
# lying on the floor without propping the body up), then picked by eye.
HEAD_BELLY = (115, 10, -15)  # roll, pitch, yaw of the head: kept near upright, tipped back in bliss
EARS_BELLY = (0, 60)         # the long ears flop forward, the near one across its chest
TAIL_BELLY = (-60, -30, 0, 16)  # tail out behind along the floor: roll, pitch, yaw, then the wag
BELLY = -130             # roll onto its back, away from the camera: the belly turns to the viewer
_cam = tk.Vector((CAM[0] - TARGET[0], CAM[1] - TARGET[1], 0)).normalized()
TO_CAM, SCREEN_R = _cam, tk.Vector((-_cam.y, _cam.x, 0))
# Legs in the air (second pass, 2026-12-01), as the husky's: each leg is aimed, with its Legs key out,
# by where its shin and its paw point in screen terms (right, toward the camera, up), plus a shift of
# the hip along its side. Front paws fold at the wrist over the chest; hind legs stand up a little apart.
LEGS = {  # leg: (hip shift, shin direction, paw direction)
    "FL": ((-0.40, 0.0, 0.0), (-0.20, 0.10, 1.0), (-1.0, 0.3, -0.4)),
    "FR": ((-0.10, 0.0, 0.0), (-0.30, -0.10, 1.0), (-1.0, 0.0, -0.4)),
    "HL": ((0.0, 0.0, 0.0), (-0.40, 0.30, 1.0), (-0.30, 0.20, 1.0)),
    "HR": ((0.0, 0.0, 0.0), (0.10, -0.10, 1.0), (0.10, 0.0, 1.0)),
}
HIP_OUT = 0.06    # every hip out through the tummy a little, so the short shins show
PADDLE = {"FL": 0.0, "FR": 0.5, "HL": 0.25, "HR": 0.75}  # bicycling: each pair alternates
PADDLE_R = 0.30   # how far a shin sways round its circle: it loves this, so big lazy circles
DOWN = tk.Vector((0, 0, -1))  # a leg's rest direction, hip to paw


def screen(r, c, z):
    return SCREEN_R * r + TO_CAM * c + tk.Vector((0, 0, z))


def _quat(rot):
    return tk.Euler([math.radians(a) for a in rot], "XYZ").to_quaternion()


def _deg(q):
    return tuple(math.degrees(a) for a in q.to_euler("XYZ"))


def belly_pose(t, roll=BELLY, paddle=1.0, legs=1.0, aim=None):
    w = paddle * rig.wave(t)
    root = (roll + 3.0 * w, 0, 2.0 * w)  # melts into the floor: barely a wriggle
    rot = {"root": root,
           "head": (HEAD_BELLY[0] * legs - 3.0 * w, HEAD_BELLY[1] * legs, HEAD_BELLY[2] * legs),
           "ear.L": (-EARS_BELLY[0] * legs, EARS_BELLY[1] * legs, 0), "ear.R": (EARS_BELLY[0] * legs, EARS_BELLY[1] * legs, 0),
           # resting on the floor, one lazy sweep up off it and back a loop
           "tail": (TAIL_BELLY[0] * legs, TAIL_BELLY[1] * legs,
                    (TAIL_BELLY[2] + TAIL_BELLY[3] * paddle * (0.5 + 0.5 * rig.wave(t, lag=0.25))) * legs)}
    loc = {}
    q_root = _quat(root)
    for leg, (hip, shin, paw) in (aim or LEGS).items():  # aim: other legs than the belly rub's
        ph = 2.0 * math.pi * (2.0 * t - PADDLE[leg])  # paddling: each shin sways round a circle
        d = screen(*shin) + screen(PADDLE_R * paddle * math.cos(ph), PADDLE_R * paddle * math.sin(ph), 0)
        pd = screen(*paw) + screen(0, 0.3 * paddle * math.sin(ph - 1.0), 0.3 * paddle * math.cos(ph - 1.0))
        q_leg = q_root.slerp(DOWN.rotation_difference(d.normalized()), legs)  # from standing under it
        q_paw = q_leg.slerp(DOWN.rotation_difference(pd.normalized()), legs)
        rot[f"leg.{leg}"] = _deg(q_root.inverted() @ q_leg)
        rot[f"paw.{leg}"] = _deg(q_leg.inverted() @ q_paw)
        loc[f"leg.{leg}"] = tuple((tk.Vector(rig.local_shift(root, screen(*hip))) + tk.Vector((0, 0, -HIP_OUT))) * legs)
    return rot, loc


SHUT = {"Smug": 0.0, "Blink": 1.0, "BrowRaise": 0.0, "Plump": 0.0}
ROLL = [(-14, 0.15, dict(rest, Tongue=0.0, Tummy=0.0, Legs=0.15)), (-55, 0.45, dict(rest, Tongue=0.0, Tummy=0.5, Legs=0.45)),
        (-95, 0.75, dict(SHUT, Breathe=0.0, Tongue=0.5, Tummy=1.0, Legs=0.75)),
        (-122, 1.0, dict(SHUT, Breathe=0.0, Tongue=1.0, Tummy=1.0, Legs=1.0))]
for i, (roll, k, keys) in enumerate(ROLL):
    rot, loc = belly_pose(0.0, roll, paddle=0.0, legs=k)
    stroke.append((f"roll{i}", rot, keys, rig.settle(arm, rot, keys, loc)))
for i in range(N):  # belly up: 8 frames at 8 fps
    t = i / N
    rot, loc = belly_pose(t)
    keys = dict(SHUT, Breathe=rig.breath(t), Tongue=1.0, Tummy=1.0, Legs=1.0)
    stroke.append((f"belly{i}", rot, keys, rig.settle(arm, rot, keys, loc)))
# render_frames fits its camera to the rest pose with whatever keys are set: the settles above left
# Legs out, which would hang the paws below the floor and refit the camera (each frame sets its own).
tk.set_key("Legs", 0.0)
stroke_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby_stroke", stroke, {},
                                  anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS)
if max(abs(a - b) for a, b in zip(stroke_anchor, eat_anchor)) > 0.01:
    raise RuntimeError(f"stroke frames' anchor {stroke_anchor} != the idle/eat anchor {eat_anchor}")
rig.pose(arm, keys=dict(rest, Tongue=0.0, Tummy=0.0, Legs=0.0))
# The head's on-screen box in idle0 (head, ears, snout: the parts on the head and ear bones), for
# telling a head pat from a body rub: a render of just those parts from the frames' camera.
(hx0, hy0, hx1, hy1), _ = rig.measure_box(arm, {"head", "ear.L", "ear.R"}, frames[0][1], frames[0][2],
                                          (TARGET[0], 0, 0), 80, os.path.join(OUT, "baby"),
                                          expect_anchor=stroke_anchor)
rig.pose(arm, keys=dict(rest, Tongue=0.0, Tummy=0.0))
stroke_json = os.path.join(OUT, "baby", "sausage_dog_baby_stroke_frames.json")
with open(stroke_json) as f:
    spec = json.load(f)
spec["loops"] = {"pat": {"frames": N, "fps": FPS}, "roll": {"frames": len(ROLL), "fps": 12},
                 "belly": {"frames": N, "fps": FPS}}
spec["points"] = {"headbox0": [hx0, hy0], "headbox1": [hx1, hy1]}  # top-left, bottom-right (exclusive)
with open(stroke_json, "w") as f:
    json.dump(spec, f, indent=2)
stop("stroke")

# --- bath tub (Stage 5 bath: docs/design.md "Bath (slice 5)"), from the idle's camera. Two layers
# round the pet sitting in it (sunk BabyView's 4 px), both anchored at its anchor: tub/back (the whole
# tub and its water) behind the pet and tub/front (near wall and rim, and the water wherever it hides
# a sunk part of it: props.render_tub's holdouts) over it.
# Long and shallow, like it: rump and tail end inside, its snout over the far end.
# Points: tub/@water (the water surface above the anchor) and tub/@jug (a floor spot right of the tub).
rig.pose(arm, keys=dict(rest, Tongue=0.0, Tummy=0.0, Legs=0.0))
TUB_AT, TUB_R, TUB_H = (0.18, 0, 0), (2.4, 1.0), 0.66
if not PUPPY:  # (the pack has one tub for every stage: today's; the puppy is reviewed in it)
    tub_spec = props.bath_tub(arm, os.path.join(OUT, "props"), "sausage_dog_tub", CAM, ink, TUB_AT, *TUB_R, TUB_H,
                              0.80, [(-1.75, -0.55, 0.1), (2.0, 0.5, 0.09)], (TARGET[0], 0, 0), 80, stroke_anchor,
                              outline_width=0.035,
                              rest_keys=dict(rest, Tongue=0.0, Tummy=0.0, Legs=0.0), jug_at=(3.0, -0.3, 0))
# --- baby sleep (Stage 5 sleep: docs/design.md "Sleep (slice 4)"), from the idle's camera, built
# after every other output so none of them change. The lazy one sprawls on its back in its bed,
# the belly rub's pose gone limp: tummy up, front paws flopped on its chest, a hind leg loose in the
# air, the head tipped back and turned to us, and its mouth hanging open in a snore (SnoreMouth, a
# part only these frames show; the snore opens it wider on each breath in). It is longer than its
# bed, so the tail drapes over one end; it sits a little down in the nest, centred on the bed.
# Loops: sleep (6 frames), stir (3, played once, then back to sleep), wake (5, played once): a
# stretch on its back, a big yawn, rolling over, and idle0's pose so the cut to idle is clean.
REST = dict(rest, Tongue=0.0, Tummy=0.0, Legs=0.0, Snore=0.0, Yawn=0.0)
rig.pose(arm, keys=REST)
snore_m = tk.flat("SD_snore", (0.42, 0.11, 0.16))  # the husky's mouth colour
tk.blob("SnoreMouth", S.surface(0.82, -0.12, -0.60, depth=0.9), (0.085, 0.11, 0.075), snore_m, rot=H.rot(y=0.3),
        segs=(24, 12), keys={"Snore": tk.k_override(radii=(0.10, 0.13, 0.11)),
                             "Yawn": tk.k_override(radii=(0.13, 0.16, 0.18))}, **O)
SNORE = [bpy.data.objects["SnoreMouth"], bpy.data.objects["SnoreMouth.Outline"]]
with stage.unscaled(arm):  # (built from the full-size model's measurements: hung on at full size)
    rig.attach(arm, SNORE, "head")
SPRAWL_ROLL = -120            # on its back (a little less over than the belly rub's -130: the face turns to us)
SPRAWL_HEAD = (8, -28, -8)    # the head's world roll, pitch, yaw: tipped back, mouth to us
EAR_NEAR, EAR_FAR = (-60, 10, 0), (0, 60, 0)  # the near ear flops down its neck (it hid inside the head)
# The puppy's short snout tipped back to us read as a teddy bear's face (seen on 5x crops): its head
# turns further round (world pitch, yaw added to every sprawled head) so the snout shows side-on, and
# the near ear lies broad across its chest instead of edge-on down its neck.
HEAD_TURN, EAR_TURN = ((0, 10, 20), (-20, 20, 0)) if PUPPY else ((0, 0, 0), (0, 0, 0))
EAR_NEAR = tuple(a + b for a, b in zip(EAR_NEAR, EAR_TURN))
SPRAWL_X = TARGET[0] - 0.32   # where its back rests along the floor: centred on its bed
SINK = 0.08                   # down into the nest, the rim over its back
STRETCH = {  # legs out straight, paws pointed, for the wake's stretch: hip shift, shin, paw (as LEGS)
    "FL": ((-0.40, 0.0, 0.0), (0.70, 0.10, 0.75), (0.80, 0.10, 0.60)),
    "FR": ((-0.10, 0.0, 0.0), (0.85, -0.10, 0.55), (0.90, -0.10, 0.40)),
    "HL": ((0.0, 0.0, 0.0), (-0.70, 0.20, 0.75), (-0.80, 0.20, 0.55)),
    "HR": ((0.0, 0.0, 0.0), (-0.90, -0.10, 0.45), (-0.95, -0.10, 0.30)),
}


def sprawl(head=SPRAWL_HEAD, aim=None, keys=None, roll=SPRAWL_ROLL, x=SPRAWL_X, sink=SINK):
    rot, loc = belly_pose(0.0, roll, paddle=0.0, aim=aim)
    rot["head"] = rig.local_rot(rot["root"], tuple(a + b for a, b in zip(head, HEAD_TURN)))
    rot["ear.R"], rot["ear.L"] = EAR_NEAR, EAR_FAR
    loc = rig.settle(arm, rot, keys, loc, x=x, x_bones={"body"})
    loc["root"] = (loc["root"][0], loc["root"][1], loc["root"][2] - sink)
    return rot, loc


def breathing(rot, loc, b):
    """Its tummy rises on each breath in: the body (and the head on it) and the legs on its rim."""
    loc = dict(loc)
    up = tk.Vector(rig.local_shift(rot["root"], (0, 0, 0.07 * b)))
    for bone in ["body"] + [f"leg.{k}" for k in LEGS]:
        loc[bone] = tuple(tk.Vector(loc.get(bone, (0, 0, 0))) + up)
    return rot, loc


SLEEP_KEYS = dict(SHUT, Breathe=0.5, Tongue=0.0, Tummy=1.0, Legs=1.0, Snore=0.0, Yawn=0.0)
base_rot, base_loc = sprawl(keys=SLEEP_KEYS)
sleep, swap, OPEN = [], {}, (SNORE, [])
SLEEP_N = 6
for i in range(SLEEP_N):  # one slow breath a loop, the snore on the breath in
    t = i / SLEEP_N
    b = rig.breath(t)
    rot, loc = breathing(dict(base_rot), base_loc, b)
    rot["tail"] = (TAIL_BELLY[0], TAIL_BELLY[1], TAIL_BELLY[2] + 4.0 * rig.wave(t, lag=0.25))
    sleep.append((f"sleep{i}", rot, dict(SLEEP_KEYS, Breathe=b, Snore=b), loc))
    swap[f"sleep{i}"] = OPEN
# Stir: a hind leg kicks out, paw flexed, and the near ear twitches as it mumbles (mouth shut), then
# the leg flops back and the snore comes back.
KICK = dict(LEGS, HL=((0.0, 0.0, 0.0), (0.45, 0.20, 1.0), (1.0, 0.10, -0.10)),
            HR=((0.0, 0.0, 0.0), (-0.60, -0.10, 0.80), (-0.60, 0.0, 0.80)))
HALF = dict(LEGS, HL=((0.0, 0.0, 0.0), (0.0, 0.25, 1.0), (0.40, 0.15, 0.70)))
STIR = [(KICK, (14, -24, -6), (-100, 35, 0), False), (HALF, (10, -27, -7), (-68, 14, 0), True),
        (LEGS, SPRAWL_HEAD, (-62, 12, 0), True)]
for i, (aim, head, ear, snoring) in enumerate(STIR):
    rot, loc = sprawl(head, aim, SLEEP_KEYS)
    loc["root"] = base_loc["root"]  # a stir doesn't shift it in the bed
    # (the puppy's ear, lying broad on its chest, flicks up off it and drops back: the teen's flick
    # added to it stood it on edge as a dark disc)
    rot["ear.R"] = ((-55, 10, 0), (-74, 26, 0), EAR_NEAR)[i] if PUPPY else ear
    rot, loc = breathing(rot, loc, 0.0)
    sleep.append((f"stir{i}", rot, dict(SLEEP_KEYS, Breathe=0.0, Snore=0.0), loc))
    swap[f"stir{i}"] = OPEN if snoring else ((), [])
# Wake: a long stretch on its back, every leg out straight; a huge yawn; over onto its side, then
# onto its feet, eyes at their usual smug half-mast; idle0.
rot, loc = sprawl((6, -38, -8), STRETCH, dict(SLEEP_KEYS, Breathe=1.0))
loc["root"] = base_loc["root"]
sleep.append(("wake0", rot, dict(SLEEP_KEYS, Breathe=1.0), loc))
rot, loc = sprawl((4, -34, -12), LEGS, dict(SLEEP_KEYS, Yawn=1.0))
loc["root"] = base_loc["root"]
sleep.append(("wake1", rot, dict(SLEEP_KEYS, Breathe=0.6, Yawn=1.0), loc))
swap["wake1"] = OPEN
for name, (roll, k, keys) in (("wake2", ROLL[1]), ("wake3", ROLL[0])):
    rot, loc = belly_pose(0.0, roll, paddle=0.0, legs=k)
    if name == "wake3":
        keys = dict(keys, BrowRaise=0.0)  # still sleepy: no cheeky brow yet
    sleep.append((name, rot, dict(REST, **keys), rig.settle(arm, rot, keys, loc)))
sleep.append(("wake4", frames[0][1], dict(REST, **frames[0][2]), {}))
WAKE_N = 5

tk.set_key("Legs", 0.0)  # (render_frames fits its camera to the rest pose with the keys as they are)
rig.pose(arm, keys=REST)
sleep_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "sausage_dog_baby_sleep", sleep, {},
                                 anchor_world=(TARGET[0], 0, 0), height_px=80, fps=FPS, swap=swap)
if max(abs(a - b) for a, b in zip(sleep_anchor, eat_anchor)) > 0.01:
    raise RuntimeError(f"sleep frames' anchor {sleep_anchor} != the idle/eat anchor {eat_anchor}")
# Where the game starts the snore's Zs: the top middle of its head (ears included) in sleep0, from a
# render of just the head's parts from the frames' camera; and that head box, for a touch on it.
(zx0, zy0, zx1, zy1), _ = rig.measure_box(arm, {"head", "ear.L", "ear.R"}, sleep[0][1], sleep[0][2],
                                          (TARGET[0], 0, 0), 80, os.path.join(OUT, "baby"),
                                          expect_anchor=sleep_anchor, loc=sleep[0][3])
rig.pose(arm, keys=REST)
sleep_json = os.path.join(OUT, "baby", "sausage_dog_baby_sleep_frames.json")
with open(sleep_json) as f:
    spec = json.load(f)
spec["loops"] = {"sleep": {"frames": SLEEP_N, "fps": 4}, "stir": {"frames": len(STIR), "fps": 8},
                 "wake": {"frames": WAKE_N, "fps": 6}}
spec["points"] = {"zz": [(zx0 + zx1) // 2, zy0], "sleepbox0": [zx0, zy0], "sleepbox1": [zx1, zy1]}
with open(sleep_json, "w") as f:
    json.dump(spec, f, indent=2)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "sausage_dog.blend"))
print("DONE ->", OUT)
