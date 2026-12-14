"""Baby husky: boisterous. Cel-shaded base model (placeholder until the moodboards land).

Run from the project root:
    blender --background --factory-startup --python art/models/husky.py
    STAGE=puppy blender ...   # the baby's new puppy look instead (lib/stage.py): renders/husky/puppy/

Stage 8: the launch baby is the puppy (the teen concepts' P, below), and the art this script makes
with STAGE unset carries on unchanged as the teen (art/pack/packs.json lists both).

Outputs in art/models/renders/husky/. Shape keys in the .blend:
    Plump  - overfeeding (body and belly swell together)
    Blink  - eyelids close (for idle blinks)
    Breathe - the chest and belly fill (idle breathing)
    Tummy  - the pink tummy patch comes out (on his back)
    Legs   - shins grow and paws slide out to their ends (legs in the air, on his back)
    Yawn   - the open mouth stretches wide (the wake's yawn; added after the other frames)

The rig (lib/rig.py) and the baby idle frames go to art/models/renders/husky/baby/:
husky_baby_frames.json lists them for the asset pack (group "baby").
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

OUT = stage.out_root(HERE, "husky")  # STAGE=puppy: renders/husky/puppy/ (lib/stage.py)
CAM = (6.0, -5.4, 2.7)
TARGET = (0.25, 0.0, 0.85)

# The look as the growth-stage concepts vary it (these defaults are the baby, exactly: factors of 1
# and shifts of 0). rise: everything above the paws goes up (longer legs; shins show when `shins`);
# body_len/body_w: the body's length and its width and height (leaner < 1); head: its scale about
# its centre, head_dx/dz moving it (a slouch); pitch > 0 dips the chin; ear: the ears' scale,
# ear_tilt their lean out, ear_taper; snout: its length; eye: the eye radius; lid: the lids' lower
# edge open (0.985: hidden; lower is a heavy lid); paw: standing paws' (radius, half-height) or
# None (shins: husky-white legs show above them); tuft, ruff (a patchy cheek ruff), flop (the near ear's tip flopped over); scale: the whole
# pet about its anchor (ink built 1/scale thick, so the line stays the baby's).
X = dict(rise=0.0, shins=False, body_len=1.0, body_w=1.0, head=1.0, head_dx=0.0, head_dz=0.0, pitch=0.0,
         ear=1.0, ear_tilt=0.32, ear_taper=0.6, snout=1.0, eye=0.145, lid=0.985, paw=None, tuft=False,
         ruff=False, flop=False, scale=1.0, leg_len=0.70)
# Concept stills for the growth stages (Stage 8, GitHub issue #30; lib/teen.py). TEEN=<variant> builds
# the model with these changes and renders stills only (renders/husky/teen_concepts/); unset, this
# script makes the baby exactly as before. The camera stays the baby's.
TEENS = {
    # A "growth spurt": a smaller head on a leaner, leggier body (white legs show under it),
    # oversized paws and ears, a longer snout, smaller eyes.
    "A": dict(rise=0.20, shins=True, body_len=1.04, body_w=0.88, head=0.84, ear=1.25, snout=1.35, eye=0.115,
              paw=(0.25, 0.17)),
    # B "just older": the baby with a smaller head and a longer snout, 10% bigger on screen.
    "B": dict(head=0.90, snout=1.25, eye=0.13, scale=1.10),
    # C "lazy teen": A's lanky build plus attitude: heavy half-lids, the head carried low with the
    # chin down, a scruffy tuft, ears a size too big with the near one's tip flopped over, and a
    # patchy cheek ruff where the adult coat is coming in.
    "C": dict(rise=0.22, shins=True, body_len=1.04, body_w=0.88, head=0.84, head_dx=0.06, head_dz=-0.20,
              pitch=0.10, ear=1.35, snout=1.35, eye=0.115, lid=0.30, paw=(0.25, 0.17), tuft=True, ruff=True,
              flop=True),
    # P "puppy" (the other framing: today's art becomes the teen): smaller on screen, a bigger head on
    # a shorter, rounder body, a short snout, short legs, big eyes, and soft ears leaning out.
    "P": dict(rise=-0.04, body_len=0.86, body_w=1.04, head=1.10, ear=0.82, ear_tilt=0.55, ear_taper=0.38,
              snout=0.72, eye=0.17, paw=(0.20, 0.20), scale=0.72, leg_len=0.60),
}
TEEN = teen.variant()
if TEEN and TEEN != "baby":
    X.update(TEENS[TEEN])
# The baby is the puppy, concept P as approved (Stage 8, #32); today's art (STAGE unset) is the teen.
PUPPY = stage.puppy()
if PUPPY:
    if TEEN:
        raise ValueError("STAGE=puppy and TEEN= are separate runs")
    X.update(TEENS["P"])
RISE, BL, BW, HS = X["rise"], X["body_len"], X["body_w"], X["head"]

COL = {
    "grey": (0.56, 0.60, 0.68),
    "white": (0.97, 0.96, 0.94),
    "iris": (0.52, 0.78, 0.96),    # pale blue
    "pupil": (0.05, 0.05, 0.08),
    "nose": (0.12, 0.11, 0.13),
    "mouth": (0.42, 0.11, 0.16),
    "tongue": (0.96, 0.52, 0.58),
    "inner_ear": (0.93, 0.72, 0.74),
    "tummy": (0.98, 0.78, 0.76),   # puppy-pink skin through the white fur: strong enough to read at 1x
}

tk.clear_scene()
ink = tk.ink(color=(0.16, 0.16, 0.22))
grey, white, inner_ear, tongue = (tk.toon(f"HU_{k}", COL[k]) for k in ("grey", "white", "inner_ear", "tongue"))
iris, pupil, nose_m, mouth_m = (tk.flat(f"HU_{k}", COL[k]) for k in ("iris", "pupil", "nose", "mouth"))
glint_m = tk.flat("Glint", (1, 1, 1))
O = dict(outline=ink, outline_width=0.035 / X["scale"])  # (scaled pets keep the line)

# Body: chunky ovoid, grey back with a white belly and a fluffy chest bib.
BODY_R = (0.95 * BL, 0.70 * BW, 0.66 * BW)
plump = tk.k_inflate(0.28, BODY_R[0], BODY_R[2])
breathe = tk.k_inflate(0.045, BODY_R[0], BODY_R[2])
tk.blob("Body", (0, 0, 0.74 + RISE), BODY_R, grey, keys={"Plump": plump, "Breathe": breathe}, **O)
_bel = (0.86 * BL, 0.60 * BW, 0.48 * BW)
tk.blob("Belly", (0.12 * BL, 0, 0.58 + RISE + 0.16 * (1 - BW)), _bel, white,
        keys={"Plump": tk.k_inflate(0.28, _bel[0], _bel[2]), "Breathe": tk.k_inflate(0.05, _bel[0], _bel[2])}, **O)
_che = (0.40 * BL, 0.50 * BW, 0.50 * BW)
tk.blob("Chest", (0.66 * BL, 0, 0.80 + RISE), _che, white,
        keys={"Breathe": tk.k_inflate(0.04, _che[0], _che[2])}, **O)
# Legs on his back (Stage 5 stroking, second pass): standing, a leg is just its white paw ball under
# the body, but on his back four balls read as blobs stuck on the tummy, not legs. So each leg also
# has a grey shin (husky legs, white socks), a speck buried in the paw until the Legs key grows it
# from the hip down and slides a slightly smaller paw out to its end. Legs = 0 everywhere else.
LEG_TOP, LEG_LEN = 0.44 + RISE, X["leg_len"]  # hip/shoulder pivot height; pivot to paw centre with the Legs key
SHIN_R = 0.105
# Per leg (front, hind): the paw's radii with the Legs key, and its wrist: how far up from the paw's
# centre it folds, where the shin ends. Front paws are little ovals, so a folded wrist shows at 1x
# (a ball turning about a point inside itself barely moves).
PAW = {1: ((0.14, 0.14, 0.21), 0.14), -1: ((0.165, 0.165, 0.18), 0.12)}


def k_paw(radii, drop):
    def spec(shape, params, coords, normals):
        return [c + tk.Vector((0, 0, -drop)) for c in shape(dict(params, radii=radii))]
    return spec


def k_shin(paw_z, wrist):
    top, bottom = LEG_TOP + 0.02, LEG_TOP - LEG_LEN + wrist - 0.03  # from inside the hip to the wrist
    # thicker at the hip: a negative taper widens toward +Z (the hip) from 0.7 x SHIN_R at the wrist. Not a
    # flipped positive taper: keys blend vertex positions, and flipped ones would cross mid-way.
    over = dict(radii=(0.7 * SHIN_R, 0.7 * SHIN_R, (top - bottom) / 2), taper=-3 / 7)

    def spec(shape, params, coords, normals):
        return [c + tk.Vector((0, 0, (top + bottom) / 2 - paw_z)) for c in shape(dict(params, **over))]
    return spec


for sx in (1, -1):
    for sy in (1, -1):
        if X["paw"]:  # (growth concepts) standing paws of another size, feet on the floor; grey shins above
            pr, ph = X["paw"]
            # (the puppy, P: its paws grow shins on its back as the baby's do, with the Legs key)
            legs_key = {} if X["shins"] else {"Legs": k_paw(PAW[sx][0], LEG_LEN - (LEG_TOP - (ph - 0.04)))}
            tk.blob(f"Leg{sx:+d}{sy:+d}", (0.52 * BL * sx + 0.03, 0.40 * BW * sy, ph - 0.04), (pr * 1.1, pr, ph),
                    white, keys=legs_key, **O)
            if X["shins"]:
                top, bot = LEG_TOP + 0.10, ph
                tk.blob(f"Shin{sx:+d}{sy:+d}", (0.52 * BL * sx, 0.40 * BW * sy, (top + bot) / 2),
                        (0.12, 0.12, (top - bot) / 2), white, taper=-0.25, segs=(24, 12), **O)  # white legs
            else:
                tk.blob(f"Shin{sx:+d}{sy:+d}", (0.52 * BL * sx, 0.40 * BW * sy, 0.20), (0.003,) * 3, grey,
                        segs=(24, 12), keys={"Legs": k_shin(0.20, PAW[sx][1])}, **O)
            continue
        tk.blob(f"Leg{sx:+d}{sy:+d}", (0.52 * sx, 0.40 * sy, 0.20), (0.21, 0.21, 0.24), white,
                keys={"Legs": k_paw(PAW[sx][0], LEG_LEN - (LEG_TOP - 0.20))}, **O)
        tk.blob(f"Shin{sx:+d}{sy:+d}", (0.52 * sx, 0.40 * sy, 0.20), (0.003,) * 3, grey, segs=(24, 12),
                keys={"Legs": k_shin(0.20, PAW[sx][1])}, **O)
# Tummy (Stage 5 stroking: a belly to rub when he rolls over). Seen from below the body is all grey
# (the white Belly sits inside it), so a pale tummy patch hides inside the body until the Tummy key
# slides it out through the underside, as the sausage dog's does. Its ink rim is a second, slightly
# bigger shell tucked just behind it: inverted-hull outlines only draw at silhouettes, and seen
# face-on the patch has none, so without the rim it melted into the white chest and muzzle.
TUMMY_C, TUMMY_R, TUMMY_IN, RIM = (0.02, 0, 0.34 + RISE), (0.66 * BL, 0.50 * BW, 0.30 * BW), 0.30, 0.035
tummy_m = tk.toon("HU_tummy", COL["tummy"])
for name, dz, grow, mat in (("Tummy", 0.0, 0.0, tummy_m), ("TummyRim", RIM + 0.01, RIM, ink)):
    radii = tuple(r + grow for r in TUMMY_R)
    tk.blob(name, (TUMMY_C[0], 0, TUMMY_C[2] + TUMMY_IN + dz), radii, mat,
            keys={"Tummy": tk.k_shift((0, 0, -TUMMY_IN)),
                  "Breathe": tk.k_inflate(0.05, radii[0], radii[2])})  # rises with the body's breath

# Tail: a curl over the back (overlapping balls; the inner outlines read as fluff).
for i, (x, z, r, mat) in enumerate([(-0.92, 1.02, 0.22, grey), (-1.05, 1.30, 0.21, grey),
                                    (-0.95, 1.55, 0.19, grey), (-0.72, 1.66, 0.16, white)]):
    tk.blob(f"Tail{i}", (x * BL, 0, z + RISE), (r, r * 0.9, r), mat, **O)

# Head: oversized and turned toward the viewer, with the classic mask:
# grey cap, white face, a grey "widow's peak" down the forehead and white brow dots.
H = tk.HeadFrame((0.95 * BL + X["head_dx"], 0.0, 1.40 + RISE + X["head_dz"]), (0.78 * HS, 0.74 * HS, 0.70 * HS),
                 yaw=-0.38, pitch=X["pitch"])
tk.blob("Head", H.c, H.r, grey, rot=H.rot(), **O)
tk.blob("Mask", H.at(0.24 * HS, 0, -0.16 * HS), (0.62 * HS, 0.68 * HS, 0.52 * HS), white, rot=H.rot(), **O)
tk.blob("Peak", H.at(0.46 * HS, 0, 0.30 * HS), (0.34 * HS, 0.13 * HS, 0.34 * HS), grey, rot=H.rot(y=0.35))
if not TEEN:  # (the concept stills keep their peak as rendered)
    # The peak has no ink of its own, and its crown end stood out of the skull: whenever the head turned or
    # tipped (pat, wake, sulk) it was a grey tip past the head's outline (fixed 2026-12-13, teen and puppy).
    # Only where it lies on the white mask does it show (grey on the grey cap it can't be seen), so its
    # vertices out of the skull anywhere the mask is not are pulled back just inside the skull. (Measured
    # by each part's closest surface point.)
    bpy.context.view_layer.update()
    _peak, _head, _mask = (bpy.data.objects[n] for n in ("Peak", "Head", "Mask"))

    def _out(ob, p):  # how far p (world) is outside ob's surface, and that surface's closest point
        ok, loc, nrm, _ = ob.closest_point_on_mesh(ob.matrix_world.inverted() @ p)
        return (ob.matrix_world.inverted() @ p - loc).dot(nrm), ob.matrix_world @ loc, nrm

    for v in _peak.data.vertices:
        p = _peak.matrix_world @ v.co
        s, at, n = _out(_head, p)
        if s > 0 and _out(_head, _out(_mask, p)[1])[0] <= 0:  # out of the skull, and no mask out there
            v.co = _peak.matrix_world.inverted() @ (at - n * 0.01)
EK = X["ear"] * HS  # the ears' scale (they grow up from their base)
for side in (1, -1):
    s = "L" if side > 0 else "R"
    tk.blob(f"Cheek.{s}", H.at(0.12 * HS, 0.62 * side * HS, -0.26 * HS), (0.26 * HS, 0.18 * HS, 0.23 * HS), white,
            rot=H.rot(), **O)
    tk.blob(f"BrowDot.{s}", H.surface(0.66, 0.34 * side, 0.55, depth=0.99), (0.07 * HS, 0.07 * HS, 0.05 * HS), white,
            rot=H.rot(), segs=(16, 8))
    # Ears: rounded cones (taper), leaning out a little; pink inner ear in front.
    flop = X["flop"] and side < 0  # (growth concepts) the near ear's tip flopped over
    up = 0.36 * (EK - 1) * 0.8 - (0.36 * EK * 0.35 if flop else 0)
    ear_c = H.at(-0.08 * HS, 0.44 * side * HS, 0.62 * HS + up)
    ear_r = (0.27 * EK, 0.14 * EK, 0.36 * EK * (0.62 if flop else 1))
    tk.blob(f"Ear.{s}", ear_c, ear_r, grey, taper=X["ear_taper"] * (0.55 if flop else 1),
            rot=H.rot(x=-X["ear_tilt"] * side, y=-0.12), **O)
    tk.blob(f"InnerEar.{s}", H.at(0.0 * HS, 0.44 * side * HS, 0.58 * HS + up),
            (0.15 * EK, 0.07 * EK, 0.24 * EK * (0.62 if flop else 1)), inner_ear, taper=X["ear_taper"],
            rot=H.rot(x=-X["ear_tilt"] * side, y=-0.12))
    if flop:  # the tip folds over outward and forward from the shortened ear's top
        top = H.at(-0.08 * HS, 0.44 * side * HS + 0.10 * EK * side, 0.62 * HS + up + 0.36 * EK * 0.55)
        tk.blob(f"EarTip.{s}", top + H.m @ tk.Vector((0.05, 0.10 * side * EK, -0.10 * EK)),
                (0.15 * EK, 0.08 * EK, 0.20 * EK), grey, taper=0.75,
                rot=H.rot(x=-2.1 * side, y=0.25), **O)
if X["tuft"]:  # (growth concepts) a scruffy tuft: three grey flicks on the crown
    for i, (f, sd, tilt) in enumerate(((0.30, 0.0, -0.45), (0.16, -0.12, 0.20), (0.36, 0.14, -0.9))):
        tk.blob(f"Tuft{i}", H.surface(f, sd, 1.0, depth=0.90), (0.08, 0.08, 0.24), grey, taper=0.85,
                rot=H.rot(x=tilt, y=0.35 + 0.2 * i), segs=(16, 12), **O)
if X["ruff"]:  # (growth concepts) the adult coat coming in: tufts of white ruff at the jaw, patchy
    for i, (side, f, up, ang, r, m) in enumerate(((-1, 0.05, -0.55, 1.2, 0.17, white), (-1, -0.20, -0.35, 1.6, 0.15, grey),
                                                  (-1, 0.25, -0.75, 0.7, 0.14, white), (1, 0.0, -0.55, -1.3, 0.16, white))):
        tk.blob(f"Ruff{i}", H.surface(f, 0.85 * side, up, depth=1.0), (r * 0.55, r * 0.55, r * 1.6), m,
                taper=0.85, rot=H.rot(x=ang, y=0.5), segs=(16, 12), **O)

EYE_R = X["eye"]  # big baby eyes
for side in (1, -1):
    s = "L" if side > 0 else "R"
    eye = H.surface(0.80, 0.40 * side, 0.18, depth=0.97)
    tk.blob(f"Eye.{s}", eye, (EYE_R,) * 3, iris, segs=(24, 12), subsurf=1)
    look = (tk.Vector(CAM) - eye).normalized()  # pupils look at the viewer
    tk.blob(f"Pupil.{s}", eye + look * EYE_R * 0.55, (EYE_R * 0.55,) * 3, pupil, segs=(20, 10), subsurf=1)
    _g = tk.glint(f"Glint.{s}", eye, EYE_R, CAM, glint_m, size=0.34)
    if PUPPY:  # its bigger eyes' catchlights poked out through the shut lids as white dots: they go when it blinks
        _gc = sum((v.co for v in _g.data.vertices), tk.Vector()) / len(_g.data.vertices)
        rig.add_key([_g], "Blink", lambda co, c=_gc: c + (co - c) * 1e-3)
    # Basis: clipped almost to nothing so wide-open eyes have no visible lid. Cap-grey with no
    # outline, so a closed lid melts into the face (a white outlined dome read as blank goggles).
    tk.blob(f"Lid.{s}", eye, (EYE_R * 1.08,) * 3, grey, rot=H.rot(), clip_below=X["lid"], segs=(32, 16),
            keys={"Blink": tk.k_override(clip_below=-0.95)})
    # Closed-eye lash line: a thin ink bar across the shut lid, a speck hidden in the eye until Blink.
    lash = eye + look * EYE_R * 1.1 + H.m @ tk.Vector((0, 0, -EYE_R * 0.12))
    tk.blob(f"Lash.{s}", lash, (0.004, 0.004, 0.004), pupil, rot=H.rot(x=0.12 * side), segs=(16, 8),
            keys={"Blink": tk.k_override(radii=(0.022, EYE_R * 1.05, 0.02))})

# Muzzle with an excited open mouth and tongue.
SN = 0.36 * HS * (X["snout"] - 1)  # how much longer the snout is (its back stays put)
S = tk.HeadFrame(H.at(0.66 * HS + SN, 0, -0.22 * HS), (0.36 * HS + SN, 0.32 * HS, 0.25 * HS), yaw=H.yaw,
                 pitch=H.pitch)
tk.blob("Snout", S.c, S.r, white, rot=H.rot(), **O)
tk.blob("Nose", H.at(1.00 * HS + 2 * SN, 0, -0.10 * HS), (0.11, 0.14, 0.09), nose_m, rot=H.rot(), segs=(24, 12))
# Wide-open mouth under the snout: a dark cavity with an outline, tongue lolling forward.
tk.blob("Mouth", S.surface(0.5, 0, -0.85, depth=0.85), (0.20, 0.22, 0.15), mouth_m, rot=H.rot(y=0.25), **O)
tk.blob("Tongue", S.surface(0.95, -0.05, -0.7, depth=1.12), (0.14, 0.13, 0.07), tongue, rot=H.rot(y=0.5), **O)

tk.setup_stage(CAM, TARGET, key_loc=(3.0, -8.5, 7.5), shadow=((0.05, 0.0), (1.5, 0.95)))

# --- rig: pivots at the joints; every part hangs off one bone (see lib/rig.py)
arm = rig.build_rig(
    [rig.Bone("root", (0, 0, 0)),
     rig.Bone("body", (0, 0, 0.74 + RISE), "root"),
     rig.Bone("head", (0.60 * BL, 0, 1.02 + RISE), "body"),          # the neck
     rig.Bone("ear.L", H.at(-0.08 * HS, 0.44 * HS, 0.50 * HS), "head"),  # ear bases
     rig.Bone("ear.R", H.at(-0.08 * HS, -0.44 * HS, 0.50 * HS), "head"),
     rig.Bone("tail.0", (-0.80 * BL, 0, 0.92 + RISE), "body"),        # tail root, then down the curl
     rig.Bone("tail.1", (-1.02 * BL, 0, 1.18 + RISE), "tail.0"),
     rig.Bone("tail.2", (-1.00 * BL, 0, 1.44 + RISE), "tail.1")]
    # Legs (Stage 5 stroking: paddling on his back): one bone per leg at its top, off root so the
    # feet stay planted when the body leans. F/H front/hind, L/R the pet's own left/right.
    + [rig.Bone(f"leg.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}", (0.52 * BL * sx, 0.40 * BW * sy, LEG_TOP), "root")
       for sx in (1, -1) for sy in (1, -1)]
    # and a wrist per leg, where the paw folds when the Legs key has slid it out to the shin's end
    + [rig.Bone(f"paw.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}",
                (0.52 * BL * sx, 0.40 * BW * sy, LEG_TOP - LEG_LEN + PAW[sx][1]), f"leg.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}")
       for sx in (1, -1) for sy in (1, -1)],
    [(r"Body|Belly|Chest|Tummy|TummyRim", "body"),
     (r"Leg\+1\+1", "paw.FL"), (r"Leg\+1-1", "paw.FR"), (r"Leg-1\+1", "paw.HL"), (r"Leg-1-1", "paw.HR"),
     (r"Shin\+1\+1", "leg.FL"), (r"Shin\+1-1", "leg.FR"), (r"Shin-1\+1", "leg.HL"), (r"Shin-1-1", "leg.HR"),
     (r"Tail0", "tail.0"), (r"Tail1", "tail.1"), (r"Tail[23]", "tail.2"),
     (r"(Inner)?Ear(Tip)?\.L", "ear.L"), (r"(Inner)?Ear(Tip)?\.R", "ear.R"),
     (r".*", "head")])  # the rest is face: head, mask, eyes, lids, snout, mouth...

if TEEN:  # concept stills only (lib/teen.py): standing as in idle0, from the idle's camera
    _ear = 4.0 * rig.wave(0.0, lag=0.15)  # idle0's pose: the ears a step behind the head
    teen.concept(arm, "husky", TEEN, {"ear.L": (-_ear, 0, 0), "ear.R": (_ear, 0, 0),
                                      "tail.1": (0, 0, 14.0 * rig.wave(0.0, 2, lag=0.12)),
                                      "tail.2": (0, 0, 10.0 * rig.wave(0.0, 2, lag=0.25))}, {"Breathe": 0.0},
                 (TARGET[0], 0, 0), 108, OUT, os.path.join(OUT, "baby", "husky_baby_frames.json"),
                 scale=X["scale"], mouth=S.surface(0.9, 0, -0.6), extra={"nose": "Nose", "headc": "Head"})
    sys.exit(0)
if PUPPY:
    # Today's camera and anchor, not a new fit, so the puppy really is smaller on screen: the teen's
    # lens (fitted to 108 px; renders/husky/teen_concepts/husky_lens.json x 2, as the anchor check
    # against the teen's idle below confirms), and the rig scaled about the anchor with its feet as
    # deep as the teen's (TEEN_FLOOR: the teen's lowest point in idle0).
    TEEN_FLOOR = -0.039818957448005676
    stage.fix_lens(37.67764663696289)
    stage.scale_about_anchor(arm, X["scale"], (TARGET[0], 0, 0))
    _ear = 4.0 * rig.wave(0.0, lag=0.15)
    rig.pose(arm, {"ear.L": (-_ear, 0, 0), "ear.R": (_ear, 0, 0), "tail.1": (0, 0, 14.0 * rig.wave(0.0, 2, lag=0.12)),
                   "tail.2": (0, 0, 10.0 * rig.wave(0.0, 2, lag=0.25))}, {"Breathe": 0.0})
    _z0, _ = rig.contact(arm, {b.name for b in arm.pose.bones})
    stage.scale_about_anchor(arm, X["scale"], (TARGET[0], 0, 0), TEEN_FLOOR - _z0)
    rig.pose(arm)
    arm["scale"] = X["scale"]  # for the later passes (looks_common.look)
tk.standard_outputs(OUT, "husky")


def stop(section):  # STOP=<section>: end the run after it (iterating on one loop)
    if os.environ.get("STOP") == section:
        print("STOP after", section)
        sys.exit(0)


# --- baby idle: boisterous. Quick puppy breaths, a busy wag, ears that bounce after the head.
FPS, N = 8, 8
frames = []
for i in range(N):
    t = i / N
    b = rig.breath(t)
    frames.append((f"idle{i}", {
        "head": (0, -3.0 * b, 0),                    # lifts a little on each breath in
        "ear.L": (-4.0 * rig.wave(t, lag=0.15), 0, 0),  # flop after the head (follow-through)
        "ear.R": (4.0 * rig.wave(t, lag=0.15), 0, 0),
        "tail.0": (0, 0, 22.0 * rig.wave(t, 2)),     # two wags a loop
        "tail.1": (0, 0, 14.0 * rig.wave(t, 2, lag=0.12)),
        "tail.2": (0, 0, 10.0 * rig.wave(t, 2, lag=0.25)),
    }, {"Breathe": b}))
idle_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby", frames, {"blink": {"Blink": 1.0}},
                                anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS)  # ~0.8 of the egg (136 px): it fitted inside
if PUPPY:  # the puppy's camera is the teen's: same anchor, same floor line
    with open(os.path.join(HERE, "renders", "husky", "baby", "husky_baby_frames.json")) as f:
        _teen = json.load(f)["anchor"]
    if max(abs(a - b) for a, b in zip(idle_anchor, _teen)) > 0.01:
        raise RuntimeError(f"puppy idle anchor {idle_anchor} != the teen's {_teen}")
stop("idle")
rig.pose(arm, keys={"Breathe": 0.0})

# --- baby eat (Stage 5 feeding): boisterous and messy. Two bites a loop (4 frames, ~0.5 s each,
# Tuning.h's kHuskyEating gulp): dive in, root about, toss the head up (kibble flies out: the
# device spawns the spills on the "toss" frames), dive again; tail going like mad, bum in the air.
# The bowl is built only now, after the idle frames, and rendered from the same fitted camera.
BOWL_AT = (1.84, -0.10, 0.0)  # under the snout when the head is down; clear of both front paws
if PUPPY:  # today's bowl (the pack has one bowl for every stage), as far from the diving nose (eat0) as the teen's
    rig.pose(arm, {"body": (0, 6, 0), "head": (0, 22, 15)})
    _n = bpy.data.objects["Nose"].matrix_world.translation
    BOWL_AT = (round(_n.x + 1.84 - 1.938, 3), round(_n.y - 0.10 + 0.024, 3), 0.0)  # (1.938, -0.024): the teen's nose
    rig.pose(arm)
bowl_mats = (tk.toon("HU_bowl", (0.86, 0.22, 0.24)), tk.toon("HU_bowl_in", (0.98, 0.93, 0.84)))
kib = [tk.toon("Kibble", (0.62, 0.36, 0.18)), tk.toon("Kibble2", (0.74, 0.47, 0.24)),
       tk.toon("Kibble3", (0.50, 0.28, 0.14))]
bowl = props.Bowl("Bowl", BOWL_AT, 0.50, 0.36, *bowl_mats, ink, CAM, outline_width=0.032)
food = {"full": bowl.food("Full", 1.0, kib, 0.055, seed=3), "half": bowl.food("Half", 0.45, kib, 0.055, seed=4),
        "low": bowl.food("Low", 0.15, kib, 0.055, seed=5, spread=0.55)}  # a few left
for ob in bowl.objects + [o for obs in food.values() for o in obs]:
    ob.hide_render = True

# Per bite frame (dive, root, toss, dive): head pitch, body lean, and a turn toward the bowl.
DIVE = (22, 23, 12, 20)  # deeper hid the face and sank the snout through the bowl's floor
LEAN = (6, 7, 3, 5)      # front end down, bum up
TURN = 15                # head turned toward his left, to the bowl (which clears his far paw)
EAT_N = 8
eat, events = [], {"toss": []}
for i in range(EAT_N):
    p, side = i % 4, (1 if i < 4 else -1)    # second bite roots to the other side
    t = i / EAT_N
    pitch = DIVE[p]
    if p == 2:
        events["toss"].append(f"eat{i}")
    eat.append((f"eat{i}", {
        "body": (side * (0, 4, -2, 2)[p], LEAN[p], 0),
        "head": (side * (0, 7, -6, 3)[p], pitch, TURN + side * (0, 3, -8, 2)[p]),
        "ear.L": (-(10, 4, -14, 6)[p], 0, 0),  # flap after the head (follow-through)
        "ear.R": ((10, 4, -14, 6)[p], 0, 0),
        "tail.0": (0, -6, 28.0 * rig.wave(t, 4)),  # four wags a loop: a blur of tail
        "tail.1": (0, 0, 18.0 * rig.wave(t, 4, lag=0.15)),
        "tail.2": (0, 0, 12.0 * rig.wave(t, 4, lag=0.3)),
    }, {"Breathe": (0.3, 0.5, 1.0, 0.4)[p]}))
eat_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby_eat", eat, {},
                               anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS)
with open(os.path.join(OUT, "baby", "husky_baby_eat_frames.json")) as f:
    spec = json.load(f)
spec["events"] = events
with open(os.path.join(OUT, "baby", "husky_baby_eat_frames.json"), "w") as f:
    json.dump(spec, f, indent=2)
props.render_props(arm, os.path.join(OUT, "props"), "husky_bowl",
                   {"empty": bowl.objects, "low": bowl.objects + food["low"], "half": bowl.objects + food["half"],
                    "full": bowl.objects + food["full"], "front": bowl.front},
                   pet_anchor_world=(TARGET[0], 0, 0), prop_anchor_world=BOWL_AT, height_px=108,
                   expect_anchor=eat_anchor, rest_keys={"Breathe": 0.0},
                   extra={"rim": bowl.rim_top})
rig.pose(arm, keys={"Breathe": 0.0})
# Named points for the game ("baby/@<name>" in the pack, offsets from the anchor): where the bowl
# goes (from the render above, so it follows the bowl), and where a flicked treat is caught (the
# front of the jaws) or bonks (the top of the head). Mouth and head were measured in idle0 by
# projecting the head mesh (2026-11-29): re-measure them if the head or the camera changes.
MOUTH, HEAD = (37, -26), (22, -85)
if PUPPY:  # measured on the puppy's idle0 (lib/stage.py project, rig.measure_box): the front of the jaws, the crown
    MOUTH = stage.project(arm, "head", S.surface(0.9, 0, -0.6), frames[0][1], frames[0][2], eat_anchor)
    _top, _ = rig.measure_box(arm, {"head"}, frames[0][1], frames[0][2], (TARGET[0], 0, 0), 108,
                              os.path.join(OUT, "baby"), expect_anchor=eat_anchor)
    HEAD = (stage.project(arm, "head", H.c, frames[0][1], frames[0][2], eat_anchor)[0], _top[1] - round(eat_anchor[1]))
    print("PUPPY MOUTH", MOUTH, "HEAD", HEAD)
eat_json = os.path.join(OUT, "baby", "husky_baby_eat_frames.json")
with open(os.path.join(OUT, "props", "husky_bowl_frames.json")) as f:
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
# Head scratches are his favourite: he leans in hard, the whole front end pushing up into the
# hand, eyes shut, ears laid back, tail a blur. Belly rubs he takes politely: on his back,
# wriggling side to side, tongue lolling, tail thumping the floor. The roll is played forwards to
# go over and backwards to get up, so roll0 sits next to idle0 and roll3 next to belly0.
rig.pose(arm, keys={"Breathe": 0.0})
stroke = []
for i in range(N):  # head pat: 8 frames at 8 fps, two pushes up into the hand a loop
    t = i / N
    push = 0.5 + 0.5 * rig.wave(t, 2)
    rub = rig.wave(t)  # and the head rubs side to side under the fingers
    stroke.append((f"pat{i}", {
        "body": (0, -7.0 - 3.0 * push, 0),           # front end up (pivot mid-body, so...)
        "head": (5.0 * rub, -13.0 - 5.0 * push, -3.0 * rub),
        "ear.L": (-4.0, -30.0 - 6.0 * rig.wave(t, 2, lag=0.15), 0),  # laid back, flapping after
        "ear.R": (4.0, -30.0 - 6.0 * rig.wave(t, 2, lag=0.15), 0),
        "tail.0": (0, -6, 30.0 * rig.wave(t, 4)),    # four wags a loop: a blur
        "tail.1": (0, 0, 20.0 * rig.wave(t, 4, lag=0.15)),
        "tail.2": (0, 0, 14.0 * rig.wave(t, 4, lag=0.3)),
    }, {"Blink": 1.0, "Breathe": push, "Tummy": 0.0, "Legs": 0.0},  # (keys are global: the belly frames' settle sets them)
        {"body": (0.03, 0, 0.06 + 0.03 * push)}))    # ...lifted, so the rump doesn't sink)

# On his back (redone 2026-12-01: the first pass tumbled at 30 degrees with the face upside down and
# the paws in one white clump). Lying flat along the floor, turned side-on so the whole tummy faces
# us (the Tummy key brings out its pink patch and ink rim), the big head stays upright and turned to
# the camera while the body rolls under it (a counter-rotation, rig.local_rot), eyes shut, tongue
# out. Legs in the air (below). Picked by eye from rendered variants.
BELLY = (-135, 35)            # root roll (onto his back, away from us), then yaw (side-on to the camera)
HEAD_BELLY = (0, -12, -10)    # the head's world roll, pitch, yaw: upright, chin up a touch, toward us
HEAD_FWD = 0.27               # and slid forward off his chest, to make room for the front paws
TAIL_BELLY = (0, -82, -35)     # the tail's world roll and pitch: out behind him along the floor, then
                              # its curl straightened (curled, its white tip read as a fifth paw). The tip
                              # comes down to just above the floor on each thump (measured with rig.contact)
_cam = tk.Vector((CAM[0] - TARGET[0], CAM[1] - TARGET[1], 0)).normalized()
TO_CAM, SCREEN_R = _cam, tk.Vector((-_cam.y, _cam.x, 0))
# Legs in the air (second pass, 2026-12-01): each leg is aimed, with its Legs key out, by where its
# shin points and where its paw points, in screen terms (right, toward the camera, up), plus a shift
# of the hip along his side. Front legs rise from the chest and fold at the wrist, paws flopping
# back over the chest; hind legs stand up from the tail end, a little apart. All four lean away from
# the face, which keeps clear air between paws and cheeks.
LEGS = {  # leg: (hip shift, shin direction, paw direction)
    "FL": ((-0.42, 0.0, 0.0), (-0.30, 0.0, 1.0), (-1.0, 0.3, -0.6)),
    "FR": ((-0.40, 0.0, 0.0), (-0.45, -0.10, 1.0), (-1.0, 0.0, -0.4)),
    "HL": ((0.0, 0.0, 0.0), (-0.70, 0.10, 0.80), (-0.50, 0.10, 1.0)),
    "HR": ((0.0, 0.0, 0.0), (-0.10, -0.20, 1.0), (-0.05, 0.0, 1.0)),
}
if PUPPY:
    # The puppy (2026-12-13 fix): on its shorter body behind its bigger head, the far front paw (FR)
    # folded back to sit right under the near hind paw (HR), a stack of white balls that read as one
    # leg at 1x. Its far front leg now comes up from further back and toward us, the paw curled
    # over the top of the chest by its ear; the hind leg leans back further, so four paws read apart.
    LEGS.update(FR=((-0.36, 0.0, 0.0), (-0.15, 0.55, 0.75), (-0.9, 0.3, -0.5)),
                HR=((0.0, 0.0, 0.0), (-0.45, -0.20, 0.9), (-0.40, 0.0, 1.0)))
HIP_OUT = 0.18  # and every hip out through the tummy, so more of each shin shows
PEDAL = {"FL": 0.0, "FR": 0.5, "HL": 0.25, "HR": 0.75}  # phases: paddling, pairs alternate
PEDAL_R = 0.18                                          # how far a shin sways round its circle
DOWN = tk.Vector((0, 0, -1))                            # a leg's rest direction, hip to paw


def screen(r, c, z):
    return SCREEN_R * r + TO_CAM * c + tk.Vector((0, 0, z))


def _quat(rot):
    return tk.Euler([math.radians(a) for a in rot], "XYZ").to_quaternion()


def _deg(q):
    return tuple(math.degrees(a) for a in q.to_euler("XYZ"))


def belly_pose(t, k=1.0, wriggle=1.0):
    """k: how far over (0 standing .. 1 on his back), for the roll; wriggle: 0 still .. 1 squirming."""
    w = wriggle * rig.wave(t, 2)               # two squirms a loop
    lag = wriggle * rig.wave(t, 2, lag=0.2)
    lean = -18.0 * math.sin(math.pi * k)       # mid-roll the head leans into the roll
    yaw = BELLY[1] * k
    root = (BELLY[0] * k + 7.0 * w, 0, yaw + 3.0 * w)
    rot = {"root": root,
           # steady while the body squirms under it, with a little nod and tilt
           "head": rig.local_rot(root, (HEAD_BELLY[0] * k + lean + 4.0 * lag, HEAD_BELLY[1] * k + 3.0 * lag,
                                        HEAD_BELLY[2] * k)),
           # thumping: lifts off the floor and back, twice a loop
           "tail.0": rig.local_rot(root, (TAIL_BELLY[0] * k,
                                          (TAIL_BELLY[1] + 14.0 * wriggle * (0.5 + 0.5 * rig.wave(t, 2, lag=0.1))) * k,
                                          yaw)),
           "tail.1": (0, TAIL_BELLY[2] * k, 0), "tail.2": (0, TAIL_BELLY[2] * k, 0)}
    loc = {"head": rig.local_shift(root, tk.Euler((0, 0, math.radians(yaw))).to_matrix() @ tk.Vector((HEAD_FWD * k, 0, 0)))}
    q_root = _quat(root)
    for leg, (hip, shin, paw) in LEGS.items():
        ph = 2.0 * math.pi * (2.0 * t - PEDAL[leg])  # paddling: the shin sways round a little circle
        d = screen(*shin) + screen(PEDAL_R * wriggle * math.cos(ph), PEDAL_R * wriggle * math.sin(ph), 0)
        pd = screen(*paw) + screen(0, 0.3 * wriggle * math.sin(ph - 1.0), 0.3 * wriggle * math.cos(ph - 1.0))
        q_leg = q_root.slerp(DOWN.rotation_difference(d.normalized()), k)  # from standing under him
        q_paw = q_leg.slerp(DOWN.rotation_difference(pd.normalized()), k)
        rot[f"leg.{leg}"] = _deg(q_root.inverted() @ q_leg)
        rot[f"paw.{leg}"] = _deg(q_leg.inverted() @ q_paw)
        loc[f"leg.{leg}"] = tuple((tk.Vector(rig.local_shift(root, screen(*hip))) + tk.Vector((0, 0, -HIP_OUT))) * k)
    return rot, loc


# What rests on the floor: everything but the tail. The tail thumps down to just above the floor (it
# never sinks: checked with rig.contact), and counted as contact it pulled the whole dog ~15 px
# sideways on every thump, to put the tail tip under the anchor.
FLOOR_BONES = {b.name for b in arm.pose.bones if not b.name.startswith("tail")}


def settled(rot, keys, loc):  # on the floor, his back under the shadow (the body's lowest points at x = 0)
    return rig.settle(arm, rot, keys, loc, bones=FLOOR_BONES, x=0.0, x_bones={"body"})


# (how far over, Tummy, Blink, Legs): eyes drooping shut, tummy and legs coming out as he goes over.
# Even steps across idle0 -> roll0..3 -> belly0 (second pass: roll3 was belly0's pose, so the tummy
# popped in and the paws resettled in one step at 12 fps): roll3 stops short of all the way over.
ROLL = [(0.15, 0.0, 0.0, 0.1), (0.35, 0.25, 0.35, 0.3), (0.56, 0.6, 0.8, 0.6), (0.78, 0.85, 1.0, 0.85)]
for i, (k, tummy, shut, legs) in enumerate(ROLL):
    rot, loc = belly_pose(0.0, k, wriggle=0.0)
    keys = {"Breathe": 0.0, "Blink": shut, "Tummy": tummy, "Legs": legs}
    stroke.append((f"roll{i}", rot, keys, settled(rot, keys, loc)))
for i in range(N):  # belly up: 8 frames at 8 fps
    t = i / N
    rot, loc = belly_pose(t)
    keys = {"Breathe": rig.breath(t), "Blink": 1.0, "Tummy": 1.0, "Legs": 1.0}
    stroke.append((f"belly{i}", rot, keys, settled(rot, keys, loc)))
# render_frames fits its camera to the rest pose with whatever keys are set: the settles above left
# Legs out, which would hang the paws below the floor and refit the camera (each frame sets its own).
tk.set_key("Legs", 0.0)
stroke_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby_stroke", stroke, {},
                                  anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS)
if max(abs(a - b) for a, b in zip(stroke_anchor, eat_anchor)) > 0.01:
    raise RuntimeError(f"stroke frames' anchor {stroke_anchor} != the idle/eat anchor {eat_anchor}")
rig.pose(arm, keys={"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0})
# The head's on-screen box in idle0 (head, ears, snout: the parts on the head and ear bones), for
# telling a head pat from a body rub: a render of just those parts from the frames' camera.
(hx0, hy0, hx1, hy1), _ = rig.measure_box(arm, {"head", "ear.L", "ear.R"}, frames[0][1], frames[0][2],
                                          (TARGET[0], 0, 0), 108, os.path.join(OUT, "baby"),
                                          expect_anchor=stroke_anchor)
if PUPPY:
    # The puppy's head is most of the puppy: this box (its whole head, face down to the chin, which is
    # a few px off the floor) plus the firmware's slop (BabyView::hitHead, 10 px each side) covered all
    # but a 6 px rim, so a rub on its chest or rump counted as a head pat (builder's review, 2026-12-13).
    # So its two sides facing the body (left: the rump; bottom: chest and front paws) come in by the
    # slop, and with the slop the touch area ends on the head's own edge there; the bottom by JOWL px
    # more, which gives a rub along the chest and paws the teen's clear reach (19 px past the slop) and
    # leaves the chin's last few px to the body. The top and the face's side are open air: untouched.
    HIT_SLOP, JOWL = 10, 3  # BabyView::hitHead's kSlop
    print("PUPPY HEADBOX whole head", (hx0, hy0, hx1, hy1))
    hx0, hy1 = hx0 + HIT_SLOP, hy1 - HIT_SLOP - JOWL
rig.pose(arm, keys={"Breathe": 0.0})
stroke_json = os.path.join(OUT, "baby", "husky_baby_stroke_frames.json")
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
# a sunk part of him: props.render_tub's holdouts) over him.
# Round and deep: he sits up in it, chin on the rim; wide enough that no paw pokes through the wall.
# Points: tub/@water (the water surface above the anchor) and tub/@jug (a floor spot right of the tub).
rig.pose(arm, keys={"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0})
TUB_AT, TUB_R, TUB_H = (0.28, 0, 0), (1.58, 1.14), 0.95
if not PUPPY:  # (the pack has one tub for every stage: today's; the puppy is reviewed in it)
    tub_spec = props.bath_tub(arm, os.path.join(OUT, "props"), "husky_tub", CAM, ink, TUB_AT, *TUB_R, TUB_H, 0.80,
                              [(-1.05, -0.68, 0.12), (1.55, 0.35, 0.1)], (TARGET[0], 0, 0), 108, stroke_anchor,
                              outline_width=0.035, rest_keys={"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0},
                              jug_at=(2.45, -0.3, 0))
# --- baby sleep (Stage 5 sleep: docs/design.md "Sleep (slice 4)"), from the idle's camera, built
# after every other output so none of them change. He curls up tight in his bed: lying down, turned
# so his length runs across the screen and the curl's inside (face, tail) faces us, his big head
# resting at the front, face to us and tilted, and a bushy tail wrapped round the front, its white
# tip over his nose. The rig's own tail (four balls curled over his back) is far too short to reach
# his nose, so the sleeping frames swap in a longer one (SleepTail*, hung off the body) and hide his
# mouth (it is open in every other frame). Sleep breathes; a stir (a touch) twitches the near ear
# and flexes a paw; the wake lifts his head, yawns, stretches in a play bow and ends at idle0.
# Loops: sleep (6 frames), stir (3, played once, then back to sleep), wake (5, played once).
REST = {"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0, "Legs": 0.0, "Yawn": 0.0}
TAIL = [ob for ob in bpy.data.objects if ob.name.startswith("Tail")]  # his own tail: Tail0..3 and their ink
MOUTH = [bpy.data.objects[n] for n in ("Mouth", "Mouth.Outline", "Tongue", "Tongue.Outline")]
# A yawn: his open mouth stretches wide and deep, the tongue dropping with the lower jaw.
rig.add_key(MOUTH[:2], "Yawn", lambda co: tk.Vector((co.x * 1.25, co.y * 1.3, co.z * 2.3 - 0.07)))
rig.add_key(MOUTH[2:], "Yawn", lambda co: co + tk.Vector((0.0, 0.0, -0.13)))
rig.pose(arm, keys=REST)

CURL_YAW, CURL_ROLL = 30, -8      # root yaw (his length across the screen), body roll (curl's inside up a touch)
CURL_HEAD = (12, -5, -30)         # the head's world roll, pitch, yaw: tilted, face to us
CURL_HEAD_AT = (0.25, -0.35, -0.30)  # and moved off the neck to rest at the front of the curl
CURL_LOW = 0.15                   # body down onto the floor (legs tucked)
CURL_LEGS = {"leg.FL": (0.30, 0.0, 0.0), "leg.FR": (0.45, -0.20, 0.0),  # front paws under his chin,
             "leg.HL": (0.15, 0.1, 0.1), "leg.HR": (0.0, 0.0, 0.05)}     # hind ones under him
LIFT = 0.25  # up onto the cushion: the bed's rim hides everything below it, and the face sits above it


def lying(yaw, roll, head, head_at, low, ears=((0, 0, 0), (0, 0, 0)), legs=None, pitch=0.0, lift=LIFT, keys=None):
    """A lying-down pose settled on the floor (his back over the shadow), then lifted by `lift`.
    head: the head's world roll, pitch, yaw (kept steady whatever the body does)."""
    body_w = (roll, pitch, yaw)  # body's world turn: root's yaw over its own roll and pitch
    rot = {"root": (0, 0, yaw), "body": (roll, pitch, 0), "head": rig.local_rot(body_w, head),
           "ear.L": ears[0], "ear.R": ears[1]}
    loc = dict(CURL_LEGS if legs is None else legs, body=(0, 0, -low), head=head_at)
    loc = rig.settle(arm, rot, keys, loc, bones=FLOOR_BONES, x=0.0, x_bones={"body"})
    loc["root"] = (loc["root"][0], loc["root"][1], loc["root"][2] + lift)
    return rot, loc


