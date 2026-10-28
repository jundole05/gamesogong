"""Build the game NPC Leon (federation investigator) on the adult male LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_leon.py -- <out_dir>

Reused from LODW v010: rig and clips, hands, shoes, the base trousers (below the
tunic hem) and the exposed skin. The head is reshaped (male_face: tapered jaw,
chin forward, lower crown, slightly larger eyes, narrower nose) and repainted with
face_paint (straight heavy brows, light liner, beard shadow); the hair is grown
with hair_gen.make_short. New parts, all skinned to the common rig:
  - uniform: fitted blue tunic to the upper thigh (the robe generators of
    make_npc_mira with tight sleeves and little flare), silver cuffs, hem and front
    trim, a blue collar narrowing to the neck, dark leather belt with silver buckle
  - metal pauldrons: shells lifted off the tunic over each shoulder
  - gold federation emblem on the left chest, leather notebook at the right hip
Character front is +Y, left is +X (rig rest A-pose).
"""

import json
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import face_paint  # noqa: E402
import hair_gen  # noqa: E402
import make_game_props as v1  # noqa: E402
import make_npc_mira as base  # noqa: E402
import male_face  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
ROOT = base.ROOT
base.SRC = ROOT + "Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend"
base.RIG = "rig_hum_adult_common_v001"
base.P = "hum_adult_{}_lodw_v010"
base.KS = 1.0
base.NAME = NAME = "hum_npc_leon_{}_" + VERSION
base.VERSION = VERSION
base.PREFIX = PREFIX = "npc_leon"
base.WAIST_Z, base.COLLAR_Z, base.HEM_Z, base.SKIRT_TOP = 0.90, 1.43, 0.80, 1.0
base.SLEEVE_FLARE = 0.006
base.BODY_OFFSET, base.SLEEVE_OFFSET = 0.013, 0.009
base.SKIRT_FLARE = 0.045

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x426891, hair 0x423830, accent 0xd0d9da.
UNIFORM = ("#2c4664", "#4f76a2")
SILVER = "#c3ccd0"
GOLD = "#d9b46e"
LEATHER = "#3b2d24"
FACE = dict(skin="#d9ae8f", blush="#c98672", blush_amount=0.08, lips="#9c6153", brow="#3b2a22",
            iris="#4b6684", age=0.15, keep_shading=0.35, brow_weight=1.3, brow_arch=0.35,
            liner=0.45, lashes=False, lip_strength=0.7, stubble=0.9, stubble_colour="#4a3a32")
HAIR = dict(dark="#241b17", light="#5e4a3d", front=0.058, side=0.022, back=-0.085, crown=0.012,
            fringe=0.009, whorl=(0.02, -0.35, 1.0), volume=0.009, tufts=0.03)
COLLAR = (1.398, 1.478)


def part_object(o, name):
    o.name = o.data.name = NAME.format(name)
    o["grain"] = ""
    v1.world_uv(o)
    return o


def join(objects):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    return bpy.context.view_layer.objects.active


