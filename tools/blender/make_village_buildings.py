"""Themed buildings for the four other villages: two houses and a landmark each.

Run headless (one run builds, exports and previews all twelve):
  blender -b --factory-startup --python tools/blender/make_village_buildings.py -- <out_dir> [detail] [key ...]
  ("detail" builds v002: roof courses and ridge caps, eave boards, framed windows with
  shutters, door frames with hinges and a step, wall corners and base courses)

Villages and themes (village 0, Riverford, keeps the cottage kit):
  Pinewatch   (솔바람 초소)  nature: tree houses, a rope bridge between tree platforms,
                              the great tree shrine
  Amberfield  (황금들녘)     lake: stilt house over the water, boathouse with dock,
                              the water mill
  Mistharbor  (안개나루)     harbour: white fisher house, warehouse with crates and
                              barrels, the lighthouse
  Emberhollow (잿불골)      medieval: half-timbered house, tall town house, the keep
Static meshes (no rig), one primitive per material, front +Y (doors face +Y), origin
on the ground at the footprint centre; lake buildings stand on posts reaching 0.6 m
below the ground plane so they can sit over water tiles.
"""

import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_materials as gm  # noqa: E402
import make_game_props as v1  # noqa: E402
import npc_archery  # noqa: E402

VERSION = "v001"
DETAIL = False  # v002: roof courses, eave boards, window frames and shutters, door trim, wall corners


def wool(dark, light):
    return lambda n, rng: gm.wool(n, rng, dark, light)


LIBRARY = {
    "stone": (gm.stone, 0.6),
    "planks": (gm.wood_planks, 1.0),
    "bark": (gm.pine_bark, 1.0),
    "needles": (gm.pine_needles, 1.5),
    "rope": (gm.canvas, 0.5),
    "plaster_cream": (wool("#bcae90", "#e6dcc2"), 1.5),
    "plaster_white": (wool("#cfd0ca", "#f2f2ec"), 1.5),
    "slate": (wool("#2c323e", "#4c5566"), 1.0),
    "tile_red": (wool("#6e2e20", "#a4523a"), 1.0),
    "thatch": (wool("#7e6230", "#c49c52"), 1.0),
    "roof_blue": (wool("#24426a", "#43699c"), 1.0),
    "paper": (gm.lantern_paper, 0.5),
}
MATS = {}


def mat(key):
    if key not in MATS:
        if key == "dark":
            MATS[key] = v1.constant_material("bld_dark_" + VERSION, "#1e1a17", 0.7)
        elif key == "lamp":
            MATS[key] = v1.constant_material("bld_lamp_" + VERSION, "#ffe08a", 0.3)
        elif key == "iron_band":
            MATS[key] = v1.constant_material("bld_iron_" + VERSION, "#2e2f33", 0.5, 0.6)
        elif key == "brass":
            MATS[key] = v1.constant_material("bld_brass_" + VERSION, "#b8903e", 0.4, 0.8)
        else:
            MATS[key] = v1.textured_material(key, OUT, 200 + len(MATS), "bld_" + VERSION, LIBRARY)
    return MATS[key]


PARTS = []


def add(o, grain=""):
    o["grain"] = grain
    PARTS.append(o)
    return o


def box(key, size, centre, yaw=0.0, rot=None):
    """Box rotated about its own centre (rot: x, y, z radians; yaw alone turns about z)."""
    return add(v1.box("b", mat(key), size, centre, rot or (0, 0, yaw)))


def cyl(key, r, a, b, seg=12):
    a, b = Vector(a), Vector(b)
    return add(v1.cylinder("c", mat(key), r, (b - a).length, seg, a, b), "len")


def tube(key, pts, radii, seg=8):
    return add(npc_archery.tube("t", mat(key), [Vector(p) for p in pts], radii, segments=seg), "len")


def blob(key, centre, size, sub=2):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    rng = np.random.default_rng(int(abs(centre[0] * 100 + centre[1] * 10 + centre[2])))
    for v in bm.verts:
        v.co *= 1 + rng.uniform(-0.08, 0.08)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    return add(v1.new_object("blob", bm, mat(key)))


