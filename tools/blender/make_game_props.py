"""Build game-ready props from scratch: ground, bridge, camp and loot.

Run headless:
  blender -b --factory-startup --python tools/blender/make_game_props.py -- <out_dir>

Conventions (same as the other game resources): metres, Blender Z-up with the
prop front on +Y (exported glTF: Y-up, front -Z), origin on the ground.
Textures come from game_materials.py (seamless, world-scaled): UVs are a
per-face planar projection in object space divided by the texture's world size,
so neighbouring props share texel density. Small one-colour parts use constant
PBR materials.
"""

import json
import math
import os
import random
import sys

import bmesh
import bpy
import mathutils
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_materials as gm  # noqa: E402

TEXTURE_PX = {"grass_ground": 1024}
DEFAULT_PX = 512


# ---------------------------------------------------------------- materials

def image_from_array(name, rgb, colorspace, out_dir):
    h, w = rgb.shape[:2]
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[..., :3] = rgb
    img = bpy.data.images.new(name, w, h, alpha=False)
    img.colorspace_settings.name = colorspace
    # numpy rows are top-down; Blender pixels start at the bottom row.
    img.pixels[:] = rgba[::-1].ravel()
    path = os.path.join(out_dir, "Textures", name + ".png")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    img.pack()
    return img


