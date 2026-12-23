"""Home concepts for the sausage dog (cheeky; cosy and warm). Concept renders for the builder
to react to, not final art.

Run from the project root, after art/models/egg_sausage_dog.py (for the contact sheet):
    blender --background --factory-startup --python art/homes/sausage_dog_homes.py

Outputs in art/homes/renders/sausage_dog/:
    <concept>.png / .json        320x240 background; egg ground point and egg-shadow colour
    sausage_dog_homes_sheet(_x2).png   those concepts with the stage-0 egg in place
    tartan_dusk_{day,night}.png        the chosen home (opaque), day and night
    tartan_dusk_frame_{day,night}.png  window frame + glazing bars only (in front of weather)
    tartan_dusk.json                   egg ground point, frame files, glass rect
    tartan_dusk_daynight_sheet(_x2).png  review: day/night with the egg, overlays on magenta

Room coordinates (lib/home.py): x = screen-right, y = away from the camera, z = up; the egg
stands at the origin. The back wall is at y = 2; keep wall props below z = 1.85 (calm top strip)
and leave x > 1.2 at the front clear (the thermometer).
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from lib import home as hm  # noqa: E402

INK = (0.52, 0.38, 0.32)  # lighter than the pet's ink, so the set recedes


def shade(c, k=0.80):
    return tuple(round(x * k, 4) for x in c)


def floorboards(name, base):
    return hm.pattern(name, base, [("Y", 0.38, 0.09, shade(base, 0.86))], lit=False)


def cosy_corner():
    """Peach wall with a panelled lower half, honey floorboards, a knitted ring cushion, a food
    bowl, and a framed portrait of... a sausage."""
    ink = hm.tk.ink("BG_ink", INK)
    floor = (0.85, 0.68, 0.50)
    hm.room_shell(hm.flat("Wall", (0.95, 0.83, 0.72)), floorboards("Floor", floor))
    hm.quad("Wainscot", [(-6, 1.99, 0), (6, 1.99, 0), (6, 1.99, 0.62), (-6, 1.99, 0.62)],
            hm.pattern("Wainscot", (0.90, 0.75, 0.63), [("X", 0.55, 0.07, (0.84, 0.69, 0.57))], lit=False))
    hm.box("Rail", (0, 1.97, 0.64), (12, 0.06, 0.06), hm.flat("Rail", (0.80, 0.62, 0.50)), bevel=0.0)
    hm.box("Skirting", (0, 1.96, 0.06), (12, 0.08, 0.12), hm.flat("Skirt", (0.80, 0.62, 0.50)), bevel=0.0)
    # The cheeky portrait: a sausage, framed like an ancestor.
    hm.box("Frame", (-1.45, 1.94, 1.28), (0.78, 0.06, 0.58), hm.toon("Frame", (0.70, 0.50, 0.36)), ink)
    hm.box("Canvas", (-1.45, 1.90, 1.28), (0.60, 0.02, 0.42), hm.flat("Canvas", (0.97, 0.92, 0.80)), bevel=0.0)
    hm.blob("Sausage", (-1.45, 1.86, 1.27), (0.22, 0.07, 0.07), hm.toon("Sausage", (0.78, 0.46, 0.38)), ink,
            width=0.02, blunt=0.6)
    # Food bowl, front left.
    hm.disc("BowlShadow", (-1.45, -0.15, 0.003), (0.36, 0.26), hm.flat("BowlSh", shade(floor)))
    hm.cylinder("Bowl", (-1.45, -0.15, 0.09), 0.27, 0.18, hm.toon("Bowl", (0.74, 0.44, 0.40)), ink, scale=(1, 1))
    hm.cylinder("Kibble", (-1.45, -0.15, 0.16), 0.21, 0.06, hm.toon("Kibble", (0.62, 0.42, 0.28)))
    # Knitted ring cushion round the egg (sage, so the caramel egg pops).
    hm.disc("NestShadow", (0, 0, 0.002), (0.98, 0.78), hm.flat("NestSh", shade(floor)))
    hm.torus("Nest", (0, 0, 0.12), 0.70, 0.20, hm.pattern("Knit", (0.66, 0.74, 0.60),
             [("Z", 0.07, 0.35, (0.60, 0.68, 0.54))]), ink, squash=0.75, scale=(1.2, 1.0))
    return shade(floor)


def mushroom_lamp(t, at, cap_day, ink):
    """A little mushroom night-light: unlit by day, glowing amber at night."""
    x, y = at
    stem = (0.95, 0.92, 0.86)
    hm.cylinder("LampStem", (x, y, 0.10), 0.06, 0.20, hm.toon("LampStem", stem if t == "day" else hm.lamplit(stem)),
                ink, width=0.02)
    cap = hm.flat("LampCap", (1.0, 0.86, 0.58)) if t == "night" else hm.toon("LampCap", cap_day)
    hm.blob("LampCap", (x, y, 0.20), (0.20, 0.20, 0.16), cap, ink, width=0.02, clip_below=0.0)


def tartan(t):
    """Ochre striped wallpaper, a window, a rumpled tartan blanket rolled into a nest ring and a
    suspiciously chewed slipper. Day: pale sky with a soft sun, a cloud and a green hill. Night:
    moonlit blue room, a crescent moon and stars outside, a mushroom night-light pooling soft
    warm light round the nest."""
    day = t == "day"
    N = (lambda c: c) if day else hm.night
    L = (lambda c: c) if day else hm.lamplit
    ink = hm.tk.ink("BG_ink", INK if day else hm.night(INK, 0.5))
    floor = (0.74, 0.57, 0.45)
    hm.room_shell(hm.pattern("Wall", N((0.90, 0.78, 0.56)), [("X", 0.50, 0.5, N((0.86, 0.73, 0.51)))], lit=False),
                  floorboards("Floor", N(floor)))
    hm.box("Skirting", (0, 1.96, 0.07), (12, 0.08, 0.14), hm.flat("Skirt", N((0.66, 0.48, 0.38))), bevel=0.0)
    # Window, upper left: frame ring and bars in front of the glass (the frame overlay).
    # As big as the husky's and in the same place (husky_homes.py: 1.38 x 1.15), seen side by side.
    S = 1.643  # window scale; everything in it scales with it
    wx, wz, ww, wh = -1.66, 1.22, 0.84 * S, 0.70 * S
    frame, glass = hm.window(wx, wz, ww, wh, hm.toon("WinFrame", N((0.92, 0.88, 0.80))), ink)
    gy = hm.GLASS_Y
    x0, z0, z1 = wx - ww / 2, wz - wh / 2, wz + wh / 2
    hill_pts = [(x0, gy - 0.012, z0)] + [
        (x0 + ww * i / 16, gy - 0.012, z0 + S * (0.10 + 0.08 * math.sin(math.pi * i / 16 * 1.4))) for i in range(17)
    ] + [(x0 + ww, gy - 0.012, z0)]
    if day:
        hm.glass_panel(glass, hm.flat("Sky", (0.72, 0.85, 0.96)))
        low = z0 + 0.24 * S
        hm.quad("SkyLow", [(x0, gy - 0.003, z0), (x0 + ww, gy - 0.003, z0), (x0 + ww, gy - 0.003, low),
                           (x0, gy - 0.003, low)], hm.flat("SkyLow", (0.83, 0.91, 0.98)))
        hm.wall_disc("Sun", (wx + 0.24 * S, gy - 0.006, z1 - 0.15 * S), (0.10 * S, 0.10 * S),
                     hm.flat("Sun", (1.0, 0.93, 0.66)))
        cloud = hm.flat("Cloud", (0.98, 0.99, 1.0))
        for i, (cx, cz, r) in enumerate(((-0.20, 0.10, 0.08), (-0.10, 0.13, 0.10), (0.01, 0.10, 0.08))):
            hm.wall_disc(f"Cloud{i}", (wx + cx * S, gy - 0.009, wz + cz * S), (r * 1.3 * S, r * S), cloud)
        hm.quad("Hill", hill_pts, hm.flat("Hill", (0.66, 0.78, 0.58)))
    else:
        hm.glass_panel(glass, hm.flat("Sky", (0.18, 0.22, 0.40)))
        hm.wall_disc("Moon", (wx + 0.18 * S, gy - 0.006, wz + 0.16 * S), (0.11 * S, 0.11 * S),
                     hm.flat("Moon", (1.0, 0.96, 0.80)))
        hm.wall_disc("MoonBite", (wx + 0.23 * S, gy - 0.009, wz + 0.19 * S), (0.10 * S, 0.10 * S),
                     hm.flat("Sky2", (0.18, 0.22, 0.40)))
        star = hm.flat("Star", (0.96, 0.94, 0.82))
        for i, (sx, sz) in enumerate(((-0.28, 0.24), (-0.13, -0.09), (0.30, -0.10), (-0.15, 0.10))):
            hm.wall_disc(f"Star{i}", (wx + sx * S, gy - 0.006, wz + sz * S), (0.03, 0.03), star, segs=12)
        hm.quad("Hill", hill_pts, hm.flat("Hill", (0.20, 0.28, 0.36)))
    hm.box("Sill", (wx, 1.88, z0 - 0.12), (ww + 0.30, 0.14, 0.06), hm.toon("Sill", N((0.88, 0.82, 0.74))), ink)
    if not day:
        hm.lamp_pool(floor, floorboards)
    # The chewed slipper.
    hm.disc("SlipShadow", (-1.35, -0.35, 0.006), (0.32, 0.16), hm.flat("SlipSh", shade(N(floor))))
    hm.blob("Slipper", (-1.35, -0.35, 0.07), (0.28, 0.13, 0.08), hm.toon("Slipper", N((0.56, 0.62, 0.74))), ink,
            yaw=0.35, blunt=0.8)
    hm.blob("SlipPom", (-1.08, -0.25, 0.13), (0.07, 0.07, 0.07), hm.toon("Pom", N((0.95, 0.93, 0.90))), ink,
            width=0.02)
    mushroom_lamp(t, (-0.95, 0.85), (0.86, 0.46, 0.42), ink)
    # One tartan bed (lamplit at night): a cushion inside a rolled ring of the same cloth. A loose
    # blanket spread under it read as two things, a blanket and a bed.
    red, green, cream = (0.70, 0.36, 0.33), (0.42, 0.46, 0.38), (0.94, 0.84, 0.66)
    hm.disc("BedShadow", (0, 0, 0.004), (1.05, 0.80), hm.flat("BedSh", L(shade(N(floor)))))
    hm.blob("Cushion", (0, 0, 0.04), (0.80, 0.62, 0.06), hm.pattern("Tartan", L(red), [
        ("X", 0.30, 0.34, L(green)), ("Y", 0.30, 0.34, L(green)), ("X", 0.30, 0.07, L(cream)),
    ]), ink)
    # The roll: its front rises ~8-10 px over the egg's base (the nest-front overlay).
    before = {o.name for o in hm.bpy.data.objects}
    hm.torus("Roll", (0, 0, 0.14), 0.70, 0.16, hm.pattern("TartanRoll", L((0.66, 0.34, 0.31)), [
        ("X", 0.30, 0.34, L((0.40, 0.44, 0.36))), ("Y", 0.30, 0.34, L((0.40, 0.44, 0.36))),
        ("Y", 0.30, 0.07, L(cream))]), ink, squash=0.80, scale=(1.2, 1.0))
    nest = [o for o in hm.bpy.data.objects if o.name not in before]
    return frame, glass, nest


def biscuit_stash():
    """Terracotta wall, a shelf with the biscuit jar (one biscuit escaping), a round rug and a
    fleecy oval dog bed."""
    ink = hm.tk.ink("BG_ink", INK)
    floor = (0.82, 0.72, 0.62)
    hm.room_shell(hm.flat("Wall", (0.90, 0.68, 0.58)), floorboards("Floor", floor))
    hm.box("Skirting", (0, 1.96, 0.07), (12, 0.08, 0.14), hm.flat("Skirt", (0.78, 0.55, 0.46)), bevel=0.0)
    # Shelf and jar, upper left.
    hm.box("Shelf", (-1.40, 1.80, 0.95), (1.10, 0.36, 0.07), hm.toon("Shelf", (0.72, 0.52, 0.38)), ink)
    hm.cylinder("Jar", (-1.55, 1.80, 1.19), 0.17, 0.40, hm.toon("Jar", (0.86, 0.90, 0.88)), ink)
    hm.cylinder("Lid", (-1.55, 1.80, 1.42), 0.18, 0.07, hm.toon("Lid", (0.80, 0.42, 0.38)), ink)
    hm.blob("Biscuit", (-1.10, 1.78, 1.03), (0.13, 0.05, 0.04), hm.toon("Biscuit", (0.86, 0.66, 0.42)), ink,
            width=0.02, blunt=0.7)
    hm.box("Book", (-0.95, 1.80, 1.10), (0.10, 0.26, 0.24), hm.toon("Book", (0.56, 0.62, 0.56)), ink)
    # Round rug.
    hm.disc("Rug", (0, 0.1, 0.002), (1.60, 1.05), hm.flat("Rug", (0.92, 0.78, 0.72)))
    hm.disc("RugIn", (0, 0.1, 0.004), (1.40, 0.90), hm.flat("RugIn", (0.95, 0.85, 0.79)))
    # Fleecy bed.
    hm.disc("BedShadow", (0, 0, 0.006), (1.05, 0.80), hm.flat("BedSh", shade((0.95, 0.85, 0.79))))
    hm.blob("Cushion", (0, 0, 0.03), (0.80, 0.58, 0.05), hm.toon("Cushion", (0.80, 0.56, 0.58)))
    hm.torus("Bed", (0, 0, 0.16), 0.74, 0.24, hm.toon("Fleece", (0.88, 0.80, 0.70)), ink, squash=0.8,
             scale=(1.25, 1.0))
    return shade((0.95, 0.85, 0.79))


hm.run("sausage_dog", [("cosy_corner", cosy_corner), ("biscuit_stash", biscuit_stash)])
# The builder's pick: day and night versions plus frame overlays (keeps the concept's name).
hm.run_window_home("sausage_dog", "tartan_dusk", tartan, bed=("BedShadow", "Cushion", "Roll"))  # no bed while awake
