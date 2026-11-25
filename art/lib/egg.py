"""Eggs for the cel-shaded pets: a shell that can split along a jagged crack line, ink crack
strokes that follow the same line, patches that hug the shell, and the frame/render/sheet
pipeline for incubation stages (0-3) and hatch frames. Imported by art/models/egg_*.py.

Techniques used (names worth looking up):
  * cel shading + inverted-hull outlines   - from lib/toon.py
  * folding a sphere into a cap            - the split halves are spheres whose vertices past the
                                             crack line are folded onto it, closing each half
                                             with an inner "lid" drawn in a dark interior colour
  * limited animation                      - 4 hatch key poses, not smooth in-betweens
"""
import json
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

from . import toon as tk


# ---------------------------------------------------------------- shape
class EggShape:
    """A tapered ellipsoid: a unit-sphere point (x, y, z) maps to (x*f*rx, y*f*ry, z*rz) with
    f = 1 - taper*(z+1)/2, so the shape narrows toward the top like an egg."""

    def __init__(self, center, radii, taper):
        self.c, self.r, self.taper = Vector(center), radii, taper

    def map(self, u, scale=1.0):
        f = 1.0 - self.taper * (u.z + 1.0) / 2.0
        return Vector((u.x * f * self.r[0], u.y * f * self.r[1], u.z * self.r[2])) * scale

    @staticmethod
    def unit(theta, z):
        z = max(-1.0, min(1.0, z))
        rho = math.sqrt(max(0.0, 1.0 - z * z))
        return Vector((rho * math.cos(theta), rho * math.sin(theta), z))

    def point(self, theta, z, lift=0.0):
        return self.c + self.map(self.unit(theta, z)) + self.normal(theta, z) * lift

    def frame(self, theta, z):
        """Local (east, north, normal) basis on the surface."""
        e = 1e-3
        p0 = self.map(self.unit(theta, z))
        pe = self.map(self.unit(theta + e, z))
        pn = self.map(self.unit(theta, min(0.999, z + e)))
        east = (pe - p0).normalized()
        north = (pn - p0).normalized()
        n = east.cross(north).normalized()
        if n.dot(p0) < 0:
            n = -n
        north = n.cross(east).normalized()
        return east, north, n

    def normal(self, theta, z):
        return self.frame(theta, z)[2]

    def world_z(self, z):
        return self.c.z + z * self.r[2]


def tri(t):
    """Triangle wave: period 1, range -1..1 (gives the zigzag of the crack line)."""
    t %= 1.0
    return 4.0 * abs(t - 0.5) - 1.0


class Crack:
    """The split line, as unit-sphere height z = c0 + amp * tri(theta * teeth / 2pi + phase)."""

    def __init__(self, c0, amp, teeth, phase=0.0):
        self.c0, self.amp, self.teeth, self.phase = c0, amp, teeth, phase

    def __call__(self, theta):
        return self.c0 + self.amp * tri(theta * self.teeth / (2 * math.pi) + self.phase)

    @property
    def top(self):
        return self.c0 + self.amp

    def corners(self, th0, th1):
        """Zigzag corner angles between th0 and th1 (inclusive ends)."""
        step = math.pi / self.teeth  # half a tooth
        k0 = math.ceil((th0 / step) + self.phase * 2)
        out = [th0]
        k = k0
        while True:
            th = (k / 2.0 - self.phase) * 2 * math.pi / self.teeth
            if th >= th1:
                break
            if th > th0:
                out.append(th)
            k += 1
        out.append(th1)
        return out


# ------------------------------------------------------------- geometry
def created(fn, *args, **kw):
    """Run fn and return the objects it added to the scene (a blob adds its outline shell too)."""
    before = {o.name for o in bpy.data.objects}
    fn(*args, **kw)
    return [o for o in bpy.data.objects if o.name not in before]