SLEEP_KEYS = dict(REST, Blink=1.0, Breathe=0.5)
curl_rot, curl_loc = lying(CURL_YAW, CURL_ROLL, CURL_HEAD, CURL_HEAD_AT, CURL_LOW, keys=SLEEP_KEYS)
# The long tail: overlapping balls along a curve (their inner ink reads as fluff, like his own
# tail) from his rump round his near side to just under his nose, which is found by posing him.
rig.pose(arm, curl_rot, SLEEP_KEYS, curl_loc)
nose = rig.to_rest(arm, "body", bpy.data.objects["Nose"].matrix_world.translation)
path = rig.bead_path([(-0.80, 0.0, 1.00), (-1.05, -0.45, 0.80), (-0.75, -0.90, 0.62), (-0.10, -1.05, 0.60),
                      nose + tk.Vector((-0.05, -0.12, -0.16))])
rig.pose(arm)
sleep_tail, NB = [], 13
for i in range(NB):
    u = i / (NB - 1)
    r = 0.16 + 0.10 * math.sin(math.pi * min(1.0, u * 1.15)) if u < 0.85 else 0.20 - 0.25 * (u - 0.85)
    ob = tk.blob(f"SleepTail{i}", rig.along(path, u), (r, r * 0.9, r), white if i >= NB - 3 else grey, **O)
    sleep_tail += [ob, bpy.data.objects[ob.name + ".Outline"]]
