"""Pet homes: full-screen cel-shaded backgrounds the egg (and later the baby) sits in front of.
Imported by art/homes/*.py.

The home is rendered with exactly the egg's camera (same position, target and lens), so the egg
sprite drops in at its anchor with matching perspective, and the egg's ground point lands at a
known pixel. The room is laid out in camera-aligned axes: x runs along screen-right, y away from
the camera, z up. Lines along x stay horizontal on screen, so the floor is level edge to edge
(the toppled egg rolls to either side).

Background rules (see "Screen budget" in docs/design.md): flat colour, lower contrast and
saturation than the pet, a lighter ink than the pet's, nothing under ~3 px, a calm top strip
(the meter icons appear there) and a calm right edge (the thermometer).

Techniques used (names worth looking up):
  * figure-ground contrast  - the hero gets the darkest ink and strongest colour; the set recedes
  * inverted hull           - outlines, as in lib/toon.py; outline() does it for any closed mesh
  * procedural patterns     - stripes/tartan from texture coordinates through hard thresholds,
                              so they stay crisp flat bands
"""
import json
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Vector

from . import toon as tk

# The eggs' camera (art/models/egg_*.py + lib/egg.py): keep these in sync.
CAM = Vector((6.0, -5.4, 2.7))
TARGET = Vector((0.0, 0.0, 0.85))
KEY = (3.0, -8.5, 7.5)
LENS = 60.0 * 1.20
W, H = 320, 240
# The egg's blob shadow darkens whatever it falls on (floor, blanket pattern) by this factor;
# shadow_rgb in each JSON is the flat fallback colour for the floor right under the egg.
SHADOW_MUL = 0.80


class Room:
    """Camera-aligned placement: P(x, y, z) with x = screen-right, y = away from camera."""

    def __init__(self):
        f = Vector((TARGET.x - CAM.x, TARGET.y - CAM.y, 0)).normalized()
        self.f = f
        self.r = f.cross(Vector((0, 0, 1))).normalized()
        self.yaw = math.atan2(self.r.y, self.r.x)  # rotation that aligns local X with screen-right

    def P(self, x, y, z):
        return self.r * x + self.f * y + Vector((0, 0, z))


ROOM = Room()


# ------------------------------------------------------------- materials
def flat(name, color):
    return tk.flat(name, color)


def _bands(nt, shade=0.80, hi=1.06):
    """Light -> three constant greys (shadow / base / highlight), to multiply a colour by."""
    diffuse = nt.nodes.new("ShaderNodeBsdfDiffuse")
    to_rgb = nt.nodes.new("ShaderNodeShaderToRGB")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "CONSTANT"
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.0, (shade, shade, shade, 1)
    els[1].position, els[1].color = 0.30, (1, 1, 1, 1)
    e = els.new(0.80)
    e.color = (hi, hi, hi, 1)
    nt.links.new(diffuse.outputs["BSDF"], to_rgb.inputs["Shader"])
    nt.links.new(to_rgb.outputs["Color"], ramp.inputs["Fac"])
    return ramp.outputs["Color"]


def _stripe(nt, coord_out, axis, period, duty=0.5):
    """1 inside a stripe, 0 outside: (coord / period) mod 1 < duty, along one axis."""
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(coord_out, sep.inputs[0])
    div = nt.nodes.new("ShaderNodeMath")
    div.operation = "DIVIDE"
    nt.links.new(sep.outputs[axis], div.inputs[0])
    div.inputs[1].default_value = period
    mod = nt.nodes.new("ShaderNodeMath")
    mod.operation = "FLOORED_MODULO"
    nt.links.new(div.outputs[0], mod.inputs[0])
    mod.inputs[1].default_value = 1.0
    lt = nt.nodes.new("ShaderNodeMath")
    lt.operation = "LESS_THAN"
    nt.links.new(mod.outputs[0], lt.inputs[0])
    lt.inputs[1].default_value = duty
    return lt.outputs[0]