def textured_material(key, out_dir, seed, version="v001", library=None):
    builder, world_size = (library or gm.LIBRARY)[key]
    px = TEXTURE_PX.get(key, DEFAULT_PX)
    base, normal, mr = builder(px, np.random.default_rng(seed))
    prefix = "prop_" + key + "_" + version
    imgs = (
        image_from_array(prefix + "_basecolor", base, "sRGB", out_dir),
        image_from_array(prefix + "_normal", normal, "Non-Color", out_dir),
        image_from_array(prefix + "_metallic_roughness", mr, "Non-Color", out_dir),
    )
    mat = bpy.data.materials.new("game_" + key + "_" + version)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tb, tn, tm = (nt.nodes.new("ShaderNodeTexImage") for _ in range(3))
    tb.image, tn.image, tm.image = imgs
    nm = nt.nodes.new("ShaderNodeNormalMap")
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    nt.links.new(tb.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(tm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    mat["world_size_m"] = world_size
    return mat


def constant_material(name, hex_colour, roughness, metallic=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    colour = gm.srgb(hex_colour) ** 2.2  # node colours are linear
    bsdf.inputs["Base Color"].default_value = (*colour, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    mat["world_size_m"] = 1.0
    return mat


# ---------------------------------------------------------------- geometry

def new_object(name, bm, material):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def box(name, material, size, centre, rotation=(0, 0, 0), grain=None):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    rot = mathutils.Euler(rotation).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(centre) @ rot, verts=bm.verts)
    obj = new_object(name, bm, material)
    obj["grain"] = grain or ""
    return obj


def cylinder(name, material, radius, depth, segments, start, end, grain="len"):
    """A cylinder between two points (for poles, logs, rope)."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segments, radius1=radius, radius2=radius, depth=depth)
    a, b = mathutils.Vector(start), mathutils.Vector(end)
    direction = (b - a).normalized()
    rot = mathutils.Vector((0, 0, 1)).rotation_difference(direction).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation((a + b) / 2) @ rot, verts=bm.verts)
    obj = new_object(name, bm, material)
    obj["grain"] = grain
    obj["grain_dir"] = tuple(direction)
    return obj


def world_uv(obj):
    """Planar UV per face along its dominant axis, scaled by the texture's world
    size. Wood grain follows the object's grain axis where it lies in the plane."""
    size = obj.data.materials[0].get("world_size_m", 1.0)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    layer = bm.loops.layers.uv.verify()
    grain = obj.get("grain", "")
    grain_dir = mathutils.Vector(obj.get("grain_dir", (0, 0, 1)))
    for f in bm.faces:
        n = f.normal
        axis = max(range(3), key=lambda i: abs(n[i]))
        a, b = [i for i in range(3) if i != axis]
        if grain in ("x", "y", "z"):
            g = "xyz".index(grain)
            if g == a:
                a, b = b, a  # grain runs along V
        elif grain == "len":
            # Pole/log: V along the length axis, U around it.
            g = max(range(3), key=lambda i: abs(grain_dir[i]))
            if g == a:
                a, b = b, a
        for loop in f.loops:
            co = loop.vert.co
            loop[layer].uv = (co[a] / size, co[b] / size)
    bm.to_mesh(obj.data)
    bm.free()


def join(name, parts, smooth_angle=None):
    for p in parts:
        world_uv(p)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    # Triangles only: n-gon caps stop the exporter from building tangents.
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    if smooth_angle:
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth_angle))
    else:
        bpy.ops.object.shade_flat()
    return obj


# ---------------------------------------------------------------- props

def ground_grass(m):
    bm = bmesh.new()
    verts = [bm.verts.new(v) for v in ((0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0))]
    bm.faces.new(verts)
    return join("ground_grass_tile_2m_v001", [new_object("tile", bm, m["grass_ground"])])


def bridge_deck(m):
    """1 m deck tile. Travel runs along local Y; planks lie across it (along X)."""
    parts = []
    width, gap = 0.235, 0.02
    for i in range(4):
        y = -0.5 + gap / 2 + width / 2 + i * (width + gap)
        tilt = (random.uniform(-0.01, 0.01), 0, 0)
        parts.append(box("plank", m["wood_planks"], (1.0, width, 0.05), (0, y, 0.035), tilt, grain="x"))
    for x in (-0.35, 0.35):
        parts.append(box("stringer", m["wood_planks"], (0.1, 1.0, 0.14), (x, 0, -0.06), grain="y"))
    return join("bridge_deck_1m_v001", parts)


def bridge_rail(m):
    """1 m rail along local Y, centred on x = 0; the code moves it to the deck edge."""
    parts = [
        box("post", m["wood_planks"], (0.1, 0.1, 1.4), (0, -0.45, 0.2), grain="z"),
        box("top_rail", m["wood_planks"], (0.07, 1.0, 0.08), (0, 0, 0.86), grain="y"),
        box("mid_rail", m["wood_planks"], (0.06, 1.0, 0.06), (0, 0, 0.48), grain="y"),
    ]
    return join("bridge_rail_1m_v001", parts)


def tent(m):
    """A-frame camp tent: 2.0 m wide, 2.4 m deep, 1.45 m ridge; opening on +Y."""
    half_w, half_l, ridge = 1.0, 1.2, 1.45
    parts = []
    for side in (-1, 1):
        bm = bmesh.new()
        rows, cols = 4, 7
        grid = []
        for r in range(rows + 1):
            t = r / rows
            row = []
            for c in range(cols + 1):
                s = c / cols
                x = side * half_w * t
                z = ridge * (1 - t) + 0.02 * t
                y = -half_l + 2 * half_l * s
                sag = 0.05 * math.sin(math.pi * s) * math.sin(math.pi * t)
                row.append(bm.verts.new((x - side * sag * 0.3, y, z - sag)))
            grid.append(row)
        for r in range(rows):
            for c in range(cols):
                quad = [grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]]
                bm.faces.new(quad if side > 0 else quad[::-1])
        parts.append(new_object("panel", bm, m["canvas"]))
    # Closed back wall and the two front flaps folded open.
    bm = bmesh.new()
    v = [bm.verts.new(p) for p in ((-half_w, -half_l, 0.02), (half_w, -half_l, 0.02), (0, -half_l, ridge))]
    bm.faces.new(v)
    parts.append(new_object("back", bm, m["canvas"]))
    for side in (-1, 1):
        bm = bmesh.new()
        hinge_bottom = mathutils.Vector((side * half_w, half_l, 0.02))
        hinge_top = mathutils.Vector((0, half_l, ridge))
        tip = mathutils.Vector((side * 0.15, half_l, 0.02))
        axis = (hinge_top - hinge_bottom).normalized()
        tip = hinge_bottom + mathutils.Matrix.Rotation(math.radians(-side * 55), 3, axis) @ (tip - hinge_bottom)
        pts = [hinge_bottom, hinge_top, tip] if side > 0 else [hinge_top, hinge_bottom, tip]
        bm.faces.new([bm.verts.new(p) for p in pts])
        parts.append(new_object("flap", bm, m["canvas"]))
    for y in (-half_l - 0.03, half_l + 0.03):
        parts.append(cylinder("pole", m["wood_planks"], 0.025, ridge + 0.08, 8, (0, y, 0), (0, y, ridge + 0.08)))
    parts.append(cylinder("ridge", m["wood_planks"], 0.022, 2 * half_l + 0.2, 8, (0, -half_l - 0.1, ridge + 0.02), (0, half_l + 0.1, ridge + 0.02)))
    for y, peg_y in ((-half_l - 0.03, -half_l - 0.8), (half_l + 0.03, half_l + 0.8)):
        parts.append(cylinder("rope", m["rope"], 0.008, 1.0, 4, (0, y, ridge), (0, peg_y, 0.03)))
        parts.append(box("peg", m["wood_planks"], (0.04, 0.04, 0.16), (0, peg_y, 0.04), grain="z"))
    for x in (-half_w - 0.05, half_w + 0.05):
        for y in (-half_l + 0.2, half_l - 0.2):
            parts.append(box("peg", m["wood_planks"], (0.035, 0.035, 0.12), (x, y, 0.03), grain="z"))
    obj = join("camp_tent_v001", parts, smooth_angle=40)
    return obj


