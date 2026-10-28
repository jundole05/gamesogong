"""v002 of the archer and raider NPCs: weapon attack clips and hand-held weapons.

Run headless on the v001 NPC blend (it is opened, never saved over):
  blender -b <Name_v001/Parts/hum_npc_<key>_v001.blend> --python tools/blender/make_npc_weapons.py -- <out_dir> saha|danwoo|rak

For each NPC:
  - a new clip on the shared rig (npc_weapon_clips): hum_attack_bow for Saha and
    Danwoo, hum_attack_dagger for Rak; the eight v001 clips are unchanged
  - a hand weapon modelled where the hand is at full draw / at the thrust and
    moved back to the rest pose, skinned only to that hand: a bow in the left
    hand (archers) or a dagger in the right hand (Rak)
  - the worn copy split off as its own mesh so the game can hide it while the
    hand weapon shows: the bow on the back (archers) or the dagger hilt in the
    sheath (Rak)
Both weapon meshes use one material each, so v002 has twelve primitives. The
game shows the hand weapon only while the attack clip plays (CODE-015).
"""

import json
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_game_props as v1  # noqa: E402
import make_npc_mira as base  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402
import npc_weapon_clips as wc  # noqa: E402

VERSION = "v002"
NPCS = {
    "saha": dict(clip="bow", worn="archery", leather="npc_saha_leather_v001",
                 sets={"skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
                       "hair": ["hair_long"],
                       "outfit": ["robe_top", "collar", "robe_skirt", "belt", "cloak", "archery", "strap", "hat"],
                       "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"]}),
    "danwoo": dict(clip="bow", worn="archery", leather="npc_danwoo_leather_v001",
                   sets={"skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
                         "hair": ["hair_short"], "shirt": ["shirt"], "gear": ["vest", "archery", "strap", "hat"],
                         "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"]}),
    "rak": dict(clip="dagger", worn="dagger", steel="npc_rak_steel_v001",
                sets={"skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
                      "hair": ["hair_short"], "shirt": ["shirt"], "gear": ["cloak", "mask", "belt", "dagger"],
                      "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"]}),
}


def join(objects, name):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    if len(objects) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    return obj


def loose_parts(obj):
    """Split a copy of `obj` into loose parts; returns the new objects (each keeps
    the vertex groups, armature modifier and parent)."""
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    return list(bpy.context.selected_objects)


def stats_of(o):
    pts = np.array([v.co[:] for v in o.data.vertices])
    centre = pts.mean(0)
    _, s, vt = np.linalg.svd(pts - centre, full_matrices=False)
    axis = vt[0]
    length = float(np.ptp((pts - centre) @ axis))
    return Vector(centre), Vector(axis), length


def one_material(obj, material):
    obj.data.materials.clear()
    obj.data.materials.append(material)
    for p in obj.data.polygons:
        p.material_index = 0


def split_back_bow(worn, leather, prefix):
    """Back bow (limb, grip wrap, string): the loose parts lined up with the longest part."""
    parts = loose_parts(worn)
    info = {p: stats_of(p) for p in parts}
    longest = max(parts, key=lambda p: info[p][2])
    bow_axis = info[longest][1]
    bow = [p for p in parts if abs(info[p][1].dot(bow_axis)) > 0.97 and info[p][2] > 0.06]
    rest = [p for p in parts if p not in bow]
    kept = join(rest, prefix.format("archery"))
    back = join(bow, prefix.format("back_bow"))
    one_material(back, leather)
    return kept, back


def split_hilt(worn, steel, prefix):
    """Dagger hilt in the sheath (guard, grip, pommel): parts well above the sheath."""
    parts = loose_parts(worn)
    info = {p: stats_of(p) for p in parts}
    sheath = max(parts, key=lambda p: len(p.data.vertices) * info[p][2])
    top = [p for p in parts if info[p][0].z > info[sheath][0].z + 0.05]
    rest = [p for p in parts if p not in top]
    kept = join(rest, prefix.format("dagger"))
    hilt = join(top, prefix.format("dagger_hilt"))
    one_material(hilt, steel)
    return kept, hilt


def skin_to_hand(obj, rig, side, posed):
    m = wc.rest_from_pose(rig, side, posed)
    for v in obj.data.vertices:
        v.co = m @ v.co
    obj.data.update()
    obj["grain"] = ""
    base.rig_mesh(obj, rig, [{"hand." + side: 1.0}] * len(obj.data.vertices))


