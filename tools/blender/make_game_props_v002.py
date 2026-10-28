"""Build GameProps v002 from scratch: herb marker, Seraph relic, festival
lantern poles, shore bank quarter pieces, reed clump and a conifer.

Run headless:
  blender -b --factory-startup --python tools/blender/make_game_props_v002.py -- <out_dir>

Same conventions and helpers as make_game_props.py (v001): metres, Blender
Z-up with the front on +Y (glTF Y-up, front -Z), origin on the ground,
seamless world-scaled textures from game_materials.py.

Shore pieces cover one quarter (0.5 x 0.5 m) of a water tile. Origin is the
tile centre; at yaw 0 the piece covers glTF x in [-0.5, 0], z in [-0.5, 0]
(the quarter towards the tile corner at -X/-Z). Its two outward sides are
local -X and local -Z. The bank keeps a shallow mud shelf (-0.035 m at
0.16 m, above the -0.05 m water line) and then drops to -0.16 m by 0.42 m into
the water, so pieces meet each other and the land ground with no step
whatever the water shape is:
  edge_a: land across local -Z only     edge_b: land across local -X only
  corner_out: land across both sides    corner_in: only the diagonal tile is land
"""

import json
import math
import os
import random
import sys

import bmesh
import bpy
import mathutils
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_materials as gm  # noqa: E402
import make_game_props as v1  # noqa: E402

VERSION = "v002"
BANK_DEPTH = 0.16
BANK_WIDTH = 0.42


# ---------------------------------------------------------------- helpers

def lump(name, material, centre, scale, seed, subdivisions=2, rough=(-0.18, 0.12)):
    rnd = random.Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=1.0)
    for v in bm.verts:
        v.co *= 1.0 + rnd.uniform(*rough)
    bmesh.ops.scale(bm, vec=scale, verts=bm.verts)
    rot = mathutils.Euler((rnd.uniform(-0.2, 0.2), rnd.uniform(-0.2, 0.2), rnd.uniform(0, math.tau)))
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(centre) @ rot.to_matrix().to_4x4(), verts=bm.verts)
    return v1.new_object(name, bm, material)