def cone(key, r, z0, h, centre=(0, 0), seg=16, r_top=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r_top, depth=h)
    bmesh.ops.translate(bm, vec=Vector((centre[0], centre[1], z0 + h / 2)), verts=bm.verts)
    return add(v1.new_object("cone", bm, mat(key)))


def gable(key, w, d, z0, rise, centre=(0, 0), ridge="x", over=0.35, thick=0.12):
    """Gable roof: ridge along x (slopes face front and back) or y (gable faces front)."""
    cx, cy = centre
    bm = bmesh.new()
    if ridge == "x":
        hx, hy = w / 2 + over, d / 2 + over
        rows = [[(x, -hy, z0), (x, 0, z0 + rise), (x, hy, z0)] for x in (-hx, hx)]
    else:
        hx, hy = w / 2 + over, d / 2 + over
        rows = [[(-hx, y, z0), (0, y, z0 + rise), (hx, y, z0)] for y in (-hy, hy)]
    vs = [[bm.verts.new((cx + p[0], cy + p[1], p[2])) for p in row] for row in rows]
    bm.faces.new([vs[0][0], vs[1][0], vs[1][1], vs[0][1]])
    bm.faces.new([vs[0][1], vs[1][1], vs[1][2], vs[0][2]])
    if DETAIL:  # slopes face up so the thickness goes under them and the courses stay on top
        bm.normal_update()
        for f in bm.faces:
            if f.normal.z < 0:
                f.normal_flip()
    o = add(v1.new_object("roof", bm, mat(key)))
    sol = o.modifiers.new("s", "SOLIDIFY")
    sol.thickness = thick * (2.0 if DETAIL and key == "thatch" else 1.0)
    sol.offset = -1
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=sol.name)
    if DETAIL:
        roof_detail(key, w, d, z0, rise, centre, ridge, over)
    return o


def roof_detail(key, w, d, z0, rise, centre, ridge, over):
    """Courses of tiles / slates / thatch along each slope, a ridge cap and eave boards."""
    cx, cy = centre
    run = (d if ridge == "x" else w) / 2 + over
    length = (w if ridge == "x" else d) + 2 * over
    a = math.atan2(rise, run)
    slope = math.hypot(run, rise)
    thatch = key == "thatch"
    step = 0.32 if thatch else 0.24
    n = max(2, int(slope / step))
    for side in (-1, 1):
        for i in range(n):
            t = (i + 0.5) / n
            h = run * (1 - t)
            z = z0 + rise * t + (0.05 if thatch else 0.03) / math.cos(a)
            lift = 0.035 if not thatch else 0.06
            if ridge == "x":
                box(key, (length + (0.06 * ((i % 2) * 2 - 1) if thatch else 0), step * 0.75, lift * 2),
                    (cx, cy + side * h, z), rot=(-side * a, 0, 0))
            else:
                box(key, (step * 0.75, length, lift * 2), (cx + side * h, cy, z), rot=(0, side * a, 0))
        if ridge == "x":
            box("planks" if not thatch else "thatch", (length, 0.08, 0.2), (cx, cy + side * run, z0 - 0.05))
        else:
            box("planks" if not thatch else "thatch", (0.08, length, 0.2), (cx + side * run, cy, z0 - 0.05))
    r = 0.16 if thatch else 0.09
    if ridge == "x":
        cyl(key, r, (cx - length / 2, cy, z0 + rise + 0.03), (cx + length / 2, cy, z0 + rise + 0.03), 8)
    else:
        cyl(key, r, (cx, cy - length / 2, z0 + rise + 0.03), (cx, cy + length / 2, z0 + rise + 0.03), 8)


