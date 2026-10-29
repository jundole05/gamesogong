"""Small themed props for the four other villages: five per village.

Run headless (one run builds, exports and previews all twenty):
  blender -b --factory-startup --python tools/blender/make_village_props.py -- <out_dir> [key ...]

Uses the shape helpers and texture library of make_village_buildings (boxes,
cylinders, tubes, lumpy blobs, gables, rope bridges and its materials).
  Pinewatch   (nature)    mushroom ring, log bench on stumps, vine lantern post,
                          birdhouse on a pole, firewood stack
  Amberfield  (lake)      reed clump with cattails, rowboat with oars, stepping
                          stones, fish drying rack, hay bale stack
  Mistharbor  (harbour)   sailboat, net drying rack, rope coils, buoys, mooring post
                          with a gull
  Emberhollow (medieval)  well with a roof, forge with anvil, banner pole, stone
                          wall section, hand cart
Static meshes, front +Y, origin on the ground at the footprint centre. Boats,
buoys and stepping stones sit with their base at the water line (z 0) and reach
below it, for water tiles.
"""

import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_game_props as v1  # noqa: E402
import make_village_buildings as mvb  # noqa: E402
from make_village_buildings import blob, box, cone, cyl, gable, mat, tube  # noqa: E402

VERSION = "v001"


def iron():
    if "iron" not in mvb.MATS:
        mvb.MATS["iron"] = v1.constant_material("prop_iron_" + VERSION, "#3a3c40", 0.45, 0.7)
    return "iron"


# ---------------------------------------------------------------- Pinewatch

def mushrooms():
    rng = np.random.default_rng(1)
    for i, a in enumerate(np.linspace(0, math.tau, 8)[:-1]):
        r = 0.45 + rng.uniform(-0.1, 0.15)
        x, y = math.cos(a) * r, math.sin(a) * r
        h = rng.uniform(0.18, 0.4)
        cyl("plaster_cream", 0.035 + h * 0.06, (x, y, 0), (x, y, h), 8)
        blob("tile_red", (x, y, h), (0.1 + h * 0.25, 0.1 + h * 0.25, 0.06 + h * 0.08), 1)
    blob("needles", (0, 0, 0.02), (0.35, 0.35, 0.06), 1)  # moss patch


def log_bench():
    for x in (-0.7, 0.7):
        cyl("bark", 0.2, (x, 0, 0), (x, 0, 0.38), 10)
    cyl("bark", 0.17, (-1.0, 0, 0.5), (1.0, 0, 0.5), 12)
    box("planks", (1.9, 0.26, 0.05), (0, 0, 0.66))


def vine_lantern():
    cyl("bark", 0.08, (0, 0, 0), (0, 0, 2.2), 8)
    cyl("bark", 0.05, (0, 0, 2.1), (0.45, 0, 2.15), 6)
    pts = [(math.cos(t * 9) * 0.1, math.sin(t * 9) * 0.1, 0.1 + t * 2.0) for t in np.linspace(0, 1, 24)]
    tube("needles", pts, [0.022] * 24, 5)
    for t in np.linspace(0.15, 0.95, 6):
        blob("needles", (math.cos(t * 9) * 0.13, math.sin(t * 9) * 0.13, 0.1 + t * 2.0), (0.07, 0.07, 0.04), 1)
    cyl("rope", 0.01, (0.42, 0, 2.15), (0.42, 0, 1.9), 4)
    blob("paper", (0.42, 0, 1.78), (0.11, 0.11, 0.15), 1)


def birdhouse():
    cyl("bark", 0.05, (0, 0, 0), (0, 0, 1.8), 8)
    box("planks", (0.32, 0.3, 0.34), (0, 0, 1.95))
    gable("thatch", 0.32, 0.3, 2.12, 0.16, ridge="y", over=0.06, thick=0.03)
    cyl("dark", 0.045, (0, 0.15, 1.98), (0, 0.16, 1.98), 10)


def firewood():
    for row in range(3):
        for i in range(4 - row):
            x = -0.45 + i * 0.3 + row * 0.15
            z = 0.13 + row * 0.24
            cyl("bark", 0.13, (x, -0.45, z), (x, 0.45, z), 10)
    cyl("bark", 0.3, (1.0, 0, 0), (1.0, 0, 0.45), 12)  # chopping stump
    box("planks", (0.04, 0.05, 0.5), (1.0, 0.05, 0.62))  # axe handle
    box(iron(), (0.14, 0.03, 0.08), (1.04, 0.05, 0.85))


# ---------------------------------------------------------------- Amberfield