def shell(name, E, mat, part="whole", crack=None, interior=None, outline=None, outline_width=0.035,
          inflate=0.0, clip_below=None, clip_above=None, segs=(96, 48), subsurf=2):
    """Egg shell (or a cap of it). part = whole | top | bottom.

    top/bottom fold every vertex past the crack line onto it, closing the half with an inner
    surface that gets the `interior` material (the dark inside of the shell).
    clip_below + inflate make a pattern cap (e.g. the husky's grey crown) on a whole egg;
    clip_below may be a function of theta, so the cap's edge can dip (a widow's peak).
    clip_above is the mirror image: a cap over the bottom of the egg (frost creeping up).
    """
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs[0], v_segments=segs[1], radius=1.0)
    coords, folded = [], []
    for v in bm.verts:
        x, y, z = v.co
        th = math.atan2(y, x)
        mode, c = None, None
        if part == "top":
            mode, c = "below", crack(th)
        elif part == "bottom":
            mode, c = "above", crack(th)
        elif clip_below is not None:
            mode, c = "below", clip_below(th) if callable(clip_below) else clip_below
        elif clip_above is not None:
            mode, c = "above", clip_above(th) if callable(clip_above) else clip_above
        was_folded = False
        if mode == "below" and z < c:
            rho = math.sqrt(max(1e-9, 1.0 - z * z))
            k = math.sqrt(max(0.0, 1.0 - c * c)) * (z + 1.0) / (c + 1.0) / rho
            x, y, z, was_folded = x * k, y * k, c, True
        elif mode == "above" and z > c:
            rho = math.sqrt(max(1e-9, 1.0 - z * z))
            k = math.sqrt(max(0.0, 1.0 - c * c)) * (1.0 - z) / (1.0 - c) / rho
            x, y, z, was_folded = x * k, y * k, c, True
        coords.append(E.map(Vector((x, y, z)), 1.0 + inflate))
        folded.append(was_folded)

    for v, co in zip(bm.verts, coords):
        v.co = co
    bm.normal_update()
    shell_coords = [v.co + v.normal * outline_width for v in bm.verts] if outline is not None else None
    fold_idx = {i for i, f in enumerate(folded) if f}

    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    me.materials.append(mat)
    if interior is not None and part in ("top", "bottom"):
        me.materials.append(interior)
        for p in me.polygons:
            if all(vi in fold_idx for vi in p.vertices):
                p.material_index = 1
    _finish(me, name, E.c, subsurf)

    if shell_coords is not None:
        for v, co in zip(bm.verts, shell_coords):
            v.co = co
        bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
        sme = bpy.data.meshes.new(name + ".Outline")
        bm.to_mesh(sme)
        sme.materials.append(outline)
        sob = _finish(sme, name + ".Outline", E.c, subsurf)
        sob.visible_shadow = False  # an enclosing opaque shell would otherwise shadow the egg
    bm.free()


def _finish(me, name, loc, subsurf):
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(name, me)
    ob.location = loc
    tk.scene().collection.objects.link(ob)
    if subsurf:
        mod = ob.modifiers.new("Subsurf", "SUBSURF")
        mod.levels = 1
        mod.render_levels = subsurf
    return ob


def on_surface_rot(E, theta, z, spin=0.0):
    """Euler rotation putting a blob's local X/Y along the surface (east/north, turned by `spin`)
    and its local Z along the outward normal."""
    east, north, n = E.frame(theta, z)
    m = Matrix((east, north, n)).transposed()
    q = Quaternion(n, spin) @ m.to_quaternion()
    return tuple(q.to_euler("XYZ"))


def patch(name, E, theta, z, radii, mat, spin=0.0, embed=0.55, outline=None, width=0.03):
    """A coloured patch hugging the shell: a flattened blob sunk into the surface so only its
    gently domed top shows, with an ink edge where it meets the shell."""
    n = E.normal(theta, z)
    loc = E.point(theta, z) - n * radii[2] * embed
    tk.blob(name, loc, radii, mat, rot=on_surface_rot(E, theta, z, spin), outline=outline,
            outline_width=width, segs=(32, 16))


