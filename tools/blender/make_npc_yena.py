"""Build the game NPC Yena (village healer) on the adult female kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_yena.py -- <out_dir>

Shares the kit parts and the robe generators with make_npc_mira (bodice and
sleeves grown from the body, skirt lofted from the hips); no cloak.
New for Yena:
  - a pale long gown with teal cuffs, hem, front trim lines and a teal sash belt
  - long straight brown hair (hair_gen.make_long) under a teal headband
  - a leather medicine bag on the right hip on a strap across the chest from
    the left shoulder, and two teal glass vials hanging at the front left
  - a young face painted with face_paint (brown brows, green-teal irises)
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
import make_npc_mira as base  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
KS = base.KS
base.NAME = NAME = "hum_npc_yena_{}_" + VERSION
base.VERSION = VERSION
base.PREFIX = PREFIX = "npc_yena"
base.HEM_Z = 0.30 * KS  # gown reaches a little lower than Mira's robe
base.COLLAR_Z = 1.365  # bodice cut below the collar, which covers its border

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0xd9e2dc, hair 0x754b38, accent 0x64a9a0.
GOWN = ("#b4c0b9", "#e2e9e4")
TEAL = "#4f9e94"
LEATHER = "#6e4b34"
GLASS = "#86d0c3"
FACE = dict(skin="#ecc7aa", blush="#dc8c7e", blush_amount=0.3, lips="#bb6862", brow="#5b3d2e",
            iris="#4f7f72", age=0.0, keep_shading=0.3, brow_weight=1.0)
HAIR = dict(dark="#4a2f23", light="#946a4f", front=0.046, side=0.010, back=-0.07, crown=0.004,
            length=0.42, width=0.105, part=0.012, top=0.06, clumps=6, locks=0.0)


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


def build_belt(rig, gown, teal):
    """Teal sash at the waist, over the seam between bodice and skirt."""
    pts = [v.co.copy() for o in gown for v in o.data.vertices]
    z0, z1 = 0.915 * KS, 0.965 * KS
    profile = base.horizontal_profile(pts, (z0 + z1) / 2, 0.03)
    belt = base.lofted_tube("belt", 32, 1, lambda a, t: Vector((
        math.cos(a) * (base.sample(profile, a) + 0.006), math.sin(a) * (base.sample(profile, a) + 0.006),
        z1 - (z1 - z0) * t)))
    belt.data.materials.append(teal)
    part_object(belt, "belt")
    base.rig_mesh(belt, rig, [{"pelvis": 0.6, "spine_01": 0.4}] * len(belt.data.vertices))
    return belt, (z0 + z1) / 2


def build_collar(rig, robe, torso, teal):
    """Teal collar narrowing from the gown's neckline (over the shoulder slope) up
    to the neck, so it hides the cut border without standing out like a ring."""
    robe_pts = [v.co.copy() for v in robe.data.vertices]
    neck_pts = [v.co.copy() for v in torso.data.vertices]
    z0, z1 = 1.335, 1.418
    low = base.horizontal_profile(robe_pts, z0 + 0.012, 0.018, floor=0.06)
    high = base.horizontal_profile(neck_pts, z1 - 0.008, 0.006, floor=0.04)

    levels = np.linspace(z0, z1, 8)
    under = [base.horizontal_profile(robe_pts + neck_pts, z, 0.008, floor=0.04) for z in levels]

    def point(a, t):
        z = z0 + (z1 - z0) * t
        r = (base.sample(low, a) + 0.008) * (1 - t) + (base.sample(high, a) + 0.011) * t
        k = min(int(t * (len(levels) - 1) + 0.5), len(levels) - 1)
        r = max(r, base.sample(under[k], a) + 0.008)  # stay over the gown's shoulder slope
        return Vector((math.cos(a) * r, math.sin(a) * r, z))

    collar = base.lofted_tube("collar", 24, 6, lambda a, t: point(a, 1 - t))
    collar.data.materials.append(teal)
    part_object(collar, "collar")
    weights = [{"neck": smooth_t, "chest": 1 - smooth_t} for smooth_t in
               (base.smooth((v.co.z - z0) / (z1 - z0)) * 0.6 for v in collar.data.vertices)]
    base.rig_mesh(collar, rig, weights)
    return collar


def build_headband(rig, head, hair, teal):
    centre, eye_z, top = hair_gen.head_frame(head)
    tilt = math.radians(35)
    band, _ = npc_gear.surface_ribbon("headband", hair_gen.bvh_of([hair]),
                                      Vector((centre.x, centre.y, eye_z + 0.03)),
                                      (0, -math.sin(tilt), math.cos(tilt)), 0.018, 0.0025, teal, samples=56)
    part_object(band, "headband")
    base.rig_mesh(band, rig, [{"head": 1.0}] * len(band.data.vertices))
    return band


def build_bag(rig, torso, gown, leather, teal):
    """Strap from the left shoulder across the chest to a bag on the right hip."""
    body_y = float(np.mean([v.co.y for v in torso.data.vertices if 1.1 * KS < v.co.z < 1.3 * KS]))
    a = Vector((0.085, body_y, 1.40 * KS))  # left shoulder top, beside the neck
    b = Vector((-0.16, body_y, 0.90 * KS))  # right hip
    normal = (a - b).cross(Vector((0, 1, 0))).normalized()
    strap, path = npc_gear.surface_ribbon("strap", hair_gen.bvh_of(gown), (a + b) / 2, normal,
                                          0.034, 0.005, leather, samples=72)
    part_object(strap, "strap")
    allowed = {"pelvis", "spine_01", "spine_02", "chest", "clavicle.L", "clavicle.R"}
    base.rig_mesh(strap, rig, npc_gear.follow_weights(strap, torso, base.DEFORM, allowed))

    hip, n = min(path, key=lambda pn: pn[0].x)
    out = Vector((n.x, n.y, 0)).normalized()
    up = Vector((0, 0, 1))
    right = up.cross(out).normalized()  # box depth axis = right x up = out
    centre = hip + out * 0.034 - up * 0.035
    parts = [npc_gear.rounded_box("bag", leather, centre, right, up, (0.17, 0.13, 0.06), 0.012)]
    parts.append(npc_gear.rounded_box("flap", leather, centre + up * 0.035 + out * 0.004, right, up,
                                      (0.176, 0.07, 0.064), 0.01))
    parts.append(npc_gear.rounded_box("buckle", teal, centre + up * 0.012 + out * 0.036, right, up,
                                      (0.026, 0.03, 0.01), 0.003))
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    bag = part_object(join(parts), "bag")
    base.rig_mesh(bag, rig, [{"pelvis": 1.0}] * len(bag.data.vertices))
    return strap, bag


def build_vials(rig, skirt, belt_z, glass, leather):
    bvh = hair_gen.bvh_of([skirt])
    parts = []
    for i, x in enumerate((0.05, 0.095)):
        z = belt_z - 0.05 - 0.008 * i
        hit, n, _, _ = bvh.ray_cast(Vector((x, 1.0, z)), Vector((0, -1, 0)))
        c = hit + Vector((n.x, n.y, 0)).normalized() * 0.017
        parts.append(v1.cylinder("vial", glass, 0.013, 0.05, 10, c - Vector((0, 0, 0.025)), c + Vector((0, 0, 0.025))))
        parts.append(v1.cylinder("cork", leather, 0.0075, 0.014, 8, c + Vector((0, 0, 0.024)), c + Vector((0, 0, 0.038))))
        # Cord up to the belt.
        parts.append(v1.cylinder("cord", leather, 0.002, 0.03, 4, c + Vector((0, 0, 0.036)), c + Vector((0, -0.004, 0.06))))
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    vials = part_object(join(parts), "vials")
    base.rig_mesh(vials, rig, [{"pelvis": 1.0}] * len(vials.data.vertices))
    return vials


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

    gown_mat = base.cloth_material("gown", *GOWN, out_dir, 11)
    teal = v1.constant_material(PREFIX + "_trim_" + VERSION, TEAL, 0.6)
    leather = v1.constant_material(PREFIX + "_leather_" + VERSION, LEATHER, 0.75)
    glass = v1.constant_material(PREFIX + "_glass_" + VERSION, GLASS, 0.12)

    robe_top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], gown_mat)
    robe_top = base.add_bands(rig, robe_top, teal, obj["torso"], collar=False)
    collar = build_collar(rig, robe_top, obj["torso"], teal)
    skirt = base.build_skirt(rig, obj["torso"], gown_mat, teal)
    belt, belt_z = build_belt(rig, [robe_top, skirt], teal)
    strap, bag = build_bag(rig, obj["torso"], [robe_top, skirt, belt], leather, teal)
    vials = build_vials(rig, skirt, belt_z, glass, leather)

    head = obj["head_resident_calm"]
    hair = hair_gen.make_long(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR,
                              body=[robe_top, collar, skirt, strap, obj["torso"], obj["arm_L"], obj["arm_R"]])
    hair.name = hair.data.name = NAME.format("hair_long")
    headband = build_headband(rig, head, hair, teal)
    face_paint.enlarge_iris(head, 1.7)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

    # Hide body under the gown: keep the neck, the skin just above the wrists and the trousers below the hem.
    for side in ("L", "R"):
        wrist, axis = base.wrist_axis(rig, side)
        base.delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    base.delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 * KS for v in vs)
                      or all(math.hypot(v.x, v.y) > 0.1 for v in vs))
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
    for o in (strap, bag, vials, headband, belt, collar):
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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_yena_" + VERSION + ".blend"),
                                compress=True)

    # Game GLB: one mesh per texture set.
    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_long"],
        "gown": ["robe_top", "collar", "robe_skirt", "belt", "headband", "strap", "bag", "vials"],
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
        merged.name = merged.data.name = "hum_npc_yena_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_yena_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "yena_parts_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("YENA_DONE", total, flush=True)


if __name__ == "__main__":
    main()