def reeds():
    rng = np.random.default_rng(2)
    for i in range(16):
        x, y = rng.uniform(-0.5, 0.5), rng.uniform(-0.4, 0.4)
        h = rng.uniform(0.9, 1.5)
        lean = Vector((rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1), 0))
        tube("needles", [(x, y, -0.3), (x + lean.x * 0.5, y + lean.y * 0.5, h * 0.5),
                         (x + lean.x, y + lean.y, h)], [0.018, 0.012, 0.003], 4)
        if i % 3 == 0:
            cyl("planks", 0.03, (x + lean.x * 0.85, y + lean.y * 0.85, h * 0.78),
                (x + lean.x * 0.92, y + lean.y * 0.92, h * 0.9), 6)


def rowboat():
    blob("planks", (0, 0, 0.0), (0.6, 1.5, 0.32))
    blob("dark", (0, 0, 0.27), (0.48, 1.25, 0.05), 1)  # inside of the hull
    for y in (-0.5, 0.5):
        box("planks", (1.0, 0.22, 0.05), (0, y, 0.42))
    for sd in (-1, 1):
        cyl("planks", 0.025, (sd * 0.3, -0.2, 0.45), (sd * 0.9, 0.6, 0.15), 5)
        box("planks", (0.06, 0.3, 0.02), (sd * 0.92, 0.66, 0.13))


def stepping_stones():
    rng = np.random.default_rng(3)
    for i in range(6):
        y = -1.8 + i * 0.72
        x = 0.25 * math.sin(i * 1.3)
        blob("stone", (x, y, -0.05), (0.32 + rng.uniform(0, 0.08), 0.26 + rng.uniform(0, 0.06), 0.12), 1)


def fish_rack():
    for x in (-0.9, 0.9):
        for y in (-0.25, 0.25):
            cyl("planks", 0.04, (x, y, 0), (x * 0.95, y * 0.6, 1.6), 6)
    cyl("planks", 0.035, (-1.0, 0, 1.5), (1.0, 0, 1.5), 6)
    for i, x in enumerate(np.linspace(-0.7, 0.7, 6)):
        cyl("rope", 0.006, (x, 0, 1.5), (x, 0, 1.3), 3)
        blob("plaster_white", (x, 0, 1.15), (0.05, 0.02, 0.15), 1)


def hay_bales():
    for x, y, z, yaw in ((-0.5, 0, 0.3, 0), (0.55, 0.05, 0.3, 0.2), (0, 0.02, 0.9, 0.1)):
        cyl("thatch", 0.32, (x - 0.45 * math.cos(yaw), y - 0.45 * math.sin(yaw), z),
            (x + 0.45 * math.cos(yaw), y + 0.45 * math.sin(yaw), z), 14)
    box("planks", (0.06, 0.06, 1.4), (1.2, 0, 0.6), rot=(0, 0.35, 0))  # pitchfork handle


# ---------------------------------------------------------------- Mistharbor

def sailboat():
    blob("planks", (0, 0, -0.05), (0.9, 2.6, 0.5))
    box("planks", (1.5, 4.4, 0.08), (0, 0, 0.42))
    cyl("planks", 0.07, (0, 0.3, 0.4), (0, 0.3, 5.0), 8)
    cyl("planks", 0.05, (0, 0.3, 1.2), (0, -1.9, 1.2), 6)
    from make_village_buildings import add  # noqa: E402
    import bmesh  # noqa: E402
    bm = bmesh.new()
    v = [bm.verts.new(p) for p in ((0, 0.25, 1.3), (0, 0.25, 4.8), (0, -1.85, 1.3))]
    bm.faces.new(v)
    sail = add(v1.new_object("sail", bm, mat("plaster_white")))
    sol = sail.modifiers.new("s", "SOLIDIFY")
    sol.thickness = 0.03
    bpy.context.view_layer.objects.active = sail
    bpy.ops.object.modifier_apply(modifier=sol.name)
    tube("rope", [(0, 0.3, 4.9), (0, 2.2, 0.5)], [0.012, 0.012], 4)
    tube("rope", [(0, 0.3, 4.9), (0, -2.0, 0.5)], [0.012, 0.012], 4)


def net_rack():
    for x in (-1.2, 0, 1.2):
        cyl("planks", 0.05, (x, 0, 0), (x, 0, 1.9), 6)
    cyl("planks", 0.04, (-1.3, 0, 1.85), (1.3, 0, 1.85), 6)
    for x in np.linspace(-1.15, 1.15, 12):  # hanging net: a sagging mesh of rope
        tube("rope", [(x, 0, 1.85), (x, 0.06, 1.2), (x, 0.03, 0.55)], [0.008] * 3, 3)
    for z in np.linspace(0.6, 1.8, 8):
        sag = 0.05 * (1.85 - z)
        tube("rope", [(-1.15, 0.03, z), (0, 0.05 + sag, z - sag), (1.15, 0.03, z)], [0.008] * 3, 3)
    for x in np.linspace(-1.0, 1.0, 5):
        blob("tile_red", (x, 0.05, 0.6), (0.04, 0.04, 0.04), 1)  # floats