def stroke(name, E, pts, mat, radius=0.017, lift=0.01):
    """An ink line drawn on the shell through (theta, z) points (a beveled curve, i.e. a tube)."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = radius
    cu.bevel_resolution = 2
    cu.use_fill_caps = True
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for p, (th, z) in zip(sp.points, pts):
        w = E.point(th, z, lift)
        p.co = (w.x, w.y, w.z, 1.0)
    cu.materials.append(mat)
    ob = bpy.data.objects.new(name, cu)
    ob.visible_shadow = False
    tk.scene().collection.objects.link(ob)
    return ob


def densify(pts, n=4):
    """Insert n-1 points between each pair (keeps long strokes hugging the curved shell)."""
    out = [pts[0]]
    for (a0, b0), (a1, b1) in zip(pts, pts[1:]):
        for i in range(1, n + 1):
            t = i / n
            out.append((a0 + (a1 - a0) * t, b0 + (b1 - b0) * t))
    return out


def seam(crack, th0, th1):
    return densify([(th, crack(th)) for th in crack.corners(th0, th1)])


def branch(crack, theta, length=0.2, drift=0.06, toward=-1):
    """A short side crack leaving the seam at `theta`, heading down (toward=-1) or up (+1)."""
    z = crack(theta)
    return densify([(theta, z), (theta + drift, z + toward * length * 0.55),
                    (theta - drift * 0.4, z + toward * length)], 3)


# ---------------------------------------------------------------- scene
def empty(name, loc, parent=None):
    e = bpy.data.objects.new(name, None)
    e.location = loc
    tk.scene().collection.objects.link(e)
    if parent is not None:
        adopt(e, parent)
    return e


def adopt(child, parent):
    """Parent without moving: the child keeps its world position at the parent's rest pose."""
    bpy.context.view_layer.update()
    child.parent = parent
    child.matrix_parent_inverse = parent.matrix_world.inverted()


class Ctx:
    """What a pet's decorate() and baby() callbacks get: shape, crack line, ink, camera."""

    def __init__(self, E, crack, ink, cam, front):
        self.E, self.crack, self.ink, self.cam, self.front = E, crack, ink, cam, front


# ------------------------------------------------------------- overlays
# Overlays are separate transparent frames, aligned with the whole-egg frames, that the device
# draws on top: frost when the egg is cold, a rosy glow when it is warm. They are rendered with
# the egg itself as a *holdout* (it punches a transparent hole that hides whatever is behind it),
# so only the part of the overlay on the camera side of the shell comes out.

FROST_BODY = (0.70, 0.85, 0.98)   # icy blue: must read on the husky's white shell too
FROST_RIM = (0.93, 0.97, 1.00)    # near-white crystals along the creeping edge
FROST_INK = (0.42, 0.58, 0.80)    # a light blue line, not the black ink: frost isn't solid
WARM_OUTER = (0.96, 0.52, 0.56)   # rose at the rim, where a glow is strongest
WARM_INNER = (0.99, 0.72, 0.70)
WARM_BLUSH = (0.98, 0.62, 0.62)


def frost_edge(level, phase=0.0):
    """Unit-height of the frost's jagged edge round the egg: two zigzags of different tooth
    counts summed, so the crystals look irregular rather than like a crown."""
    base, amp = level
    def edge(th):
        return (base + amp * tri(th * 7 / (2 * math.pi) + phase)
                + amp * 0.55 * tri(th * 17 / (2 * math.pi) + phase * 2.3))
    return edge


def frost_overlay(name, E, level, phase=0.0):
    """A frost cap creeping up from the bottom: a near-white crystal band at the front edge,
    icy blue below it, and a thin light-blue line tracing the edge."""
    edge = frost_edge(level, phase)
    body_edge = lambda th: edge(th) - 0.09  # noqa: E731
    rim_m = tk.toon(name + "_rim", FROST_RIM, shade=(0.84, 0.90, 1.0))
    body_m = tk.toon(name + "_body", FROST_BODY, shade=(0.80, 0.86, 1.0))
    objs = created(shell, name + ".Rim", E, rim_m, clip_above=edge, inflate=0.004)
    objs += created(shell, name + ".Body", E, body_m, clip_above=body_edge, inflate=0.008)
    n = 480
    pts = [(2 * math.pi * i / n, edge(2 * math.pi * i / n)) for i in range(n + 1)]
    objs.append(stroke(name + ".Line", E, pts, tk.flat(name + "_line", FROST_INK), radius=0.014, lift=0.006))
    return objs