def hand_bow(rig, posed, leather, name):
    """Bow held upright in the left fist at full draw, limbs bending toward the target."""
    grip = posed @ Vector((0, 0.055, 0))
    up, out = Vector((0, 0, 1)), Vector((0, 1, 0))
    depth = 0.07
    line = grip - out * depth
    bow = npc_archery.bow(name, line + up * 0.5, line - up * 0.5, out, leather, leather, depth=depth)
    skin_to_hand(bow, rig, "L", posed)
    return bow


def hand_dagger(rig, posed, steel, name):
    """Dagger in the right fist at the thrust, blade along the hand toward the target."""
    m3 = posed.to_3x3()
    grip = posed @ Vector((0, 0.05, 0))
    f = (m3 @ Vector((0, 1, 0))).normalized()
    side = (m3 @ Vector((1, 0, 0))).normalized()
    parts = [v1.cylinder("grip", steel, 0.011, 0.09, 8, grip - f * 0.05, grip + f * 0.04),
             npc_gear.rounded_box("guard", steel, grip + f * 0.045, side, f, (0.07, 0.014, 0.02), 0.005),
             npc_gear.rounded_box("blade", steel, grip + f * 0.15, side, f, (0.03, 0.2, 0.007), 0.003),
             v1.cylinder("pommel", steel, 0.015, 0.018, 10, grip - f * 0.05, grip - f * 0.068)]
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    dagger = join(parts, name)
    skin_to_hand(dagger, rig, "R", posed)
    return dagger


def triangles(o):
    deps = bpy.context.evaluated_depsgraph_get()
    ev = o.evaluated_get(deps)
    mesh = ev.to_mesh()
    mesh.calc_loop_triangles()
    n = len(mesh.loop_triangles)
    ev.to_mesh_clear()
    return n


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir = os.path.abspath(args[0])
    key = args[1]
    cfg = NPCS[key]
    old = "hum_npc_" + key + "_{}_v001"
    new = "hum_npc_" + key + "_{}_" + VERSION
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    base.DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data_create()
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name.endswith("_v001"):
            o.name = o.data.name = o.name[:-5] + "_" + VERSION

    worn = bpy.data.objects[new.format(cfg["worn"])]
    if cfg["clip"] == "bow":
        action, posed = wc.add_bow_clip(rig)
        leather = bpy.data.materials[cfg["leather"]]
        kept, hidden = split_back_bow(worn, leather, new)
        held = hand_bow(rig, posed, leather, new.format("hand_bow"))
        extra = {"back_bow": [hidden.name], "hand_bow": [held.name]}
    else:
        action, posed = wc.add_dagger_clip(rig)
        steel = bpy.data.materials[cfg["steel"]]
        kept, hidden = split_hilt(worn, steel, new)
        held = hand_dagger(rig, posed, steel, new.format("hand_dagger"))
        extra = {"dagger_hilt": [hidden.name], "hand_dagger": [held.name]}
    for o in (hidden, held):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.to_mesh(o.data)
        bm.free()
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()

    stats = {o.name: {"triangles": triangles(o), "materials": [m.name for m in o.data.materials]}
             for o in sorted(bpy.data.objects, key=lambda o: o.name) if o.type == "MESH"}
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    stem = "hum_npc_" + key + "_" + VERSION
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", stem + ".blend"), compress=True)

    sets = {k: [new.format(p) for p in v] for k, v in cfg["sets"].items()}
    sets.update(extra)
    exported = []
    for set_name, names in sets.items():
        copies = []
        for n in names:
            src = bpy.data.objects[n]
            c = src.copy()
            c.data = src.data.copy()
            bpy.context.scene.collection.objects.link(c)
            bpy.context.view_layer.objects.active = c
            for mod in list(c.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(c)
        exported.append(join(copies, "hum_npc_" + key + "_" + set_name + "_game_" + VERSION))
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
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", key + "_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": sum(s["triangles"] for s in stats.values()), "parts": stats,
                   "texture_sets": sets, "attack_clip": action.name,
                   "attack_frames": list(action.frame_range), "weapon_nodes": {
                       "hand": "hum_npc_" + key + "_" + list(extra)[1] + "_game_" + VERSION,
                       "worn": "hum_npc_" + key + "_" + list(extra)[0] + "_game_" + VERSION},
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("WEAPONS_DONE", key, sum(s["triangles"] for s in stats.values()), flush=True)


if __name__ == "__main__":
    main()