def slab(name, material, outline, origin, u, v, thickness):
    """Flat prism: a 2D outline [(a, b), ...] laid out as origin + u*a + v*b,
    extruded by `thickness` along u x v."""
    n = u.cross(v).normalized() * thickness
    bm = bmesh.new()
    top = [bm.verts.new(origin + u * a + v * b + n * 0.5) for a, b in outline]
    bottom = [bm.verts.new(origin + u * a + v * b - n * 0.5) for a, b in outline]
    bm.faces.new(top)
    bm.faces.new(bottom[::-1])
    for i in range(len(outline)):
        j = (i + 1) % len(outline)
        bm.faces.new([bottom[i], bottom[j], top[j], top[i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return v1.new_object(name, bm, material)


def lathe(name, material, profile, segments, centre=(0, 0, 0)):
    """Open surface of revolution from [(radius, z), ...]."""
    bm = bmesh.new()
    cx, cy, cz = centre
    rings = [[bm.verts.new((cx + r * math.cos(a), cy + r * math.sin(a), cz + z))
              for a in (i / segments * math.tau for i in range(segments))] for r, z in profile]
    for r0, r1 in zip(rings, rings[1:]):
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new([r0[i], r0[j], r1[j], r1[i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return v1.new_object(name, bm, material)


# ---------------------------------------------------------------- herb marker

def herb_plant(m, centre, seed, height):
    """A low rosette of folded leaves with a few flower stalks."""
    rnd = random.Random(seed)
    parts = []
    bm = bmesh.new()
    base = Vector(centre) + Vector((0, 0, 0.005))
    up = Vector((0, 0, 1))
    for i in range(9):
        a = i / 9 * math.tau + rnd.uniform(-0.25, 0.25)
        d = Vector((math.cos(a), math.sin(a), 0))
        side = Vector((-math.sin(a), math.cos(a), 0))
        length = rnd.uniform(0.6, 1.0) * height * 0.75
        lift = rnd.uniform(0.45, 0.9)
        mid = base + d * length * 0.45 * math.cos(lift) + up * length * 0.45 * math.sin(lift)
        tip = base + d * length * math.cos(lift * 0.5) + up * length * 0.55 * math.sin(lift)
        w = length * 0.22
        verts = [bm.verts.new(p) for p in (base, mid - side * w - up * 0.012, tip, mid + side * w - up * 0.012)]
        bm.faces.new([verts[0], verts[1], verts[2]])
        bm.faces.new([verts[0], verts[2], verts[3]])
    parts.append(v1.new_object("leaves", bm, m["herb_leaf"]))
    for k in range(3):
        a = rnd.uniform(0, math.tau)
        top = base + Vector((math.cos(a) * 0.05, math.sin(a) * 0.05, height * rnd.uniform(0.9, 1.15)))
        parts.append(v1.cylinder("stalk", m["herb_leaf"], 0.006, (top - base).length, 4, base, top))
        parts.append(lump("flower", m["herb_flower"], top, (0.028, 0.028, 0.02), seed * 7 + k, subdivisions=1))
    return parts


def herb_marker(m):
    """Path waymark where herbs are gathered: a carved post with a cloth band
    (the tint material: the game colours it by path access), a small cairn and
    medicinal herbs around it. Glow anchor at the cloth band."""
    tilt = (0.05, -0.04, 0)
    post_parts = [
        v1.box("post", m["wood_planks"], (0.09, 0.09, 1.0), (0.05, -0.05, 0.5), grain="z"),
        v1.box("band", m["marker_cloth"], (0.104, 0.104, 0.045), (0.05, -0.05, 0.84)),
        v1.box("strip", m["marker_cloth"], (0.05, 0.006, 0.3), (0.075, -0.003, 0.69), (0.08, 0.0, 0.05)),
        v1.box("strip", m["marker_cloth"], (0.045, 0.006, 0.24), (0.03, -0.001, 0.71), (-0.06, 0.0, -0.1)),
    ]
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=4, radius1=0.075, radius2=0.0, depth=0.09)
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation((0.05, -0.05, 1.045))
                        @ mathutils.Matrix.Rotation(math.pi / 4, 4, "Z"), verts=bm.verts)
    cap = v1.new_object("cap", bm, m["wood_planks"])
    cap["grain"] = "z"
    post_parts.append(cap)
    for p in post_parts:
        p.rotation_euler = tilt
    parts = []  # first part must be unrotated: join keeps the active object's transform
    for i, (c, s) in enumerate((((0.17, -0.1, 0.05), (0.12, 0.1, 0.075)), ((-0.06, -0.14, 0.04), (0.1, 0.09, 0.06)),
                                ((0.08, 0.1, 0.04), (0.11, 0.09, 0.06)), ((0.1, -0.06, 0.13), (0.08, 0.07, 0.055)))):
        parts.append(lump("cairn", m["stone"], c, s, 40 + i))
    for i, (x, y, h) in enumerate(((0.42, 0.1, 0.36), (-0.3, 0.28, 0.3), (-0.35, -0.3, 0.26), (0.25, 0.42, 0.28),
                                   (0.32, -0.38, 0.32))):
        parts += herb_plant(m, (x, y, 0), 60 + i, h)
    parts += post_parts
    obj = v1.join("herb_marker_v001", parts, smooth_angle=50)
    return obj, {"glow_anchor_m": [0.05, 0.84, 0.05]}


# ---------------------------------------------------------------- seraph relic

def seraph_relic(m):
    """Remains of a Seraph statue: a cracked octagonal plinth, a broken column,
    a stone wing leaning on it (feathers fan towards the camera side), a fallen
    column drum, rubble and pale blue crystals growing from the cracks."""
    rnd = random.Random(11)
    parts = []
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.78, radius2=0.74, depth=0.28)
    for v in bm.verts:
        if v.co.z > 0:
            v.co.z += rnd.uniform(-0.04, 0.02)
    bmesh.ops.translate(bm, vec=(0, 0, 0.13), verts=bm.verts)
    bmesh.ops.rotate(bm, verts=bm.verts, matrix=mathutils.Euler((0.03, -0.02, 0.2)).to_matrix())
    parts.append(v1.new_object("plinth", bm, m["relic_stone"]))
    parts.append(v1.box("chunk", m["relic_stone"], (0.38, 0.3, 0.22), (0.72, -0.55, 0.1), (0.25, 0.12, 0.6)))

    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=0.25, radius2=0.23, depth=1.0)
    for v in bm.verts:
        if v.co.z > 0:
            v.co.z += rnd.uniform(-0.28, 0.04) if v.co.length > 0.1 else -0.1
    bmesh.ops.translate(bm, vec=(-0.1, -0.15, 0.27 + 0.5), verts=bm.verts)
    column = v1.new_object("column", bm, m["relic_stone"])
    column["grain"] = "len"
    parts.append(column)
    parts.append(v1.cylinder("drum", m["relic_stone"], 0.22, 0.85, 12, (-1.25, 0.25, 0.22), (-0.6, 0.85, 0.22)))

    # Wing in a plane facing the game camera (+X+Y): u runs left on screen, up is +Z.
    u = Vector((-0.707, 0.707, 0))
    up = Vector((0, 0, 1))
    root = Vector((0.05, 0.1, 1.0))
    for i, (angle, length) in enumerate(((12, 1.35), (24, 1.3), (36, 1.18), (48, 1.02), (60, 0.86), (72, 0.7))):
        a = math.radians(angle)
        direction = u * math.cos(a) + up * math.sin(a)
        side = direction.cross(u.cross(up)).normalized()
        if i == 1:
            length *= 0.62  # broken feather
        outline = [(0, -0.07), (0.15 * length, -0.09), (0.82 * length, -0.06), (length, 0), (0.82 * length, 0.06),
                   (0.15 * length, 0.09), (0, 0.07)]
        origin = root + u.cross(up).normalized() * (0.02 * i)
        parts.append(slab("feather", m["relic_stone"], outline, origin, direction, side, 0.06))
    arm = math.radians(58)
    arm_dir = u * math.cos(arm) + up * math.sin(arm)
    parts.append(slab("wing_arm", m["relic_stone"], [(-0.1, -0.12), (0.75, -0.08), (0.9, 0), (0.75, 0.1), (-0.1, 0.12)],
                      root + u.cross(up).normalized() * 0.08, arm_dir, arm_dir.cross(u.cross(up)).normalized(), 0.12))

    crystal_root = Vector((0.3, 0.2, 0.27))
    for i in range(6):
        a = i / 6 * math.tau + rnd.uniform(-0.3, 0.3)
        lean = Vector((math.cos(a) * 0.35, math.sin(a) * 0.35, 1)).normalized()
        start = crystal_root + Vector((math.cos(a) * 0.06, math.sin(a) * 0.06, -0.03))
        length = rnd.uniform(0.22, 0.42)
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=5, radius1=rnd.uniform(0.035, 0.055), radius2=0.0, depth=length)
        rot = Vector((0, 0, 1)).rotation_difference(lean).to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(start + lean * length / 2) @ rot, verts=bm.verts)
        parts.append(v1.new_object("crystal", bm, m["relic_crystal"]))
    for i in range(6):
        a = rnd.uniform(0, math.tau)
        r = rnd.uniform(0.85, 1.15)
        parts.append(lump("rubble", m["relic_stone"], (math.cos(a) * r, math.sin(a) * r, 0.04),
                          (rnd.uniform(0.07, 0.13), rnd.uniform(0.06, 0.1), 0.06), 80 + i, subdivisions=1))
    obj = v1.join("seraph_relic_v001", parts, smooth_angle=30)
    # glTF (x, z, -y) of the crystal cluster centre.
    return obj, {"glow_anchor_m": [0.3, 0.45, -0.2]}


