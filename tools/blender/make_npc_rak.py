"""Build the game NPC Rak (raider) on the adult male LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_rak.py -- <out_dir>

Reuses (no new face design):
  - Leon's head shape and face paint, darker brows and a heavier beard shadow
  - the work shirt recoloured dark (make_npc_doran.recolour_shirt)
  - Saha's long cloak (make_npc_saha.build_cloak) in dark purple, Leon's belt
New parts, all skinned to the common rig:
  - cloth face mask over the nose, mouth and chin, hanging straight from the nose
  - dagger in a leather sheath on the right hip
  - short dark hair (hair_gen.make_short)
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
import make_npc_doran as doran  # noqa: E402
import make_npc_leon as leon  # noqa: E402
import make_npc_mira as base  # noqa: E402
import make_npc_saha as saha  # noqa: E402
import male_face  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
base.SRC = doran.base.SRC
base.RIG = "rig_hum_adult_common_v001"
base.P = "hum_adult_{}_lodw_v010"
base.KS = saha.KS = 1.0
base.NAME = doran.NAME = leon.NAME = saha.NAME = saha.yena.NAME = NAME = "hum_npc_rak_{}_" + VERSION
base.VERSION = doran.VERSION = VERSION
base.PREFIX = doran.PREFIX = PREFIX = "npc_rak"
face_paint.IRIS_BY_SIZE = True

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x624950, hair 0x302b31, accent 0xa87965.
doran.SHIRT = "#3d3538"
CLOAK = ("#38263a", "#5d4159")
LEATHER = "#3a2a22"
STEEL = "#8d8f94"
FACE = dict(leon.FACE, brow="#241c1c", iris="#5a4a3e", stubble=1.0, stubble_colour="#3a2f2c", age=0.25)
HAIR = dict(leon.HAIR, dark="#1f1a1c", light="#4f4448", tufts=0.022)


def build_mask(rig, head, centre, eye_z, cloth, cols=24, rows=10):
    """Cloth over the nose, mouth and chin: per column round the face, from just
    under the eyes (lower toward the ears) down past the chin. Each row is kept at
    least as far out as the row above (scaled a little), so the cloth hangs from
    the nose instead of following the lips."""
    bvh = hair_gen.bvh_of([head])
    cy = centre.y - 0.01
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    grid = []
    prev = None
    for r in range(rows + 1):
        t = r / rows
        row, reach = [], []
        for k in range(cols + 1):
            s = k / cols * 2 - 1
            a = s * math.radians(100)
            side = base.smooth((abs(a) - math.radians(25)) / math.radians(65))
            z_top = eye_z - 0.024 - 0.01 * side
            z_bot = eye_z - 0.128 + 0.07 * side ** 1.3
            z = z_top + (z_bot - z_top) * t
            d = Vector((math.sin(a), math.cos(a), 0.0))
            o = Vector((0, cy, z))
            hit, n, _, _ = bvh.ray_cast(o + d * 0.25, -d)
            dist = (hit - o).length if hit is not None else 0.07
            dist += 0.006 + 0.005 * (1 - side)  # clear the nose tip
            if prev is not None:
                dist = max(dist, prev[k] - 0.006 * (1 - side))
            reach.append(dist)
            p = o + d * dist
            if r == rows:  # the lower edge tucks in a little under the chin
                p += Vector((0, -0.008 * (1 - side), -0.006))
            row.append(bm.verts.new(p))
        prev = reach
        grid.append(row)
    for r in range(rows):
        for k in range(cols):
            f = bm.faces.new([grid[r][k], grid[r + 1][k], grid[r + 1][k + 1], grid[r][k + 1]])
            for loop, (i, j) in zip(f.loops, ((k, r), (k, r + 1), (k + 1, r + 1), (k + 1, r))):
                loop[uv].uv = (i / cols, 1 - j / rows * 0.5)
    bm.normal_update()
    for f in bm.faces:
        m = f.calc_center_median()
        if f.normal.dot(Vector((m.x, m.y - cy, 0))) < 0:
            f.normal_flip()
    mesh = bpy.data.meshes.new("mask")
    bm.to_mesh(mesh)
    bm.free()
    mask = bpy.data.objects.new("mask", mesh)
    bpy.context.scene.collection.objects.link(mask)
    mask.data.materials.append(cloth)
    sol = mask.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.003
    sol.offset = -1.0
    bpy.context.view_layer.objects.active = mask
    bpy.ops.object.modifier_apply(modifier=sol.name)
    mask = doran.part_object(mask, "mask")
    base.rig_mesh(mask, rig, [{"head": 1.0}] * len(mask.data.vertices))
    return mask


def build_dagger(rig, belt, bottom, leather, steel):
    """Dagger hanging hilt-up in a sheath from the belt at the right hip, angled forward."""
    bvh = hair_gen.bvh_of([belt, bottom])
    hit, n, _, _ = bvh.ray_cast(Vector((-1.0, 0.03, 0.93)), Vector((1, 0, 0)))
    out = Vector((n.x, n.y, 0)).normalized()
    down = Vector((0, 0.35, -1)).normalized()  # tip forward a little
    across = down.cross(out).normalized()
    top = hit + out * 0.022
    parts = [npc_gear.rounded_box("sheath", leather, top + down * 0.11, across, -down, (0.045, 0.2, 0.018), 0.008)]
    parts.append(npc_gear.rounded_box("sheath_tip", steel, top + down * 0.205, across, -down, (0.04, 0.025, 0.02),
                                      0.006))
    parts.append(npc_gear.rounded_box("guard", steel, top - down * 0.006, across, -down, (0.075, 0.014, 0.022), 0.005))
    grip_end = top - down * 0.09
    parts.append(v1.cylinder("grip", leather, 0.011, 0.08, 8, top - down * 0.01, grip_end))
    parts.append(v1.cylinder("pommel", steel, 0.016, 0.018, 10, grip_end, grip_end - down * 0.018))
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    dagger = doran.part_object(doran.join(parts), "dagger")
    base.rig_mesh(dagger, rig, [{"pelvis": 1.0}] * len(dagger.data.vertices))
    return dagger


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

    cloak_mat = base.cloth_material("cloak", *CLOAK, out_dir, 81)
    leather = v1.constant_material(PREFIX + "_leather_" + VERSION, LEATHER, 0.7)
    steel = v1.constant_material(PREFIX + "_steel_" + VERSION, STEEL, 0.35, 0.9)

    shirt = obj["top_work"]
    doran.recolour_shirt(shirt, out_dir)
    belt, _ = leon.build_belt(rig, [shirt, obj["bottom"]], leather, steel)
    cloak = saha.build_cloak(rig, obj["torso"], shirt, obj["bottom"], cloak_mat, steel)
    dagger = build_dagger(rig, belt, obj["bottom"], leather, steel)

    head = obj["head_resident_calm"]
    male_face.apply(head)
    centre, eye_z, _ = hair_gen.head_frame(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    hair.name = hair.data.name = NAME.format("hair_short")
    mask = build_mask(rig, head, centre, eye_z, cloak_mat)
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for k in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[k].data.materials[0] = skin_mat

    base.delete_faces(obj["bottom"], lambda vs: all(v.z > 0.995 for v in vs))
    bpy.data.objects.remove(obj.pop("hair_low_tied"), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "torso", "arm_L": "arm_L", "arm_R": "arm_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers", "top_work": "shirt"}
    for k, new in renames.items():
        obj[k].name = obj[k].data.name = NAME.format(new)
    for o in (belt, cloak, dagger, mask):
        doran.triangulate(o)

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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_rak_" + VERSION + ".blend"),
                                compress=True)

    sets = {
        "skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_short"],
        "shirt": ["shirt"],
        "gear": ["cloak", "mask", "belt", "dagger"],
        "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"],
    }
    exported = []
    for set_name, keys in sets.items():
        copies = []
        for k in keys:
            src = bpy.data.objects[NAME.format(k)]
            c = src.copy()
            c.data = src.data.copy()
            bpy.context.scene.collection.objects.link(c)
            bpy.context.view_layer.objects.active = c
            for mod in list(c.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(c)
        merged = doran.join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_rak_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_rak_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "rak_parts_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("RAK_DONE", total, flush=True)


if __name__ == "__main__":
    main()