def stone_lump(m, name, centre, scale, seed):
    rnd = random.Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
    for v in bm.verts:
        v.co *= 1.0 + rnd.uniform(-0.18, 0.12)
    bmesh.ops.scale(bm, vec=scale, verts=bm.verts)
    rot = mathutils.Euler((0, 0, rnd.uniform(0, math.tau))).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(centre) @ rot, verts=bm.verts)
    return new_object(name, bm, m["stone"])


def campfire(m):
    """Stone ring, a log teepee and an ash bed. Flame anchor: (0, 0, 0.22)."""
    parts = []
    for i in range(8):
        a = i / 8 * math.tau + 0.2
        r = 0.42
        parts.append(stone_lump(m, "stone", (math.cos(a) * r, math.sin(a) * r, 0.04),
                                (random.uniform(0.13, 0.17), random.uniform(0.1, 0.13), 0.085), i))
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, cap_ends=True, segments=16, radius=0.33)
    bmesh.ops.translate(bm, vec=(0, 0, 0.006), verts=bm.verts)
    parts.append(new_object("ash", bm, m["ash"]))
    for i in range(5):
        a = i / 5 * math.tau
        foot = (math.cos(a) * 0.27, math.sin(a) * 0.27, 0.03)
        top = (math.cos(a) * 0.04, math.sin(a) * 0.04, 0.36)
        parts.append(cylinder("log", m["wood_planks"], 0.04, 0.45, 6, foot, top))
    return join("campfire_v001", parts, smooth_angle=35)


def coin_pile(m):
    """About 0.3 m across: a short stack and scattered coins."""
    parts = []
    rnd = random.Random(5)
    spots = [(0, 0, k) for k in range(4)] + [(rnd.uniform(-0.12, 0.12), rnd.uniform(-0.12, 0.12), 0) for _ in range(6)]
    for i, (x, y, level) in enumerate(spots):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=0.045, radius2=0.045, depth=0.01)
        tilt = mathutils.Euler((rnd.uniform(-0.15, 0.15), rnd.uniform(-0.15, 0.15), rnd.uniform(0, math.tau)))
        mat = mathutils.Matrix.Translation((x, y, 0.006 + level * 0.011)) @ tilt.to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=mat, verts=bm.verts)
        parts.append(new_object("coin", bm, m["gold"]))
    return join("loot_coin_pile_v001", parts, smooth_angle=50)


