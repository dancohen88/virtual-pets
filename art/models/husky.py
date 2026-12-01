"""Baby husky: boisterous. Cel-shaded base model (placeholder until the moodboards land).

Run from the project root:
    blender --background --factory-startup --python art/models/husky.py

Outputs in art/models/renders/husky/. Shape keys in the .blend:
    Plump  - overfeeding (body and belly swell together)
    Blink  - eyelids close (for idle blinks)
    Breathe - the chest and belly fill (idle breathing)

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
from lib import toon as tk  # noqa: E402

OUT = os.path.join(HERE, "renders", "husky")
CAM = (6.0, -5.4, 2.7)
TARGET = (0.25, 0.0, 0.85)

COL = {
    "grey": (0.56, 0.60, 0.68),
    "white": (0.97, 0.96, 0.94),
    "iris": (0.52, 0.78, 0.96),    # pale blue
    "pupil": (0.05, 0.05, 0.08),
    "nose": (0.12, 0.11, 0.13),
    "mouth": (0.42, 0.11, 0.16),
    "tongue": (0.96, 0.52, 0.58),
    "inner_ear": (0.93, 0.72, 0.74),
    "tummy": (0.99, 0.88, 0.88),   # puppy-pink skin through the white fur
}

tk.clear_scene()
ink = tk.ink(color=(0.16, 0.16, 0.22))
grey, white, inner_ear, tongue = (tk.toon(f"HU_{k}", COL[k]) for k in ("grey", "white", "inner_ear", "tongue"))
iris, pupil, nose_m, mouth_m = (tk.flat(f"HU_{k}", COL[k]) for k in ("iris", "pupil", "nose", "mouth"))
glint_m = tk.flat("Glint", (1, 1, 1))
O = dict(outline=ink, outline_width=0.035)

# Body: chunky ovoid, grey back with a white belly and a fluffy chest bib.
BODY_R = (0.95, 0.70, 0.66)
plump = tk.k_inflate(0.28, BODY_R[0], BODY_R[2])
breathe = tk.k_inflate(0.045, BODY_R[0], BODY_R[2])
tk.blob("Body", (0, 0, 0.74), BODY_R, grey, keys={"Plump": plump, "Breathe": breathe}, **O)
tk.blob("Belly", (0.12, 0, 0.58), (0.86, 0.60, 0.48), white,
        keys={"Plump": tk.k_inflate(0.28, 0.86, 0.48), "Breathe": tk.k_inflate(0.05, 0.86, 0.48)}, **O)
tk.blob("Chest", (0.66, 0, 0.80), (0.40, 0.50, 0.50), white,
        keys={"Breathe": tk.k_inflate(0.04, 0.40, 0.50)}, **O)
for sx in (1, -1):
    for sy in (1, -1):
        tk.blob(f"Leg{sx:+d}{sy:+d}", (0.52 * sx, 0.40 * sy, 0.20), (0.21, 0.21, 0.24), white, **O)
# Tummy (Stage 5 stroking: a belly to rub when he rolls over). Seen from below the body is all grey
# (the white Belly sits inside it), so a pale tummy patch hides inside the body until the Tummy key
# slides it out through the underside, as the sausage dog's does. Its ink rim is a second, slightly
# bigger shell tucked just behind it: inverted-hull outlines only draw at silhouettes, and seen
# face-on the patch has none, so without the rim it melted into the white chest and muzzle.
TUMMY_C, TUMMY_R, TUMMY_IN, RIM = (0.02, 0, 0.34), (0.66, 0.50, 0.30), 0.30, 0.035
tummy_m = tk.toon("HU_tummy", COL["tummy"])
for name, dz, grow, mat in (("Tummy", 0.0, 0.0, tummy_m), ("TummyRim", RIM + 0.01, RIM, ink)):
    radii = tuple(r + grow for r in TUMMY_R)
    tk.blob(name, (TUMMY_C[0], 0, TUMMY_C[2] + TUMMY_IN + dz), radii, mat,
            keys={"Tummy": tk.k_shift((0, 0, -TUMMY_IN)),
                  "Breathe": tk.k_inflate(0.05, radii[0], radii[2])})  # rises with the body's breath

# Tail: a curl over the back (overlapping balls; the inner outlines read as fluff).
for i, (x, z, r, mat) in enumerate([(-0.92, 1.02, 0.22, grey), (-1.05, 1.30, 0.21, grey),
                                    (-0.95, 1.55, 0.19, grey), (-0.72, 1.66, 0.16, white)]):
    tk.blob(f"Tail{i}", (x, 0, z), (r, r * 0.9, r), mat, **O)

# Head: oversized and turned toward the viewer, with the classic mask:
# grey cap, white face, a grey "widow's peak" down the forehead and white brow dots.
H = tk.HeadFrame((0.95, 0.0, 1.40), (0.78, 0.74, 0.70), yaw=-0.38)
tk.blob("Head", H.c, H.r, grey, rot=H.rot(), **O)
tk.blob("Mask", H.at(0.24, 0, -0.16), (0.62, 0.68, 0.52), white, rot=H.rot(), **O)
tk.blob("Peak", H.at(0.46, 0, 0.30), (0.34, 0.13, 0.34), grey, rot=H.rot(y=0.35))
for side in (1, -1):
    s = "L" if side > 0 else "R"
    tk.blob(f"Cheek.{s}", H.at(0.12, 0.62 * side, -0.26), (0.26, 0.18, 0.23), white, rot=H.rot(), **O)
    tk.blob(f"BrowDot.{s}", H.surface(0.66, 0.34 * side, 0.55, depth=0.99), (0.07, 0.07, 0.05), white,
            rot=H.rot(), segs=(16, 8))
    # Ears: rounded cones (taper), leaning out a little; pink inner ear in front.
    ear_c = H.at(-0.08, 0.44 * side, 0.62)
    tk.blob(f"Ear.{s}", ear_c, (0.27, 0.14, 0.36), grey, taper=0.6,
            rot=H.rot(x=-0.32 * side, y=-0.12), **O)
    tk.blob(f"InnerEar.{s}", H.at(0.0, 0.44 * side, 0.58), (0.15, 0.07, 0.24), inner_ear, taper=0.6,
            rot=H.rot(x=-0.32 * side, y=-0.12))

EYE_R = 0.145  # big baby eyes
for side in (1, -1):
    s = "L" if side > 0 else "R"
    eye = H.surface(0.80, 0.40 * side, 0.18, depth=0.97)
    tk.blob(f"Eye.{s}", eye, (EYE_R,) * 3, iris, segs=(24, 12), subsurf=1)
    look = (tk.Vector(CAM) - eye).normalized()  # pupils look at the viewer
    tk.blob(f"Pupil.{s}", eye + look * EYE_R * 0.55, (EYE_R * 0.55,) * 3, pupil, segs=(20, 10), subsurf=1)
    tk.glint(f"Glint.{s}", eye, EYE_R, CAM, glint_m, size=0.34)
    # Basis: clipped almost to nothing so wide-open eyes have no visible lid. Cap-grey with no
    # outline, so a closed lid melts into the face (a white outlined dome read as blank goggles).
    tk.blob(f"Lid.{s}", eye, (EYE_R * 1.08,) * 3, grey, rot=H.rot(), clip_below=0.985, segs=(32, 16),
            keys={"Blink": tk.k_override(clip_below=-0.95)})
    # Closed-eye lash line: a thin ink bar across the shut lid, a speck hidden in the eye until Blink.
    lash = eye + look * EYE_R * 1.1 + H.m @ tk.Vector((0, 0, -EYE_R * 0.12))
    tk.blob(f"Lash.{s}", lash, (0.004, 0.004, 0.004), pupil, rot=H.rot(x=0.12 * side), segs=(16, 8),
            keys={"Blink": tk.k_override(radii=(0.022, EYE_R * 1.05, 0.02))})

# Muzzle with an excited open mouth and tongue.
S = tk.HeadFrame(H.at(0.66, 0, -0.22), (0.36, 0.32, 0.25), yaw=H.yaw)
tk.blob("Snout", S.c, S.r, white, rot=H.rot(), **O)
tk.blob("Nose", H.at(1.00, 0, -0.10), (0.11, 0.14, 0.09), nose_m, rot=H.rot(), segs=(24, 12))
# Wide-open mouth under the snout: a dark cavity with an outline, tongue lolling forward.
tk.blob("Mouth", S.surface(0.5, 0, -0.85, depth=0.85), (0.20, 0.22, 0.15), mouth_m, rot=H.rot(y=0.25), **O)
tk.blob("Tongue", S.surface(0.95, -0.05, -0.7, depth=1.12), (0.14, 0.13, 0.07), tongue, rot=H.rot(y=0.5), **O)

tk.setup_stage(CAM, TARGET, key_loc=(3.0, -8.5, 7.5), shadow=((0.05, 0.0), (1.5, 0.95)))

# --- rig: pivots at the joints; every part hangs off one bone (see lib/rig.py)
arm = rig.build_rig(
    [rig.Bone("root", (0, 0, 0)),
     rig.Bone("body", (0, 0, 0.74), "root"),
     rig.Bone("head", (0.60, 0, 1.02), "body"),          # the neck
     rig.Bone("ear.L", H.at(-0.08, 0.44, 0.50), "head"),  # ear bases
     rig.Bone("ear.R", H.at(-0.08, -0.44, 0.50), "head"),
     rig.Bone("tail.0", (-0.80, 0, 0.92), "body"),        # tail root, then down the curl
     rig.Bone("tail.1", (-1.02, 0, 1.18), "tail.0"),
     rig.Bone("tail.2", (-1.00, 0, 1.44), "tail.1")]
    # Legs (Stage 5 stroking: paddling on his back): one bone per leg at its top, off root so the
    # feet stay planted when the body leans. F/H front/hind, L/R the pet's own left/right.
    + [rig.Bone(f"leg.{'F' if sx > 0 else 'H'}{'L' if sy > 0 else 'R'}", (0.52 * sx, 0.40 * sy, 0.44), "root")
       for sx in (1, -1) for sy in (1, -1)],
    [(r"Body|Belly|Chest|Tummy|TummyRim", "body"),
     (r"Leg\+1\+1", "leg.FL"), (r"Leg\+1-1", "leg.FR"), (r"Leg-1\+1", "leg.HL"), (r"Leg-1-1", "leg.HR"),
     (r"Tail0", "tail.0"), (r"Tail1", "tail.1"), (r"Tail[23]", "tail.2"),
     (r"(Inner)?Ear\.L", "ear.L"), (r"(Inner)?Ear\.R", "ear.R"),
     (r".*", "head")])  # the rest is face: head, mask, eyes, lids, snout, mouth...

tk.standard_outputs(OUT, "husky")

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
rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby", frames, {"blink": {"Blink": 1.0}},
                  anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS)  # ~0.8 of the egg (136 px): it fitted inside
rig.pose(arm, keys={"Breathe": 0.0})

# --- baby eat (Stage 5 feeding): boisterous and messy. Two bites a loop (4 frames, ~0.5 s each,
# Tuning.h's kHuskyEating gulp): dive in, root about, toss the head up (kibble flies out: the
# device spawns the spills on the "toss" frames), dive again; tail going like mad, bum in the air.
# The bowl is built only now, after the idle frames, and rendered from the same fitted camera.
BOWL_AT = (1.84, -0.10, 0.0)  # under the snout when the head is down; clear of both front paws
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
    }, {"Blink": 1.0, "Breathe": push, "Tummy": 0.0},  # (keys are global: the belly frames' settle sets Tummy)
        {"body": (0.03, 0, 0.06 + 0.03 * push)}))    # ...lifted, so the rump doesn't sink)

# On his back (redone 2026-12-01: the first pass tumbled at 30 degrees with the face upside down and
# the paws in one white clump). Lying flat along the floor, turned side-on so the whole tummy faces
# us (the Tummy key brings out its pink patch and ink rim), the big head stays upright and turned to
# the camera while the body rolls under it (a counter-rotation, rig.local_rot), eyes shut, tongue
# out. Front paws curled at his chest beside the head, hind paws up at the tail end: two pairs at
# either end of the tummy, leaving it clear. Picked by eye from rendered variants.
BELLY = (-135, 35)            # root roll (onto his back, away from us), then yaw (side-on to the camera)
HEAD_BELLY = (0, -12, -10)    # the head's world roll, pitch, yaw: upright, chin up a touch, toward us
HEAD_FWD = 0.20               # and slid forward off his chest, to make room for the front paws
TAIL_BELLY = (0, -95)         # the tail's world roll and pitch: out behind him along the floor
LEGS_BELLY = {"leg.FL": (-130, -35), "leg.FR": (-120, -40), "leg.HL": (-200, -10), "leg.HR": (-215, -45)}
# Where each paw goes, as a shift in screen terms (right, toward the camera, up): placed, since a
# leg's ball sits so close to its pivot that turning it barely moves the paw.
_cam = tk.Vector((CAM[0] - TARGET[0], CAM[1] - TARGET[1], 0)).normalized()
TO_CAM, SCREEN_R = _cam, tk.Vector((-_cam.y, _cam.x, 0))
PAWS = {"leg.FL": (0.0, 0.05, 0.0), "leg.FR": (0.0, 0.45, -0.10),
        "leg.HL": (-0.20, -0.10, 0.20), "leg.HR": (-0.10, 0.05, 0.03)}
PEDAL = {"leg.FL": 0.0, "leg.FR": 0.5, "leg.HL": 0.25, "leg.HR": 0.75}  # phases: paddling, pairs alternate


def screen(r, c, z):
    return SCREEN_R * r + TO_CAM * c + tk.Vector((0, 0, z))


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
                                          yaw))}
    loc = {"head": rig.local_shift(root, tk.Euler((0, 0, math.radians(yaw))).to_matrix() @ tk.Vector((HEAD_FWD * k, 0, 0)))}
    for b, (r, p) in LEGS_BELLY.items():
        full = rig.local_rot((BELLY[0], 0, BELLY[1]), (r, p, BELLY[1]))  # the leg's turn off his body
        rot[b] = tuple(a * k for a in full)
        ph = 2.0 * math.pi * (2.0 * t - PEDAL[b])
        paw = screen(*PAWS[b]) + screen(0.05 * wriggle * math.cos(ph), 0, 0.05 * wriggle * math.sin(ph))
        loc[b] = tuple((tk.Vector((0, 0, -0.16)) + tk.Vector(rig.local_shift(root, paw))) * k)  # out of the fluff, to its place
    return rot, loc


def settled(rot, keys, loc):  # on the floor, his back under the shadow (the body's lowest points at x = 0)
    return rig.settle(arm, rot, keys, loc, x=0.0, x_bones={"body"})


# (how far over, Tummy, Blink): eyes shut and tummy out as he goes over
ROLL = [(0.12, 0.0, 0.0), (0.42, 0.35, 0.0), (0.75, 0.8, 1.0), (1.0, 1.0, 1.0)]
for i, (k, tummy, shut) in enumerate(ROLL):
    rot, loc = belly_pose(0.0, k, wriggle=0.0)
    keys = {"Breathe": 0.0, "Blink": shut, "Tummy": tummy}
    stroke.append((f"roll{i}", rot, keys, settled(rot, keys, loc)))
for i in range(N):  # belly up: 8 frames at 8 fps
    t = i / N
    rot, loc = belly_pose(t)
    keys = {"Breathe": rig.breath(t), "Blink": 1.0, "Tummy": 1.0}
    stroke.append((f"belly{i}", rot, keys, settled(rot, keys, loc)))
stroke_anchor = rig.render_frames(arm, os.path.join(OUT, "baby"), "husky_baby_stroke", stroke, {},
                                  anchor_world=(TARGET[0], 0, 0), height_px=108, fps=FPS)
if max(abs(a - b) for a, b in zip(stroke_anchor, eat_anchor)) > 0.01:
    raise RuntimeError(f"stroke frames' anchor {stroke_anchor} != the idle/eat anchor {eat_anchor}")
rig.pose(arm, keys={"Breathe": 0.0, "Blink": 0.0, "Tummy": 0.0})
# The head's on-screen box in idle0 (head, ears, snout: the parts on the head and ear bones), for
# telling a head pat from a body rub: a render of just those parts from the frames' camera.
(hx0, hy0, hx1, hy1), _ = rig.measure_box(arm, {"head", "ear.L", "ear.R"}, frames[0][1], frames[0][2],
                                          (TARGET[0], 0, 0), 108, os.path.join(OUT, "baby"),
                                          expect_anchor=stroke_anchor)
rig.pose(arm, keys={"Breathe": 0.0})
stroke_json = os.path.join(OUT, "baby", "husky_baby_stroke_frames.json")
with open(stroke_json) as f:
    spec = json.load(f)
spec["loops"] = {"pat": {"frames": N, "fps": FPS}, "roll": {"frames": len(ROLL), "fps": 12},
                 "belly": {"frames": N, "fps": FPS}}
spec["points"] = {"headbox0": [hx0, hy0], "headbox1": [hx1, hy1]}  # top-left, bottom-right (exclusive)
with open(stroke_json, "w") as f:
    json.dump(spec, f, indent=2)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "husky.blend"))
print("DONE ->", OUT)