def gable_wall(key, w, z0, rise, y, cx=0.0, axis="x"):
    """Triangle wall under a gable end."""
    bm = bmesh.new()
    if axis == "x":  # ridge along y: triangle in the x-z plane at depth y
        a, b, c = (cx - w / 2, y, z0), (cx + w / 2, y, z0), (cx, y, z0 + rise)
    else:  # ridge along x: triangle in the y-z plane at x = y argument
        a, b, c = (y, cx - w / 2, z0), (y, cx + w / 2, z0), (y, cx, z0 + rise)
    v = [bm.verts.new(p) for p in (a, b, c)]
    bm.faces.new(v)
    o = add(v1.new_object("gw", bm, mat(key)))
    sol = o.modifiers.new("s", "SOLIDIFY")
    sol.thickness = 0.15
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return o


def wall(key, size, centre, yaw=0.0):
    """Main wall block; with DETAIL, corner quoins or posts and a base course."""
    o = box(key, size, centre, yaw)
    if not DETAIL:
        return o
    w, d, h = size
    cx, cy, cz = centre
    z0 = cz - h / 2
    timber = key in ("planks", "bark")
    for sx in (-1, 1):
        for sy in (-1, 1):
            px, py = cx + sx * (w / 2), cy + sy * (d / 2)
            if timber:
                box("bark", (0.2, 0.2, h + 0.04), (px, py, cz))
            else:
                for i, z in enumerate(np.arange(z0 + 0.2, z0 + h - 0.1, 0.42)):
                    long_x = i % 2 == 0
                    box("stone", (0.42 if long_x else 0.26, 0.26 if long_x else 0.42, 0.36),
                        (px - sx * (0.08 if long_x else 0.0), py - sy * (0.0 if long_x else 0.08), z))
    if z0 < 0.3:  # base course on walls that stand on the ground
        box("stone" if not timber else "planks", (w + 0.12, d + 0.12, 0.3), (cx, cy, z0 + 0.15))
    return o


def door(x, y, w=0.95, h=1.95, z=0.0, key="dark"):
    box(key, (w, 0.08, h), (x, y + 0.04, z + h / 2))
    box("planks", (w + 0.2, 0.1, 0.14), (x, y + 0.05, z + h + 0.07))
    if DETAIL:
        for sx in (-1, 1):
            box("planks", (0.12, 0.14, h), (x + sx * (w / 2 + 0.06), y + 0.07, z + h / 2))
        for hz in (0.25, 0.75):
            box("iron_band", (w * 0.7, 0.1, 0.06), (x - w * 0.12, y + 0.09, z + h * hz))
        blob("brass", (x + w * 0.32, y + 0.12, z + h * 0.5), (0.04, 0.04, 0.04), 1)
        if z < 0.05:
            box("stone", (w + 0.5, 0.45, 0.12), (x, y + 0.3, 0.06))


def window(x, y, z, w=0.7, h=0.8, face="y"):
    if face == "y":
        box("dark", (w, 0.06, h), (x, y + 0.03, z))
        box("planks", (w + 0.16, 0.1, 0.08), (x, y + 0.05, z - h / 2 - 0.04))
        if DETAIL:
            box("planks", (w + 0.16, 0.1, 0.07), (x, y + 0.06, z + h / 2 + 0.03))
            for sx in (-1, 1):
                box("planks", (0.07, 0.1, h), (x + sx * (w / 2 + 0.035), y + 0.06, z))
                box("planks", (w / 2, 0.05, h + 0.04), (x + sx * (w * 0.75 + 0.1), y + 0.04, z))
                for k in (-0.25, 0.0, 0.25):
                    box("dark", (w / 2 - 0.08, 0.06, 0.02), (x + sx * (w * 0.75 + 0.1), y + 0.065, z + k * h))
            box("planks", (w, 0.08, 0.04), (x, y + 0.06, z))
            box("planks", (0.04, 0.08, h), (x, y + 0.06, z))
            box("planks", (w + 0.3, 0.2, 0.06), (x, y + 0.1, z - h / 2 - 0.09))
    else:
        box("dark", (0.06, w, h), (y + 0.03 * (1 if y > 0 else -1), x, z))


def railing(points, h=0.9, key="planks", post=0.07):
    for i, p in enumerate(points):
        cyl(key, post, p, (p[0], p[1], p[2] + h), 6)
        if i:
            q = points[i - 1]
            cyl(key, 0.035, (q[0], q[1], q[2] + h), (p[0], p[1], p[2] + h), 5)