with stage.unscaled(arm):  # (built in the full-size rig's rest frame: hung on at full size)
    rig.attach(arm, sleep_tail, "body")


def breathing(rot, loc, b, head_bob=1.0):
    """Sleep's breath on a pose: the body rises and fills (the tail with it), the head rides up."""
    rot, loc = dict(rot), dict(loc)
    bx, by, bz = loc["body"]
    loc["body"] = (bx, by, bz + 0.08 * b)
    hx, hy, hz = loc["head"]
    loc["head"] = (hx, hy, hz - 0.02 * b * head_bob)  # (the head is on the body: it rides most of the rise)
    return rot, loc


sleep, swap, CURLED = [], {}, (sleep_tail, TAIL + MOUTH)
SLEEP_N = 6
for i in range(SLEEP_N):  # one slow breath a loop
    b = rig.breath(i / SLEEP_N)
    rot, loc = breathing(curl_rot, curl_loc, b)
    rot["ear.L"] = (-2.0 * rig.wave(i / SLEEP_N, lag=0.2), 0, 0)
    sleep.append((f"sleep{i}", rot, dict(SLEEP_KEYS, Breathe=b), loc))
    swap[f"sleep{i}"] = CURLED
# Stir: the near ear flicks back and the head snuggles up a touch, then the ear flicks forward,
# and settles; a front paw flexes up past his cheek on the way. Ends a step from sleep0.
STIR = [  # near ear rot, head world rot change, head lift, front paw (FR) loc
    ((14, -60, 0), (5, -4, 0), 0.06, (0.75, -0.85, 0.55)),
    ((-10, 22, 0), (2, -2, 0), 0.03, (0.65, -0.70, 0.35)),
    ((-2, 4, 0), (0, 0, 0), 0.0, CURL_LEGS["leg.FR"]),
]
for i, (ear, dh, up, paw) in enumerate(STIR):
    head = tuple(a + d for a, d in zip(CURL_HEAD, dh))
    rot, loc = lying(CURL_YAW, CURL_ROLL, head, (CURL_HEAD_AT[0], CURL_HEAD_AT[1], CURL_HEAD_AT[2] + up),
                     CURL_LOW, ears=((0, 0, 0), ear), legs=dict(CURL_LEGS, **{"leg.FR": paw}), keys=SLEEP_KEYS)
    loc["root"] = curl_loc["root"]  # settled as the sleep pose: a stir doesn't shift him in the bed
    rot, loc = breathing(rot, loc, 0.5 - 0.5 * i / (len(STIR) - 1))
    sleep.append((f"stir{i}", rot, dict(SLEEP_KEYS, Breathe=0.5 - 0.5 * i / (len(STIR) - 1)), loc))
    swap[f"stir{i}"] = CURLED
