"""One landmark per outer region, tall enough to be spotted from a distance.

Run headless (one run builds, exports and previews all four):
  blender -b --factory-startup --python tools/blender/make_region_landmarks.py -- <out_dir> [key ...]

  old_fortress     (옛 성채 폐허)  broken curtain walls and a tall square watchtower
  seraph_fall      (세라프 추락지)  a giant half-buried wreck in a crater, cyan crystals
  mist_marsh       (안개 늪지)     drowned old trees around a pool and an old ferry dock
  ember_highland   (잿불 고원)     a rock hill with a cave mouth leaking embers

Uses the shape helpers and texture library of make_village_buildings. Static meshes,
front +Y (the side the region road arrives from), origin on the ground at the
footprint centre.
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
from make_village_buildings import blob, box, cone, cyl, tube  # noqa: E402

VERSION = "v001"


def flat(key, colour, roughness, metallic=0.0):
    """Plain coloured material registered under `key` for the shape helpers."""
    if key not in mvb.MATS:
        mvb.MATS[key] = v1.constant_material("landmark_" + key + "_" + VERSION, colour, roughness, metallic)
    return key


def crystal_cluster(centre, scale, rng):
    key = flat("crystal", "#62e4ff", 0.15)
    for i in range(5):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(0, 0.35) * scale
        h = rng.uniform(0.7, 1.6) * scale * (1.4 if i == 0 else 1.0)
        r = rng.uniform(0.14, 0.24) * scale
        x, y = centre[0] + math.cos(a) * d, centre[1] + math.sin(a) * d
        tilt = (rng.uniform(-0.35, 0.35), rng.uniform(-0.35, 0.35))
        top = (x + tilt[0] * h, y + tilt[1] * h, centre[2] + h)
        tube(key, [(x, y, centre[2] - 0.1), (x + tilt[0] * h * 0.75, y + tilt[1] * h * 0.75, centre[2] + h * 0.75), top],
             [r, r * 0.8, 0.01], seg=6)


def rubble(rng, count, inner, outer, key="stone", size=(0.5, 0.4, 0.35)):
    for _ in range(count):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(inner, outer)
        s = rng.uniform(0.6, 1.3)
        box(key, (size[0] * s, size[1] * s, size[2] * s), (math.cos(a) * d, math.sin(a) * d, size[2] * s / 2),
            rot=(rng.uniform(-0.2, 0.2), rng.uniform(-0.2, 0.2), rng.uniform(0, math.pi)))


def old_fortress():
    rng = np.random.default_rng(21)
    # Watchtower at the back left: 3.6 m square, 11 m tall, battlements and a broken roof frame.
    tx, ty, side, height = -1.6, -1.4, 3.6, 8.4
    for k, (dx, dy, w, d) in enumerate(((0, side / 2, side, 0.6), (0, -side / 2, side, 0.6),
                                         (side / 2, 0, 0.6, side), (-side / 2, 0, 0.6, side))):
        box("stone", (w, d, height), (tx + dx, ty + dy, height / 2))
        for z in (2.8, 5.0, 7.0):
            if dy > 0 or dx > 0:
                box("dark", (0.25 if w > 1 else 0.62, 0.62 if w > 1 else 0.25, 0.8),
                    (tx + dx * 1.01 + (0.3 if w > 1 else 0), ty + dy * 1.01, z))  # arrow slits
    box("stone", (side + 0.5, side + 0.5, 0.4), (tx, ty, height + 0.2))  # corbel course
    for j in range(3):  # battlements
        off = -side / 2 + 0.45 + j * (side - 0.9) / 2
        for dx, dy in ((off, side / 2 + 0.05), (off, -side / 2 - 0.05), (side / 2 + 0.05, off),
                       (-side / 2 - 0.05, off)):
            box("stone", (0.55, 0.55, 0.7), (tx + dx, ty + dy, height + 0.75))
    for x in (-1.2, 0.0, 1.2):
        box("planks", (0.18, side + 0.2, 0.18), (tx + x, ty, height + 1.2), rot=(0.18 * (x + 1), 0, 0))
    cyl("planks", 0.07, (tx + 1.1, ty + 1.1, height + 0.4), (tx + 1.1, ty + 1.1, height + 2.6), 6)
    box("tile_red", (1.2, 0.05, 0.75), (tx + 1.75, ty + 1.1, height + 2.2), rot=(0, 0.08, 0))  # torn banner
    box("dark", (1.2, 0.2, 2.2), (tx, ty + side / 2 + 0.05, 1.1))  # tower door
    box("stone", (1.6, 0.4, 0.25), (tx, ty + side / 2 + 0.35, 2.35))  # lintel
    # Curtain walls: one running right from the tower, one forward, both broken with gaps.
    for x0, x1, top in ((0.3, 2.2, 4.6), (2.9, 4.4, 2.6)):
        box("stone", (x1 - x0, 1.0, top), ((x0 + x1) / 2, ty, top / 2))
        for x in np.arange(x0 + 0.3, x1, 0.75):
            box("stone", (0.45, 1.05, 0.55), (x, ty, top + 0.27))
    for y0, y1, top in ((ty + side / 2, 1.8, 3.8), (2.6, 3.6, 1.6)):
        box("stone", (1.0, y1 - y0, top), (tx - 1.2, (y0 + y1) / 2, top / 2))
        for y in np.arange(y0 + 0.3, y1, 0.75):
            box("stone", (1.05, 0.45, 0.5), (tx - 1.2, y, top + 0.25))
    # Gate arch remnant in front.
    for x in (1.0, 2.8):
        box("stone", (0.8, 0.9, 3.4), (x, 2.8, 1.7))
    box("stone", (2.8, 0.9, 0.6), (1.9, 2.8, 3.7), rot=(0, 0.12, 0))
    rubble(rng, 18, 2.5, 5.0)
    for i in range(7):
        a = rng.uniform(0, math.tau)
        blob("needles", (tx + math.cos(a) * 1.9, ty + math.sin(a) * 1.9, rng.uniform(0.4, 6.0)), (0.5, 0.5, 0.2), 1)


def seraph_fall():
    rng = np.random.default_rng(22)
    hull = flat("hull", "#d8d2c2", 0.35, 0.3)
    trim = flat("trim", "#b88d3a", 0.3, 0.85)
    ash = flat("scorch", "#3a3532", 0.95)
    # Crater rim of torn earth and stone.
    for a in np.linspace(0, math.tau, 22)[:-1]:
        r = 4.6 + rng.uniform(-0.3, 0.4)
        blob("stone" if rng.uniform() < 0.5 else "bark", (math.cos(a) * r, math.sin(a) * r, 0.25),
             (rng.uniform(0.6, 1.0), rng.uniform(0.5, 0.8), rng.uniform(0.35, 0.6)), 1)
    cyl(ash, 4.2, (0, 0, -0.02), (0, 0, 0.04), 24)  # scorched crater floor
    # The wreck: a broad hull torn open at the top, driven into the ground at an angle.
    lean, yaw = math.radians(34), math.radians(-25)
    axis = np.array([math.sin(lean) * math.cos(yaw), math.sin(lean) * math.sin(yaw), math.cos(lean)])
    base = np.array([-0.6, -0.4, -1.4])
    pts = [tuple(base + axis * t) for t in (0, 2.5, 5.0, 7.2)]
    tube(hull, pts, [1.8, 1.9, 1.75, 1.5], seg=12)
    top = base + axis * 7.2
    cyl("dark", 1.35, tuple(top - axis * 0.05), tuple(top + axis * 0.02), 12)  # torn-open end
    for k in range(7):  # jagged broken plating around the opening
        a = k / 7 * math.tau + 0.3
        side0 = np.cross(axis, [0, 0, 1])
        side0 /= np.linalg.norm(side0)
        up0 = np.cross(side0, axis)
        rim = top + (side0 * math.cos(a) + up0 * math.sin(a)) * 1.45 + axis * rng.uniform(0.2, 0.9)
        box(hull, (0.5, 0.12, rng.uniform(0.8, 1.6)), tuple(rim), rot=(rng.uniform(-0.4, 0.4), lean, yaw + a))
    for t, r in ((1.6, 1.95), (3.9, 1.95), (6.2, 1.66)):
        p = base + axis * t
        cyl(trim, r, tuple(p - axis * 0.14), tuple(p + axis * 0.14), 12)  # golden rings
    cyl(trim, 0.55, tuple(base + axis * 4.5 + np.array([0, 0, 1.75])), tuple(base + axis * 4.5 + np.array([0, 0, 1.95])), 10)
    # Wings of overlapping feather plates: one raised and fanned, one torn off lying in the crater.
    side = np.cross(axis, [0, 0, 1])
    side /= np.linalg.norm(side)
    root = base + axis * 4.6
    for k in range(5):
        spread = 0.35 + k * 0.22
        length = 4.2 - k * 0.45
        direction = side * math.cos(spread) + np.array([0, 0, 1]) * math.sin(spread)
        centre = root + side * 1.6 + direction * length / 2
        angle = math.atan2(direction[2], math.hypot(direction[0], direction[1]))
        box(hull, (length, 0.9, 0.12), tuple(centre), rot=(0, -angle, yaw - math.pi / 2))
        box(trim, (length, 0.12, 0.14), tuple(centre + np.array([0, 0, 0.3])), rot=(0, -angle, yaw - math.pi / 2))
    for k in range(4):
        box(hull, (3.4 - k * 0.5, 0.85, 0.12), (2.0 + k * 0.25, 2.4 - k * 0.35, 0.12 + k * 0.03),
            rot=(0.05, -0.08, 0.5 + k * 0.28))
    rubble(rng, 12, 1.8, 4.2, key=hull, size=(0.6, 0.35, 0.12))  # hull plating shards
    # Cyan crystals grown through the wreck and around the crater.
    for p, s in (((1.8, -2.0, 0.0), 2.0), ((-2.7, 1.3, 0.0), 1.6), ((2.9, 0.4, 0.0), 1.3),
                 ((-1.5, -3.1, 0.0), 1.5), ((0.4, 3.1, 0.0), 1.2), (tuple(top - axis * 0.4), 1.2),
                 ((-3.4, -1.0, 0.0), 1.1), ((3.2, -2.6, 0.0), 1.0), ((-0.6, 1.9, 0.0), 0.9)):
        crystal_cluster(p, s, rng)


def drowned_tree(x, y, height, lean, rng):
    bark = flat("dead_bark", "#4a4238", 0.9)
    top = (x + math.cos(lean) * height * 0.22, y + math.sin(lean) * height * 0.22, height)
    tube(bark, [(x, y, -0.3), (x + (top[0] - x) * 0.4, y + (top[1] - y) * 0.4, height * 0.45), top],
         [0.42, 0.3, 0.06], seg=8)
    for i in range(5):
        t = rng.uniform(0.45, 0.9)
        sx, sy, sz = x + (top[0] - x) * t, y + (top[1] - y) * t, height * t
        a = rng.uniform(0, math.tau)
        length = rng.uniform(1.0, 2.2) * (1.1 - t * 0.5)
        end = (sx + math.cos(a) * length, sy + math.sin(a) * length, sz + rng.uniform(0.3, 1.0))
        tube(bark, [(sx, sy, sz), ((sx + end[0]) / 2, (sy + end[1]) / 2, (sz + end[2]) / 2 + 0.2), end],
             [0.12, 0.07, 0.02], seg=5)
    for root in range(4):
        a = root / 4 * math.tau + rng.uniform(-0.3, 0.3)
        tube(bark, [(x, y, 0.3), (x + math.cos(a) * 0.9, y + math.sin(a) * 0.9, 0.15),
                    (x + math.cos(a) * 1.4, y + math.sin(a) * 1.4, -0.2)], [0.18, 0.12, 0.05], seg=5)
    blob("needles", (top[0], top[1], height * 0.7), (0.5, 0.45, 0.25), 1)  # hanging moss


def mist_marsh():
    rng = np.random.default_rng(23)
    water = flat("pool", "#2b4a4a", 0.12)
    # Still pool behind the dock.
    cyl(water, 4.4, (0.4, -1.4, -0.02), (0.4, -1.4, 0.05), 28)
    for a in np.linspace(0, math.tau, 18)[:-1]:
        blob("bark", (0.4 + math.cos(a) * 4.5, -1.4 + math.sin(a) * 4.1, 0.05), (0.6, 0.45, 0.14), 1)  # muddy bank
    # Old ferry dock reaching from the front bank into the pool.
    for y in (2.6, 1.4, 0.2, -1.0, -2.2):
        for x in (-0.65, 0.65):
            cyl("planks", 0.11, (x, y, -0.3), (x, y, 0.85 if y > 1 else 0.75), 8)
    for i, y in enumerate(np.arange(2.8, -2.4, -0.34)):
        if i not in (7, 11):  # missing boards
            box("planks", (1.6, 0.3, 0.07), (0, y, 0.62 + 0.04 * (i % 2)), rot=(0, 0.04 * ((i % 3) - 1), 0))
    cyl("planks", 0.09, (-0.9, -2.2, 0.2), (-0.9, -2.2, 2.9), 8)  # lantern post at the end
    box("planks", (0.6, 0.08, 0.08), (-0.65, -2.2, 2.85))
    box("iron_band", (0.26, 0.26, 0.34), (-0.4, -2.2, 2.55))
    box("lamp", (0.18, 0.18, 0.24), (-0.4, -2.2, 2.55))
    # The ferry raft, half sunk beside the dock, and its guide rope post.
    box("planks", (1.8, 3.0, 0.22), (1.9, -2.1, 0.08), rot=(0.06, -0.12, 0.2))
    for x in (1.2, 2.6):
        box("planks", (0.12, 3.0, 0.3), (x, -2.1 + (x - 1.9) * 0.2, 0.25), rot=(0.06, -0.12, 0.2))
    cyl("planks", 0.13, (3.4, -4.6, -0.2), (3.4, -4.6, 2.2), 8)
    cyl("rope", 0.03, (0.65, -2.2, 0.8), (3.4, -4.6, 2.0), 4)
    # Drowned old trees standing in the water, tall enough to read from far away.
    drowned_tree(-2.4, -2.6, 8.0, 0.6, rng)
    drowned_tree(2.9, 0.2, 6.5, 2.4, rng)
    drowned_tree(-0.4, -4.8, 7.2, -1.2, rng)
    for i in range(14):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(3.4, 4.8)
        cone("needles", 0.22, 0.0, rng.uniform(0.8, 1.4), (0.4 + math.cos(a) * d, -1.4 + math.sin(a) * d), seg=5)


def ember_highland():
    rng = np.random.default_rng(24)
    ember = flat("ember", "#ff7a2a", 0.4)
    ash = flat("ash_rock", "#4b4541", 0.9)
    # Rock hill built from heaped boulders, highest at the back.
    for i in range(26):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(0, 3.6)
        x, y = math.cos(a) * d, math.sin(a) * d - 0.8
        if y > 1.0 and abs(x) < 1.6:
            continue  # keep the cave mouth open
        h = 7.5 * (1 - d / 4.8) * (0.75 if y > 0 else 1.0)
        blob("stone" if i % 3 else ash, (x, y, h * 0.5), (rng.uniform(1.4, 2.2), rng.uniform(1.3, 2.0), max(1.0, h * 0.55)), 2)
    blob("stone", (0.2, -1.4, 6.6), (1.3, 1.2, 1.8), 2)  # summit crag
    blob(ash, (-1.2, -1.0, 7.4), (0.7, 0.6, 1.2), 1)
    # Cave mouth facing front: dark hollow framed by timber supports.
    blob("dark", (0, 1.6, 1.2), (1.4, 0.9, 1.5), 2)
    for x in (-1.2, 1.2):
        cyl("planks", 0.14, (x, 2.3, 0), (x, 2.3, 2.6), 8)
    box("planks", (2.9, 0.3, 0.3), (0, 2.3, 2.65))
    box("planks", (0.3, 0.3, 1.0), (1.0, 2.6, 0.5), rot=(0.5, 0, 0.2))  # fallen prop
    # Embers spilling out of the cave and glowing in the cracks.
    for i in range(22):
        x = rng.uniform(-1.3, 1.3)
        y = rng.uniform(1.9, 4.2)
        blob(ember, (x, y, 0.08), (rng.uniform(0.16, 0.32),) * 2 + (0.1,), 1)
    blob(ember, (0.0, 2.1, 0.12), (1.0, 0.7, 0.16), 2)  # glowing spill at the mouth
    for p in ((0.0, 1.7, 0.6), (-0.5, 1.6, 0.9), (0.6, 1.8, 0.5), (0.1, 1.4, 1.4)):
        blob(ember, p, (0.45, 0.32, 0.28), 1)
    for i in range(10):  # glowing cracks running up the front of the hill
        x = rng.uniform(-3.0, 3.0)
        z = rng.uniform(1.0, 5.0)
        y = 2.2 - z * 0.45 + rng.uniform(-0.2, 0.2) - abs(x) * 0.35
        box(ember, (0.14, 0.5, 1.2), (x, y, z), rot=(0.6, rng.uniform(-0.5, 0.5), 0))
    blob(ash, (-2.6, 2.6, 0.3), (0.7, 0.6, 0.4), 1)
    blob(ash, (2.7, 2.4, 0.25), (0.6, 0.5, 0.3), 1)
    rubble(rng, 10, 3.6, 4.8, key=ash)


LANDMARKS = {
    "old_fortress": ("field", old_fortress, "old fortress ruin with a watchtower"),
    "seraph_fall": ("field", seraph_fall, "half-buried seraph wreck with cyan crystals"),
    "mist_marsh": ("field", mist_marsh, "drowned trees and an old ferry dock"),
    "ember_highland": ("field", ember_highland, "rock hill cave mouth leaking embers"),
}


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    mvb.OUT = os.path.abspath(args[0])
    keys = args[1:] or list(LANDMARKS)
    mvb.BUILDINGS.clear()
    mvb.BUILDINGS.update(LANDMARKS)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    import render_lodw_assembly as ra  # noqa: E402
    scene = bpy.context.scene
    ra.setup_render(scene, 24)
    os.makedirs(os.path.join(mvb.OUT, "Previews"), exist_ok=True)
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, -0.001))
    bpy.context.active_object.data.materials.append(ra.clay("floor", (0.34, 0.36, 0.33)))
    report = {}
    for key in keys:
        obj = mvb.build(key)
        obj.name = obj.data.name = "landmark_" + key + "_" + VERSION
        pts = np.array([v.co[:] for v in obj.data.vertices])
        lo, hi = pts.min(0), pts.max(0)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        obj.select_set(True)
        path = os.path.join(mvb.OUT, "Exports", obj.name + ".glb")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True,
                                  export_apply=True)
        report[key] = {"use": LANDMARKS[key][0], "title": LANDMARKS[key][2], "triangles": len(obj.data.polygons),
                       "materials": [m.name for m in obj.data.materials],
                       "footprint_m": [round(float(hi[0] - lo[0]), 2), round(float(hi[1] - lo[1]), 2)],
                       "height_m": round(float(hi[2]), 2)}
        size = max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - min(lo[2], 0)) * 1.35
        cam = ra.camera(scene, (0, 0, float(hi[2]) * 0.4), 135, 30, float(size))
        ra.save(ra.render(scene, os.path.join(mvb.OUT, "Previews"), 420, 420),
                os.path.join(mvb.OUT, "Previews", "_" + key + ".png"))
        bpy.data.objects.remove(cam, do_unlink=True)
        obj.hide_render = True
        print("LANDMARK_DONE", key, len(obj.data.polygons), [round(float(v), 2) for v in (*lo, *hi)], flush=True)
    os.makedirs(os.path.join(mvb.OUT, "Specifications"), exist_ok=True)
    spec = os.path.join(mvb.OUT, "Specifications", "region_landmarks_" + VERSION + ".json")
    old = json.load(open(spec, encoding="utf-8")) if os.path.exists(spec) else {}
    old.update(report)
    with open(spec, "w", encoding="utf-8") as f:
        json.dump(old, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