# ---------------------------------------------------------------- festival lanterns

def festival_lanterns(m):
    """Two poles 3 m apart along X with a sagging rope and three paper lanterns.
    Origin between the pole feet; the string faces +Y (front)."""
    parts = []
    span, top = 1.5, 2.45
    for x in (-span, span):
        parts.append(v1.cylinder("pole", m["wood_planks"], 0.045, 2.6, 8, (x, 0, 0), (x, 0, 2.6)))
        parts.append(v1.box("foot", m["wood_planks"], (0.18, 0.18, 0.1), (x, 0, 0.05), grain="z"))
        parts.append(v1.box("arm", m["wood_planks"], (0.05, 0.05, 0.3), (x, 0, top), (0, math.pi / 2, 0), grain="x"))

    def rope_z(x):
        return top - 0.3 * (1 - (x / span) ** 2)

    xs = [-span + 2 * span * i / 12 for i in range(13)]
    for a, b in zip(xs, xs[1:]):
        parts.append(v1.cylinder("rope", m["rope"], 0.009, 0.1, 4, (a, 0, rope_z(a)), (b, 0, rope_z(b))))
    anchors = []
    for x in (-0.85, 0.0, 0.85):
        hook = rope_z(x)
        body_top = hook - 0.12
        parts.append(v1.cylinder("cord", m["rope"], 0.005, 0.12, 4, (x, 0, hook), (x, 0, body_top)))
        profile = [(0.05, 0.0), (0.12, -0.05), (0.145, -0.16), (0.12, -0.27), (0.05, -0.32)]
        parts.append(lathe("lantern", m["lantern_paper"], profile, 10, (x, 0, body_top)))
        parts.append(v1.cylinder("cap", m["wood_planks"], 0.065, 0.03, 10, (x, 0, body_top + 0.01), (x, 0, body_top - 0.02)))
        parts.append(v1.cylinder("cap", m["wood_planks"], 0.065, 0.03, 10, (x, 0, body_top - 0.3), (x, 0, body_top - 0.33)))
        parts.append(v1.box("tassel", m["tassel"], (0.02, 0.02, 0.1), (x, 0, body_top - 0.39)))
        anchors.append([round(x, 3), round(body_top - 0.16, 3), 0.0])
    obj = v1.join("festival_lantern_poles_v001", parts, smooth_angle=50)
    return obj, {"light_anchors_m": anchors}