# Wake (a tap in the morning): head up, eyes still shut; a big yawn, head thrown back; up into a
# play-bow stretch (front down, bum and tail up, eyes squeezed shut, his own tail back); rising,
# eyes half open; and idle0's pose, eyes open, so the cut to idle is clean.
rot, loc = lying(CURL_YAW, CURL_ROLL, (6, -16, -26), (0.22, -0.32, -0.12), CURL_LOW, keys=SLEEP_KEYS)
loc["root"] = curl_loc["root"]
sleep.append(("wake0", rot, dict(SLEEP_KEYS, Breathe=0.6), loc))
swap["wake0"] = CURLED
rot, loc = lying(CURL_YAW, -4, (0, -34, -18), (0.18, -0.25, 0.02), CURL_LOW, keys=dict(SLEEP_KEYS, Yawn=1.0),
                 ears=((-6, -10, 0), (6, -10, 0)))
loc["root"] = curl_loc["root"]
sleep.append(("wake1", rot, dict(SLEEP_KEYS, Breathe=1.0, Yawn=1.0), loc))
swap["wake1"] = (sleep_tail, TAIL)
bow = {"body": (0, 22, 0), "head": (0, -14, 0), "ear.L": (-6, -20, 0), "ear.R": (6, -20, 0),
       "tail.0": (0, -18, 10), "tail.1": (0, 0, 6), "tail.2": (0, 0, 4)}
