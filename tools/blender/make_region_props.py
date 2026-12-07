"""Props for the four outer regions (two per region) and the reward chest (closed and open).

Run headless (one run builds, exports and previews all ten):
  blender -b --factory-startup --python tools/blender/make_region_props.py -- <out_dir> [key ...]

  fortress_wall      옛 성채 폐허   broken curtain wall piece with an arched window
  fortress_catapult  옛 성채 폐허   wrecked siege engine with scattered stone shot
  seraph_crystal     세라프 추락지  tall cyan crystal outcrop on a stone bed
  seraph_shard       세라프 추락지  fallen hull plate with a golden ring, half buried
  marsh_tree         안개 늪지     drowned dead tree in a small pool with reeds
  marsh_hut          안개 늪지     abandoned stilt hut with a sagging thatch roof
  ember_vent         잿불 고원     ash rock mound with a glowing vent
  ember_pillars      잿불 고원     cluster of dark basalt columns with ember cracks
  chest_closed       (all)         reward chest, closed
  chest_open         (all)         reward chest, lid thrown back, coins inside

Uses the shape helpers and texture library of make_village_buildings. Static meshes,
front +Y, origin on the ground at the footprint centre.
"""

import json
import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_game_props as v1  # noqa: E402
import make_village_buildings as mvb  # noqa: E402
from make_village_buildings import blob, box, cone, cyl, gable, tube  # noqa: E402

VERSION = "v001"


def flat(key, colour, roughness, metallic=0.0):
    if key not in mvb.MATS:
        mvb.MATS[key] = v1.constant_material("regionprop_" + key + "_" + VERSION, colour, roughness, metallic)
    return key


def fortress_wall():
    rng = np.random.default_rng(31)
    box("stone", (4.2, 0.9, 0.35), (0, 0, 0.17))  # base course
    for x0, x1, top in ((-2.0, -0.7, 3.6), (0.7, 1.4, 3.1), (1.4, 2.0, 1.6)):
        box("stone", (x1 - x0, 0.8, top), ((x0 + x1) / 2, 0, top / 2))
    box("stone", (1.4, 0.8, 1.0), (0, 0, 0.5))  # sill under the window
    tube("stone", [(-0.7, 0, 2.4), (-0.35, 0, 3.0), (0.35, 0, 3.0), (0.7, 0, 2.4)], [0.25, 0.25, 0.25, 0.25], seg=6)
    for x in (-1.7, -1.0):
        box("stone", (0.45, 0.85, 0.5), (x, 0, 3.85))  # merlons left standing
    for _ in range(9):
        a = rng.uniform(-2.6, -0.5)
        d = rng.uniform(0.9, 2.2)
        s = rng.uniform(0.6, 1.2)
        box("stone", (0.5 * s, 0.4 * s, 0.35 * s), (math.cos(a) * d * 1.2, math.sin(a) * d, 0.17 * s),
            rot=(0, 0, rng.uniform(0, math.pi)))
    for _ in range(4):
        blob("needles", (rng.uniform(-2, 2), rng.uniform(-0.45, 0.45), rng.uniform(0.6, 3.0)), (0.35, 0.3, 0.15), 1)


def fortress_catapult():
    rng = np.random.default_rng(32)
    for x in (-0.8, 0.8):
        box("planks", (0.22, 3.0, 0.22), (x, 0, 0.35))  # base rails
        tube("planks", [(x, -0.6, 0.4), (x, 0.0, 1.8), (x, 0.4, 0.4)], [0.1, 0.1, 0.1], seg=6)  # A-frames
    for y in (-1.3, 1.3):
        box("planks", (1.8, 0.2, 0.2), (0, y, 0.35))
    cyl("planks", 0.09, (-0.9, 0.0, 1.75), (0.9, 0.0, 1.75), 8)  # axle
    box("planks", (0.18, 3.2, 0.18), (0.1, -0.6, 1.2), rot=(0.55, 0, 0.1))  # broken throwing arm
    box("planks", (0.6, 0.6, 0.25), (0.15, -1.9, 0.35), rot=(0.4, 0, 0.3))  # sling bucket fallen
    for x, y in ((-1.2, -1.4), (1.1, 1.6)):
        cyl("planks", 0.42, (x - 0.08, y, 0.42), (x + 0.08, y, 0.42), 12)  # wheels
    cyl("planks", 0.42, (1.3, -1.1, 0.06), (1.3, -1.1, 0.2), 12)  # wheel off its axle
    for _ in range(5):
        blob("stone", (rng.uniform(-1.8, 1.8), rng.uniform(1.6, 2.4), 0.25), (0.28, 0.28, 0.26), 1)  # stone shot