def ring(r, z, n):
    return [(math.cos(a) * r, math.sin(a) * r, z) for a in np.linspace(0, math.tau, n + 1)]


def ladder(x, y, z0, z1, key="planks"):
    for dx in (-0.22, 0.22):
        cyl(key, 0.04, (x + dx, y, z0), (x + dx, y - 0.05, z1), 6)
    for z in np.arange(z0 + 0.3, z1, 0.32):
        cyl(key, 0.025, (x - 0.22, y, z), (x + 0.22, y, z), 5)


def rope_bridge(a, b, sag, width=1.0):
    a, b = Vector(a), Vector(b)
    n = int((b - a).length / 0.35)
    side = (b - a).cross(Vector((0, 0, 1))).normalized()
    rails = {-1: [], 1: []}
    for i in range(n + 1):
        t = i / n
        p = a.lerp(b, t) + Vector((0, 0, -sag * 4 * t * (1 - t)))
        if 0 < i < n:
            d = (b - a).normalized()
            box("planks", (0.28, width, 0.05), p, math.atan2(d.y, d.x))
        for s in (-1, 1):
            rails[s].append(p + side * (s * width / 2) + Vector((0, 0, 0.85)))
    for s in (-1, 1):
        tube("rope", rails[s], [0.025] * len(rails[s]), 5)
        for i in range(0, len(rails[s]), 3):
            p = rails[s][i]
            cyl("rope", 0.012, p, p - Vector((0, 0, 0.85)), 4)


# ---------------------------------------------------------------- Emberhollow: medieval

def med_house():
    wall("stone", (5.0, 4.0, 2.6), (0, 0, 1.3))
    wall("plaster_cream", (5.4, 4.4, 2.2), (0, 0, 3.7))
    for x in (-2.62, -0.9, 0.9, 2.62):
        for y in (-2.22, 2.22):
            box("planks", (0.18, 0.18, 2.2), (x, y, 3.7))
    for z in (2.65, 4.75):
        for y in (-2.22, 2.22):
            box("planks", (5.5, 0.2, 0.18), (0, y, z))
    for sx in (-1, 1):
        box("planks", (0.16, 0.16, 2.4), (sx * 1.75, 2.24, 3.7), rot=(0, sx * 0.7, 0))
    gable("slate", 5.4, 4.4, 4.8, 2.4, ridge="x")
    for x in (-2.7, 2.7):
        gable_wall("plaster_cream", 4.4, 4.8, 2.4, x, axis="y")
    box("stone", (0.6, 0.6, 2.4), (1.6, -0.8, 6.3))
    door(0, 2.0)
    for x in (-1.75, 1.75):
        window(x, 2.0, 1.5, 0.7, 0.8)
    for x in (-1.75, 0, 1.75):
        window(x, 2.2, 3.7, 0.6, 0.8)


def med_townhouse():
    box("stone", (4.0, 5.0, 1.0), (0, 0, 0.5))
    wall("plaster_white", (4.0, 5.0, 5.6), (0, 0, 3.8))
    for x in (-2.0, 0, 2.0):
        box("planks", (0.18, 0.18, 5.6), (x, 2.52, 3.8))
    for z in (1.05, 2.9, 4.75, 6.55):
        box("planks", (4.1, 0.2, 0.16), (0, 2.52, z))
        box("planks", (4.1, 0.2, 0.16), (0, -2.52, z))
    gable("tile_red", 4.0, 5.0, 6.6, 2.6, ridge="y")
    for y in (-2.5, 2.5):
        gable_wall("plaster_white", 4.0, 6.6, 2.6, y, axis="x")
    door(-0.9, 2.5)
    window(0.9, 2.5, 1.9, 0.7, 0.9)
    for z in (3.8, 5.6):
        for x in (-0.9, 0.9):
            window(x, 2.5, z, 0.6, 0.9)
    box("tile_red", (1.4, 0.8, 0.12), (-0.9, 2.9, 2.35))  # door canopy


