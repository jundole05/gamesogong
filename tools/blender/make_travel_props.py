"""Fast-travel waystone and region quest board.

Run headless (one run builds, exports and previews both):
  blender -b --factory-startup --python tools/blender/make_travel_props.py -- <out_dir> [key ...]

  waystone      빠른 이동 표지석: carved standing stone on a stepped base, cyan crystal set in the
                front and on top, rune grooves
  quest_board   지역 의뢰 게시판: plank notice board under a small roof, pinned notices, a lantern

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
from make_village_buildings import blob, box, cyl, gable, tube  # noqa: E402

VERSION = "v001"
PREFIX = "travel"  # file and material name prefix; make_village_treasury.py sets its own


def flat(key, colour, roughness, metallic=0.0):
    if key not in mvb.MATS:
        mvb.MATS[key] = v1.constant_material(PREFIX + "_" + key + "_" + VERSION, colour, roughness, metallic)
    return key


def waystone():
    crystal = flat("crystal", "#62e4ff", 0.15)
    box("stone", (1.6, 1.6, 0.22), (0, 0, 0.11))  # stepped base
    box("stone", (1.15, 1.15, 0.2), (0, 0, 0.32))
    # Monolith: stacked, slightly tapering blocks so it reads as carved.
    z = 0.42
    for i, (w, h) in enumerate(((0.72, 0.7), (0.66, 0.7), (0.6, 0.6), (0.52, 0.4))):
        box("stone", (w, w * 0.75, h), (0, 0, z + h / 2), rot=(0, 0, 0.04 * (i % 2)))
        z += h
    tube(crystal, [(0, 0, z - 0.05), (0, 0, z + 0.35), (0, 0, z + 0.62)], [0.16, 0.12, 0.01], seg=6)  # top crystal
    box(crystal, (0.22, 0.06, 0.32), (0, 0.26, 1.35))  # crystal set in the front
    for zz in (0.75, 1.0, 1.75, 2.0):  # rune grooves
        box("dark", (0.36, 0.04, 0.04), (0, 0.255 if zz < 1.5 else 0.23, zz))
    for zz in (0.85, 1.85):
        box("dark", (0.04, 0.04, 0.2), (0, 0.255 if zz < 1.5 else 0.23, zz))
    for a in np.linspace(0, math.tau, 7)[:-1]:
        blob("needles", (math.cos(a) * 0.85, math.sin(a) * 0.85, 0.12), (0.18, 0.15, 0.08), 1)


def quest_board():
    for x in (-0.85, 0.85):
        cyl("planks", 0.08, (x, 0, 0), (x, 0, 2.1), 8)
    box("planks", (1.7, 0.08, 1.05), (0, 0.02, 1.35))  # board
    box("planks", (1.85, 0.12, 0.08), (0, 0.04, 0.8))
    box("planks", (1.85, 0.12, 0.08), (0, 0.04, 1.9))
    gable("tile_red", 2.1, 0.6, 2.05, 0.3, ridge="x", over=0.1, thick=0.06)
    for x, z, w, h, tilt in ((-0.5, 1.5, 0.42, 0.52, 0.05), (0.05, 1.42, 0.38, 0.46, -0.06),
                             (0.55, 1.55, 0.36, 0.4, 0.03), (0.4, 1.08, 0.4, 0.3, -0.04),
                             (-0.35, 1.05, 0.34, 0.3, 0.08)):
        box("paper", (w, 0.02, h), (x, 0.075, z), rot=(0, tilt, 0))
        box("dark", (0.04, 0.03, 0.04), (x, 0.09, z + h / 2 - 0.05))  # pin
    cyl("planks", 0.03, (0.85, 0.05, 1.95), (1.15, 0.05, 1.95), 6)  # lantern arm
    box("iron_band", (0.16, 0.16, 0.22), (1.15, 0.05, 1.75))
    box("lamp", (0.11, 0.11, 0.15), (1.15, 0.05, 1.75))
    box("stone", (0.3, 0.3, 0.12), (-0.85, 0, 0.06))
    box("stone", (0.3, 0.3, 0.12), (0.85, 0, 0.06))


PROPS = {
    "waystone": (waystone, "fast-travel waystone with a cyan crystal"),
    "quest_board": (quest_board, "region quest notice board"),
}


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    mvb.OUT = os.path.abspath(args[0])
    keys = args[1:] or list(PROPS)
    mvb.BUILDINGS.clear()
    mvb.BUILDINGS.update({k: ("field", v[0], v[1]) for k, v in PROPS.items()})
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
        obj.name = obj.data.name = PREFIX + "_" + key + "_" + VERSION
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(mvb.OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        report[key] = {"title": PROPS[key][1], "triangles": len(obj.data.polygons),
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2)}
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - min(lo[2], 0)) * 1.35
        cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.4), 135, 30, float(size))
        ra.save(ra.render(scene, os.path.join(mvb.OUT, "Previews"), 320, 320),
                os.path.join(mvb.OUT, "Previews", "_" + key + ".png"))
        bpy.data.objects.remove(cam, do_unlink=True)
        obj.hide_render = True
        print("TRAVEL_DONE", key, len(obj.data.polygons), [round(float(v), 2) for v in (*lo, *hi)], flush=True)
    os.makedirs(os.path.join(mvb.OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(mvb.OUT, "Specifications", PREFIX + "_props_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