def crystal(x, y, z, h, r, tilt, key):
    tube(key, [(x, y, z - 0.1), (x + tilt[0] * h * 0.7, y + tilt[1] * h * 0.7, z + h * 0.7),
               (x + tilt[0] * h, y + tilt[1] * h, z + h)], [r, r * 0.8, 0.01], seg=6)


def seraph_crystal():
    rng = np.random.default_rng(33)
    key = flat("crystal", "#62e4ff", 0.15)
    for i in range(7):
        a = rng.uniform(0, math.tau)
        blob("stone", (math.cos(a) * 1.0, math.sin(a) * 0.9, 0.15), (0.6, 0.5, 0.3), 1)
    crystal(0, 0, 0, 3.4, 0.42, (0.05, 0.02), key)
    for i in range(8):
        a = i / 8 * math.tau + rng.uniform(-0.2, 0.2)
        d = rng.uniform(0.4, 0.9)
        crystal(math.cos(a) * d, math.sin(a) * d, 0, rng.uniform(1.0, 2.3), rng.uniform(0.16, 0.28),
                (math.cos(a) * 0.35, math.sin(a) * 0.35), key)


def seraph_shard():
    rng = np.random.default_rng(34)
    hull = flat("hull", "#d8d2c2", 0.35, 0.3)
    trim = flat("trim", "#b88d3a", 0.3, 0.85)
    ash = flat("scorch", "#3a3532", 0.95)
    cyl(ash, 1.9, (0, 0, -0.02), (0, 0, 0.03), 18)
    box(hull, (2.8, 0.22, 2.2), (0, 0, 0.9), rot=(0.35, 0.15, 0.2))  # plate stuck in the ground
    box(trim, (2.8, 0.26, 0.18), (0, 0.32, 1.85), rot=(0.35, 0.15, 0.2))
    cyl(trim, 0.85, (-1.1, 1.0, 0.0), (-1.1, 1.0, 0.25), 14)  # fallen golden ring
    cyl(ash, 0.62, (-1.1, 1.0, 0.0), (-1.1, 1.0, 0.27), 14)
    for _ in range(6):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(1.0, 1.8)
        box(hull, (0.5, 0.3, 0.08), (math.cos(a) * d, math.sin(a) * d, 0.06), rot=(0, 0, rng.uniform(0, math.pi)))
    key = flat("crystal", "#62e4ff", 0.15)
    for x, y, h in ((0.9, -0.7, 1.1), (1.2, -0.4, 0.7), (-0.4, -1.1, 0.8)):
        crystal(x, y, 0, h, 0.15, (0.2, -0.1), key)