# ---------------------------------------------------------------- shore

def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def bank_profile(d):
    """Mud shelf just above the water line, then the drop under it."""
    return -0.035 * smooth(d / 0.16) - (BANK_DEPTH - 0.035) * smooth((d - 0.12) / (BANK_WIDTH - 0.12))


def shore_distance(kind, dx, dz):
    """Distance from land for a point dx from the local -X side and dz from
    the local -Z side (both within the 0.5 m quarter)."""
    if kind == "edge_a":
        return dz
    if kind == "edge_b":
        return dx
    if kind == "corner_in":
        return math.hypot(dx, dz)
    r = BANK_WIDTH  # corner_out: land wraps round a rounded water corner
    if dx < r and dz < r:
        return r - math.hypot(r - dx, r - dz)
    return min(dx, dz)


def shore_piece(m, kind):
    n = 8
    bm = bmesh.new()
    grid = []
    for j in range(n + 1):
        row = []
        for i in range(n + 1):
            x = -0.5 + 0.5 * i / n  # Blender x = glTF x
            y = 0.5 * j / n  # Blender y = -glTF z; glTF -Z side is y = 0.5
            dx, dz = x + 0.5, 0.5 - y
            row.append(bm.verts.new((x, y, bank_profile(shore_distance(kind, dx, dz)))))
        grid.append(row)
    for j in range(n):
        for i in range(n):
            bm.faces.new([grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]])
    parts = [v1.new_object("bank", bm, m["shore"])]
    if kind in ("edge_a", "edge_b"):
        rnd = random.Random(kind)
        for k in range(3):
            along = 0.08 + 0.34 * k / 2 + rnd.uniform(-0.03, 0.03)
            d = rnd.uniform(0.08, 0.26)
            dx, dz = (along, d) if kind == "edge_a" else (d, along)
            x, y = dx - 0.5, 0.5 - dz
            s = rnd.uniform(0.025, 0.045)
            parts.append(lump("pebble", m["stone"], (x, y, bank_profile(d) + s * 0.3), (s * 1.3, s, s * 0.6), k + 7,
                              subdivisions=1))
    obj = v1.join("shore_" + kind + "_v001", parts, smooth_angle=60)
    return obj, {}