def bricks(name, block, mortar, size=(0.80, 0.40), mortar_w=0.035):
    """Staggered blocks (running bond) on a wall in the room's X-Z plane, crisp mortar lines:
    Blender's Brick texture, its mortar mask through a hard threshold."""
    m, nt, out = tk._material(name)
    coord = nt.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(coord, sep.inputs[0])
    comb = nt.nodes.new("ShaderNodeCombineXYZ")  # wall X-Z -> texture X-Y
    nt.links.new(sep.outputs["X"], comb.inputs["X"])
    nt.links.new(sep.outputs["Z"], comb.inputs["Y"])
    br = nt.nodes.new("ShaderNodeTexBrick")
    br.offset = 0.5
    tk.set_input(br, "Scale", 1.0)
    tk.set_input(br, "Mortar Size", mortar_w)
    tk.set_input(br, "Mortar Smooth", 0.0)
    tk.set_input(br, "Brick Width", size[0])
    tk.set_input(br, "Row Height", size[1])
    nt.links.new(comb.outputs[0], br.inputs["Vector"])
    gt = nt.nodes.new("ShaderNodeMath")
    gt.operation = "GREATER_THAN"
    nt.links.new(br.outputs["Fac"], gt.inputs[0])
    gt.inputs[1].default_value = 0.5
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    nt.links.new(gt.outputs[0], mix.inputs["Factor"])
    mix.inputs[6].default_value = (*tk.srgb_to_linear(block), 1)
    mix.inputs[7].default_value = (*tk.srgb_to_linear(mortar), 1)
    emit = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(mix.outputs[2], emit.inputs["Color"])
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    return m


def pattern(name, base, stripes=(), lit=True, shade=0.80):
    """Flat colour with crisp stripes laid over it, optionally cel-lit.

    stripes: list of (axis 'X'|'Y'|'Z', period, duty, colour) in the object's own coordinates,
    applied in order (two crossing stripe sets with a third colour = tartan).
    """
    m, nt, out = tk._material(name)
    coord = nt.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    rgb = nt.nodes.new("ShaderNodeRGB")
    rgb.outputs[0].default_value = (*tk.srgb_to_linear(base), 1)
    col = rgb.outputs[0]
    for axis, period, duty, c in stripes:
        s = _stripe(nt, coord, axis, period, duty)
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        nt.links.new(s, mix.inputs["Factor"])
        nt.links.new(col, mix.inputs[6])
        mix.inputs[7].default_value = (*tk.srgb_to_linear(c), 1)
        col = mix.outputs[2]
    if lit:
        mul = nt.nodes.new("ShaderNodeMix")
        mul.data_type = "RGBA"
        mul.blend_type = "MULTIPLY"
        mul.inputs["Factor"].default_value = 1.0
        nt.links.new(col, mul.inputs[6])
        nt.links.new(_bands(nt, shade), mul.inputs[7])
        col = mul.outputs[2]
    emit = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(col, emit.inputs["Color"])
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    return m


def toon(name, color):
    """A softer toon than the pets': the shadow band is closer to the base colour (less contrast)."""
    return pattern(name, color, lit=True, shade=0.80)


# -------------------------------------------------------------- geometry
def _link(name, bm, mat, smooth=True):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    for p in me.polygons:
        p.use_smooth = smooth
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    tk.scene().collection.objects.link(ob)
    return ob


def outline(ob, ink, width=0.03):
    """Inverted-hull outline for any closed mesh: a copy pushed out along its vertex normals,
    faces flipped, drawn in a backface-culled ink material."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.normal_update()
    for v in bm.verts:
        v.co = v.co + v.normal * width
    bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
    sh = _link(ob.name + ".Outline", bm, ink)
    bm.free()
    sh.matrix_world = ob.matrix_world.copy()
    sh.visible_shadow = False
    return sh


def place(ob, at, yaw=0.0, tilt=(0.0, 0.0)):
    ob.location = ROOM.P(*at)
    ob.rotation_euler = (tilt[0], tilt[1], ROOM.yaw + yaw)
    return ob


def box(name, at, size, mat, ink=None, yaw=0.0, bevel=0.02, width=0.03, smooth=False):
    """Axis-aligned (room axes) box centred at `at` with full size (sx, sy, sz); bevelled so the
    outline shell's vertex normals stay sensible at the corners."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    if bevel:
        bmesh.ops.bevel(bm, geom=bm.edges[:] + bm.verts[:], offset=bevel, segments=2, affect="EDGES")
    ob = place(_link(name, bm, mat, smooth), at, yaw)
    bm.free()
    if ink is not None:
        bpy.context.view_layer.update()
        outline(ob, ink, width)
    return ob


