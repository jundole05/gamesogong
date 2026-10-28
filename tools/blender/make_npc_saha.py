"""Build the game NPC Saha (Varka guide, archer) on the adult female kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_saha.py -- <out_dir>

Shares the kit parts and the robe generators with make_npc_mira and Yena's face
settings (only the brows follow the hair colour; no new face design).
New for Saha:
  - a knee-length light olive tunic with leather trims and belt
  - a long green cloak: closed round the neck with a gold clasp, open at the
    front, down the back to the calves (arms stay outside below the shoulders)
  - long light-brown straight hair (hair_gen.make_long)
  - a green hunter's hat after the user's reference: pointed front brim, back
    brim turned up, a peaked crown, gold crest with a gem, two gold studs and two
    feathers
  - a quiver over the right shoulder and a bow across the back (npc_archery,
    shared with Danwoo later), on a strap across the chest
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
import make_npc_yena as yena  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
KS = base.KS
base.NAME = yena.NAME = NAME = "hum_npc_saha_{}_" + VERSION
base.VERSION = yena.VERSION = VERSION
base.PREFIX = yena.PREFIX = PREFIX = "npc_saha"
base.HEM_Z = 0.52 * KS  # tunic to the knee
base.COLLAR_Z = 1.365
base.SKIRT_FLARE = 0.07
face_paint.IRIS_BY_SIZE = True

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x577350, hair 0x44342b, accent 0xb3b87b,
# with the hat, hair and feathers after the user's reference picture.
GREEN = ("#3d6a37", "#62984f")  # cloak and hat
TUNIC = ("#7f8752", "#b2b97e")  # tunic, feathers and fletching
LEATHER = "#5c3f2a"
GOLD = "#d4a94f"
FACE = dict(yena.FACE, brow="#80603f")
HAIR = dict(yena.HAIR, dark="#6e5038", light="#c7a57a", length=0.45)


def back_point(bvh, x, z):
    hit, n, _, _ = bvh.ray_cast(Vector((x, -1.0, z)), Vector((0, 1, 0)))
    return hit, n


def build_cloak(rig, torso, robe_top, skirt, green, gold, cols=26, rows=18):
    """Green cloak: round the neck at the top, open at the front, narrowing to the
    back half below the shoulders so the arms stay outside, down to the calves.
    Upper rows follow the chest and clavicles; lower rows blend into the thighs."""
    pts = [v.co.copy() for o in (torso, robe_top, skirt) for v in o.data.vertices
           if abs(v.co.x) < 0.2]
    top_z, hem_z = 1.40 * KS, 0.30 * KS
    profiles = {}

    def radius(a, z):
        key = round(z, 3)
        if key not in profiles:
            profiles[key] = base.horizontal_profile(pts, z, 0.03, sectors=48, floor=0.05)
        return base.sample(profiles[key], a)

    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    grid = []
    hang = None
    for r in range(rows + 1):
        t = r / rows
        z = top_z + (hem_z - top_z) * t
        # Half-width of the front opening round +Y: narrow at the neck, the whole
        # front half from the armpits down.
        gap = 0.35 + (math.pi / 2 + 0.25 - 0.35) * base.smooth((t - 0.05) / 0.22)
        row = []
        for c in range(cols + 1):
            a = math.pi / 2 + gap + (2 * math.pi - 2 * gap) * c / cols
            rad = radius(a, z) + 0.016 + 0.01 * t
            rad += 0.045 * math.cos(a) ** 2 * base.smooth((z - 1.12 * KS) / 0.12)  # over the shoulders
            p = Vector((math.cos(a) * rad, math.sin(a) * rad, z))
            if hang is not None and z < 1.0 * KS:  # hang straight from the hips, flaring a little
                drop = hang[c].z - z
                q = Vector((hang[c].x * (1 + 0.12 * drop), hang[c].y * (1 + 0.18 * drop), z))
                p = q if q.xy.length > p.xy.length else p
            row.append(p)
        if hang is None and z < 1.0 * KS:
            hang = [p.copy() for p in row]
        grid.append([bm.verts.new(p) for p in row])
    for r in range(rows):
        for c in range(cols):
            f = bm.faces.new([grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]])
            for loop, (i, j) in zip(f.loops, ((c, r), (c, r + 1), (c + 1, r + 1), (c + 1, r))):
                loop[uv].uv = (i / cols * 2, 1 - j / rows * 2)
    bm.normal_update()
    for f in bm.faces:
        m = f.calc_center_median()
        if f.normal.dot(Vector((m.x, m.y, 0))) < 0:
            f.normal_flip()
    mesh = bpy.data.meshes.new("cloak")
    bm.to_mesh(mesh)
    bm.free()
    cloak = bpy.data.objects.new("cloak", mesh)
    bpy.context.scene.collection.objects.link(cloak)
    cloak.data.materials.append(green)
    sol = cloak.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.004
    sol.offset = -1.0
    sol.use_rim = True
    bpy.context.view_layer.objects.active = cloak
    bpy.ops.object.modifier_apply(modifier=sol.name)
    cloak["grain"] = ""
    # Gold clasp where the cloak closes under the chin.
    a = math.pi / 2
    front = Vector((0, radius(a, top_z - 0.03) + 0.022, top_z - 0.03))
    clasp = [v1.cylinder("clasp", gold, 0.017, 0.008, 10, front, front + Vector((0, 0.008, 0)))]
    for p in clasp:
        p["grain"] = ""
        v1.world_uv(p)
    cloak = yena.part_object(yena.join([cloak] + clasp), "cloak")

    upper = npc_gear.follow_weights(cloak, torso, base.DEFORM,
                                    {"spine_01", "spine_02", "chest", "neck", "clavicle.L", "clavicle.R"})
    weights = []
    for v, wu in zip(cloak.data.vertices, upper):
        t = base.smooth((1.0 * KS - v.co.z) / 0.15)
        legs = base.smooth((0.9 * KS - v.co.z) / 0.4) * 0.7
        left = base.smooth((v.co.x + 0.05) / 0.1)
        w = {k: x * (1 - t) / (sum(wu.values()) or 1) for k, x in wu.items()}
        w["pelvis"] = w.get("pelvis", 0) + t * (1 - legs)
        w["thigh.L"] = t * legs * left
        w["thigh.R"] = t * legs * (1 - left)
        weights.append(w)
    base.rig_mesh(cloak, rig, weights)
    return cloak


def build_archery(rig, cloak, torso, leather, tunic, gold):
    """Quiver over the right shoulder blade, bow across the back the other way, and
    a strap from the right shoulder across the chest to the left hip."""
    bvh = hair_gen.bvh_of([cloak])
    top, n_top = back_point(bvh, -0.07, 1.34 * KS)
    bottom, n_bottom = back_point(bvh, 0.06, 0.93 * KS)
    out = Vector((0, -1, 0))
    quiver = npc_archery.quiver("quiver", top, bottom, out, leather, tunic, gold)
    upper, _ = back_point(bvh, 0.13, 1.36 * KS)
    lower, _ = back_point(bvh, -0.11, 0.66 * KS)
    bow = npc_archery.bow("bow", upper + out * 0.012, lower + out * 0.03, out, leather, tunic, depth=0.07)
    gear = yena.join([quiver, bow])
    yena.part_object(gear, "archery")
    w = []
    for v in gear.data.vertices:
        k = base.smooth((1.15 * KS - v.co.z) / 0.3)
        w.append({"chest": 0.6 * (1 - k), "spine_02": 0.4, "spine_01": 0.6 * k})
    base.rig_mesh(gear, rig, w)

    body_y = float(np.mean([v.co.y for v in torso.data.vertices if 1.1 * KS < v.co.z < 1.3 * KS]))
    a = Vector((-0.085, body_y, 1.40 * KS))
    b = Vector((0.16, body_y, 0.92 * KS))
    normal = (a - b).cross(Vector((0, 1, 0))).normalized()
    strap, _ = npc_gear.surface_ribbon("strap", hair_gen.bvh_of([cloak, torso]), (a + b) / 2, normal,
                                       0.03, 0.005, leather, samples=72)
    yena.part_object(strap, "strap")
    base.rig_mesh(strap, rig, npc_gear.follow_weights(strap, torso, base.DEFORM,
                                                      {"pelvis", "spine_01", "spine_02", "chest", "clavicle.L",
                                                       "clavicle.R"}))
    return gear, strap


def feather(name, material, root, direction, side, length, width, curl):
    """Flat feather: a strip along `direction` bending toward `side`, widest past the middle."""
    bm = bmesh.new()
    n = 8
    rows = []
    for i in range(n + 1):
        s = i / n
        centre = root + direction * (length * s) + side * (curl * s * s)
        w = width * math.sin(math.pi * min(1.0, s * 1.15)) ** 0.7
        across = direction.cross(side).normalized()
        rows.append((bm.verts.new(centre - across * w), bm.verts.new(centre + across * w)))
    for i in range(n):
        bm.faces.new([rows[i][0], rows[i + 1][0], rows[i + 1][1], rows[i][1]])
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def build_hat(rig, head, hair, green, gold, tunic, leather):
    """Hunter's hat: a band over the hair, a crown rising to a front-to-back ridge
    (higher at the back), a brim that comes to a point at the front and turns up at
    the back and sides; gold crest and gem at the front left, studs on the left,
    feathers sweeping back from the crest."""
    centre, eye_z, _ = hair_gen.head_frame(head)
    pts = [v.co.copy() for o in (head, hair) for v in o.data.vertices]
    z_band = eye_z + 0.045
    prof = base.horizontal_profile(pts, z_band + 0.015, 0.03, sectors=48, centre=(centre.x, centre.y), floor=0.06)

    def band_point(a, dz=0.0, grow=0.0):
        r = base.sample(prof, a) + 0.008 + grow
        tilt = 0.012 * math.sin(a)  # sits a little back on the head
        return Vector((centre.x + math.cos(a) * r, centre.y + math.sin(a) * r, z_band + tilt + dz))

    def crown(a, t):
        p = band_point(a)
        rel = p - Vector((centre.x, centre.y, p.z))
        squeeze = 1 - 0.82 * t ** 1.3
        stretch = 1 + 0.12 * t
        height = (0.075 + 0.05 * max(0.0, -math.sin(a))) * t ** 0.9  # ridge higher toward the back
        return Vector((centre.x + rel.x * squeeze, centre.y + rel.y * stretch - 0.012 * t, p.z + height))

    hat = base.lofted_tube("hat_crown", 40, 10, lambda a, t: crown(a, 1 - t))
    bm = bmesh.new()
    bm.from_mesh(hat.data)
    top_edges = [e for e in bm.edges if e.is_boundary and min(v.co.z for v in e.verts) > z_band + 0.04]
    bmesh.ops.holes_fill(bm, edges=top_edges, sides=0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(hat.data)
    bm.free()
    hat.data.materials.append(green)

    def brim(a, t):
        front = max(0.0, math.sin(a)) ** 6
        back = max(0.0, -math.sin(a))
        width = 0.012 + 0.07 * front + 0.02 * back
        p = band_point(a, grow=width * t)
        p.z += (0.045 * back ** 1.5 + 0.012 * (1 - front)) * t - 0.012 * front * t
        return p

    rim = base.lofted_tube("hat_brim", 64, 2, lambda a, t: brim(a, t))
    rim.data.materials.append(green)
    sol = rim.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.004
    bpy.context.view_layer.objects.active = rim
    bpy.ops.object.modifier_apply(modifier=sol.name)

    # Crest at the front left of the crown, feathers sweeping up and back from it.
    a = math.radians(62)
    base_pt = crown(a, 0.35)
    out = (base_pt - Vector((centre.x, centre.y, base_pt.z))).normalized()
    up = Vector((0, 0, 1))
    right = up.cross(out).normalized()
    crest = npc_gear.rounded_box("crest", gold, base_pt + out * 0.008, right, up, (0.04, 0.05, 0.01), 0.006)
    gem = bpy.data.objects.new("gem", bpy.data.meshes.new("gem"))
    gbm = bmesh.new()
    bmesh.ops.create_icosphere(gbm, subdivisions=1, radius=0.008)
    bmesh.ops.translate(gbm, vec=base_pt + out * 0.016 - up * 0.008, verts=gbm.verts)
    gbm.to_mesh(gem.data)
    gbm.free()
    bpy.context.scene.collection.objects.link(gem)
    gem.data.materials.append(tunic)
    parts = [hat, rim, crest, gem]
    for k, da in enumerate((math.radians(35), math.radians(18))):
        stud_pt = crown(da, 0.25)
        s_out = (stud_pt - Vector((centre.x, centre.y, stud_pt.z))).normalized()
        parts.append(npc_gear.rounded_box("stud", gold, stud_pt + s_out * 0.004, up.cross(s_out), up,
                                          (0.014, 0.014, 0.006), 0.003))
    back_dir = Vector((0.15, -0.6, 0.78)).normalized()
    parts.append(feather("feather", tunic, base_pt + out * 0.01 + up * 0.015, back_dir, out, 0.13, 0.016, 0.02))
    parts.append(feather("feather2", tunic, base_pt + out * 0.012 + up * 0.01,
                         Vector((0.35, -0.5, 0.79)).normalized(), out, 0.1, 0.012, 0.025))
    parts.append(feather("feather3", leather, base_pt + out * 0.006 - right * 0.01,
                         Vector((0.25, -0.85, 0.45)).normalized(), out, 0.11, 0.014, 0.015))
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    hat = yena.part_object(yena.join(parts), "hat")
    base.rig_mesh(hat, rig, [{"head": 1.0}] * len(hat.data.vertices))
    return hat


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

    green = base.cloth_material("green", *GREEN, out_dir, 51)
    tunic = base.cloth_material("tunic", *TUNIC, out_dir, 52)
    leather = v1.constant_material(PREFIX + "_leather_" + VERSION, LEATHER, 0.7)
    gold = v1.constant_material(PREFIX + "_gold_" + VERSION, GOLD, 0.35, 1.0)

    robe_top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], tunic)
    robe_top = base.add_bands(rig, robe_top, leather, obj["torso"], collar=False)
    collar = yena.build_collar(rig, robe_top, obj["torso"], tunic)
    skirt = base.build_skirt(rig, obj["torso"], tunic, leather)
    belt, _ = yena.build_belt(rig, [robe_top, skirt], leather)
    cloak = build_cloak(rig, obj["torso"], robe_top, skirt, green, gold)
    archery, strap = build_archery(rig, cloak, obj["torso"], leather, tunic, gold)

    head = obj["head_resident_calm"]
    hair = hair_gen.make_long(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR,
                              body=[robe_top, collar, skirt, cloak, archery, strap, obj["torso"], obj["arm_L"],
                                    obj["arm_R"]])
    hair.name = hair.data.name = NAME.format("hair_long")
    hat = build_hat(rig, head, hair, green, gold, tunic, leather)
    face_paint.enlarge_iris(head, 1.7)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

    # Hide body under the tunic: keep the neck, the skin just above the wrists and the trousers below the hem.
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
    for o in (cloak, archery, strap, hat, belt, collar):
        yena.triangulate(o)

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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_saha_" + VERSION + ".blend"),
                                compress=True)

    # Game GLB: one mesh per texture set.
    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_long"],
        "outfit": ["robe_top", "collar", "robe_skirt", "belt", "cloak", "archery", "strap", "hat"],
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
        merged = yena.join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_saha_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_saha_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "saha_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("SAHA_DONE", total, flush=True)


if __name__ == "__main__":
    main()