def med_keep():
    wall("stone", (6.0, 6.0, 10.0), (0, 0, 5.0))
    for i in range(8):
        for side in range(4):
            t = -2.6 + i * 0.74
            pos = [(t, 3.0), (t, -3.0), (3.0, t), (-3.0, t)][side]
            box("stone", (0.45, 0.45, 0.7), (pos[0], pos[1], 10.35))
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl("stone", 0.9, (sx * 3.0, sy * 3.0, 0), (sx * 3.0, sy * 3.0, 11.2), 14)
            cone("slate", 1.15, 11.2, 2.4, (sx * 3.0, sy * 3.0), 14)
    door(0, 3.0, 1.6, 2.8)
    for z in (4.5, 7.5):
        for x in (-1.5, 1.5):
            window(x, 3.0, z, 0.4, 1.2)
    cyl("planks", 0.06, (0, 0, 10.0), (0, 0, 14.0), 6)
    box("tile_red", (1.6, 0.05, 1.0), (0.82, 0, 13.4))  # banner


# ---------------------------------------------------------------- Pinewatch: nature

def canopy(cx, cy, z, r):
    for dx, dy, dz, s in ((0, 0, 0, 1.0), (0.8, 0.3, -0.6, 0.75), (-0.7, -0.4, -0.5, 0.8), (0.1, -0.8, 0.7, 0.7)):
        blob("needles", (cx + dx * r * 0.6, cy + dy * r * 0.6, z + dz * r * 0.5), (r * s, r * s, r * s * 0.7))


def trunk(cx, cy, r, h):
    cyl("bark", r, (cx, cy, -0.1), (cx, cy, h), 14)
    for a in (0.3, 2.4, 4.4):
        cyl("bark", r * 0.45, (cx + math.cos(a) * r * 2.2, cy + math.sin(a) * r * 2.2, -0.05), (cx, cy, 1.2), 8)


def platform(cx, cy, z, r, rail=True):
    cyl("planks", r, (cx, cy, z - 0.2), (cx, cy, z), 16)
    if rail:
        railing([(cx + p[0], cy + p[1], z) for p in ring(r - 0.1, 0, 12)][:-1] + [(cx + r - 0.1, cy, z)], 0.9)
    for a in (0.6, 2.7, 4.8):
        cyl("planks", 0.08, (cx + math.cos(a) * r * 0.85, cy + math.sin(a) * r * 0.85, z - 0.2),
            (cx + math.cos(a) * 0.5, cy + math.sin(a) * 0.5, z - 1.6), 6)


def tree_house():
    trunk(0, 0, 0.6, 8.5)
    platform(0, 0, 3.6, 2.6)
    wall("planks", (2.6, 2.4, 2.0), (0, -0.4, 4.6))
    gable("thatch", 2.6, 2.4, 5.6, 1.2, (0, -0.4), ridge="x", over=0.3)
    for x in (-1.3, 1.3):
        gable_wall("planks", 2.4, 5.6, 1.2, x, cx=-0.4, axis="y")
    door(0, 0.8, 0.8, 1.7, z=3.6)
    window(-0.9, 0.8, 4.7, 0.5, 0.5)
    ladder(1.6, 2.0, 0.0, 3.6)
    canopy(0, 0, 8.6, 2.6)


def tree_bridge():
    for x in (-4.5, 4.5):
        trunk(x, 0, 0.45, 7.0)
        platform(x, 0, 3.2, 1.6, rail=False)
        canopy(x, 0, 7.2, 1.9)
    wall("planks", (1.8, 1.8, 1.7), (4.5, -0.3, 4.05))
    gable("thatch", 1.8, 1.8, 4.9, 0.9, (4.5, -0.3), ridge="x", over=0.25)
    rope_bridge((-3.0, 0, 3.2), (3.0, 0, 3.2), 0.55)
    ladder(-4.5, 1.7, 0.0, 3.2)


