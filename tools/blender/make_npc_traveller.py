"""Build the travelling NPCs that share a coat and pack, on the adult male LODW v010 kit:
the trader Hamin and the camp keeper.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_traveller.py -- <out_dir> hamin|keeper

Shared parts (no new face design; existing male face settings recoloured):
  - knee-length travel coat from the robe generators of make_npc_mira (fitted
    sleeves, a little flare), leather belt and collar
  - backpack with a flap, a rolled bedroll strapped on top and shoulder straps
    over the shoulders down the chest
Per character:
  - hamin: Doran's face, brown coat, short brown hair
  - keeper: Leon's face, tan-orange coat, short grey hair combed back and
    Oren's beard and moustache
Character front is +Y, left is +X (rig rest A-pose).
"""

import json
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import face_paint  # noqa: E402
import hair_gen  # noqa: E402
import make_game_props as v1  # noqa: E402
import make_npc_doran as doran  # noqa: E402
import make_npc_leon as leon  # noqa: E402
import make_npc_mira as base  # noqa: E402
import make_npc_oren as oren  # noqa: E402
import make_npc_saha as saha  # noqa: E402
import male_face  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
base.SRC = doran.base.SRC
base.RIG = "rig_hum_adult_common_v001"
base.P = "hum_adult_{}_lodw_v010"
base.KS = 1.0
base.WAIST_Z, base.COLLAR_Z, base.HEM_Z, base.SKIRT_TOP = 0.90, 1.43, 0.50, 1.0
base.SLEEVE_FLARE = 0.012
base.BODY_OFFSET, base.SLEEVE_OFFSET = 0.016, 0.012
base.SKIRT_FLARE = 0.09
face_paint.IRIS_BY_SIZE = True

LEATHER = "#4a3426"
BRASS = "#c9a25a"
CANVAS = ("#8a8068", "#b9ae92")
PEOPLE = {
    # 2D colours (TutorialVisuals.h / FirstLevel.cpp): Hamin cloth 0x87624b, hair 0x3a3030, accent 0xd5ae67;
    # keeper 0xc88b56.
    "hamin": dict(title="hamin", coat=("#5f4434", "#937059"), shape=doran.SHAPE,
                  face=dict(doran.FACE, brow="#3a2c26", blush_amount=0.2, age=0.3),
                  hair=dict(leon.HAIR, dark="#2a2221", light="#5e4c45")),
    "keeper": dict(title="keeper", coat=("#94603a", "#cf9661"), shape=None,
                   face=dict(leon.FACE, brow="#6f6359", age=0.7, stubble=0.0),
                   hair=dict(dark="#625a52", light="#b3a99c", front=0.045, side=0.018, back=-0.08, crown=0.01,
                             fringe=0.005, whorl=(0.0, -0.5, 1.0), volume=0.003, tufts=0.0)),
}