def rope_coils():
    for cx, cy, r, n in ((-0.4, 0, 0.35, 4), (0.4, 0.1, 0.28, 3)):
        for k in range(n):
            pts = [(cx + math.cos(a) * (r - k * 0.06), cy + math.sin(a) * (r - k * 0.06), 0.04 + k * 0.05)
                   for a in np.linspace(0, math.tau, 25)]
            tube("rope", pts, [0.035] * 25, 5)
    cyl("planks", 0.2, (0.9, -0.2, 0), (0.9, -0.2, 0.55), 12)  # barrel


def buoys():
    for x, y, col in ((-0.8, 0, "tile_red"), (0.0, 0.5, "plaster_white"), (0.8, -0.2, "tile_red")):
        blob(col, (x, y, 0.05), (0.28, 0.28, 0.32), 2)
        cyl(iron(), 0.025, (x, y, 0.3), (x, y, 1.1), 5)
        blob("lamp", (x, y, 1.15), (0.06, 0.06, 0.06), 1)


def mooring_post():
    cyl("planks", 0.16, (0, 0, -0.6), (0, 0, 1.0), 10)
    blob("planks", (0, 0, 1.0), (0.17, 0.17, 0.05), 1)
    for k in range(3):
        pts = [(math.cos(a) * 0.18, math.sin(a) * 0.18, 0.55 + k * 0.05) for a in np.linspace(0, math.tau, 13)]
        tube("rope", pts, [0.025] * 13, 4)
    blob("plaster_white", (0, 0, 1.17), (0.09, 0.16, 0.08), 1)  # gull body
    blob("plaster_white", (0, 0.13, 1.25), (0.05, 0.05, 0.05), 1)  # head
    cone("lamp", 0.02, 1.24, 0.05, (0, 0.2), 6)  # beak (pointing up a little)
    box("slate", (0.3, 0.12, 0.02), (0, -0.05, 1.2))  # folded wings


# ---------------------------------------------------------------- Emberhollow

def well():
    pts = []
    cyl("stone", 0.85, (0, 0, 0), (0, 0, 0.8), 18)
    cyl("dark", 0.68, (0, 0, 0.6), (0, 0, 0.82), 18)
    for x in (-0.8, 0.8):
        cyl("planks", 0.07, (x, 0, 0.7), (x, 0, 2.2), 6)
    gable("slate", 1.9, 1.3, 2.1, 0.6, ridge="x", over=0.1, thick=0.06)
    cyl("planks", 0.05, (-0.8, 0, 1.75), (0.8, 0, 1.75), 6)
    cyl("rope", 0.012, (0, 0, 1.75), (0, 0, 1.15), 4)
    cyl("planks", 0.13, (0, 0, 0.9), (0, 0, 1.15), 10)  # bucket
    del pts


def forge():
    box("stone", (1.4, 1.0, 0.9), (-0.6, 0, 0.45))
    blob("lamp", (-0.6, 0, 0.92), (0.4, 0.25, 0.08), 1)  # glowing coals
    box("stone", (0.6, 0.6, 2.0), (-0.6, -0.35, 1.9))  # chimney hood
    cyl("planks", 0.22, (0.8, 0, 0), (0.8, 0, 0.55), 10)  # anvil stump
    box(iron(), (0.5, 0.2, 0.18), (0.8, 0, 0.66))
    cone(iron(), 0.1, 0.62, 0.0001, (1.12, 0), 8)
    box(iron(), (0.2, 0.15, 0.1), (0.8, 0, 0.6))
    cyl("planks", 0.25, (0.6, 0.8, 0), (0.6, 0.8, 0.5), 12)  # quench barrel
    cyl("dark", 0.21, (0.6, 0.8, 0.46), (0.6, 0.8, 0.51), 12)


def banner():
    cyl("planks", 0.06, (0, 0, 0), (0, 0, 3.4), 8)
    cyl("planks", 0.04, (-0.5, 0, 3.2), (0.5, 0, 3.2), 6)
    box("tile_red", (0.95, 0.04, 1.4), (0, 0, 2.48))
    box("brass", (0.3, 0.05, 0.3), (0, 0.03, 2.6))  # emblem
    cone("brass", 0.07, 3.4, 0.18, seg=8)
    blob("stone", (0, 0, 0.05), (0.3, 0.3, 0.12), 1)


