"""Home concepts for the husky (boisterous; fresh and snowy). Concept renders for the builder to
react to, not final art.

Run from the project root, after art/models/egg_husky.py (for the contact sheet):
    blender --background --factory-startup --python art/homes/husky_homes.py

Outputs in art/homes/renders/husky/ (same set as sausage_dog_homes.py).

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


def snowy_window():
    """Cool blue room, a big window onto snowy hills and pines, a chunky teal knitted ring and a
    well-chewed rope toy."""
    ink = hm.tk.ink("BG_ink", INK)
    floor = (0.74, 0.70, 0.68)
    hm.room_shell(hm.flat("Wall", (0.80, 0.86, 0.91)), floorboards("Floor", floor))
    hm.quad("Wainscot", [(-6, 1.99, 0), (6, 1.99, 0), (6, 1.99, 0.62), (-6, 1.99, 0.62)],
            hm.pattern("Wainscot", (0.71, 0.78, 0.85), [("X", 0.55, 0.07, (0.66, 0.73, 0.80))], lit=False))
    hm.box("Rail", (0, 1.97, 0.64), (12, 0.06, 0.06), hm.flat("Rail", (0.92, 0.94, 0.96)), bevel=0.0)
    # Window, left of the egg, onto a snowy evening.
    wx, wz, ww, wh = -1.30, 1.18, 1.10, 0.92
    hm.box("WinFrame", (wx, 1.95, wz), (ww + 0.16, 0.06, wh + 0.16), hm.toon("WinFrame", (0.94, 0.95, 0.97)), ink)
    hm.box("Sky", (wx, 1.91, wz), (ww, 0.02, wh), hm.flat("Sky", (0.66, 0.78, 0.92)), bevel=0.0)
    hill_m = hm.flat("Hill", (0.92, 0.95, 0.99))
    x0, x1, zb = wx - ww / 2, wx + ww / 2, wz - wh / 2
    hill("HillA", x0, wx + 0.15, 1.895, zb, 0.36, hill_m)
    hill("HillB", wx - 0.20, x1, 1.893, zb, 0.26, hm.flat("HillB", (0.86, 0.91, 0.97)))
    tree = hm.flat("Pine", (0.44, 0.58, 0.64))
    pine("PineA", wx - 0.15, 1.885, wz - 0.32, 0.42, 0.22, tree)
    pine("PineB", wx + 0.05, 1.884, wz - 0.36, 0.32, 0.17, tree)
    snowflakes(wx - ww / 2 + 0.05, wx + ww / 2 - 0.05, wz - 0.2, wz + wh / 2 - 0.06, 1.88, 9, seed=3)
    bar = hm.flat("Bar", (0.94, 0.95, 0.97))
    hm.box("BarV", (wx, 1.875, wz), (0.05, 0.02, wh), bar, bevel=0.0)
    hm.box("BarH", (wx, 1.875, wz + 0.08), (ww, 0.02, 0.05), bar, bevel=0.0)
    # Rope toy, front left: striped rope with two knots.
    hm.disc("RopeShadow", (-1.35, -0.30, 0.003), (0.46, 0.15), hm.flat("RopeSh", shade(floor)))
    hm.blob("Rope", (-1.35, -0.30, 0.07), (0.34, 0.06, 0.06), hm.pattern("Rope", (0.92, 0.88, 0.80),
            [("X", 0.12, 0.5, (0.80, 0.42, 0.40))]), ink, yaw=-0.25, width=0.02)
    knot = hm.toon("Knot", (0.80, 0.42, 0.40))
    for side in (-1, 1):
        x = -1.35 + side * 0.34 * math.cos(0.25)
        y = -0.30 - side * 0.34 * math.sin(0.25)
        hm.blob(f"Knot{side}", (x, y, 0.08), (0.09, 0.09, 0.08), knot, ink, width=0.02)
    # Chunky knitted ring round the egg.
    hm.disc("NestShadow", (0, 0, 0.002), (1.00, 0.80), hm.flat("NestSh", shade(floor)))
    hm.torus("Nest", (0, 0, 0.13), 0.72, 0.22, hm.pattern("Knit", (0.46, 0.64, 0.68),
             [("Z", 0.07, 0.35, (0.41, 0.58, 0.62))]), ink, squash=0.75, scale=(1.2, 1.0))
    return shade(floor)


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


hm.run("husky", [("snowy_window", snowy_window), ("igloo", igloo), ("snow_yard", snow_yard)])