def reed_clump(m):
    """Reeds and three cattails, about 1 m tall. Base sits in shallow water."""
    rnd = random.Random(21)
    parts = []
    bm = bmesh.new()
    for i in range(11):
        a = rnd.uniform(0, math.tau)
        base = Vector((math.cos(a) * rnd.uniform(0, 0.09), math.sin(a) * rnd.uniform(0, 0.09), -0.1))
        lean = Vector((math.cos(a), math.sin(a), 0)) * rnd.uniform(0.08, 0.3)
        height = rnd.uniform(0.65, 1.05)
        side = Vector((-math.sin(a), math.cos(a), 0))
        pts = []
        for k in range(4):
            t = k / 3
            centre = base + Vector((0, 0, height * t)) + lean * t * t
            w = 0.018 * (1 - t) + 0.002
            pts.append((bm.verts.new(centre - side * w), bm.verts.new(centre + side * w)))
        for (a0, b0), (a1, b1) in zip(pts, pts[1:]):
            bm.faces.new([a0, b0, b1, a1])
    parts.append(v1.new_object("blades", bm, m["reed"]))
    for i in range(3):
        a = i / 3 * math.tau + 0.4
        base = Vector((math.cos(a) * 0.05, math.sin(a) * 0.05, -0.1))
        top = base + Vector((math.cos(a) * 0.08, math.sin(a) * 0.08, rnd.uniform(0.9, 1.15)))
        head = base + (top - base) * 0.8
        parts.append(v1.cylinder("stalk", m["reed"], 0.005, (top - base).length, 4, base, top))
        parts.append(v1.cylinder("head", m["cattail"], 0.019, 0.13, 6, head - (top - base).normalized() * 0.065,
                                 head + (top - base).normalized() * 0.065))
    obj = v1.join("reed_clump_v001", parts, smooth_angle=60)
    return obj, {}


# ---------------------------------------------------------------- conifer

def conifer(m):
    """Spruce-like conifer for the Pinewatch area: tapering trunk and eight
    drooping star-shaped skirts of needles (doubled, offset half a step)."""
    rnd = random.Random(31)
    parts = []
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.19, radius2=0.03, depth=6.2)
    bmesh.ops.translate(bm, vec=(0, 0, 3.1), verts=bm.verts)
    trunk = v1.new_object("trunk", bm, m["pine_bark"])
    trunk["grain"] = "z"
    parts.append(trunk)
    tiers = 8
    for t in range(tiers):
        f = t / (tiers - 1)
        z0 = 0.9 + f * 4.7
        radius = 1.6 * (1 - f) + 0.32 * f
        height = 1.05 * (1 - f) + 0.7 * f
        for layer in range(2):
            bm = bmesh.new()
            points = 14
            offset = (layer * 0.5 + rnd.uniform(-0.1, 0.1)) / points * math.tau
            r_scale = 1.0 - 0.1 * layer
            apex = bm.verts.new((0, 0, z0 + height))
            mid, outer = [], []
            for i in range(points):
                a = offset + i / points * math.tau
                tip = (1.0 if i % 2 == 0 else 0.72) * radius * r_scale * rnd.uniform(0.9, 1.08)
                droop = 0.12 if i % 2 == 0 else 0.04
                mid.append(bm.verts.new((math.cos(a) * tip * 0.52, math.sin(a) * tip * 0.52,
                                         z0 + height * 0.42 - 0.04 * layer)))
                outer.append(bm.verts.new((math.cos(a) * tip, math.sin(a) * tip,
                                           z0 - droop - 0.06 * layer + rnd.uniform(-0.04, 0.04))))
            for i in range(points):
                j = (i + 1) % points
                bm.faces.new([apex, mid[i], mid[j]])
                bm.faces.new([mid[i], outer[i], outer[j], mid[j]])
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            parts.append(v1.new_object("skirt", bm, m["pine_needles"]))
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=0.12, radius2=0.0, depth=0.7)
    bmesh.ops.translate(bm, vec=(0, 0, 6.15), verts=bm.verts)
    parts.append(v1.new_object("leader", bm, m["pine_needles"]))
    obj = v1.join("tree_conifer_v001", parts, smooth_angle=55)
    return obj, {}