def cylinder(name, at, radius, height, mat, ink=None, segs=48, width=0.03, scale=(1, 1)):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=radius, radius2=radius, depth=height)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=min(0.02, height * 0.2), segments=2, affect="EDGES")
    bmesh.ops.scale(bm, vec=(scale[0], scale[1], 1), verts=bm.verts)
    ob = place(_link(name, bm, mat), at)
    bm.free()
    if ink is not None:
        bpy.context.view_layer.update()
        outline(ob, ink, width)
    return ob


def torus(name, at, major, minor, mat, ink=None, squash=1.0, scale=(1, 1), width=0.03, segs=(64, 24)):
    """A ring cushion / nest: a torus, optionally flattened (squash < 1) and stretched oval."""
    bm = bmesh.new()
    for i in range(segs[0]):
        a = 2 * math.pi * i / segs[0]
        for j in range(segs[1]):
            b = 2 * math.pi * j / segs[1]
            rr = major + minor * math.cos(b)
            bm.verts.new((rr * math.cos(a) * scale[0], rr * math.sin(a) * scale[1], minor * math.sin(b) * squash))
    bm.verts.ensure_lookup_table()
    for i in range(segs[0]):
        for j in range(segs[1]):
            a = i * segs[1] + j
            b = ((i + 1) % segs[0]) * segs[1] + j
            c = ((i + 1) % segs[0]) * segs[1] + (j + 1) % segs[1]
            d = i * segs[1] + (j + 1) % segs[1]
            bm.faces.new((bm.verts[a], bm.verts[b], bm.verts[c], bm.verts[d]))
    bm.normal_update()
    ob = place(_link(name, bm, mat), at)
    bm.free()
    if ink is not None:
        bpy.context.view_layer.update()
        outline(ob, ink, width)
    return ob


def blob(name, at, radii, mat, ink=None, yaw=0.0, width=0.03, **kw):
    """lib/toon.py's soft blob, placed in room coordinates."""
    rot = (0, 0, ROOM.yaw + yaw)
    return tk.blob(name, ROOM.P(*at), radii, mat, rot=rot, outline=ink, outline_width=width, **kw)


def quad(name, corners, mat):
    """A flat polygon through room-coordinate corners (walls, floors, painted shapes)."""
    bm = bmesh.new()
    vs = [bm.verts.new(c) for c in corners]
    bm.faces.new(vs)
    ob = place(_link(name, bm, mat, smooth=False), (0, 0, 0))  # object coords = room coords
    bm.free()
    return ob


def disc(name, at, radii, mat, segs=48):
    """A flat ellipse lying on the floor (or any horizontal plane): props' blob shadows."""
    bm = bmesh.new()
    vs = [bm.verts.new((radii[0] * math.cos(2 * math.pi * i / segs), radii[1] * math.sin(2 * math.pi * i / segs), 0))
          for i in range(segs)]
    bm.faces.new(vs)
    ob = place(_link(name, bm, mat, smooth=False), at)
    bm.free()
    return ob


def wall_disc(name, at, radii, mat, segs=48):
    """A flat ellipse standing upright, facing the camera (moons, round windows, plates)."""
    bm = bmesh.new()
    vs = [bm.verts.new((radii[0] * math.cos(2 * math.pi * i / segs), 0, radii[1] * math.sin(2 * math.pi * i / segs)))
          for i in range(segs)]
    bm.faces.new(vs)
    ob = place(_link(name, bm, mat, smooth=False), at)
    bm.free()
    return ob


def room_shell(wall_mat, floor_mat, wall_y=2.0, half_width=6.0, height=4.0, near=-4.0):
    """Back wall (facing the camera) and floor. Wide enough to fill the frame at any edge."""
    quad("Floor", [(-half_width, near, 0), (half_width, near, 0), (half_width, wall_y, 0),
                   (-half_width, wall_y, 0)], floor_mat)
    quad("Wall", [(-half_width, wall_y, 0), (half_width, wall_y, 0), (half_width, wall_y, height),
                  (-half_width, wall_y, height)], wall_mat)


# ----------------------------------------------------------------- render
def stage(backdrop=(0.9, 0.9, 0.9)):
    tk.setup_stage(tuple(CAM), tuple(TARGET), key_loc=KEY, lens=LENS, backdrop=backdrop)
    cam = tk.scene().camera
    cam.data.sensor_fit = "HORIZONTAL"