def great_tree():
    cyl("bark", 1.4, (0, 0, -0.1), (0, 0, 12.0), 18)
    for a in np.linspace(0, math.tau, 6)[:-1]:
        cyl("bark", 0.6, (math.cos(a) * 3.0, math.sin(a) * 3.0, -0.05), (0, 0, 2.0), 8)
    for z, r in ((3.0, 3.2), (6.5, 2.8)):
        cyl("planks", r, (0, 0, z - 0.25), (0, 0, z), 20)
        railing([(p[0], p[1], z) for p in ring(r - 0.12, 0, 16)], 0.9)
    steps = 26
    for i in range(steps):
        a = i / steps * math.tau * 1.4
        z = 0.2 + i * (6.5 - 0.2) / steps
        box("planks", (0.9, 0.45, 0.1), (math.cos(a) * 1.85, math.sin(a) * 1.85, z), a + math.pi / 2)
    for a in np.linspace(0, math.tau, 7)[:-1]:
        p = (math.cos(a) * 2.6, math.sin(a) * 2.6)
        cyl("rope", 0.012, (p[0], p[1], 6.4), (p[0], p[1], 5.6), 4)
        blob("paper", (p[0], p[1], 5.45), (0.16, 0.16, 0.22), 1)
    canopy(0, 0, 13.0, 4.5)
    box("planks", (1.4, 0.12, 0.6), (0, 3.25, 3.6))  # shrine plaque on the lower railing


# ---------------------------------------------------------------- Amberfield: lake

def stilts(w, d, z, nx=3, ny=3):
    for x in np.linspace(-w / 2 + 0.2, w / 2 - 0.2, nx):
        for y in np.linspace(-d / 2 + 0.2, d / 2 - 0.2, ny):
            cyl("planks", 0.13, (x, y, -0.6), (x, y, z), 8)


def lake_house():
    stilts(6.0, 5.0, 1.2)
    box("planks", (6.0, 5.0, 0.2), (0, 0, 1.2))
    wall("planks", (4.0, 3.4, 2.4), (0, -0.5, 2.5))
    gable("thatch", 4.0, 3.4, 3.7, 1.8, (0, -0.5), ridge="x", over=0.45)
    for x in (-2.0, 2.0):
        gable_wall("planks", 3.4, 3.7, 1.8, x, cx=-0.5, axis="y")
    door(0, 1.2, z=1.3)
    for x in (-1.3, 1.3):
        window(x, 1.2, 2.6, 0.6, 0.6)
    railing([(-3.0, 2.5, 1.3), (-1.0, 2.5, 1.3)], 0.85)
    railing([(1.0, 2.5, 1.3), (3.0, 2.5, 1.3)], 0.85)
    for i in range(4):
        box("planks", (1.6, 0.4, 0.12), (0, 2.75 + i * 0.4, 1.0 - i * 0.3))


def boathouse():
    stilts(3.4, 8.0, 0.5, 2, 4)
    box("planks", (3.4, 8.0, 0.16), (-1.6, 0, 0.5))
    for x in (-3.1, 1.6):
        for y in (-3.6, 0, 3.6):
            cyl("planks", 0.12, (x, y, -0.6), (x, y, 3.0), 8)
    gable("thatch", 4.7, 8.0, 3.0, 1.6, (-0.75, 0), ridge="y", over=0.4)
    box("planks", (0.15, 8.0, 1.6), (-3.1, 0, 1.3))
    blob("planks", (0.6, 0.0, 0.05), (0.55, 1.7, 0.32))  # upturned-hull boat moored by the dock
    box("planks", (0.9, 2.6, 0.08), (0.6, 0.0, 0.3))
    for y in (-2.0, 1.5):
        cyl("planks", 0.25, (-2.6, y, 0.58), (-2.6, y, 1.2), 10)  # barrels


