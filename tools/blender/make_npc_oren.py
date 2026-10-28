"""Build the game NPC Oren (carpenter of Yeoulmok) on the adult male LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_oren.py -- <out_dir>

Built like Doran (make_npc_doran), whose part builders are reused:
  - face: Doran's head shape and face paint, only with grey brows and more age
    lines (no new face design for this NPC)
  - work shirt recoloured to slate blue-grey (no belly)
  - Doran's bib apron, pocket, neck strap and waist tie, in brown leather
New parts, all skinned to the common rig:
  - full grey beard over the jaw and chin, joined by the moustache (hair material)
  - claw hammer hanging in a leather loop at the right front of the apron
  - short grey hair (hair_gen.make_short), no cap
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
import make_npc_mira as base  # noqa: E402
import male_face  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
base.NAME = doran.NAME = NAME = "hum_npc_oren_{}_" + VERSION
base.VERSION = doran.VERSION = VERSION
base.PREFIX = doran.PREFIX = PREFIX = "npc_oren"

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x586a72, hair 0xaaa49a, accent 0x9c7955.
doran.SHIRT = "#566a74"
LEATHER = ("#5e412b", "#8f6a48")
STRAP = "#3f2b1e"  # straps, pocket trim, hammer loop and the dark wooden handle
IRON = "#6f7479"
FACE = dict(doran.FACE, brow="#9b958c", age=0.9, blush_amount=0.28, stubble=0.0)
HAIR = dict(dark="#6c665e", light="#d8d2c7", front=0.05, side=0.02, back=-0.08, crown=0.01,
            fringe=0.006, whorl=(0.0, -0.3, 1.0), volume=0.007, tufts=0.034)


def build_beard(rig, head, centre, eye_z, hair_mat, cols=24, rows=10):
    """Beard shell over the jaw and chin: per column round the face, from below the
    lower lip (rising to the sideburns at the sides) down to the jaw line, found by
    horizontal rays onto the head; one more row hangs a little below the chin.
    Thickest at the chin, thin at every edge."""
    bvh = hair_gen.bvh_of([head])
    cy = centre.y - 0.01
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    grid = []
    for r in range(rows + 2):
        t = min(r / rows, 1.0)
        row = []
        for k in range(cols + 1):
            s = k / cols * 2 - 1
            a = s * math.radians(100)  # 0 is the front
            side = base.smooth((abs(a) - math.radians(20)) / math.radians(70))
            z_top = eye_z - 0.072 + 0.068 * side
            z_bot = eye_z - 0.122 + 0.075 * side ** 1.3
            z = z_top + (z_bot - z_top) * t
            d = Vector((math.sin(a), math.cos(a), 0.0))
            hit, n, _, _ = bvh.ray_cast(Vector((0, cy, z)) + d * 0.25, -d)
            if hit is None:
                hit, n = Vector((0, cy, z)) + d * 0.07, d
            front = max(0.0, math.cos(a)) ** 1.5
            edge = base.smooth(t / 0.3) * base.smooth((1 - abs(s)) / 0.2)
            thick = 0.0012 + (0.004 + 0.011 * front * base.smooth((t - 0.2) / 0.6)) * edge
            p = hit + n * thick
            if r == rows + 1:  # tip: below the chin, tucked a little toward the neck
                p = grid[-1][k].co + Vector((0, -0.006 * front, -0.004 - 0.022 * front))
            row.append(bm.verts.new(p))
        grid.append(row)
    rows += 1
    for r in range(rows):
        for k in range(cols):
            f = bm.faces.new([grid[r][k], grid[r + 1][k], grid[r + 1][k + 1], grid[r][k + 1]])
            for loop, (i, j) in zip(f.loops, ((k, r), (k, r + 1), (k + 1, r + 1), (k + 1, r))):
                loop[uv].uv = (i / cols * 1.5, j / rows * 0.5)
    bm.normal_update()
    for f in bm.faces:
        m = f.calc_center_median()
        if f.normal.dot(Vector((m.x, m.y - cy, 0))) < 0:
            f.normal_flip()
    mesh = bpy.data.meshes.new("beard")
    bm.to_mesh(mesh)
    bm.free()
    beard = bpy.data.objects.new("beard", mesh)
    bpy.context.scene.collection.objects.link(beard)
    beard.data.materials.append(hair_mat)
    base.rig_mesh(beard, rig, [{"head": 1.0}] * len(beard.data.vertices))
    return beard


def build_hammer(rig, apron, strap_mat, iron):
    """Claw hammer hanging head-up in a leather loop at the right front of the apron."""
    bvh = hair_gen.bvh_of([apron])
    x = -0.125
    top, n_top, _, _ = bvh.ray_cast(Vector((x, 1.0, 0.97)), Vector((0, -1, 0)))
    bottom, n_bottom, _, _ = bvh.ray_cast(Vector((x, 1.0, 0.75)), Vector((0, -1, 0)))
    out = (n_top + n_bottom).normalized()
    start, end = bottom + n_bottom * 0.017, top + n_top * 0.017
    handle = v1.cylinder("handle", strap_mat, 0.0105, (end - start).length, 10, start, end)
    up = (end - start).normalized()
    across = up.cross(out).normalized()
    head = npc_gear.rounded_box("hammer_head", iron, end + up * 0.014 + across * 0.012, across, up,
                                (0.085, 0.026, 0.026), 0.004)
    face = v1.cylinder("hammer_face", iron, 0.016, 0.022, 12, end + up * 0.014 - across * 0.03,
                       end + up * 0.014 - across * 0.052)
    claw = npc_gear.rounded_box("hammer_claw", iron, end + up * 0.008 + across * 0.062, across, up,
                                (0.03, 0.014, 0.02), 0.003)
    loop_c = start + (end - start) * 0.72 - out * 0.004
    loop = npc_gear.rounded_box("hammer_loop", strap_mat, loop_c, across, up, (0.036, 0.022, 0.03), 0.004)
    parts = [handle, head, face, claw, loop]
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    hammer = doran.part_object(doran.join(parts), "hammer")
    base.rig_mesh(hammer, rig, npc_gear.follow_weights(hammer, apron, base.DEFORM, base.DEFORM))
    return hammer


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

    leather = base.cloth_material("leather", *LEATHER, out_dir, 41)
    strap = v1.constant_material(PREFIX + "_strap_" + VERSION, STRAP, 0.7)
    iron = v1.constant_material(PREFIX + "_iron_" + VERSION, IRON, 0.45, 0.85)

    top = obj["top_work"]
    doran.recolour_shirt(top, out_dir)
    apron = doran.build_apron(rig, top, obj["bottom"], leather)
    pocket, apron_strap, waist_tie = doran.build_apron_gear(rig, apron, top, obj["bottom"], obj["torso"],
                                                            leather, strap)
    hammer = build_hammer(rig, apron, strap, iron)

    head = obj["head_resident_calm"]
    male_face.apply(head, doran.SHAPE)
    centre, eye_z, _ = hair_gen.head_frame(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    hair_mat = hair.data.materials[0]
    moustache = doran.build_moustache(rig, head, eye_z, hair_mat)
    beard = build_beard(rig, head, centre, eye_z, hair_mat)
    hair = doran.join([hair, moustache, beard])
    hair.name = hair.data.name = NAME.format("hair_short")
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

    # Trousers above the shirt hem (0.943) never show: keep a 5 cm overlap for bending.
    base.delete_faces(obj["bottom"], lambda vs: all(v.z > 0.995 for v in vs))
    bpy.data.objects.remove(obj.pop("hair_low_tied"), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "torso", "arm_L": "arm_L", "arm_R": "arm_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers", "top_work": "shirt"}
    for key, new in renames.items():
        obj[key].name = obj[key].data.name = NAME.format(new)
    for o in (apron, pocket, apron_strap, waist_tie, hammer, hair):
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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_oren_" + VERSION + ".blend"),
                                compress=True)

    # Game GLB: one mesh per texture set.
    sets = {
        "skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_short"],
        "shirt": ["shirt"],
        "apron": ["apron", "pocket", "apron_strap", "apron_tie", "hammer"],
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
        merged = doran.join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_oren_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_oren_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "oren_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("OREN_DONE", total, flush=True)


if __name__ == "__main__":
    main()
