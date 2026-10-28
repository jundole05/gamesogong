"""Build the game NPC Danwoo (hunter) on the adult male LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_danwoo.py -- <out_dir>

Reuses (no new face design):
  - Leon's head shape (male_face defaults) and face paint, brows in the hair colour
  - the work shirt recoloured to green (make_npc_doran.recolour_shirt)
  - Saha's bow and quiver (npc_archery) on the back, on a strap across the chest
New parts, all skinned to the common rig:
  - brown leather vest lofted round the shirt torso, open down the front in a V
  - wide round-brimmed brown felt hat with a band and one feather
  - short dark-brown hair (hair_gen.make_short)
Character front is +Y, left is +X (rig rest A-pose).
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
import face_paint  # noqa: E402
import hair_gen  # noqa: E402
import make_game_props as v1  # noqa: E402
import make_npc_doran as doran  # noqa: E402
import make_npc_leon as leon  # noqa: E402
import make_npc_mira as base  # noqa: E402
import make_npc_saha as saha  # noqa: E402
import male_face  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
base.SRC = doran.base.SRC
base.RIG = "rig_hum_adult_common_v001"
base.P = "hum_adult_{}_lodw_v010"
base.KS = 1.0
base.NAME = doran.NAME = NAME = "hum_npc_danwoo_{}_" + VERSION
base.VERSION = doran.VERSION = VERSION
base.PREFIX = doran.PREFIX = PREFIX = "npc_danwoo"
face_paint.IRIS_BY_SIZE = True

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x65704a, hair 0x5b432c, accent 0xb7a17b.
doran.SHIRT = "#5f6d44"
VEST = ("#4e3423", "#7c573a")
FELT = ("#4a3a2b", "#73604a")
LIGHT = "#cdb98f"  # feather, fletching, bow string, hat band trim
FACE = dict(leon.FACE, brow="#3e2b1e", iris="#5b4632")
HAIR = dict(leon.HAIR, dark="#2e2017", light="#6d5039")


def build_vest(rig, shirt, leather, cols=36, rows=12):
    """Vest lofted round the shirt torso (sleeves left out of the outline), from the
    shoulders to the shirt hem, open down the front in a V that narrows to the hem."""
    pts = [v.co.copy() for v in shirt.data.vertices if abs(v.co.x) < 0.16]
    top_z, hem_z = 1.42, 0.97
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    grid = []
    for r in range(rows + 1):
        t = r / rows
        z = top_z + (hem_z - top_z) * t
        prof = base.horizontal_profile(pts, z, 0.025, sectors=48, floor=0.08)
        gap = 0.1 + 0.45 * (1 - base.smooth(t / 0.6))  # half-angle of the front opening
        row = []
        for c in range(cols + 1):
            ang = math.pi / 2 + gap + (2 * math.pi - 2 * gap) * c / cols
            rad = base.sample(prof, ang) + 0.012 + 0.004 * t
            row.append(bm.verts.new((math.cos(ang) * rad, math.sin(ang) * rad, z)))
        grid.append(row)
    for r in range(rows):
        for c in range(cols):
            f = bm.faces.new([grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]])
            for loop, (i, j) in zip(f.loops, ((c, r), (c, r + 1), (c + 1, r + 1), (c + 1, r))):
                loop[uv].uv = (i / cols * 2, 1 - j / rows)
    bm.normal_update()
    for f in bm.faces:
        m = f.calc_center_median()
        if f.normal.dot(Vector((m.x, m.y, 0))) < 0:
            f.normal_flip()
    mesh = bpy.data.meshes.new("vest")
    bm.to_mesh(mesh)
    bm.free()
    vest = bpy.data.objects.new("vest", mesh)
    bpy.context.scene.collection.objects.link(vest)
    vest.data.materials.append(leather)
    sol = vest.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.005
    sol.offset = -1.0
    sol.use_rim = True
    bpy.context.view_layer.objects.active = vest
    bpy.ops.object.modifier_apply(modifier=sol.name)
    vest = doran.part_object(vest, "vest")
    base.rig_mesh(vest, rig, npc_gear.follow_weights(vest, shirt, base.DEFORM,
                                                     {"pelvis", "spine_01", "spine_02", "chest", "neck",
                                                      "clavicle.L", "clavicle.R"}))
    return vest


def build_hat(rig, head, hair, felt, light):
    """Round felt hat: a crown over the hair with a dent along the top, a wide brim
    turning down a little at the front and back, a light band and one feather."""
    centre, eye_z, _ = hair_gen.head_frame(head)
    pts = [v.co.copy() for o in (head, hair) for v in o.data.vertices]
    z_band = eye_z + 0.05
    prof = base.horizontal_profile(pts, z_band + 0.015, 0.03, sectors=48, centre=(centre.x, centre.y), floor=0.06)

    def edge(a, grow=0.0, dz=0.0):
        r = base.sample(prof, a) + 0.008 + grow
        return Vector((centre.x + math.cos(a) * r, centre.y + math.sin(a) * r, z_band + 0.006 * math.sin(a) + dz))

    def crown(a, t):
        p = edge(a)
        rel = p - Vector((centre.x, centre.y, p.z))
        s = 1 - 0.25 * t ** 2
        dent = 0.012 * t ** 3 * math.cos(a) ** 2  # pinched along the top, front to back
        return Vector((centre.x + rel.x * s * (1 - 0.15 * t), centre.y + rel.y * s, p.z + 0.085 * t - dent))

    hat = base.lofted_tube("hat_crown", 36, 8, lambda a, t: crown(a, 1 - t))
    bm = bmesh.new()
    bm.from_mesh(hat.data)
    top = [e for e in bm.edges if e.is_boundary and min(v.co.z for v in e.verts) > z_band + 0.05]
    bmesh.ops.holes_fill(bm, edges=top, sides=0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(hat.data)
    bm.free()
    hat.data.materials.append(felt)

    def brim(a, t):
        fb = abs(math.sin(a))  # front and back turn down, sides stay level
        return edge(a, grow=0.065 * t, dz=-0.018 * fb * t * t + 0.01 * (1 - fb) * t * t)

    rim = base.lofted_tube("hat_brim", 48, 3, brim)
    rim.data.materials.append(felt)
    sol = rim.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.005
    bpy.context.view_layer.objects.active = rim
    bpy.ops.object.modifier_apply(modifier=sol.name)
    band = base.lofted_tube("hat_band", 36, 1, lambda a, t: crown(a, 0.03 + 0.22 * t)
                            + Vector((math.cos(a), math.sin(a), 0)) * 0.003)
    band.data.materials.append(light)
    a = math.radians(20)  # feather tucked into the band on the left side, sweeping back
    root = crown(a, 0.15)
    out = (root - Vector((centre.x, centre.y, root.z))).normalized()
    plume = saha.feather("feather", light, root + out * 0.006, Vector((0.25, -0.75, 0.6)).normalized(), out,
                         0.14, 0.017, 0.02)
    parts = [hat, rim, band, plume]
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    hat = doran.part_object(doran.join(parts), "hat")
    base.rig_mesh(hat, rig, [{"head": 1.0}] * len(hat.data.vertices))
    return hat


def build_archery(rig, vest, shirt, trousers, leather, light):
    """Saha's layout on the male back: quiver over the right shoulder blade, bow
    across the other way, strap from the right shoulder to the left hip."""
    bvh = hair_gen.bvh_of([vest, shirt, trousers])
    top, _ = saha.back_point(bvh, -0.075, 1.40)
    bottom, _ = saha.back_point(bvh, 0.065, 0.98)
    out = Vector((0, -1, 0))
    quiver = npc_archery.quiver("quiver", top, bottom, out, leather, light, leather)
    upper, _ = saha.back_point(bvh, 0.14, 1.42)
    lower, _ = saha.back_point(bvh, -0.12, 0.72)
    bow = npc_archery.bow("bow", upper + out * 0.012, lower + out * 0.03, out, leather, light, depth=0.08)
    gear = doran.part_object(doran.join([quiver, bow]), "archery")
    w = []
    for v in gear.data.vertices:
        k = base.smooth((1.2 - v.co.z) / 0.3)
        w.append({"chest": 0.6 * (1 - k), "spine_02": 0.4, "spine_01": 0.6 * k})
    base.rig_mesh(gear, rig, w)

    body_y = float(np.mean([v.co.y for v in shirt.data.vertices if 1.15 < v.co.z < 1.35 and abs(v.co.x) < 0.15]))
    a = Vector((-0.09, body_y, 1.46))
    b = Vector((0.17, body_y, 0.97))
    normal = (a - b).cross(Vector((0, 1, 0))).normalized()
    strap, _ = npc_gear.surface_ribbon("strap", hair_gen.bvh_of([vest, shirt]), (a + b) / 2, normal,
                                       0.032, 0.005, leather, samples=72)
    strap = doran.part_object(strap, "strap")
    base.rig_mesh(strap, rig, npc_gear.follow_weights(strap, shirt, base.DEFORM,
                                                      {"pelvis", "spine_01", "spine_02", "chest", "clavicle.L",
                                                       "clavicle.R"}))
    return gear, strap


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

    leather = base.cloth_material("leather", *VEST, out_dir, 61)
    felt = base.cloth_material("felt", *FELT, out_dir, 62, world_size=0.3)
    light = v1.constant_material(PREFIX + "_light_" + VERSION, LIGHT, 0.6)

    shirt = obj["top_work"]
    doran.recolour_shirt(shirt, out_dir)
    vest = build_vest(rig, shirt, leather)
    archery, strap = build_archery(rig, vest, shirt, obj["bottom"], leather, light)

    head = obj["head_resident_calm"]
    male_face.apply(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    hair.name = hair.data.name = NAME.format("hair_short")
    hat = build_hat(rig, head, hair, felt, light)
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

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
    for o in (vest, archery, strap, hat):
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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_danwoo_" + VERSION + ".blend"),
                                compress=True)

    sets = {
        "skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_short"],
        "shirt": ["shirt"],
        "gear": ["vest", "archery", "strap", "hat"],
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
        merged.name = merged.data.name = "hum_npc_danwoo_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_danwoo_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "danwoo_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("DANWOO_DONE", total, flush=True)


if __name__ == "__main__":
    main()