def water_mill():
    box("stone", (5.4, 5.0, 1.2), (0, 0, 0.6))
    wall("planks", (5.0, 4.6, 3.2), (0, 0, 2.8))
    gable("thatch", 5.0, 4.6, 4.4, 2.2, ridge="x", over=0.45)
    for x in (-2.5, 2.5):
        gable_wall("planks", 4.6, 4.4, 2.2, x, axis="y")
    door(0, 2.3, z=1.2)
    window(-1.6, 2.3, 3.0, 0.6, 0.7)
    window(1.6, 2.3, 3.0, 0.6, 0.7)
    hub = Vector((3.2, 0, 2.3))
    cyl("planks", 0.25, hub - Vector((0.4, 0, 0)), hub + Vector((0.6, 0, 0)), 10)
    for side in (-0.25, 0.25):
        rim = [hub + Vector((side, math.cos(a) * 2.2, math.sin(a) * 2.2)) for a in np.linspace(0, math.tau, 25)]
        tube("planks", rim, [0.06] * 25, 6)
    for a in np.linspace(0, math.tau, 13)[:-1]:
        p = hub + Vector((0, math.cos(a) * 1.9, math.sin(a) * 1.9))
        box("planks", (0.62, 0.08, 0.6), p, rot=(a, 0, 0))
        cyl("planks", 0.04, hub, hub + Vector((0, math.cos(a) * 2.1, math.sin(a) * 2.1)), 4)


# ---------------------------------------------------------------- Mistharbor: harbour

def fisher_house():
    wall("plaster_white", (5.0, 4.0, 2.8), (0, 0, 1.4))
    gable("roof_blue", 5.0, 4.0, 2.8, 1.9, ridge="x", over=0.4)
    for x in (-2.5, 2.5):
        gable_wall("plaster_white", 4.0, 2.8, 1.9, x, axis="y")
    box("plaster_white", (0.6, 0.6, 1.8), (-1.6, -0.9, 4.4))
    door(0.8, 2.0, key="roof_blue")
    window(-1.0, 2.0, 1.6, 0.8, 0.8)
    box("planks", (1.1, 0.3, 0.25), (-1.0, 2.15, 1.05))  # flower box
    for x in (-1.25, -1.0, -0.75):
        blob("needles", (x, 2.15, 1.25), (0.12, 0.1, 0.1), 1)
    for x in (1.8, 2.2):
        cyl("planks", 0.04, (x, 2.6, 0), (x, 2.6, 1.6), 5)
    tube("rope", [(1.8, 2.6, 1.5), (2.0, 2.6, 1.35), (2.2, 2.6, 1.5)], [0.02, 0.02, 0.02], 4)  # net line


def warehouse():
    wall("planks", (8.0, 5.0, 4.0), (0, 0, 2.0))
    gable("tile_red", 8.0, 5.0, 4.0, 2.0, ridge="x", over=0.4)
    for x in (-4.0, 4.0):
        gable_wall("planks", 5.0, 4.0, 2.0, x, axis="y")
    box("dark", (2.6, 0.08, 3.0), (0, 2.54, 1.5))
    for x in (-1.35, 1.35):
        box("planks", (0.16, 0.14, 3.1), (x, 2.58, 1.55))
    window(-3.0, 2.5, 2.8, 0.8, 0.6)
    window(3.0, 2.5, 2.8, 0.8, 0.6)
    for x, y, s in ((2.2, 3.4, 0.8), (3.1, 3.3, 0.7), (2.6, 3.4, 0.6), (-2.6, 3.3, 0.8)):
        box("planks", (s, s, s), (x, y, s / 2 + (0.8 if s == 0.6 else 0)))
    for x in (-3.4, -3.0):
        cyl("planks", 0.32, (x, 3.6, 0), (x, 3.6, 0.95), 12)


