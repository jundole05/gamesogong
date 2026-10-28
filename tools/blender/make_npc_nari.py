"""Build the game NPC Nari (the child of the square) from the adult female kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_nari.py -- <out_dir>

Built like Yena on the female kit, then turned into a child:
  - the head (with hair and ribbons) is enlarged above the neck seam, so the
    seam still meets the neck
  - everything is scaled by CHILD (about 1.65 m -> 1.3 m): the meshes, the rig's
    rest bones and every location key of every clip, so the clips keep their
    names and play on the smaller body; clip speeds scale by the same factor
Parts (face reused from Yena, only the colours changed; no new face design):
  - warm terracotta dress to below the knee with yellow trims and sash, the
    bust taken out of its front
  - short hair base with two hanging bunches tied with yellow ribbons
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
import make_npc_mira as base  # noqa: E402
import make_npc_yena as yena  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
KS = base.KS
base.NAME = yena.NAME = NAME = "hum_npc_nari_{}_" + VERSION
base.VERSION = yena.VERSION = VERSION
base.PREFIX = yena.PREFIX = PREFIX = "npc_nari"
base.HEM_Z = 0.45 * KS
base.COLLAR_Z = 1.365
base.SKIRT_FLARE = 0.1
face_paint.IRIS_BY_SIZE = True
CHILD = 0.79  # whole-body scale
HEAD = 0.16  # extra head size above the neck seam

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0xb5744d, hair 0x49312d, accent 0xe9c775.
DRESS = ("#9a5a3a", "#cf8b62")
YELLOW = "#e9c46a"
FACE = dict(yena.FACE, brow="#5a3d30", blush_amount=0.42, lips="#c6766c", iris="#6a4a34")
HAIR = dict(dark="#3b2620", light="#7a5543", front=0.046, side=0.012, back=-0.075, crown=0.006,
            fringe=0.006, whorl=(0.0, -0.4, 1.0), volume=0.004, tufts=0.026)


def build_bunches(rig, head, hair_mat, yellow):
    """Two bunches hanging from the sides of the head to the shoulders, each tied
    with a yellow ribbon bow at the root."""
    centre, eye_z, _ = hair_gen.head_frame(head)
    bunches, bows = [], []
    for sd in (1, -1):
        root = Vector((centre.x + sd * 0.07, centre.y - 0.035, eye_z + 0.03))
        offs = [(0, 0, 0), (0.025, -0.012, -0.05), (0.04, -0.02, -0.11), (0.042, -0.024, -0.17),
                (0.036, -0.026, -0.22)]
        pts = [root + Vector((sd * x, y, z)) for x, y, z in offs]
        bunches.append(npc_archery.tube("bunch", hair_mat, pts, [0.018, 0.027, 0.026, 0.018, 0.004], segments=10))
        out = Vector((sd, -0.3, 0)).normalized()
        up = Vector((0, 0, 1))
        across = up.cross(out).normalized()
        knot = root + out * 0.012 + Vector((0, 0, -0.006))
        bows.append(npc_gear.rounded_box("knot", yellow, knot, across, up, (0.024, 0.026, 0.018), 0.006))
        for tilt in (1, -1):
            bows.append(npc_gear.rounded_box("loop", yellow, knot + across * (0.03 * tilt) + up * 0.006, across,
                                             up + across * (0.25 * tilt), (0.045, 0.034, 0.01), 0.007))
    for p in bunches + bows:
        p["grain"] = ""
        v1.world_uv(p)
    hair = yena.join(bunches)
    base.rig_mesh(hair, rig, [{"head": 1.0}] * len(hair.data.vertices))
    ribbons = yena.part_object(yena.join(bows), "ribbons")
    base.rig_mesh(ribbons, rig, [{"head": 1.0}] * len(ribbons.data.vertices))
    return hair, ribbons


def flatten_chest(robe):
    """Take the bust out of the dress front: a child's chest is flat."""
    for v in robe.data.vertices:
        p = v.co
        if p.y > 0 and abs(p.x) < 0.17:
            k = base.smooth((p.z - 1.08 * KS) / 0.08) * base.smooth((1.42 * KS - p.z) / 0.08)
            p.y -= max(0.0, p.y - 0.075) * 0.85 * k
    robe.data.update()


def action_fcurves(action):
    if hasattr(action, "fcurves") and len(action.fcurves):
        yield from action.fcurves
    for layer in getattr(action, "layers", []):
        for strip in layer.strips:
            for bag in getattr(strip, "channelbags", []):
                yield from bag.fcurves


def make_child(rig, meshes, head_parts):
    """Enlarge the head above the neck seam, then scale body, rest bones and clip
    location keys by CHILD."""
    seam = 1.485 * KS
    pivot = rig.data.bones["head"].head_local.copy()
    for o in head_parts:
        for v in o.data.vertices:
            f = 1 + HEAD * base.smooth((v.co.z - seam) / 0.06)
            v.co = pivot + (v.co - pivot) * f
        o.data.update()
    for o in meshes:
        for v in o.data.vertices:
            v.co *= CHILD
        o.data.update()
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for eb in rig.data.edit_bones:
        eb.head *= CHILD
        eb.tail *= CHILD
    bpy.ops.object.mode_set(mode="OBJECT")
    for action in bpy.data.actions:
        for fc in action_fcurves(action):
            if fc.data_path.endswith("location"):
                for kp in fc.keyframe_points:
                    kp.co.y *= CHILD
                    kp.handle_left.y *= CHILD
                    kp.handle_right.y *= CHILD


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

    dress_mat = base.cloth_material("dress", *DRESS, out_dir, 91)
    yellow = v1.constant_material(PREFIX + "_yellow_" + VERSION, YELLOW, 0.6)

    robe_top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], dress_mat)
    flatten_chest(robe_top)
    robe_top = base.add_bands(rig, robe_top, yellow, obj["torso"], collar=False)
    collar = yena.build_collar(rig, robe_top, obj["torso"], dress_mat)
    skirt = base.build_skirt(rig, obj["torso"], dress_mat, yellow)
    belt, _ = yena.build_belt(rig, [robe_top, skirt], yellow)

    head = obj["head_resident_calm"]
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    bunches, ribbons = build_bunches(rig, head, hair.data.materials[0], yellow)
    hair = yena.join([hair, bunches])
    hair.name = hair.data.name = NAME.format("hair")
    face_paint.enlarge_iris(head, 1.7)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for k in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[k].data.materials[0] = skin_mat

    for side in ("L", "R"):
        wrist, axis = base.wrist_axis(rig, side)
        base.delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    base.delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 * KS for v in vs)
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
    for o in (collar, belt, hair, ribbons):
        yena.triangulate(o)

    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    make_child(rig, meshes, [obj["head_resident_calm"], hair, ribbons])

    parts = {o.name: o for o in meshes}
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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_nari_" + VERSION + ".blend"),
                                compress=True)

    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair"],
        "dress": ["robe_top", "collar", "robe_skirt", "belt", "ribbons"],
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
        merged = yena.join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_nari_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_nari_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "nari_parts_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "child_scale": CHILD, "head_scale": 1 + HEAD,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("NARI_DONE", total, flush=True)


if __name__ == "__main__":
    main()