bow_loc = {"leg.FL": (0.30, 0, 0), "leg.FR": (0.30, 0, 0), "body": (0.05, 0, -0.06)}
bow_keys = dict(REST, Blink=1.0, Breathe=1.0, Yawn=0.5)
sleep.append(("wake2", bow, bow_keys, rig.settle(arm, bow, bow_keys, bow_loc, x=0.0, x_bones={"body"})))
rise = {"body": (0, -3, 0), "head": (0, -6, 4), "ear.L": (-3, -6, 0), "ear.R": (3, -6, 0),
        "tail.0": (0, 0, -12), "tail.1": (0, 0, -8), "tail.2": (0, 0, -6)}
rise_keys = dict(REST, Blink=0.8, Breathe=0.5)
sleep.append(("wake3", rise, rise_keys, rig.settle(arm, rise, rise_keys, {"body": (0, 0, 0.02)}, x=0.0, x_bones={"body"})))
sleep.append(("wake4", frames[0][1], dict(REST, **frames[0][2]), {}))
WAKE_N = 5

rig.pose(arm, keys=REST)
sleep_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby_sleep", sleep, {},
                                 anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS, swap=swap)
if max(abs(a - b) for a, b in zip(sleep_anchor, eat_anchor)) > 0.01:
    raise RuntimeError(f"sleep frames' anchor {sleep_anchor} != the idle/eat anchor {eat_anchor}")