def triangulate(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = True


def build_collar(rig, robe, torso, material):
    z0, z1 = COLLAR
    collar = npc_gear.neck_collar("collar", robe, torso, material, z0, z1)
    part_object(collar, "collar")
    weights = [{"neck": t, "chest": 1 - t} for t in
               (base.smooth((v.co.z - z0) / (z1 - z0)) * 0.6 for v in collar.data.vertices)]
    base.rig_mesh(collar, rig, weights)
    return collar


def build_belt(rig, gown, leather, silver):
    pts = [v.co.copy() for o in gown for v in o.data.vertices]
    z0, z1 = 0.945, 0.995
    profile = base.horizontal_profile(pts, (z0 + z1) / 2, 0.03)
    belt = base.lofted_tube("belt", 32, 1, lambda a, t: Vector((
        math.cos(a) * (base.sample(profile, a) + 0.006), math.sin(a) * (base.sample(profile, a) + 0.006),
        z1 - (z1 - z0) * t)))
    belt.data.materials.append(leather)
    front = Vector((0, base.sample(profile, math.pi / 2) + 0.012, (z0 + z1) / 2))
    buckle = npc_gear.rounded_box("buckle", silver, front, (1, 0, 0), (0, 0, 1), (0.05, 0.042, 0.01), 0.004)
    for p in (belt, buckle):
        p["grain"] = ""
        v1.world_uv(p)
    belt = part_object(join([belt, buckle]), "belt")
    base.rig_mesh(belt, rig, [{"pelvis": 0.6, "spine_01": 0.4}] * len(belt.data.vertices))
    return belt, (z0 + z1) / 2


def shell(name, bvh, centre, axis, up, along, spread, lift, material, rows=6, cols=12):
    """Curved plate over a limb: the garment surface round `axis` (from `centre`),
    `along` (start, end) metres down the axis, `spread` radians either side of `up`,
    lifted `lift` off the surface; thickened."""
    side = axis.cross(up).normalized()
    up = side.cross(axis).normalized()
    bm = bmesh.new()
    grid = []
    for r in range(rows + 1):
        d = along[0] + (along[1] - along[0]) * r / rows
        row = []
        for c in range(cols + 1):
            a = -spread + 2 * spread * c / cols
            out = up * math.cos(a) + side * math.sin(a)
            origin = centre + axis * d
            hit, n, _, _ = bvh.ray_cast(origin + out * 0.4, -out)
            p = (hit if hit is not None else origin + out * 0.06) + out * lift
            row.append(bm.verts.new(p))
        grid.append(row)
    for r in range(rows):
        for c in range(cols):
            bm.faces.new([grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]])
    bm.normal_update()
    for f in bm.faces:
        if f.normal.dot(f.calc_center_median() - (centre + axis * along[0])) < 0:
            f.normal_flip()
    inner = [v for v in bm.verts if not v.is_boundary]
    bmesh.ops.smooth_vert(bm, verts=inner, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    sol = obj.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.006
    sol.offset = -1.0
    sol.use_rim = True
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return obj


def build_pauldrons(rig, robe, silver):
    """Two overlapping metal plates over each shoulder, following the upper arm."""
    bvh = hair_gen.bvh_of([robe])
    plates = []
    for side in ("L", "R"):
        bone = rig.data.bones["upperarm." + side]
        centre = bone.head_local.copy()
        axis = (bone.tail_local - bone.head_local).normalized()
        for along, spread, lift in (((-0.045, 0.085), 1.75, 0.012), ((0.07, 0.13), 1.5, 0.018)):
            p = shell("pauldron", bvh, centre, axis, Vector((0, 0, 1)), along, spread, lift, silver)
            p["grain"] = ""
            v1.world_uv(p)
            weights = []
            for v in p.data.vertices:
                w = base.smooth(((v.co - centre).dot(axis) + 0.02) / 0.08)
                weights.append({"upperarm." + side: w, "clavicle." + side: 1 - w})
            base.rig_mesh(p, rig, weights)
            plates.append(p)
    return part_object(join(plates), "pauldrons")


def build_badges(rig, robe, skirt, belt, gold, leather, silver):
    """Gold emblem on the left chest and a leather notebook at the right front hip."""
    bvh = hair_gen.bvh_of([robe])
    hit, n, _, _ = bvh.ray_cast(Vector((0.075, 1.0, 1.32)), Vector((0, -1, 0)))
    disc = v1.cylinder("emblem", gold, 0.022, 0.006, 12, hit + n * 0.002, hit + n * 0.008)
    gem = npc_gear.rounded_box("emblem_star", gold, hit + n * 0.011, (1, 0, 0), (0, 0, 1), (0.014, 0.022, 0.006),
                               0.002)
    emblem = [disc, gem]
    for p in emblem:
        p["grain"] = ""
        v1.world_uv(p)
    emblem = part_object(join(emblem), "emblem")
    base.rig_mesh(emblem, rig, [{"chest": 1.0}] * len(emblem.data.vertices))

    bvh = hair_gen.bvh_of([skirt, belt])
    hit, n, _, _ = bvh.ray_cast(Vector((-0.105, 1.0, 0.905)), Vector((0, -1, 0)))
    out = Vector((n.x, n.y, 0)).normalized()
    up = Vector((0, 0, 1))
    right = up.cross(out).normalized()
    centre = hit + out * 0.014
    book = npc_gear.rounded_box("notebook", leather, centre, right, up, (0.075, 0.1, 0.024), 0.004)
    clasp = npc_gear.rounded_box("clasp", silver, centre + out * 0.013, right, up, (0.012, 0.03, 0.004), 0.0015)
    for p in (book, clasp):
        p["grain"] = ""
        v1.world_uv(p)
    book = part_object(join([book, clasp]), "notebook")
    base.rig_mesh(book, rig, [{"pelvis": 1.0}] * len(book.data.vertices))
    return emblem, book


def main():
    out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    bpy.ops.wm.open_mainfile(filepath=base.SRC)
    rig = bpy.data.objects[base.RIG]
    base.DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    obj = {k: bpy.data.objects[base.P.format(k)] for k in (
        "head_resident_calm", "hair_low_tied", "torso", "arm_L", "arm_R", "leg_L", "leg_R",
        "hand_L", "hand_R", "shoe_L", "shoe_R", "bottom", "top_work")}

    uniform = base.cloth_material("uniform", *UNIFORM, out_dir, 21)
    silver = v1.constant_material(PREFIX + "_silver_" + VERSION, SILVER, 0.35, 0.9)
    gold = v1.constant_material(PREFIX + "_gold_" + VERSION, GOLD, 0.35, 1.0)
    leather = v1.constant_material(PREFIX + "_leather_" + VERSION, LEATHER, 0.7)

    robe_top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], uniform)
    robe_top = base.add_bands(rig, robe_top, silver, obj["torso"], collar=False)
    collar = build_collar(rig, robe_top, obj["torso"], uniform)
    skirt = base.build_skirt(rig, obj["torso"], uniform, silver)
    belt, belt_z = build_belt(rig, [robe_top, skirt], leather, silver)
    pauldrons = build_pauldrons(rig, robe_top, silver)
    emblem, notebook = build_badges(rig, robe_top, skirt, belt, gold, leather, silver)

    head = obj["head_resident_calm"]
    male_face.apply(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    hair.name = hair.data.name = NAME.format("hair_short")
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

    # Hide body under the tunic: keep the neck, the skin just above the wrists and the trousers below the hem.
    for side in ("L", "R"):
        wrist, axis = base.wrist_axis(rig, side)
        base.delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    base.delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 for v in vs) or all(math.hypot(v.x, v.y) > 0.1 for v in vs))
    base.delete_faces(obj["bottom"], lambda vs: all(v.z > base.HEM_Z + 0.07 for v in vs))
    for key in ("torso", "arm_L", "arm_R"):
        for mod in list(obj[key].modifiers):
            if mod.type == "MASK":
                obj[key].modifiers.remove(mod)

    for key in ("hair_low_tied", "top_work"):
        bpy.data.objects.remove(obj.pop(key), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "neck", "arm_L": "wrist_L", "arm_R": "wrist_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers"}
    for key, new in renames.items():
        obj[key].name = obj[key].data.name = NAME.format(new)
    for o in (collar, belt, pauldrons, emblem, notebook):
        triangulate(o)

    parts = {o.name: o for o in bpy.data.objects if o.type == "MESH"}
    stats = {}
    for name, o in sorted(parts.items()):
        deps = bpy.context.evaluated_depsgraph_get()
        ev = o.evaluated_get(deps)
        mesh = ev.to_mesh()
        mesh.calc_loop_triangles()
        stats[name] = {"triangles": len(mesh.loop_triangles), "materials": [m.name for m in o.data.materials]}
        ev.to_mesh_clear()
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_leon_" + VERSION + ".blend"),
                                compress=True)

    # Game GLB: one mesh per texture set.
    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_short"],
        "uniform": ["robe_top", "collar", "robe_skirt", "belt", "pauldrons", "emblem", "notebook"],
        "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"],
    }
    exported = []
    for set_name, keys in sets.items():
        copies = []
        for key in keys:
            src = bpy.data.objects[NAME.format(key)]
            c = src.copy()
            c.data = src.data.copy()
            bpy.context.scene.collection.objects.link(c)
            bpy.context.view_layer.objects.active = c
            for mod in list(c.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(c)
        merged = join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_leon_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_leon_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "leon_parts_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("LEON_DONE", total, flush=True)


if __name__ == "__main__":
    main()