def egg_ground():
    """Pixel (top-left origin) where the egg touches the floor: the world origin."""
    from bpy_extras.object_utils import world_to_camera_view
    sc = tk.scene()
    sc.render.resolution_x, sc.render.resolution_y = W, H
    bpy.context.view_layer.update()
    v = world_to_camera_view(sc, sc.camera, Vector((0, 0, 0)))
    return round(v.x * W, 2), round((1.0 - v.y) * H, 2)


def render_home(out_dir, name, shadow_rgb):
    """Render the opaque background and write its JSON (egg ground point + egg shadow colour)."""
    os.makedirs(out_dir, exist_ok=True)
    path = tk.render(os.path.join(out_dir, f"{name}.png"), W, H)
    # Force opaque: the room fills the frame, but film_transparent leaves alpha in the PNG.
    px = tk.load_rgba(path)
    px[..., 3] = 1.0
    tk.save_rgba(px, path)
    gx, gy = egg_ground()
    with open(os.path.join(out_dir, f"{name}.json"), "w") as f:
        json.dump({"name": name, "egg_ground": [gx, gy], "shadow_rgb": list(shadow_rgb),
                   "shadow_mul": SHADOW_MUL}, f, indent=2)
    return path


def contact_sheet(out_dir, pet, names, egg_dir):
    """Each concept with the current stage0 egg (and its shadow, re-tinted to the floor) at its
    ground point; device size plus a 2x blow-up."""
    eg = os.path.join(egg_dir, f"egg_{pet}_frames.json")
    meta = json.load(open(eg))
    ax, ay = meta["anchor"]

    def top_down(path):
        return tk.load_rgba(path)[::-1]

    sprite = top_down(os.path.join(egg_dir, meta["frames"]["stage0"]))
    shadow = top_down(os.path.join(egg_dir, meta["frames"]["shadow"]))
    cells = []
    for n in names:
        home = top_down(os.path.join(out_dir, f"{n}.png"))
        info = json.load(open(os.path.join(out_dir, f"{n}.json")))
        gx, gy = info["egg_ground"]
        x0, y0 = int(round(ax - gx)), int(round(ay - gy))
        s = shadow[y0:y0 + H, x0:x0 + W]
        e = sprite[y0:y0 + H, x0:x0 + W]
        img = home.copy()
        sa = (s[..., 3:4] > 0.5).astype(np.float32)
        img[..., :3] = img[..., :3] * (1 - sa * (1 - info.get("shadow_mul", SHADOW_MUL)))
        a = e[..., 3:4]
        img[..., :3] = e[..., :3] * a + img[..., :3] * (1 - a)
        img[..., 3] = 1.0
        cells.append(img)
        gap = np.ones((H, 6, 4), dtype=np.float32)
        cells.append(gap)
    row = np.concatenate(cells[:-1], axis=1)
    tk.save_rgba(row[::-1], os.path.join(out_dir, f"{pet}_homes_sheet.png"))
    tk.save_rgba(tk.upscale(row, 2)[::-1], os.path.join(out_dir, f"{pet}_homes_sheet_x2.png"))
    return os.path.join(out_dir, f"{pet}_homes_sheet_x2.png")


def run(pet, concepts):
    """Build and render each (name, builder) concept; a builder makes the set and returns the
    egg-shadow colour for its floor (sRGB). Then the contact sheet with the egg."""
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = os.path.join(here, "homes", "renders", pet)
    egg_dir = os.path.join(here, "models", "renders", f"egg_{pet}")
    names = []
    for name, build in concepts:
        tk.clear_scene()
        stage()
        shadow_rgb = build()
        render_home(out, name, shadow_rgb)
        names.append(name)
        print(f"[{pet}] rendered {name}")
    if os.path.exists(os.path.join(egg_dir, f"egg_{pet}_frames.json")):
        print("SHEET ->", contact_sheet(out, pet, names, egg_dir))
    else:
        print(f"(no egg frames in {egg_dir}: run art/models/egg_{pet}.py for the contact sheet)")


# ------------------------------------------------- day / night window homes
# A window home renders four layers with identical pixel positions: the opaque day and night
# backgrounds, and for each a "frame" overlay holding only the window frame and glazing bars.
# The device draws background -> weather particles (clipped to the glass rect) -> frame overlay,
# so the bars sit in front of falling rain or snow. Glass panes stay plain sky in the
# backgrounds: the weather is the device's job.