# Where the game starts the snore's Zs: the top middle of his head (ears included) in sleep0, from a
# render of just the head's parts from the frames' camera; and that head box, for a touch on it.
for ob in MOUTH:  # (closed while asleep)
    ob.hide_render = True
(zx0, zy0, zx1, zy1), _ = rig.measure_box(arm, {"head", "ear.L", "ear.R"}, sleep[0][1], sleep[0][2],
                                          (TARGET[0], 0, 0), 108, os.path.join(OUT, "baby"),
                                          expect_anchor=sleep_anchor, loc=sleep[0][3])
for ob in MOUTH:
    ob.hide_render = False
rig.pose(arm, keys=REST)
sleep_json = os.path.join(OUT, "baby", "husky_baby_sleep_frames.json")
with open(sleep_json) as f:
    spec = json.load(f)
spec["loops"] = {"sleep": {"frames": SLEEP_N, "fps": 4}, "stir": {"frames": len(STIR), "fps": 8},
                 "wake": {"frames": WAKE_N, "fps": 6}}
spec["points"] = {"zz": [(zx0 + zx1) // 2, zy0], "sleepbox0": [zx0, zy0], "sleepbox1": [zx1, zy1]}
with open(sleep_json, "w") as f:
    json.dump(spec, f, indent=2)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "husky.blend"))
print("DONE ->", OUT)