def lighthouse():
    bm = bmesh.new()
    rings, seg = [], 20
    for i in range(9):
        t = i / 8
        r = 1.9 - 0.65 * t
        z = 12.0 * t
        angles = np.linspace(0, math.tau, seg + 1)[:-1]
        rings.append([bm.verts.new((math.cos(a) * r, math.sin(a) * r, z)) for a in angles])
    for a, b in zip(rings, rings[1:]):
        for k in range(seg):
            bm.faces.new([a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]])
    bm.normal_update()
    add(v1.new_object("tower", bm, mat("plaster_white")))
    for z in (3.5, 8.0):
        r = 1.9 - 0.65 * z / 12 + 0.03
        cyl("tile_red", r, (0, 0, z), (0, 0, z + 1.1), 20)
    cyl("stone", 2.0, (0, 0, 12.0), (0, 0, 12.3), 20)
    railing([(p[0], p[1], 12.3) for p in ring(1.9, 0, 16)], 0.8, key="brass", post=0.04)
    cyl("lamp", 0.9, (0, 0, 12.3), (0, 0, 13.8), 16)
    for a in np.linspace(0, math.tau, 7)[:-1]:
        cyl("dark", 0.06, (math.cos(a) * 0.9, math.sin(a) * 0.9, 12.3), (math.cos(a) * 0.9, math.sin(a) * 0.9, 13.8), 4)
    cone("tile_red", 1.2, 13.8, 1.4, seg=16)
    door(0, 1.9, 1.0, 2.1)
    for z in (5.8, 10.0):
        window(0, 1.9 - 0.65 * z / 12, z, 0.45, 0.8)
    box("planks", (2.4, 6.0, 0.2), (0, 4.2, 0.3))  # pier toward the sea (+Y)
    for y in (2.2, 4.2, 6.2):
        for x in (-1.0, 1.0):
            cyl("planks", 0.12, (x, y, -0.6), (x, y, 0.5), 8)


BUILDINGS = {
    # key: (village, builder, title)
    "ember_house_a": ("Emberhollow", med_house, "half-timbered house"),
    "ember_house_b": ("Emberhollow", med_townhouse, "tall town house"),
    "ember_landmark": ("Emberhollow", med_keep, "the keep"),
    "pine_house_a": ("Pinewatch", tree_house, "tree house"),
    "pine_house_b": ("Pinewatch", tree_bridge, "tree platforms and rope bridge"),
    "pine_landmark": ("Pinewatch", great_tree, "the great tree shrine"),
    "amber_house_a": ("Amberfield", lake_house, "stilt house"),
    "amber_house_b": ("Amberfield", boathouse, "boathouse with dock"),
    "amber_landmark": ("Amberfield", water_mill, "the water mill"),
    "mist_house_a": ("Mistharbor", fisher_house, "fisher house"),
    "mist_house_b": ("Mistharbor", warehouse, "warehouse"),
    "mist_landmark": ("Mistharbor", lighthouse, "the lighthouse"),
}


def build(key):
    PARTS.clear()
    BUILDINGS[key][1]()
    for o in PARTS:
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
        v1.world_uv(o)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in PARTS:
        o.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = "bld_" + key + "_" + VERSION
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def main():
    global OUT
    args = sys.argv[sys.argv.index("--") + 1:]
    OUT = os.path.abspath(args[0])
    global DETAIL, VERSION
    if "detail" in args:
        args.remove("detail")
        DETAIL, VERSION = True, "v002"
    keys = args[1:] or list(BUILDINGS)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    import render_lodw_assembly as ra  # noqa: E402
    scene = bpy.context.scene
    ra.setup_render(scene, 24)
    floor = None
    report = {}
    os.makedirs(os.path.join(OUT, "Previews"), exist_ok=True)
    for key in keys:
        obj = build(key)
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        tris = len(obj.data.polygons)
        report[key] = {"village": BUILDINGS[key][0], "title": BUILDINGS[key][2], "triangles": tris,
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2), "below_ground_m": round(float(-min(lo[2], 0)), 2)}
        if floor is None:
            bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, -0.001))
            floor = bpy.context.active_object
            floor.data.materials.append(ra.clay("floor", (0.34, 0.36, 0.33)))
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2]) * 1.25
        tiles = []
        for yaw, pitch in ((135, 30), (180, 8)):
            cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.42), yaw, pitch, float(size))
            tiles.append(ra.render(scene, os.path.join(OUT, "Previews"), 420, 420))
            bpy.data.objects.remove(cam, do_unlink=True)
        ra.save(ra.grid([tiles]), os.path.join(OUT, "Previews", "_" + key + ".png"))
        obj.hide_render = True
        print("BUILDING_DONE", key, tris, flush=True)
    os.makedirs(os.path.join(OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(OUT, "Specifications", "village_buildings_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
