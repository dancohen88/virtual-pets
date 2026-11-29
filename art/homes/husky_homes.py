"""Home concepts for the husky (boisterous; fresh and snowy). Concept renders for the builder to
react to, not final art.

Run from the project root, after art/models/egg_husky.py (for the contact sheet):
    blender --background --factory-startup --python art/homes/husky_homes.py

Outputs in art/homes/renders/husky/ (same set as sausage_dog_homes.py; the chosen home is\nsnowy_window, with _day/_night backgrounds, _frame_day/_frame_night overlays and a glass rect).

The husky's egg is white, so nothing directly behind it may be white: floors and nests are
mid-tone blues, teals and greys (figure-ground contrast).
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import home as hm  # noqa: E402

INK = (0.38, 0.44, 0.56)  # lighter and cooler than the pet's ink


def shade(c, k=0.80):
    return tuple(round(x * k, 4) for x in c)


def floorboards(name, base):
    return hm.pattern(name, base, [("Y", 0.38, 0.09, shade(base, 0.86))], lit=False)


def snowflakes(x0, x1, z0, z1, y, n, seed, r=0.035, color=(0.98, 0.99, 1.0)):
    rnd = random.Random(seed)
    m = hm.flat(f"Snow{seed}", color)
    for i in range(n):
        hm.wall_disc(f"Flake{seed}.{i}", (rnd.uniform(x0, x1), y, rnd.uniform(z0, z1)), (r, r), m, segs=12)


def hill(name, x0, x1, y, z0, peak, mat, n=24):
    """A snowy hill clipped to [x0, x1]: flat bottom at z0, a rounded top rising by `peak`."""
    pts = [(x0, y, z0)]
    for i in range(n + 1):
        t = i / n
        pts.append((x0 + (x1 - x0) * t, y, z0 + peak * math.sin(math.pi * t) ** 0.7))
    pts.append((x1, y, z0))
    hm.quad(name, pts, mat)


def pine(name, x, y, z, h, w, mat):
    hm.quad(name, [(x - w / 2, y, z), (x + w / 2, y, z), (x, y, z + h)], mat)


def mushroom_lamp(t, at, cap_day, ink):
    """A little mushroom night-light: unlit by day, glowing amber at night."""
    x, y = at
    stem = (0.95, 0.94, 0.92)
    hm.cylinder("LampStem", (x, y, 0.10), 0.06, 0.20, hm.toon("LampStem", stem if t == "day" else hm.lamplit(stem)),
                ink, width=0.02)
    cap = hm.flat("LampCap", (1.0, 0.86, 0.58)) if t == "night" else hm.toon("LampCap", cap_day)
    hm.blob("LampCap", (x, y, 0.20), (0.20, 0.20, 0.16), cap, ink, width=0.02, clip_below=0.0)


def snowy_window(t):
    """Cool blue room, a big window onto snowy hills and pines, a chunky teal knitted ring and a
    well-chewed rope toy. Night: dark blue snowy night outside, moonlit room, a mushroom
    night-light pooling soft warm light round the nest. The panes hold no snowflakes: the device
    draws falling snow behind the glazing bars."""
    day = t == "day"
    N = (lambda c: c) if day else hm.night
    L = (lambda c: c) if day else hm.lamplit
    ink = hm.tk.ink("BG_ink", INK if day else hm.night(INK, 0.5))
    floor = (0.74, 0.70, 0.68)
    hm.room_shell(hm.flat("Wall", N((0.80, 0.86, 0.91))), floorboards("Floor", N(floor)))
    # Window, left of the egg (top kept below the calm strip, right edge clear of the egg).
    S = 1.25  # window scale (device feedback: a little bigger); everything in it scales with it
    wx, wz, ww, wh = -1.66, 1.22, 1.10 * S, 0.92 * S
    x0, x1, zb = wx - ww / 2, wx + ww / 2, wz - wh / 2
    # Panelling and dado rail stop at the window, so the rail never crosses the glass.
    wain = hm.pattern("Wainscot", N((0.71, 0.78, 0.85)), [("X", 0.55, 0.07, N((0.66, 0.73, 0.80)))], lit=False)
    hm.quad("Wainscot", [(-6, 1.99, 0), (6, 1.99, 0), (6, 1.99, 0.62), (-6, 1.99, 0.62)], wain)
    rail = hm.flat("Rail", N((0.92, 0.94, 0.96)))
    left, right = x0 - 0.08, x1 + 0.08
    hm.box("RailL", ((-6 + left) / 2, 1.97, 0.64), (left + 6, 0.06, 0.06), rail, bevel=0.0)
    hm.box("RailR", ((right + 6) / 2, 1.97, 0.64), (6 - right, 0.06, 0.06), rail, bevel=0.0)
    frame, glass = hm.window(wx, wz, ww, wh, hm.toon("WinFrame", N((0.94, 0.95, 0.97))), ink,
                             bars=((0.0, None), (None, 0.08 * S)))
    gy = hm.GLASS_Y
    sky, hill_a, hill_b, tree = (((0.66, 0.78, 0.92), (0.92, 0.95, 0.99), (0.86, 0.91, 0.97), (0.44, 0.58, 0.64))
                                 if day else
                                 ((0.14, 0.18, 0.34), (0.42, 0.50, 0.68), (0.35, 0.43, 0.61), (0.15, 0.22, 0.32)))
    hm.glass_panel(glass, hm.flat("Sky", sky))
    if not day:
        hm.wall_disc("Moon", (wx + 0.30 * S, gy - 0.004, wz + 0.28 * S), (0.09 * S, 0.09 * S),
                     hm.flat("Moon", (0.94, 0.95, 0.86)))
        star = hm.flat("Star", (0.88, 0.90, 0.98))
        for i, (sx, sz) in enumerate(((-0.36, 0.30), (-0.12, 0.20), (0.14, 0.34))):
            hm.wall_disc(f"Star{i}", (wx + sx * S, gy - 0.004, wz + sz * S), (0.028, 0.028), star, segs=12)
    hill("HillA", x0, wx + 0.15 * S, gy - 0.008, zb, 0.36 * S, hm.flat("Hill", hill_a))
    hill("HillB", wx - 0.20 * S, x1, gy - 0.010, zb, 0.26 * S, hm.flat("HillB", hill_b))
    pm = hm.flat("Pine", tree)
    pine("PineA", wx - 0.15 * S, gy - 0.013, zb + 0.14 * S, 0.42 * S, 0.22 * S, pm)
    pine("PineB", wx + 0.05 * S, gy - 0.014, zb + 0.10 * S, 0.32 * S, 0.17 * S, pm)
    hm.box("Sill", (wx, 1.88, zb - 0.12), (ww + 0.30, 0.14, 0.06), hm.toon("Sill", N((0.94, 0.95, 0.97))), ink)
    if not day:
        hm.lamp_pool(floor, floorboards)
    # Rope toy, front left: striped rope with two knots.
    hm.disc("RopeShadow", (-1.35, -0.30, 0.006), (0.46, 0.15), hm.flat("RopeSh", shade(N(floor))))
    hm.blob("Rope", (-1.35, -0.30, 0.07), (0.34, 0.06, 0.06), hm.pattern("Rope", L((0.92, 0.88, 0.80)),
            [("X", 0.12, 0.5, L((0.80, 0.42, 0.40)))]), ink, yaw=-0.25, width=0.02)
    knot = hm.toon("Knot", L((0.80, 0.42, 0.40)))
    for side in (-1, 1):
        x = -1.35 + side * 0.34 * math.cos(0.25)
        y = -0.30 - side * 0.34 * math.sin(0.25)
        hm.blob(f"Knot{side}", (x, y, 0.08), (0.09, 0.09, 0.08), knot, ink, width=0.02)
    mushroom_lamp(t, (-1.30, 0.95), (0.52, 0.66, 0.84), ink)
    # Chunky knitted ring round the egg (lamplit at night); its front rises ~10 px over the egg's
    # base (the nest-front overlay).
    hm.disc("NestShadow", (0, 0, 0.006), (1.00, 0.80), hm.flat("NestSh", shade(L(N(floor)) if not day else floor)))
    before = {o.name for o in hm.bpy.data.objects}
    hm.torus("Nest", (0, 0, 0.13), 0.72, 0.22, hm.pattern("Knit", L((0.46, 0.64, 0.68)),
             [("Z", 0.07, 0.35, L((0.41, 0.58, 0.62)))]), ink, squash=0.75, scale=(1.2, 1.0))
    nest = [o for o in hm.bpy.data.objects if o.name not in before]
    return frame, glass, nest


def igloo():
    """Inside a snow-block igloo: block courses on the wall, an arched doorway onto the night
    with a star, and a grey fur rug."""
    ink = hm.tk.ink("BG_ink", INK)
    floor = (0.70, 0.80, 0.88)
    hm.room_shell(hm.bricks("Blocks", (0.88, 0.92, 0.96), (0.74, 0.82, 0.90), size=(0.95, 0.42)), hm.pattern("Ice", floor, [("Y", 0.9, 0.04, shade(floor, 0.92))], lit=False))
    # Smooth snow above the blocks: keeps the top strip (meter icons) calm.
    hm.quad("Dome", [(-6, 1.995, 1.80), (6, 1.995, 1.80), (6, 1.995, 4), (-6, 1.995, 4)],
            hm.flat("Dome", (0.90, 0.94, 0.97)))
    # Arched doorway, left.
    dx, dw, dh = -1.45, 0.80, 0.80
    night = hm.flat("Night", (0.30, 0.38, 0.56))
    hm.quad("Door", [(dx - dw / 2, 1.99, 0), (dx + dw / 2, 1.99, 0), (dx + dw / 2, 1.99, dh),
                     (dx - dw / 2, 1.99, dh)], night)
    hm.wall_disc("Arch", (dx, 1.99, dh), (dw / 2, dw / 2), night)
    hm.quad("DoorSnow", [(dx - dw / 2, 1.985, 0), (dx + dw / 2, 1.985, 0), (dx + dw / 2, 1.985, 0.22),
                         (dx - dw / 2, 1.985, 0.16)], hm.flat("DoorSnow", (0.84, 0.90, 0.96)))
    hm.wall_disc("Star", (dx + 0.14, 1.98, dh + 0.12), (0.045, 0.045), hm.flat("Star", (1.0, 0.94, 0.70)), segs=12)
    hm.wall_disc("Star2", (dx - 0.18, 1.98, dh - 0.05), (0.03, 0.03), hm.flat("Star2", (0.92, 0.94, 1.0)), segs=12)
    # A snowball stash, front left: boisterous ammunition.
    snow = hm.toon("Snowball", (0.90, 0.94, 0.98))
    for i, (x, y, r) in enumerate(((-1.55, -0.25, 0.12), (-1.30, -0.35, 0.11), (-1.43, -0.30, 0.11))):
        z = r if i < 2 else r + 0.17
        hm.blob(f"Ball{i}", (x, y, z), (r, r, r), snow, ink, width=0.02)
    hm.disc("BallsShadow", (-1.42, -0.30, 0.003), (0.36, 0.16), hm.flat("BallSh", shade(floor)))
    # Fur rug.
    hm.blob("Rug", (0, -0.05, 0.02), (1.30, 0.90, 0.07), hm.pattern("Fur", (0.62, 0.64, 0.70),
            [("X", 0.22, 0.18, (0.56, 0.58, 0.64))]), ink)
    return shade((0.62, 0.64, 0.70), 0.72)


def snow_yard():
    """Outdoors on a snow day: a kennel with a snowy roof, mid-blue shaded snow (so the white egg
    still pops), a striped woolly blanket and a tennis ball."""
    ink = hm.tk.ink("BG_ink", INK)
    ground = (0.78, 0.85, 0.93)
    hm.room_shell(hm.flat("Sky", (0.83, 0.90, 0.97)), hm.flat("Snow", ground), wall_y=4.0, height=6.0)
    hm.wall_disc("HillFar", (-2.6, 3.99, 0.0), (2.4, 0.55), hm.flat("HillFar", (0.88, 0.93, 0.98)))
    hm.wall_disc("HillNear", (1.5, 3.98, 0.0), (2.8, 0.42), hm.flat("HillNear", (0.84, 0.90, 0.96)))
    snowflakes(-2.8, -0.9, 0.9, 1.75, 3.9, 9, seed=7, r=0.045, color=(1.0, 1.0, 1.0))
    # Kennel, back left.
    kx, ky = -1.75, 1.2
    wood = hm.toon("Kennel", (0.66, 0.42, 0.36))
    hm.disc("KennelShadow", (kx, ky, 0.003), (0.62, 0.55), hm.flat("KenSh", shade(ground)))
    hm.box("KennelBody", (kx, ky, 0.40), (0.90, 0.80, 0.80), wood, ink)
    roof = hm.toon("Roof", (0.92, 0.95, 0.99))
    for side in (-1, 1):
        # Build flat, tilt about the depth axis, then turn to the room (XYZ Euler: Z applies last).
        r = hm.box(f"Roof{side}", (kx + side * 0.24, ky, 0.93), (0.60, 0.95, 0.10), roof)
        r.rotation_euler = (0, side * 0.62, hm.ROOM.yaw)
        hm.bpy.context.view_layer.update()
        hm.outline(r, ink)
    hm.wall_disc("KennelDoor", (kx + 0.0, ky - 0.41, 0.30), (0.20, 0.24), hm.flat("KDoor", (0.30, 0.24, 0.26)))
    # Tennis ball, front left.
    hm.disc("BallShadow", (-1.20, -0.45, 0.003), (0.16, 0.08), hm.flat("BallSh", shade(ground)))
    hm.blob("Ball", (-1.20, -0.45, 0.11), (0.11, 0.11, 0.11), hm.toon("Ball", (0.84, 0.90, 0.40)), ink, width=0.02)
    # Striped woolly blanket on the snow.
    hm.blob("Blanket", (0, -0.05, 0.02), (1.30, 0.92, 0.07), hm.pattern("Wool", (0.44, 0.56, 0.74), [
        ("X", 0.40, 0.25, (0.80, 0.44, 0.42)), ("X", 0.40, 0.08, (0.95, 0.93, 0.88))]), ink, yaw=-0.1)
    return shade((0.44, 0.56, 0.74), 0.72)


hm.run("husky", [("igloo", igloo), ("snow_yard", snow_yard)])
# The builder's pick: day and night versions plus frame overlays.
hm.run_window_home("husky", "snowy_window", snowy_window, bed=("NestShadow", "Nest"))  # no bed while awake