def marsh_tree():
    rng = np.random.default_rng(35)
    water = flat("pool", "#2b4a4a", 0.12)
    bark = flat("dead_bark", "#4a4238", 0.9)
    cyl(water, 1.9, (0, 0, -0.02), (0, 0, 0.04), 18)
    for a in np.linspace(0, math.tau, 12)[:-1]:
        blob("bark", (math.cos(a) * 2.0, math.sin(a) * 1.9, 0.04), (0.45, 0.35, 0.1), 1)
    top = (0.5, -0.3, 5.2)
    tube(bark, [(0, 0, -0.3), (0.2, -0.1, 2.4), top], [0.34, 0.24, 0.05], seg=8)
    for _ in range(5):
        t = rng.uniform(0.45, 0.9)
        sx, sy, sz = top[0] * t, top[1] * t, top[2] * t
        a = rng.uniform(0, math.tau)
        length = rng.uniform(0.8, 1.6)
        end = (sx + math.cos(a) * length, sy + math.sin(a) * length, sz + rng.uniform(0.2, 0.8))
        tube(bark, [(sx, sy, sz), end], [0.09, 0.02], seg=5)
    blob("needles", (0.3, -0.2, 3.6), (0.4, 0.35, 0.25), 1)
    for _ in range(10):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(1.3, 2.0)
        cone("needles", 0.16, 0.0, rng.uniform(0.6, 1.1), (math.cos(a) * d, math.sin(a) * d), seg=5)


def marsh_hut():
    for x in (-1.0, 1.0):
        for y in (-0.9, 0.9):
            cyl("planks", 0.1, (x, y, -0.2), (x, y, 1.1), 8)  # stilts
    box("planks", (2.4, 2.2, 0.14), (0, 0, 1.1))
    for x in (-1.1, 1.1):
        box("planks", (0.12, 2.0, 1.4), (x, 0, 1.85))
    box("planks", (2.2, 0.12, 1.4), (0, -1.0, 1.85))
    box("planks", (0.7, 0.12, 1.4), (-0.75, 1.0, 1.85))  # front wall with a doorway
    box("planks", (0.7, 0.12, 1.4), (0.75, 1.0, 1.85))
    gable("thatch", 2.6, 2.4, 2.55, 0.8, ridge="x", over=0.2, thick=0.1)
    box("planks", (0.8, 1.4, 0.08), (0, 1.75, 0.55), rot=(0.65, 0, 0))  # ramp down to the mud
    box("dark", (0.6, 0.14, 1.1), (0, 1.0, 1.7))


def ember_vent():
    rng = np.random.default_rng(37)
    ember = flat("ember", "#ff7a2a", 0.4)
    ash = flat("ash_rock", "#4b4541", 0.9)
    for i in range(9):
        a = i / 9 * math.tau
        blob(ash if i % 2 else "stone", (math.cos(a) * 1.0, math.sin(a) * 0.9, 0.45), (0.8, 0.7, 0.6), 1)
    blob(ash, (0, 0, 0.8), (0.9, 0.8, 0.7), 2)
    blob(ember, (0, 0, 1.4), (0.45, 0.4, 0.2), 1)  # glowing mouth
    for _ in range(6):
        a = rng.uniform(0, math.tau)
        box(ember, (0.08, 0.5, 0.06), (math.cos(a) * 0.9, math.sin(a) * 0.8, 1.0), rot=(0.5, 0, a))
    for _ in range(8):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(1.5, 2.1)
        blob(ember if _ % 3 == 0 else ash, (math.cos(a) * d, math.sin(a) * d, 0.05), (0.18, 0.15, 0.08), 1)


def ember_pillars():
    rng = np.random.default_rng(38)
    ember = flat("ember", "#ff7a2a", 0.4)
    basalt = flat("basalt", "#2f2b2a", 0.85)
    for i in range(9):
        a = i / 9 * math.tau + rng.uniform(-0.2, 0.2)
        d = 0.0 if i == 0 else rng.uniform(0.6, 1.4)
        h = (4.2 if i == 0 else rng.uniform(1.4, 3.4))
        x, y = math.cos(a) * d, math.sin(a) * d
        cyl(basalt, 0.42, (x, y, 0), (x, y, h), 6)
        if i % 3 == 0:
            box(ember, (0.06, 0.06, h * 0.5), (x + 0.4, y, h * 0.45))
    for _ in range(5):
        a = rng.uniform(0, math.tau)
        cyl(basalt, 0.4, (math.cos(a) * 2.0, math.sin(a) * 2.0, 0.3),
            (math.cos(a) * 2.0 + math.cos(a + 1.2) * 1.2, math.sin(a) * 2.0 + math.sin(a + 1.2) * 1.2, 0.3), 6)