NIGHT_BLUE = (0.22, 0.27, 0.46)
LAMP_AMBER = (1.00, 0.80, 0.52)


def lum(c):
    return 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2]


def night(c, keep=0.30):
    """Moonlit version of a day colour: mostly a single cool blue scaled by the colour's
    lightness (so values stay ordered and readable), plus a little of its own hue."""
    k = 0.60 + 0.80 * lum(c)  # floor raised from 0.45: the first night rooms read too dark on the device
    return tuple(round(min(1.0, (1 - keep) * b * k + keep * x * 0.62), 4) for b, x in zip(NIGHT_BLUE, c))


def lamplit(c, k=0.86):
    """A day colour under the warm night-light: darker than day, pushed toward amber."""
    return tuple(round(min(1.0, x * k * a + 0.04), 4) for x, a in zip(c, (1.0, 0.86, 0.70)))


def lerp(a, b, t):
    return tuple(round(x + (y - x) * t, 4) for x, y in zip(a, b))


def lamp_pool(floor_day, make_floor, center=(-0.40, 0.38), outer=(2.30, 1.60), inner=(0.95, 0.68), steps=5):
    """Soft lamplight on the night floor: `steps` concentric flat bands, each a small step from
    its neighbours, blending hue and brightness from the room's night blue at the edge to warm
    lamplight round the nest. Many small flat steps read as a soft glow without the banding
    a smooth gradient gets in RGB565 (posterisation, chosen rather than suffered).
    Centred on a multiple of the floorboard period (0.38) so the boards' lines carry through.
    make_floor(name, colour) builds the floor material (with its board lines)."""
    cool, warm = night(floor_day), lamplit(floor_day, 0.80)
    for i in range(steps):
        t = (i + 1) / steps                    # 0.2 .. 1.0, outer -> inner
        k = i / (steps - 1)
        radii = (outer[0] + (inner[0] - outer[0]) * k, outer[1] + (inner[1] - outer[1]) * k)
        col = lerp(cool, warm, t ** 0.85)
        disc(f"Pool{i}", (center[0], center[1], 0.002 + 0.0006 * i), radii, make_floor(f"Pool{i}", col))


def window(wx, wz, ww, wh, frame_mat, ink, bars=((0.0, None), (None, 0.0)), border=0.08):
    """A window on the back wall: a frame ring of four border pieces plus glazing bars, all in
    front of the glass plane. bars: (x offset, None) = vertical bar, (None, z offset) = horizontal.
    Returns (frame objects incl. outline shells, glass rect corners in room coordinates).
    Glass content goes at y in [GLASS_Y - 0.015, GLASS_Y]."""
    objs = []
    fy, depth = 1.94, 0.06
    x0, x1, z0, z1 = wx - ww / 2, wx + ww / 2, wz - wh / 2, wz + wh / 2
    pieces = [
        ("Top", (wx, fy, z1 + border / 2), (ww + 2 * border, depth, border)),
        ("Bottom", (wx, fy, z0 - border / 2), (ww + 2 * border, depth, border)),
        ("Left", (x0 - border / 2, fy, wz), (border, depth, wh)),
        ("Right", (x1 + border / 2, fy, wz), (border, depth, wh)),
    ]
    for i, b in enumerate(bars):
        if b[0] is not None:
            pieces.append((f"BarV{i}", (wx + b[0], fy + 0.01, wz), (0.05, 0.03, wh)))
        else:
            pieces.append((f"BarH{i}", (wx, fy + 0.01, wz + b[1]), (ww, 0.03, 0.05)))
    for nm, at, size in pieces:
        before = {o.name for o in bpy.data.objects}
        box("Win" + nm, at, size, frame_mat, ink, bevel=0.01, width=0.02)
        objs += [o for o in bpy.data.objects if o.name not in before]
    corners = [(x0, GLASS_Y, z0), (x1, GLASS_Y, z0), (x1, GLASS_Y, z1), (x0, GLASS_Y, z1)]
    return objs, corners


GLASS_Y = 1.975


def glass_panel(corners, mat, name="Glass"):
    quad(name, corners, mat)


