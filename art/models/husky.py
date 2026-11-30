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
     rig.Bone("tail.2", (-1.00, 0, 1.44), "tail.1")],
    [(r"Body|Belly|Chest", "body"),
     (r"Leg.*", "root"),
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
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "husky.blend"))
print("DONE ->", OUT)
