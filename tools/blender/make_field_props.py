"""Props for the roads between villages and the open field: signposts, cairns, a rest
stop, and sights (ruined tower, stone circle, abandoned cart, wayside shrine).

Run headless (one run builds, exports and previews all eight):
  blender -b --factory-startup --python tools/blender/make_field_props.py -- <out_dir> [key ...]

Uses the shape helpers and texture library of make_village_buildings.
The signpost is two assets so the game can point it: `field_sign_post` (the post)
and `field_sign_arrow` (one arrow board pointing +X, origin where it meets the post
axis); the game adds one arrow per village, turned toward it, at the heights in
SIGN_ARROW_Z, and writes the village name next to it. Static meshes, front +Y,
origin on the ground at the footprint centre.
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
from make_village_buildings import blob, box, cone, cyl, gable  # noqa: E402

VERSION = "v001"
SIGN_ARROW_Z = (1.75, 1.45, 1.15, 0.85)  # arrow board heights on the post, top first


def iron():
    if "iron" not in mvb.MATS:
        mvb.MATS["iron"] = v1.constant_material("field_iron_" + VERSION, "#3a3c40", 0.45, 0.7)
    return "iron"


def moss(centre, size):
    blob("needles", centre, size, 1)


def sign_post():
    cyl("planks", 0.08, (0, 0, -0.1), (0, 0, 2.05), 8)
    cone("slate", 0.16, 2.05, 0.18, seg=8)
    for a in np.linspace(0, math.tau, 6)[:-1]:
        blob("stone", (math.cos(a) * 0.22, math.sin(a) * 0.22, 0.06), (0.13, 0.11, 0.09), 1)


def sign_arrow():
    box("planks", (0.62, 0.05, 0.2), (0.4, 0.0, 0.0))
    from make_village_buildings import add  # noqa: E402
    import bmesh  # noqa: E402
    bm = bmesh.new()
    pts = [(0.71, -0.025, 0.14), (0.71, -0.025, -0.14), (0.88, -0.025, 0.0)]
    a = [bm.verts.new(p) for p in pts]
    b = [bm.verts.new((p[0], 0.025, p[2])) for p in pts]
    bm.faces.new(a)
    bm.faces.new(list(reversed(b)))
    for i in range(3):
        j = (i + 1) % 3
        bm.faces.new([a[i], a[j], b[j], b[i]])
    add(v1.new_object("tip", bm, mvb.mat("planks")))
    box("dark", (0.5, 0.06, 0.03), (0.38, 0.0, 0.05))  # carved lines where the name would be
    box("dark", (0.36, 0.06, 0.03), (0.33, 0.0, -0.04))
    cyl(iron(), 0.015, (0.08, -0.04, 0), (0.08, 0.04, 0), 6)  # nail


def cairn():
    rng = np.random.default_rng(5)
    z, r = 0.0, 0.55
    for layer in range(5):
        n = max(1, 7 - layer * 2)
        for a in np.linspace(0, math.tau, n + 1)[:-1]:
            a += rng.uniform(-0.3, 0.3)
            s = 0.22 - layer * 0.03
            blob("stone", (math.cos(a) * r, math.sin(a) * r, z + s * 0.6), (s * 1.2, s, s * 0.8), 1)
        z += 0.22 - layer * 0.025
        r *= 0.55
    moss((0.3, 0.2, 0.25), (0.18, 0.15, 0.06))


def rest_stop():
    for x in (-0.8, 0.8):
        cyl("bark", 0.17, (x, 1.0, 0), (x, 1.0, 0.4), 10)
    cyl("bark", 0.16, (-1.05, 1.0, 0.52), (1.05, 1.0, 0.52), 12)
    box("planks", (2.0, 0.26, 0.05), (0, 1.0, 0.67))
    cyl("stone", 0.55, (0, -0.8, 0), (0, -0.8, 0.65), 16)
    cyl("dark", 0.44, (0, -0.8, 0.5), (0, -0.8, 0.66), 16)
    for x in (-0.55, 0.55):
        cyl("planks", 0.05, (x, -0.8, 0.6), (x, -0.8, 1.6), 6)
    gable("thatch", 1.3, 0.9, 1.55, 0.4, (0, -0.8), ridge="x", over=0.1, thick=0.06)
    cyl("planks", 0.035, (-0.55, -0.8, 1.3), (0.55, -0.8, 1.3), 6)
    cyl("planks", 0.11, (0.25, -0.8, 0.66), (0.25, -0.8, 0.86), 10)  # bucket on the rim
    cyl("planks", 0.07, (-1.6, 0.2, 0), (-1.6, 0.2, 1.1), 6)  # rope post for a horse


def ruined_tower():
    rng = np.random.default_rng(6)
    seg, r = 20, 2.2
    for i in range(seg):
        a0, a1 = i / seg * math.tau, (i + 1) / seg * math.tau
        h = 1.2 + 5.5 * max(0.0, math.cos(a0 - 2.4)) ** 2 + rng.uniform(0, 0.6)  # tall at the back, broken low in front
        if 0.9 < a0 < 1.7:
            h = 0.4  # breach
        am = (a0 + a1) / 2
        box("stone", (0.6, 2 * r * math.sin(math.pi / seg) + 0.05, h),
            (math.cos(am) * r, math.sin(am) * r, h / 2), am)
        if h > 3 and i % 3 == 0:
            box("dark", (0.62, 0.25, 0.7), (math.cos(am) * r, math.sin(am) * r, h - 1.2), am)  # arrow slit
    for i in range(9):  # fallen blocks
        a = rng.uniform(0.5, 2.2)
        d = rng.uniform(2.8, 4.2)
        box("stone", (0.6, 0.45, 0.4), (math.cos(a) * d, math.sin(a) * d, 0.2), rng.uniform(0, math.pi))
    for i in range(6):
        a = rng.uniform(0, math.tau)
        moss((math.cos(a) * 2.5, math.sin(a) * 2.5, rng.uniform(0.3, 2.5)), (0.4, 0.4, 0.15))
    box("planks", (0.25, 3.0, 0.2), (-0.4, 0.3, 3.4), rot=(0.25, 0, 0.6))  # broken floor beam


def stone_circle():
    rng = np.random.default_rng(7)
    for i, a in enumerate(np.linspace(0, math.tau, 9)[:-1]):
        h = rng.uniform(1.4, 2.2) if i != 3 else 0.5  # one stone has fallen
        tilt = rng.uniform(-0.08, 0.08)
        p = (math.cos(a) * 3.0, math.sin(a) * 3.0)
        if i == 3:
            box("stone", (0.6, 1.8, 0.45), (p[0], p[1], 0.22), a)
        else:
            box("stone", (0.65, 0.45, h), (p[0], p[1], h / 2), rot=(tilt, 0, a + math.pi / 2))
            moss((p[0], p[1], h * 0.7), (0.3, 0.25, 0.12))
    box("stone", (1.6, 1.0, 0.5), (0, 0, 0.25))  # altar
    box("stone", (1.8, 1.2, 0.12), (0, 0, 0.56))
    moss((0.5, 0.2, 0.62), (0.4, 0.3, 0.06))
    blob("paper", (-0.3, 0.0, 0.7), (0.08, 0.08, 0.1), 1)  # offering


def abandoned_cart():
    box("planks", (1.2, 1.8, 0.5), (0.0, 0.0, 0.55), rot=(0.12, -0.18, 0.3))
    cyl("planks", 0.42, (-0.7, -0.4, 0.42), (-0.62, -0.4, 0.42), 14)
    box("planks", (0.85, 0.08, 0.85), (0.9, 0.4, 0.05), rot=(1.4, 0, 0.5))  # fallen wheel
    cyl("planks", 0.04, (0.2, 0.9, 0.4), (0.6, 2.0, 0.05), 6)  # broken shaft
    for x, y, s, r in ((1.3, -0.6, 0.5, 0.4), (1.6, 0.1, 0.4, 1.1), (-1.2, 0.9, 0.45, 0.2)):
        box("planks", (s, s, s), (x, y, s / 2), r)
    cyl("planks", 0.25, (-1.4, -0.7, 0.25), (-0.9, -1.0, 0.25), 12)  # barrel on its side
    for i in range(5):
        moss((-0.2 + i * 0.4, -0.9 + (i % 2) * 1.6, 0.05), (0.35, 0.3, 0.12))


def shrine():
    box("stone", (1.6, 1.4, 0.3), (0, 0, 0.15))
    box("stone", (1.2, 1.0, 0.25), (0, 0, 0.42))
    for x in (-0.55, 0.55):
        for y in (-0.4, 0.4):
            cyl("planks", 0.07, (x, y, 0.55), (x, y, 1.9), 8)
    box("planks", (1.0, 0.8, 0.9), (0, -0.1, 1.0))
    box("dark", (0.5, 0.06, 0.6), (0, 0.31, 1.0))
    blob("brass", (0, 0.36, 1.0), (0.12, 0.05, 0.16), 1)  # small idol in the niche
    gable("tile_red", 1.2, 1.0, 1.9, 0.5, ridge="x", over=0.25, thick=0.08)
    cyl("rope", 0.012, (0.6, 0.55, 1.85), (0.6, 0.55, 1.5), 4)
    blob("paper", (0.6, 0.55, 1.38), (0.1, 0.1, 0.14), 1)
    for x in (-0.3, 0.0, 0.3):
        blob("paper", (x, 0.6, 0.62), (0.05, 0.05, 0.05), 1)  # offerings on the step


PROPS = {
    "sign_post": ("road", sign_post, "signpost post (arrows added by the game)"),
    "sign_arrow": ("road", sign_arrow, "signpost arrow board pointing +X"),
    "cairn": ("road", cairn, "roadside cairn"),
    "rest_stop": ("road", rest_stop, "rest stop: log bench and small roofed well"),
    "ruined_tower": ("field", ruined_tower, "ruined old tower"),
    "stone_circle": ("field", stone_circle, "mossy stone circle with an altar"),
    "abandoned_cart": ("field", abandoned_cart, "abandoned cart and crates"),
    "shrine": ("field", shrine, "small wayside shrine"),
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
        obj.name = obj.data.name = "field_" + key + "_" + VERSION
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(mvb.OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        report[key] = {"use": PROPS[key][0], "title": PROPS[key][2], "triangles": len(obj.data.polygons),
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2)}
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - min(lo[2], 0)) * 1.35
        cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.4), 135, 30, float(size))
        ra.save(ra.render(scene, os.path.join(mvb.OUT, "Previews"), 360, 360),
                os.path.join(mvb.OUT, "Previews", "_" + key + ".png"))
        bpy.data.objects.remove(cam, do_unlink=True)
        obj.hide_render = True
        print("FIELD_DONE", key, len(obj.data.polygons), flush=True)
    os.makedirs(os.path.join(mvb.OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(mvb.OUT, "Specifications", "field_props_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    old["sign_arrow_heights_m"] = list(SIGN_ARROW_Z)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