def project_rect(corners):
    """Pixel bounding box [x, y, w, h] (top-left origin) of room-coordinate points."""
    from bpy_extras.object_utils import world_to_camera_view
    sc = tk.scene()
    sc.render.resolution_x, sc.render.resolution_y = W, H
    bpy.context.view_layer.update()
    xs, ys = [], []
    for c in corners:
        v = world_to_camera_view(sc, sc.camera, ROOM.P(*c))
        xs.append(v.x * W)
        ys.append((1.0 - v.y) * H)
    x0, y0 = math.floor(min(xs)), math.floor(min(ys))
    return [x0, y0, math.ceil(max(xs)) - x0, math.ceil(max(ys)) - y0]


FRONT_CUT = -0.15  # room depth: nest parts nearer the camera than this go in the front overlay


def masked_copy(mat, cut=FRONT_CUT):
    """A copy of `mat` that turns into a holdout (transparent, hides what's behind) wherever the
    surface lies behind room depth `cut`: so only the nest's near rim renders, with exactly the
    pixels it has in the background."""
    m = mat.copy()
    nt = m.node_tree
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    src = out.inputs["Surface"].links[0].from_socket
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    nt.links.new(geo.outputs["Position"], dot.inputs[0])
    dot.inputs[1].default_value = tuple(ROOM.f)
    gt = nt.nodes.new("ShaderNodeMath")
    gt.operation = "GREATER_THAN"
    nt.links.new(dot.outputs["Value"], gt.inputs[0])
    gt.inputs[1].default_value = cut
    hold = nt.nodes.new("ShaderNodeHoldout")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(gt.outputs[0], mix.inputs["Fac"])
    nt.links.new(src, mix.inputs[1])
    nt.links.new(hold.outputs["Holdout"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return m


def _render_only(path, objs, swap=None):
    keep = {o.name for o in objs}
    hidden, swapped = [], []
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE") and o.name not in keep and not o.hide_render:
            o.hide_render = True
            hidden.append(o)
    if swap:
        for o in objs:
            for slot in o.material_slots:
                swapped.append((slot, slot.material))
                slot.material = swap(slot.material)
    tk.render(path, W, H)
    for o in hidden:
        o.hide_render = False
    for slot, m in swapped:
        slot.material = m


def render_window_variant(out_dir, name, t, frame_objs, front_objs=()):
    """Render <name>_<t>.png (opaque), <name>_frame_<t>.png (frame and bars only) and
    <name>_front_<t>.png (the nest's near rim only, drawn over the egg)."""
    os.makedirs(out_dir, exist_ok=True)
    bg = tk.render(os.path.join(out_dir, f"{name}_{t}.png"), W, H)
    px = tk.load_rgba(bg)
    px[..., 3] = 1.0
    tk.save_rgba(px, bg)
    _render_only(os.path.join(out_dir, f"{name}_frame_{t}.png"), frame_objs)
    if front_objs:
        _render_only(os.path.join(out_dir, f"{name}_front_{t}.png"), front_objs, swap=masked_copy)


def render_awake(out_dir, name, t, bed):
    """<name>_awake_<t>.png: the room as already built, minus every object whose name starts with
    one of `bed` (and its outline). The game shows it while the pet is awake, so the bed only
    appears when it's needed, at bedtime (and for the egg, whose nest it is)."""
    hidden = [o for o in bpy.data.objects if o.name.startswith(tuple(bed)) and not o.hide_render]
    for o in hidden:
        o.hide_render = True
    path = tk.render(os.path.join(out_dir, f"{name}_awake_{t}.png"), W, H)
    px = tk.load_rgba(path)
    px[..., 3] = 1.0
    tk.save_rgba(px, path)
    for o in hidden:
        o.hide_render = False


def run_window_home(pet, name, build, bed=()):
    """build(t) makes the set for t in ('day', 'night') and returns (frame objects, glass corners,
    nest objects for the front overlay). bed: name prefixes of everything that makes up the bed
    (nest, blanket, its shadow): if given, an awake room without it is rendered too."""
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = os.path.join(here, "homes", "renders", pet)
    glass = None
    for t in ("day", "night"):
        tk.clear_scene()
        stage()
        frame_objs, corners, front_objs = build(t)
        render_window_variant(out, name, t, frame_objs, front_objs)
        glass = project_rect(corners)
        if bed:
            render_awake(out, name, t, bed)
        print(f"[{pet}] rendered {name} {t}")
    gx, gy = egg_ground()
    frames = {"day": f"{name}_day.png", "night": f"{name}_night.png",
              "frame_day": f"{name}_frame_day.png", "frame_night": f"{name}_frame_night.png",
              "front_day": f"{name}_front_day.png", "front_night": f"{name}_front_night.png"}
    if bed:
        frames.update({"awake_day": f"{name}_awake_day.png", "awake_night": f"{name}_awake_night.png"})
    with open(os.path.join(out, f"{name}.json"), "w") as f:
        json.dump({"name": name, "egg_ground": [gx, gy], "frames": frames, "glass": glass}, f, indent=2)
    egg_dir = os.path.join(here, "models", "renders", f"egg_{pet}")
    if os.path.exists(os.path.join(egg_dir, f"egg_{pet}_frames.json")):
        print("SHEET ->", window_sheet(out, pet, name, egg_dir))


# Rough stand-in for the device's night tint on the egg, for judging the sheet only.
NIGHT_EGG_TINT = (0.62, 0.68, 0.88)


def window_sheet(out_dir, pet, name, egg_dir):
    """Top row: day and night with the egg (night egg tinted as the device will), frame overlay and
    nest-front overlay on top, glass rect outlined in magenta. Bottom row: each frame overlay alone on magenta, to check
    the panes are transparent, with the nest-front overlay. Device size plus a 2x blow-up."""
    meta = json.load(open(os.path.join(egg_dir, f"egg_{pet}_frames.json")))
    info = json.load(open(os.path.join(out_dir, f"{name}.json")))
    ax, ay = meta["anchor"]
    gx, gy = info["egg_ground"]
    x0, y0 = int(round(ax - gx)), int(round(ay - gy))

    def top_down(path):
        return tk.load_rgba(path)[::-1]

    egg = top_down(os.path.join(egg_dir, meta["frames"]["stage0"]))[y0:y0 + H, x0:x0 + W]
    shadow = top_down(os.path.join(egg_dir, meta["frames"]["shadow"]))[y0:y0 + H, x0:x0 + W]
    magenta = np.zeros((H, W, 4), dtype=np.float32)
    magenta[...] = (1.0, 0.0, 1.0, 1.0)

    def over(top, under):
        a = top[..., 3:4]
        out = under.copy()
        out[..., :3] = top[..., :3] * a + under[..., :3] * (1 - a)
        return out

    top, bottom = [], []
    for t in ("day", "night"):
        img = top_down(os.path.join(out_dir, info["frames"][t]))
        frame = top_down(os.path.join(out_dir, info["frames"]["frame_" + t]))
        sa = (shadow[..., 3:4] > 0.5).astype(np.float32)
        img[..., :3] *= 1 - sa * (1 - SHADOW_MUL)
        img = over(frame, img)
        e = egg.copy()
        if t == "night":
            e[..., :3] *= np.array(NIGHT_EGG_TINT, dtype=np.float32)
        img = over(e, img)
        front = top_down(os.path.join(out_dir, info["frames"]["front_" + t]))
        img = over(front, img)
        if t == "day":  # how much of the egg's base the rim covers, down the egg's centre columns
            cols = range(int(gx) - 10, int(gx) + 11)
            lips = [int(((front[:, c, 3] > 0.5) & (egg[:, c, 3] > 0.5)).sum()) for c in cols]
            print(f"[{pet}] {name}: front rim covers {min(lips)}-{max(lips)} px of the egg's base (centre columns)")
        rx, ry, rw, rh = info["glass"]
        img[ry, rx:rx + rw, :3] = img[ry + rh - 1, rx:rx + rw, :3] = (1, 0, 1)
        img[ry:ry + rh, rx, :3] = img[ry:ry + rh, rx + rw - 1, :3] = (1, 0, 1)
        top.append(img)
        bottom.append(over(front, over(frame, magenta)))
    gap = np.ones((H, 6, 4), dtype=np.float32)
    row1 = np.concatenate([top[0], gap, top[1]], axis=1)
    row2 = np.concatenate([bottom[0], gap, bottom[1]], axis=1)
    sheet = np.concatenate([row1, np.ones((6, row1.shape[1], 4), dtype=np.float32), row2], axis=0)
    path = os.path.join(out_dir, f"{name}_daynight_sheet.png")
    tk.save_rgba(sheet[::-1], path)
    tk.save_rgba(tk.upscale(sheet, 2)[::-1], path.replace(".png", "_x2.png"))
    return path.replace(".png", "_x2.png")