def stone_wall():
    rng = np.random.default_rng(4)
    for row in range(4):
        x = -2.0 + (0.25 if row % 2 else 0)
        while x < 2.0:
            w = rng.uniform(0.4, 0.65)
            box("stone", (min(w, 2.0 - x) - 0.03, 0.5, 0.28), (x + min(w, 2.0 - x) / 2, 0, 0.14 + row * 0.3))
            x += w
    box("stone", (4.1, 0.6, 0.12), (0, 0, 1.26))


def cart():
    box("planks", (1.2, 1.8, 0.5), (0, 0, 0.75))
    box("planks", (1.25, 1.85, 0.06), (0, 0, 0.52))
    for sd in (-1, 1):
        cyl("planks", 0.42, (sd * 0.66, -0.2, 0.42), (sd * 0.74, -0.2, 0.42), 14)
        cyl(iron(), 0.05, (sd * 0.6, -0.2, 0.42), (sd * 0.8, -0.2, 0.42), 6)
        cyl("planks", 0.04, (sd * 0.4, 0.9, 0.6), (sd * 0.35, 2.0, 0.45), 6)
    blob("thatch", (0, 0, 1.05), (0.5, 0.75, 0.25), 1)  # load under canvas


PROPS = {
    "pine_mushrooms": ("Pinewatch", mushrooms, "mushroom ring"),
    "pine_log_bench": ("Pinewatch", log_bench, "log bench"),
    "pine_vine_lantern": ("Pinewatch", vine_lantern, "vine lantern post"),
    "pine_birdhouse": ("Pinewatch", birdhouse, "birdhouse on a pole"),
    "pine_firewood": ("Pinewatch", firewood, "firewood stack and chopping stump"),
    "amber_reeds": ("Amberfield", reeds, "reeds and cattails (water edge)"),
    "amber_rowboat": ("Amberfield", rowboat, "rowboat (on water)"),
    "amber_stepping_stones": ("Amberfield", stepping_stones, "stepping stones (shallow water)"),
    "amber_fish_rack": ("Amberfield", fish_rack, "fish drying rack"),
    "amber_hay_bales": ("Amberfield", hay_bales, "hay bales"),
    "mist_sailboat": ("Mistharbor", sailboat, "sailboat (on the sea)"),
    "mist_net_rack": ("Mistharbor", net_rack, "net drying rack"),
    "mist_rope_coils": ("Mistharbor", rope_coils, "rope coils and barrel"),
    "mist_buoys": ("Mistharbor", buoys, "buoys (on the sea)"),
    "mist_mooring_post": ("Mistharbor", mooring_post, "mooring post with a gull"),
    "ember_well": ("Emberhollow", well, "well"),
    "ember_forge": ("Emberhollow", forge, "forge and anvil"),
    "ember_banner": ("Emberhollow", banner, "banner pole"),
    "ember_stone_wall": ("Emberhollow", stone_wall, "stone wall section"),
    "ember_cart": ("Emberhollow", cart, "hand cart"),
}


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    mvb.OUT = os.path.abspath(args[0])
    keys = args[1:] or list(PROPS)
    mvb.BUILDINGS.clear()
    mvb.BUILDINGS.update(PROPS)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    import render_lodw_assembly as ra  # noqa: E402
    scene = bpy.context.scene
    ra.setup_render(scene, 24)
    os.makedirs(os.path.join(mvb.OUT, "Previews"), exist_ok=True)
    bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 0, -0.001))
    bpy.context.active_object.data.materials.append(ra.clay("floor", (0.34, 0.36, 0.33)))
    report = {}
    for key in keys:
        obj = mvb.build(key)
        obj.name = obj.data.name = "prop_" + key + "_" + VERSION
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(mvb.OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        report[key] = {"village": PROPS[key][0], "title": PROPS[key][2], "triangles": len(obj.data.polygons),
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2), "below_ground_m": round(float(-min(lo[2], 0)), 2)}
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2]) * 1.35
        cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.4), 135, 30, float(size))
        ra.save(ra.render(scene, os.path.join(mvb.OUT, "Previews"), 300, 300),
                os.path.join(mvb.OUT, "Previews", "_" + key + ".png"))
        bpy.data.objects.remove(cam, do_unlink=True)
        obj.hide_render = True
        print("PROP_DONE", key, len(obj.data.polygons), flush=True)
    os.makedirs(os.path.join(mvb.OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(mvb.OUT, "Specifications", "village_props_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