def build_pack(rig, coat, collar, canvas, leather, brass):
    """Backpack on the coat back with a flap and buckle, a bedroll on top tied with
    two straps, and shoulder straps over both shoulders down the chest."""
    bvh = hair_gen.bvh_of([coat])
    back, _ = saha.back_point(bvh, 0.0, 1.17)
    out, up, right = Vector((0, -1, 0)), Vector((0, 0, 1)), Vector((-1, 0, 0))
    centre = back + out * 0.075
    parts = [npc_gear.rounded_box("pack", canvas, centre, right, up, (0.27, 0.32, 0.13), 0.025)]
    parts.append(npc_gear.rounded_box("flap", canvas, centre + up * 0.1 + out * 0.008, right, up,
                                      (0.276, 0.13, 0.136), 0.02))
    parts.append(npc_gear.rounded_box("buckle", brass, centre + up * 0.05 + out * 0.075, right, up,
                                      (0.03, 0.03, 0.008), 0.003))
    roll_c = centre + up * 0.2 + out * 0.01
    parts.append(v1.cylinder("bedroll", canvas, 0.055, 0.38, 14, roll_c - right * 0.19, roll_c + right * 0.19))
    for sd in (-1, 1):
        c = roll_c + right * (sd * 0.11)
        parts.append(v1.cylinder("tie", leather, 0.058, 0.02, 14, c - right * 0.01, c + right * 0.01))
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    pack = doran.part_object(doran.join(parts), "pack")
    base.rig_mesh(pack, rig, [{"chest": 0.6, "spine_02": 0.4}] * len(pack.data.vertices))

    bvh_c = hair_gen.bvh_of([coat, collar])  # straps lie over the collar
    straps = []
    for sd in (1, -1):
        route = [Vector((sd * 0.08, back.y - 0.02, 1.32)), Vector((sd * 0.1, -0.02, 1.45)),
                 Vector((sd * 0.1, 0.1, 1.33)), Vector((sd * 0.1, 0.12, 1.2))]
        straps.append(doran.path_ribbon("strap", bvh_c, route, 0.035, 0.006, leather))
    for p in straps:
        p["grain"] = ""
        v1.world_uv(p)
    strap = doran.part_object(doran.join(straps), "pack_strap")
    base.rig_mesh(strap, rig, npc_gear.follow_weights(strap, coat, base.DEFORM,
                                                      {"spine_01", "spine_02", "chest", "clavicle.L", "clavicle.R"}))
    return pack, strap


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir = os.path.abspath(args[0])
    who = PEOPLE[args[1]]
    key = who["title"]
    base.NAME = doran.NAME = leon.NAME = NAME = "hum_npc_" + key + "_{}_" + VERSION
    base.VERSION = doran.VERSION = VERSION
    base.PREFIX = doran.PREFIX = PREFIX = "npc_" + key

    bpy.ops.wm.open_mainfile(filepath=base.SRC)
    rig = bpy.data.objects[base.RIG]
    base.DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    obj = {k: bpy.data.objects[base.P.format(k)] for k in (
        "head_resident_calm", "hair_low_tied", "torso", "arm_L", "arm_R", "leg_L", "leg_R",
        "hand_L", "hand_R", "shoe_L", "shoe_R", "bottom", "top_work")}

    coat_mat = base.cloth_material("coat", *who["coat"], out_dir, 71)
    canvas = base.cloth_material("canvas", *CANVAS, out_dir, 72)
    leather = v1.constant_material(PREFIX + "_leather_" + VERSION, LEATHER, 0.7)
    brass = v1.constant_material(PREFIX + "_brass_" + VERSION, BRASS, 0.4, 0.9)

    robe_top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], coat_mat)
    robe_top = base.add_bands(rig, robe_top, leather, obj["torso"], collar=False)
    collar = leon.build_collar(rig, robe_top, obj["torso"], coat_mat)
    skirt = base.build_skirt(rig, obj["torso"], coat_mat, leather)
    belt, _ = leon.build_belt(rig, [robe_top, skirt], leather, brass)
    pack, strap = build_pack(rig, robe_top, collar, canvas, leather, brass)

    head = obj["head_resident_calm"]
    male_face.apply(head, who["shape"])
    centre, eye_z, _ = hair_gen.head_frame(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, who["hair"])
    if key == "keeper":
        hair_mat = hair.data.materials[0]
        hair = doran.join([hair, doran.build_moustache(rig, head, eye_z, hair_mat),
                           oren.build_beard(rig, head, centre, eye_z, hair_mat)])
    hair.name = hair.data.name = NAME.format("hair")
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, who["face"])
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, who["face"])
    for k in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[k].data.materials[0] = skin_mat

    # Hide body under the coat: keep the neck, the skin just above the wrists and the trousers below the hem.
    for side in ("L", "R"):
        wrist, axis = base.wrist_axis(rig, side)
        base.delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    base.delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 for v in vs)
                      or all(math.hypot(v.x, v.y) > 0.1 for v in vs))
    base.delete_faces(obj["bottom"], lambda vs: all(v.z > base.HEM_Z + 0.07 for v in vs))
    for k in ("torso", "arm_L", "arm_R"):
        for mod in list(obj[k].modifiers):
            if mod.type == "MASK":
                obj[k].modifiers.remove(mod)
    for k in ("hair_low_tied", "top_work"):
        bpy.data.objects.remove(obj.pop(k), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "neck", "arm_L": "wrist_L", "arm_R": "wrist_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers"}
    for k, new in renames.items():
        obj[k].name = obj[k].data.name = NAME.format(new)
    for o in (collar, belt, pack, strap, hair):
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
    stem = "hum_npc_" + key + "_" + VERSION
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", stem + ".blend"), compress=True)

    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair"],
        "coat": ["robe_top", "collar", "robe_skirt", "belt", "pack", "pack_strap"],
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
        merged.name = merged.data.name = "hum_npc_" + key + "_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", stem + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", key + "_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("TRAVELLER_DONE", key, total, flush=True)


if __name__ == "__main__":
    main()