def chest(open_lid):
    iron = "iron_band"
    box("planks", (1.0, 0.65, 0.5), (0, 0, 0.25))
    for x in (-0.38, 0.38):
        box(iron, (0.07, 0.68, 0.52), (x, 0, 0.26))
    if open_lid:
        # Lid hinged at the back edge, thrown back past upright.
        tube("planks", [(-0.5, -0.33, 0.5), (0.5, -0.33, 0.5)], [0.02, 0.02], seg=4)
        box("planks", (1.0, 0.65, 0.16), (0, -0.42, 0.78), rot=(-1.9, 0, 0))
        for x in (-0.38, 0.38):
            box(iron, (0.07, 0.68, 0.18), (x, -0.43, 0.78), rot=(-1.9, 0, 0))
        gold = flat("gold", "#e9bd4c", 0.3, 0.9)
        box("dark", (0.9, 0.55, 0.05), (0, 0, 0.46))
        for i in range(14):
            rng = np.random.default_rng(40 + i)
            cyl(gold, 0.07, (rng.uniform(-0.38, 0.38), rng.uniform(-0.22, 0.22), 0.47),
                (rng.uniform(-0.38, 0.38), rng.uniform(-0.22, 0.22), 0.5), 8)
        blob(gold, (0, 0, 0.5), (0.35, 0.2, 0.08), 1)
    else:
        box("planks", (1.02, 0.67, 0.2), (0, 0, 0.6))  # lid
        box("planks", (1.0, 0.45, 0.12), (0, 0, 0.75))  # raised top of the lid
        for x in (-0.38, 0.38):
            box(iron, (0.07, 0.7, 0.22), (x, 0, 0.6))
            box(iron, (0.07, 0.48, 0.14), (x, 0, 0.75))
        box("brass", (0.16, 0.06, 0.2), (0, 0.345, 0.55))  # lock plate
    box("brass", (0.14, 0.05, 0.14), (0, 0.335, 0.35) if open_lid else (0, 0.335, 0.3))


PROPS = {
    "fortress_wall": (0, fortress_wall, "broken curtain wall piece with an arched window"),
    "fortress_catapult": (0, fortress_catapult, "wrecked siege engine and stone shot"),
    "seraph_crystal": (1, seraph_crystal, "tall cyan crystal outcrop"),
    "seraph_shard": (1, seraph_shard, "fallen hull plate and golden ring, half buried"),
    "marsh_tree": (2, marsh_tree, "drowned dead tree in a small pool"),
    "marsh_hut": (2, marsh_hut, "abandoned stilt hut"),
    "ember_vent": (3, ember_vent, "ash mound with a glowing vent"),
    "ember_pillars": (3, ember_pillars, "basalt columns with ember cracks"),
    "chest_closed": (-1, lambda: chest(False), "reward chest, closed"),
    "chest_open": (-1, lambda: chest(True), "reward chest, open with coins"),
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
    bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, -0.001))
    bpy.context.active_object.data.materials.append(ra.clay("floor", (0.34, 0.36, 0.33)))
    report = {}
    for key in keys:
        obj = mvb.build(key)
        obj.name = obj.data.name = "regionprop_" + key + "_" + VERSION
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(mvb.OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        report[key] = {"region": PROPS[key][0], "title": PROPS[key][2], "triangles": len(obj.data.polygons),
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2)}
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - min(lo[2], 0)) * 1.35
        cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.4), 135, 30, float(size))
        ra.save(ra.render(scene, os.path.join(mvb.OUT, "Previews"), 300, 300),
                os.path.join(mvb.OUT, "Previews", "_" + key + ".png"))
        bpy.data.objects.remove(cam, do_unlink=True)
        obj.hide_render = True
        print("REGIONPROP_DONE", key, len(obj.data.polygons), [round(float(v), 2) for v in (*lo, *hi)], flush=True)
    os.makedirs(os.path.join(mvb.OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(mvb.OUT, "Specifications", "region_props_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