# ---------------------------------------------------------------- main

def main():
    out_dir = sys.argv[sys.argv.index("--") + 1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    random.seed(4)
    m = {key: v1.textured_material(key, out_dir, 100 + seed, VERSION, gm.LIBRARY_V002)
         for seed, key in enumerate(gm.LIBRARY_V002)}
    # Shared v001 textures (same seeds as v001, rebuilt here and saved under v002 names).
    for seed, key in enumerate(gm.LIBRARY):
        if key in ("wood_planks", "stone"):
            m[key] = v1.textured_material(key, out_dir, seed, VERSION)
    m["rope"] = v1.constant_material("game_rope_v002", "#a8916a", 0.9)
    m["marker_cloth"] = v1.constant_material("game_marker_cloth_v002", "#ece6d4", 0.85)
    m["herb_leaf"] = v1.constant_material("game_herb_leaf_v002", "#5c8a46", 0.75)
    m["herb_flower"] = v1.constant_material("game_herb_flower_v002", "#efe6b0", 0.7)
    m["relic_crystal"] = v1.constant_material("game_relic_crystal_v002", "#a8cbff", 0.15)
    m["tassel"] = v1.constant_material("game_tassel_v002", "#a3322b", 0.8)
    m["reed"] = v1.constant_material("game_reed_v002", "#76834a", 0.8)
    m["cattail"] = v1.constant_material("game_cattail_v002", "#5a3b26", 0.9)

    builders = [herb_marker, seraph_relic, festival_lanterns, reed_clump, conifer]
    builders += [lambda m, k=k: shore_piece(m, k) for k in ("edge_a", "edge_b", "corner_out", "corner_in")]
    stats = {}
    for i, build in enumerate(builders):
        obj, extra = build(m)
        tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        obj.location = (0, 0, 0)
        v1.export(obj, os.path.join(out_dir, "Exports", obj.name + ".glb"))
        dims = obj.dimensions
        lo = [min((obj.matrix_world @ Vector(c))[a] for c in obj.bound_box) for a in range(3)]
        hi = [max((obj.matrix_world @ Vector(c))[a] for c in obj.bound_box) for a in range(3)]
        stats[obj.name] = {
            "triangles": tris,
            "materials": [s.material.name for s in obj.material_slots],
            "size_m": [round(dims.x, 3), round(dims.y, 3), round(dims.z, 3)],
            "min_xyz_blender": [round(v, 3) for v in lo],
            "max_xyz_blender": [round(v, 3) for v in hi],
            **extra,
        }
        obj.location.x = i * 4.0  # catalogue layout in the .blend only
        print("PROP", obj.name, tris, flush=True)
    bpy.context.preferences.filepaths.save_version = 0
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "game_props_v002.blend"), compress=True)
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "game_props_stats_v002.json"), "w", encoding="utf-8") as f:
        json.dump(stats, f, ensure_ascii=False, indent=2)
    print("PROPS_DONE")


if __name__ == "__main__":
    main()