def rim_glow_material(name, outer, inner, start=0.50, strong=0.72):
    """Flat two-band glow at the silhouette, transparent in the middle. The band comes from the
    Layer Weight node's Facing output (0 facing the camera, 1 at grazing angles) through a
    constant ColorRamp, so its edges are crisp: no semi-transparency for EEVEE to dither."""
    m, nt, out = tk._material(name)
    lw = nt.nodes.new("ShaderNodeLayerWeight")
    tk.set_input(lw, "Blend", 0.5)
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "CONSTANT"
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.0, (0, 0, 0, 0)
    els[1].position, els[1].color = start, (*tk.srgb_to_linear(inner), 1)
    e = els.new(strong)
    e.color = (*tk.srgb_to_linear(outer), 1)
    emit = nt.nodes.new("ShaderNodeEmission")
    hold = nt.nodes.new("ShaderNodeHoldout")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lw.outputs["Facing"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], emit.inputs["Color"])
    nt.links.new(ramp.outputs["Alpha"], mix.inputs["Fac"])
    nt.links.new(hold.outputs["Holdout"], mix.inputs[1])
    nt.links.new(emit.outputs["Emission"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return m


def warm_overlay(name, E, front):
    """A thin rosy rim light round the silhouette plus two blushing cheeks on the front."""
    m = rim_glow_material(name + "_glow", WARM_OUTER, WARM_INNER)
    # Inflated past the husky's crown cap (0.012) so the glow wraps it, still inside the ink.
    objs = created(shell, name + ".Glow", E, m, inflate=0.02)
    blush = tk.flat(name + "_blush", WARM_BLUSH)
    for side in (1, -1):
        objs += created(patch, f"{name}.Cheek.{side:+d}", E, front + 0.42 * side, -0.04, (0.13, 0.075, 0.05),
                        blush, embed=0.45)
    return objs


def build_egg(cfg):
    """Build the whole egg scene and render every frame + sheets. See egg_sausage_dog.py."""
    tk.clear_scene()
    E = EggShape(cfg["center"], cfg["radii"], cfg["taper"])
    crack = Crack(*cfg["crack"])
    cam = Vector(cfg["cam"])
    front = math.atan2(cam.y, cam.x)  # the shell's side facing the camera
    ink = tk.ink(color=cfg["ink"])
    shell_m = tk.toon(cfg["name"] + "_shell", cfg["shell"])
    inside_m = tk.flat(cfg["name"] + "_inside", cfg["interior"])
    ctx = Ctx(E, crack, ink, cam, front)

    cut_z = E.world_z(crack.c0)
    root = empty("EggRoot", (0, 0, 0))
    lid_e = empty("Lid", (0, 0, cut_z), root)
    baby_e = empty("Baby", (0, 0, cut_z), root)

    g = {}
    g["whole"] = created(shell, "Shell", E, shell_m, outline=ink)
    g["top"] = created(shell, "ShellTop", E, shell_m, part="top", crack=crack, interior=inside_m, outline=ink)
    g["bottom"] = created(shell, "ShellBottom", E, shell_m, part="bottom", crack=crack, interior=inside_m,
                          outline=ink)
    lid_dec, base_dec = cfg["decorate"](ctx)
    g["lid_dec"], g["base_dec"] = lid_dec, base_dec

    # Crack stages build on each other: stage n shows strokes 1..n.
    span = cfg.get("crack_spans", (0.35, 0.95, 1.65))
    g["crack1"] = [stroke("Crack1", E, seam(crack, front - span[0], front + span[0] * 0.6), ink)]
    g["crack2"] = [stroke("Crack2a", E, seam(crack, front - span[1], front - span[0]), ink),
                   stroke("Crack2b", E, seam(crack, front + span[0] * 0.6, front + span[1] * 0.8), ink),
                   stroke("Crack2c", E, branch(crack, front + 0.08, 0.20, toward=-1), ink)]
    g["crack3"] = [stroke("Crack3a", E, seam(crack, front - span[2], front - span[1]), ink),
                   stroke("Crack3b", E, seam(crack, front + span[1] * 0.8, front + span[2]), ink),
                   stroke("Crack3c", E, branch(crack, front - 0.62, 0.24, drift=-0.07, toward=-1), ink),
                   stroke("Crack3d", E, branch(crack, front + 0.55, 0.16, toward=+1), ink)]

    g["baby"] = created(cfg["baby"], ctx, Vector((0, 0, cut_z)))

    frost_levels = cfg.get("frost_levels", ((-0.62, 0.08), (-0.24, 0.11), (0.08, 0.13)))
    for i, lvl in enumerate(frost_levels, start=1):
        g[f"frost{i}"] = frost_overlay(f"Frost{i}", E, lvl, phase=0.13 * i)
    g["warm"] = warm_overlay("Warm", E, front)

    for name in ("whole", "bottom", "base_dec", "crack1", "crack2", "crack3"):
        for o in g[name]:
            adopt(o, root)
    for o in g["top"] + g["lid_dec"]:
        adopt(o, lid_e)
    for o in g["baby"]:
        adopt(o, baby_e)

    sh = cfg["shadow"]
    # The egg is the hero: about 55-60% of the screen height (see "Screen budget" in
    # docs/design.md). Zooming the lens keeps outlines proportional, unlike scaling pixels.
    lens = 60.0 * cfg.get("zoom", 1.20)
    tk.setup_stage(tuple(cam), cfg["target"], key_loc=cfg["key"], shadow=sh, lens=lens)
    shadow_ob = bpy.data.objects["BlobShadow"]
    sc = tk.scene()
    cam_ob = sc.camera

    # Screen-space helpers for the hatch poses: `toward` points at the camera (rotating about it
    # tilts the lid in the picture plane), `right` is screen-right.
    toward = Vector((cam.x, cam.y, 0)).normalized()
    right = (-toward).cross(Vector((0, 0, 1))).normalized()
    up = Vector((0, 0, 1))
    lid_rest = Vector((0, 0, cut_z))
    head_top = cfg.get("head_top", 0.36)
    overlay_names = {"frost1", "frost2", "frost3", "warm"}

    def show_only(objs):
        names = {o.name for o in objs}
        for o in bpy.data.objects:
            if o.type in ("MESH", "CURVE") and o.name != shadow_ob.name:
                o.hide_render = o.name not in names

    def pose(stage=0, halves=False, baby=False, squash=1.0, lid_off=(0, 0), lid_tilt=0.0, baby_up=0.0):
        vis = set()
        vis.update(g["base_dec"] + g["lid_dec"])
        if halves:
            vis.update(g["top"] + g["bottom"])
        else:
            vis.update(g["whole"])
            for s in range(1, stage + 1):
                vis.update(g[f"crack{s}"])
        if baby:
            vis.update(g["baby"])
        show_only(vis)
        sx = 1.0 + (1.0 - squash) * 0.6
        root.scale = (sx, sx, squash)
        lid_e.location = lid_rest + up * lid_off[0] + right * lid_off[1]
        lid_e.rotation_mode = "QUATERNION"
        lid_e.rotation_quaternion = Quaternion(toward, lid_tilt)
        baby_e.location = lid_rest + up * baby_up

    def overlay(key):
        """The whole egg as a holdout, the overlay visible; outline shells hidden (they enclose
        the egg, and a holdout ignores their backface culling)."""
        pose(stage=0)
        holders = [o for o in g["whole"] + g["base_dec"] + g["lid_dec"] if not o.name.endswith(".Outline")]
        show_only(holders + g[key])
        for o in holders:
            o.is_holdout = True
        return holders

    frames = [
        ("stage0", dict(stage=0)),
        ("stage1", dict(stage=1)),
        ("stage2", dict(stage=2)),
        ("stage3", dict(stage=3)),
        # Hatch, in limited-animation key poses: squash (anticipation), pop, peek, shell hat.
        ("hatch1", dict(stage=3, squash=0.88)),
        ("hatch2", dict(halves=True, lid_off=(0.24, 0.05), lid_tilt=-0.28)),
        ("hatch3", dict(halves=True, baby=True, baby_up=0.06, lid_off=(0.62, 0.34), lid_tilt=-0.62)),
        ("hatch4", dict(halves=True, baby=True, baby_up=head_top,
                        lid_off=(head_top + cfg.get("hat_lift", 0.30), -0.04), lid_tilt=0.30)),
        ("frost1", None), ("frost2", None), ("frost3", None), ("warm", None),
    ]

    out = cfg["out"]
    os.makedirs(out, exist_ok=True)
    name = cfg["name"]

    # Device frames go on a padded canvas: same pixels per world unit as a 320x240 render (the
    # lens shrinks as the canvas grows), so a lid flying high is never clipped. The pack builder
    # crops each frame to its pixels and keeps the offset to the anchor.
    pad = cfg.get("pad", 2)
    W, H = 320 * pad, 240 * pad
    cam_ob.data.lens = lens / pad
    cam_ob.data.sensor_fit = "HORIZONTAL"
    sc.render.resolution_x, sc.render.resolution_y = W, H
    bpy.context.view_layer.update()
    # Anchor: where the egg touches the floor (world origin), in top-left pixel coordinates.
    from bpy_extras.object_utils import world_to_camera_view
    v = world_to_camera_view(sc, cam_ob, Vector((0, 0, 0)))
    anchor = (round(v.x * W, 2), round((1.0 - v.y) * H, 2))

    def top_down(px):  # Blender stores pixel rows bottom-up
        return px[::-1]

    sprites, files = {}, {}
    shadow_ob.hide_render = True
    for fname, kw in frames:
        holders = []
        if kw is None:
            holders = overlay(fname)
        else:
            pose(**kw)
        fn = f"{name}_{fname}_sprite.png"
        sprites[fname] = top_down(tk.load_rgba(tk.render(os.path.join(out, fn), W, H)))
        files[fname] = fn
        for o in holders:
            o.is_holdout = False

    # Shadow-only layer (optional on device: draw it under the egg, unrotated, when the egg leans).
    pose(stage=0)
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE"):
            o.hide_render = o is not shadow_ob
    shadow_ob.hide_render = False
    fn = f"{name}_shadow.png"
    shadow = top_down(tk.load_rgba(tk.render(os.path.join(out, fn), W, H)))
    files["shadow"] = fn

    with open(os.path.join(out, f"{name}_frames.json"), "w") as f:
        json.dump({"name": name, "anchor": list(anchor), "frames": files}, f, indent=2)

    # ---- previews for humans (top-down arrays, flipped back on save)
    bg = np.array(cfg.get("backdrop", (0.98, 0.90, 0.84)), dtype=np.float32)

    def over(top, under):
        a = top[..., 3:4]
        return np.concatenate([top[..., :3] * a + under[..., :3] * (1 - a),
                               np.maximum(a, under[..., 3:4])], axis=-1)

    def composite(px, *layers):
        base = over(shadow, np.broadcast_to(np.concatenate([bg, [1.0]]), px.shape).copy())
        img = over(px, base)
        for layer in layers:
            img = over(layer, img)
        return img

    def save(px, path):
        tk.save_rgba(px[::-1], path)

    x0, y0 = (W - 320) // 2, (H - 240) // 2
    save(composite(sprites["stage0"])[y0:y0 + 240, x0:x0 + 320], os.path.join(out, f"{name}_320x240.png"))
    # Sheet cells: 320 x 300, anchor 50 px above the bottom, so a flying lid fits.
    ay = int(round(anchor[1]))
    cy0 = max(0, ay + 50 - 300)

    def cell(img):
        return img[cy0:cy0 + 300, x0:x0 + 320]

    rows = [
        [cell(composite(sprites[f"stage{i}"])) for i in range(4)],
        [cell(composite(sprites[f"hatch{i}"])) for i in range(1, 5)],
        [cell(composite(sprites["stage0"], sprites[k])) for k in ("warm", "frost1", "frost2", "frost3")],
    ]
    sheet = np.concatenate([np.concatenate(r, axis=1) for r in rows], axis=0)
    save(sheet, os.path.join(out, f"{name}_sheet.png"))
    save(tk.upscale(sheet, 2), os.path.join(out, f"{name}_sheet_x2.png"))

    for key in ("stage0", "hatch3", "hatch4"):
        a = sprites[key][..., 3] > 0.5
        rr = np.where(a.any(axis=1))[0]
        cc = np.where(a.any(axis=0))[0]
        print(f"[{name}] {key} bbox: {cc.max() - cc.min() + 1} x {rr.max() - rr.min() + 1} px, "
              f"top {rr.min()} (canvas {W}x{H}), anchor {anchor}")

    pose(stage=0)
    shadow_ob.hide_render = False
    cam_ob.data.lens = lens
    sc.render.resolution_x, sc.render.resolution_y = 320, 240
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, f"{name}.blend"))
    print("DONE ->", out)