def potion(m):
    """Red healing potion, 0.24 m tall, standing."""
    profile = [(0.0, 0.0), (0.06, 0.0), (0.075, 0.03), (0.08, 0.08), (0.07, 0.13), (0.03, 0.16), (0.022, 0.17), (0.022, 0.21), (0.028, 0.215), (0.0, 0.215)]
    bm = bmesh.new()
    rings = []
    seg = 10
    for r, z in profile:
        ring = [bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for a in (i / seg * math.tau for i in range(seg))]
        rings.append(ring)
    for r0, r1 in zip(rings, rings[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new([r0[i], r0[j], r1[j], r1[i]])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    glass = new_object("glass", bm, m["potion_glass"])
    cork = cylinder("cork", m["cork"], 0.02, 0.035, 8, (0, 0, 0.205), (0, 0, 0.24))
    return join("loot_potion_v001", [glass, cork], smooth_angle=60)


def ring_band(bm, profile, segments, rx, ry):
    """Open tube through elliptical rings: profile = [(height, scale), ...]."""
    rings = []
    for z, s in profile:
        rings.append([bm.verts.new((rx * s * math.cos(a), ry * s * math.sin(a), z))
                      for a in (i / segments * math.tau for i in range(segments))])
    for r0, r1 in zip(rings, rings[1:]):
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new([r0[i], r0[j], r1[j], r1[i]])


def armour(m):
    """Leather cuirass standing upright (reads far better from the 30 degree game
    camera than one lying flat): narrow waist, broad chest, shoulder straps, belt
    with an iron buckle and chest studs. 0.36 x 0.24 m, 0.5 m tall; front +Y."""
    bm = bmesh.new()
    ring_band(bm, [(0.0, 0.88), (0.07, 0.82), (0.17, 0.8), (0.29, 0.95), (0.4, 1.0), (0.46, 0.78)], 12, 0.18, 0.12)
    shell = new_object("shell", bm, m["leather"])
    mod = shell.modifiers.new("thick", "SOLIDIFY")
    mod.thickness = 0.012
    bpy.context.view_layer.objects.active = shell
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bm = bmesh.new()
    ring_band(bm, [(0.075, 0.86), (0.115, 0.86)], 12, 0.18, 0.12)
    belt = new_object("belt", bm, m["leather"])
    parts = [shell, belt]
    for x in (-0.085, 0.085):
        parts.append(box("strap", m["leather"], (0.045, 0.21, 0.016), (x, 0.0, 0.475), grain="y"))
    parts.append(box("buckle", m["iron"], (0.05, 0.02, 0.05), (0, 0.105, 0.095)))
    for x in (-0.07, 0.07):
        for z in (0.26, 0.34):
            parts.append(box("stud", m["iron"], (0.02, 0.012, 0.02), (x, 0.112 if z > 0.3 else 0.107, z)))
    return join("loot_armour_leather_v001", parts, smooth_angle=45)


# ---------------------------------------------------------------- main

def export(obj, path):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=True,
                              export_tangents=True, export_animations=False, export_yup=True)


def main():
    out_dir = sys.argv[sys.argv.index("--") + 1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    random.seed(3)
    m = {key: textured_material(key, out_dir, seed) for seed, key in enumerate(gm.LIBRARY)}
    m["rope"] = constant_material("game_rope_v001", "#a8916a", 0.9)
    m["gold"] = constant_material("game_gold_v001", "#d4a94a", 0.32, 1.0)
    m["iron"] = constant_material("game_iron_v001", "#626a6c", 0.45, 1.0)
    m["potion_glass"] = constant_material("game_potion_glass_v001", "#a32632", 0.12)
    m["cork"] = constant_material("game_cork_v001", "#a17d57", 0.85)

    builders = [ground_grass, bridge_deck, bridge_rail, tent, campfire, coin_pile, potion, armour]
    stats = {}
    for i, build in enumerate(builders):
        obj = build(m)
        obj.location.x = i * 3.0  # catalogue layout in the .blend only
        tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        loc = obj.location.copy()
        obj.location = (0, 0, 0)
        export(obj, os.path.join(out_dir, "Exports", obj.name + ".glb"))
        dims = obj.dimensions
        obj.location = loc
        stats[obj.name] = {
            "triangles": tris,
            "materials": [s.material.name for s in obj.material_slots],
            "size_m": [round(dims.x, 3), round(dims.y, 3), round(dims.z, 3)],
        }
        print("PROP", obj.name, tris, flush=True)
    bpy.context.preferences.filepaths.save_version = 0
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "game_props_v001.blend"), compress=True)
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "game_props_stats_v001.json"), "w", encoding="utf-8") as f:
        json.dump(stats, f, ensure_ascii=False, indent=2)
    print("PROPS_DONE")


if __name__ == "__main__":
    main()
