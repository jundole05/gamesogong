"""Variants for the ordinary residents of the other villages: two per profession.

Run headless, one variant per run (the source kit is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_residents.py -- <out_dir> <key>
  keys: mayor_a, mayor_b, investigator_a, ..., child_b (see VARIANTS)

Each variant is assembled from the parts made for the named NPCs, without their
signature pieces (Mira's brooch, Leon's emblem and notebook, Yena's vials and
headband, Saha's and Danwoo's hats, Doran's cap, Rak's mask colour):
  - body: the adult female kit, the adult male LODW v010, or a child (either kit
    scaled with make_npc_nari.make_child)
  - outfit: robe / tunic / coat from the robe generators of make_npc_mira, or the
    recoloured work shirt with a vest, an apron, a cloak or a mask on top
  - hair: short, long or bun (hair_gen), colour per variant; beard and moustache
  - face: an existing face setting (Mira, Yena, Leon or Doran) with the brow,
    iris and skin colours changed, never a new face design
Hunters and raiders get the weapon clip and hand weapon of v002 (npc_weapon_clips):
the worn weapon (back bow / dagger hilt) and the hand weapon are their own meshes.
Children never attack: no weapon clip, no weapon meshes.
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
import make_npc_danwoo as danwoo  # noqa: E402
import make_npc_leon as leon  # noqa: E402
import make_npc_mira as base  # noqa: E402
import make_npc_nari as nari  # noqa: E402
import make_npc_oren as oren  # noqa: E402
import make_npc_rak as rak  # noqa: E402
import make_npc_saha as saha  # noqa: E402
import make_npc_traveller as traveller  # noqa: E402
import make_npc_weapons as mw  # noqa: E402
import make_npc_yena as yena  # noqa: E402
import male_face  # noqa: E402
import npc_archery  # noqa: E402
import npc_weapon_clips as wc  # noqa: E402

VERSION = "v001"
ROOT = base.ROOT
KITS = {
    "female": dict(src=ROOT + "Resources/Characters/Human/GameLODW_F_v001/Examples/hum_adult_f_lodw_v001.blend",
                   rig="rig_hum_adult_f_v001", p="hum_adult_f_{}_lodw_v001", ks=0.955),
    "male": dict(src=ROOT + "Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend",
                 rig="rig_hum_adult_common_v001", p="hum_adult_{}_lodw_v010", ks=1.0),
}
MIRA_FACE = dict(skin="#e6bfa1", blush="#d4887a", blush_amount=0.22, lips="#a95c5a", brow="#a49c93",
                 iris="#62798a", age=1.0, keep_shading=0.3, brow_weight=0.9)
FACES = {"mira": (None, MIRA_FACE), "yena": (None, yena.FACE), "leon": ({}, leon.FACE),
         "doran": (doran.SHAPE, doran.FACE)}
SHORT = dict(front=0.055, side=0.02, back=-0.082, crown=0.01, fringe=0.007, whorl=(0.02, -0.35, 1.0),
             volume=0.006, tufts=0.026)
LONG = dict(front=0.046, side=0.010, back=-0.07, crown=0.004, length=0.38, width=0.105, part=0.012, top=0.06,
            clumps=6, locks=0.0)
BUN = dict(front=0.040, side=0.012, back=-0.06, bun_dir=(0.0, -0.45, 0.89), bun_size=0.04, crown=0.002)


def V(**k):
    return k


VARIANTS = {
    "mayor_a": V(job="Mayor", kit="female", outfit="robe", hem=0.33, flare=0.12, cloth=("#5a2a30", "#8a4a50"),
                 trim="#c9a85a", hair="bun", hair_c=("#8f8880", "#d8d2c8"), face="mira",
                 face_c=dict(brow="#9a948c")),
    "mayor_b": V(job="Mayor", kit="male", outfit="robe", hem=0.35, flare=0.1, cloth=("#344a5e", "#5a7590"),
                 trim="#b9c0c4", hair="short", hair_c=("#9a958e", "#e2ddd5"), face="doran",
                 face_c=dict(brow="#c9c3ba", age=0.9, stubble=0.0), beard=True),
    "investigator_a": V(job="Investigator", kit="male", outfit="tunic", hem=0.8, flare=0.045,
                        cloth=("#2f4a3a", "#55765f"), trim="#c2a25a", hair="short", hair_c=("#7a6440", "#c9ab72"),
                        face="leon", face_c=dict(brow="#6e5636", iris="#5d7a52"), pauldrons=True),
    "investigator_b": V(job="Investigator", kit="female", outfit="tunic", hem=0.55, flare=0.06,
                        cloth=("#26324a", "#46597e"), trim="#b9c0c4", hair="long", hair_c=("#1e1a1c", "#4a3f44"),
                        hair_len=0.32, face="yena", face_c=dict(brow="#241e20", iris="#3f5f8a")),
    "healer_a": V(job="Healer", kit="female", outfit="robe", hem=0.30, flare=0.12, cloth=("#9fb3c4", "#d6e2ea"),
                  trim="#eef0ea", hair="bun", hair_c=("#5a2c1e", "#a85c3c"), face="yena",
                  face_c=dict(brow="#5a2c1e", iris="#4f7f5a"), bag=True),
    "healer_b": V(job="Healer", kit="male", outfit="robe", hem=0.5, flare=0.08, cloth=("#bfb39a", "#e8dfcb"),
                  trim="#4f9e94", hair="short", hair_c=("#4a3527", "#8a6a50"), face="leon",
                  face_c=dict(brow="#3e2c20", age=0.4, stubble=0.0), moustache=True),
    "merchant_a": V(job="Merchant", kit="female", outfit="robe", hem=0.45, flare=0.1, cloth=("#8a6a2a", "#c79e4a"),
                    trim="#5c3f2a", hair="long", hair_c=("#2a201c", "#5e4a3e"), hair_len=0.4, face="yena",
                    face_c=dict(brow="#2a201c", iris="#6a4a30"), bag=True),
    "merchant_b": V(job="Merchant", kit="male", outfit="coat", cloth=("#33452e", "#5a7550"), trim="#4a3426",
                    hair="short", hair_c=("#6b3a20", "#b0683c"), face="doran",
                    face_c=dict(brow="#6b3a20", stubble=0.5), pack=True),
    "hunter_a": V(job="Hunter", kit="male", outfit="vest", shirt="#6a5a3a", cloth=("#3e2c20", "#664a34"),
                  trim="#4a3426", hair="short", hair_c=("#151214", "#3e3438"), face="leon",
                  face_c=dict(brow="#151214", stubble=1.0), weapon="bow"),
    "hunter_b": V(job="Hunter", kit="female", outfit="tunic", hem=0.55, flare=0.06, cloth=("#4f5a44", "#7f8a6c"),
                  trim="#4a3426", hair="bun", hair_c=("#4a3020", "#86603e"), face="yena",
                  face_c=dict(brow="#4a3020", iris="#5a6a3a"), weapon="bow"),
    "artisan_a": V(job="Artisan", kit="male", outfit="apron", shirt="#8a4a2e", cloth=("#4a3a2c", "#76604a"),
                   trim="#2e2219", hair="short", hair_c=("#2a1f18", "#5a4434"), face="doran",
                   face_c=dict(brow="#2a1f18"), moustache=True, hammer=True),
    "artisan_b": V(job="Artisan", kit="female", outfit="apron", shirt="#6f7a4a", cloth=("#8a8068", "#b9ae92"),
                   trim="#5c3f2a", hair="bun", hair_c=("#141214", "#3a3438"), face="yena",
                   face_c=dict(brow="#141214", iris="#4a3a30")),
    "raider_a": V(job="Raider", kit="male", outfit="cloak", shirt="#353235", cloth=("#3e1e22", "#66363c"),
                  trim="#8d8f94", hair="short", hair_c=("#3a281c", "#6e5038"), face="leon",
                  face_c=dict(brow="#2a1c14", stubble=1.0), mask=True, weapon="dagger"),
    "raider_b": V(job="Raider", kit="female", outfit="mask", shirt="#3a2e28", cloth=("#1f3a3a", "#3d6464"),
                  trim="#8d8f94", hair="long", hair_c=("#4a1a14", "#8a3a2a"), hair_len=0.34, face="yena",
                  face_c=dict(brow="#3a1a14", iris="#4a3a2a"), mask=True, weapon="dagger"),
    "child_a": V(job="Child", kit="male", child=0.75, outfit="shirt", shirt="#4a6a8a", hair="short",
                 hair_c=("#6b5a3a", "#b49a68"), face="doran",
                 face_c=dict(brow="#6b5a3a", blush_amount=0.4, age=0.0, stubble=0.0)),
    "child_b": V(job="Child", kit="female", child=0.79, outfit="robe", hem=0.45, flare=0.1,
                 cloth=("#3e6a4a", "#6a9a72"), trim="#e8dcc0", hair="long", hair_c=("#6a4a30", "#b08a62"),
                 hair_len=0.2, face="yena", face_c=dict(brow="#6a4a30", blush_amount=0.42, iris="#5a4a3a")),
}
SPEEDS = {"female": (1.10, 2.87), "male": (1.15, 3.0)}


def setup(key, cfg):
    kit = KITS[cfg["kit"]]
    base.SRC, base.RIG, base.P, base.KS = kit["src"], kit["rig"], kit["p"], kit["ks"]
    for m in (yena, saha, nari):
        m.KS = kit["ks"]
    name = "hum_res_" + key + "_{}_" + VERSION
    for m in (base, doran, leon, yena):
        m.NAME = name
        m.VERSION = VERSION
    for m in (base, doran, yena):
        m.PREFIX = "res_" + key
    base.HEM_Z = cfg.get("hem", 0.5) * kit["ks"]
    base.SKIRT_FLARE = cfg.get("flare", 0.08)
    base.WAIST_Z, base.SKIRT_TOP = 0.90 * kit["ks"], 1.0 * kit["ks"]
    base.COLLAR_Z = 1.365 if cfg["kit"] == "female" else 1.43
    base.SLEEVE_FLARE = 0.012 if cfg["kit"] == "male" else 0.02
    base.BODY_OFFSET, base.SLEEVE_OFFSET = (0.016, 0.012) if cfg["kit"] == "male" else (0.016, 0.02)
    doran.APRON_TOP, doran.APRON_WAIST, doran.APRON_HEM = (z * kit["ks"] for z in (1.33, 1.0, 0.5))
    face_paint.IRIS_BY_SIZE = True
    return name


def robe(rig, obj, cfg, cloth, trim, leather, male):
    top = base.build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], cloth)
    if cfg.get("child") and not male:
        nari.flatten_chest(top)
    top = base.add_bands(rig, top, trim, obj["torso"], collar=False)
    if male:
        collar = leon.build_collar(rig, top, obj["torso"], cloth)
        skirt = base.build_skirt(rig, obj["torso"], cloth, trim)
        belt, _ = leon.build_belt(rig, [top, skirt], leather, trim)
    else:
        collar = yena.build_collar(rig, top, obj["torso"], cloth)
        skirt = base.build_skirt(rig, obj["torso"], cloth, trim)
        belt, _ = yena.build_belt(rig, [top, skirt], leather)
    return [top, collar, skirt, belt]


def hide_under_robe(rig, obj):
    ks = base.KS
    for side in ("L", "R"):
        wrist, axis = base.wrist_axis(rig, side)
        base.delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    base.delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 * ks for v in vs)
                      or all(math.hypot(v.x, v.y) > 0.1 for v in vs))
    base.delete_faces(obj["bottom"], lambda vs: all(v.z > base.HEM_Z + 0.07 for v in vs))
    for k in ("torso", "arm_L", "arm_R"):
        for mod in list(obj[k].modifiers):
            if mod.type == "MASK":
                obj[k].modifiers.remove(mod)


def joined_copy(objects, name):
    copies = []
    for o in objects:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    return mw.join(copies, name)


def archery(rig, back_objects, leather, light, male):
    """Quiver over the right shoulder blade (joined into the outfit) and a back bow
    (its own mesh, one material)."""
    ks = base.KS
    shape = joined_copy(back_objects, "back_shape")
    bvh = hair_gen.bvh_of([shape])
    top, _ = saha.back_point(bvh, -0.07, 1.36 * ks)
    bottom, _ = saha.back_point(bvh, 0.06, 0.97 * ks)
    upper, _ = saha.back_point(bvh, 0.13, 1.38 * ks)
    lower, _ = saha.back_point(bvh, -0.11, 0.72 * ks)
    bpy.data.objects.remove(shape, do_unlink=True)
    out = Vector((0, -1, 0))
    quiver = npc_archery.quiver("quiver", top, bottom, out, leather, light, leather)
    bow = npc_archery.bow("back_bow", upper + out * 0.012, lower + out * 0.03, out, leather, leather, depth=0.07)
    mw.one_material(bow, leather)
    for o in (quiver, bow):
        o["grain"] = ""
        v1.world_uv(o)
        w = []
        for v in o.data.vertices:
            k = base.smooth((1.2 * ks - v.co.z) / 0.3)
            w.append({"chest": 0.6 * (1 - k), "spine_02": 0.4, "spine_01": 0.6 * k})
        base.rig_mesh(o, rig, w)
    return quiver, bow


def triangulate(o):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(o.data)
    bm.free()
    for p in o.data.polygons:
        p.use_smooth = True


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir, key = os.path.abspath(args[0]), args[1]
    cfg = VARIANTS[key]
    name = setup(key, cfg)
    male = cfg["kit"] == "male"
    prefix = "res_" + key + "_" + VERSION

    bpy.ops.wm.open_mainfile(filepath=base.SRC)
    rig = bpy.data.objects[base.RIG]
    base.DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data_create()
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    obj = {k: bpy.data.objects[base.P.format(k)] for k in (
        "head_resident_calm", "hair_low_tied", "torso", "arm_L", "arm_R", "leg_L", "leg_R",
        "hand_L", "hand_R", "shoe_L", "shoe_R", "bottom", "top_work")}

    metal = cfg.get("trim", "").lower() in ("#c9a85a", "#b9c0c4", "#c2a25a", "#8d8f94")
    trim = v1.constant_material(prefix + "_trim", cfg.get("trim", "#5c3f2a"), 0.55, 0.8 if metal else 0.0)
    leather = v1.constant_material(prefix + "_leather", "#4a3426", 0.7)
    outfit, shirt, worn, hand = [], None, None, None
    robe_like = cfg["outfit"] in ("robe", "tunic", "coat")
    if robe_like:
        cloth = base.cloth_material("cloth", *cfg["cloth"], out_dir, 101)
        if cfg["outfit"] == "tunic":
            base.SLEEVE_FLARE = 0.006 if male else 0.012
        if cfg["outfit"] == "coat":
            base.HEM_Z = 0.5 * base.KS
        outfit += robe(rig, obj, cfg, cloth, trim, leather, male)
        bpy.data.objects.remove(obj.pop("top_work"), do_unlink=True)
    else:
        shirt = obj["top_work"]
        doran.SHIRT = cfg["shirt"]
        doran.recolour_shirt(shirt, out_dir)
        cloth = base.cloth_material("cloth", *cfg["cloth"], out_dir, 101) if "cloth" in cfg else None
    light = v1.constant_material(prefix + "_light", "#cdb98f", 0.6)

    if cfg.get("pauldrons"):
        outfit.append(leon.build_pauldrons(rig, outfit[0], trim))
    if cfg.get("bag"):
        strap, bag = yena.build_bag(rig, obj["torso"], outfit[:3], leather, trim)
        outfit += [strap, bag]
    if cfg.get("pack"):
        outfit += list(traveller.build_pack(rig, outfit[0], outfit[1], light, leather, trim))
    if cfg["outfit"] == "vest":
        outfit.append(danwoo.build_vest(rig, shirt, cloth))
    if cfg["outfit"] == "apron":
        apron = doran.build_apron(rig, shirt, obj["bottom"], cloth)
        outfit += [apron] + list(doran.build_apron_gear(rig, apron, shirt, obj["bottom"], obj["torso"], cloth, trim))
        if cfg.get("hammer"):
            iron = v1.constant_material(prefix + "_iron", "#6f7479", 0.45, 0.85)
            outfit.append(oren.build_hammer(rig, apron, trim, iron))
    belt = None
    if cfg["outfit"] in ("cloak", "mask"):
        if male:
            belt, _ = leon.build_belt(rig, [shirt, obj["bottom"]], leather, trim)
        else:
            belt, _ = yena.build_belt(rig, [shirt, obj["bottom"]], leather)
        outfit.append(belt)
    if cfg["outfit"] == "cloak":
        outfit.append(saha.build_cloak(rig, obj["torso"], shirt, obj["bottom"], cloth, trim))

    if cfg.get("weapon") == "bow":
        back = (outfit if robe_like else [shirt] + outfit) + [obj["bottom"]]
        quiver, worn = archery(rig, back, leather, light, male)
        outfit.append(quiver)
        action, posed = wc.add_bow_clip(rig)
        hand = mw.hand_bow(rig, posed, leather, name.format("hand_bow"))
    elif cfg.get("weapon") == "dagger":
        steel = trim  # raiders' trim is steel: buckle, clasp and dagger share it
        dagger = rak.build_dagger(rig, belt, obj["bottom"], leather, steel)
        kept, worn = mw.split_hilt(dagger, steel, name)
        outfit.append(kept)
        action, posed = wc.add_dagger_clip(rig)
        hand = mw.hand_dagger(rig, posed, steel, name.format("hand_dagger"))
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()

    head = obj["head_resident_calm"]
    shape, face = FACES[cfg["face"]]
    if male:
        male_face.apply(head, shape)
    centre, eye_z, _ = hair_gen.head_frame(head)
    dark, light_hair = cfg["hair_c"]
    if cfg["hair"] == "short":
        hair = hair_gen.make_short(head, rig, out_dir, prefix, dict(SHORT, dark=dark, light=light_hair))
    elif cfg["hair"] == "bun":
        hair = hair_gen.make_updo(head, rig, out_dir, prefix, dict(BUN, dark=dark, light=light_hair))
    else:
        body = (outfit if robe_like else [shirt] + outfit) + [obj["torso"]]
        hair = hair_gen.make_long(head, rig, out_dir, prefix,
                                  dict(LONG, dark=dark, light=light_hair, length=cfg.get("hair_len", 0.38)),
                                  body=[o for o in body if o is not None])
    hair_mat = hair.data.materials[0]
    extra = []
    if cfg.get("beard"):
        extra.append(oren.build_beard(rig, head, centre, eye_z, hair_mat))
    if cfg.get("beard") or cfg.get("moustache"):
        extra.append(doran.build_moustache(rig, head, eye_z, hair_mat))
    if extra:
        hair = mw.join([hair] + extra, name.format("hair"))
    hair.name = hair.data.name = name.format("hair")
    if cfg.get("mask"):
        outfit.append(rak.build_mask(rig, head, centre, eye_z, cloth))
    face = dict(face, **cfg["face_c"])
    face_paint.enlarge_iris(head, 1.45 if male else 1.7)
    face_paint.make_eye_material(head, out_dir, prefix, face)
    skin_mat, _ = face_paint.paint_head(head, out_dir, prefix, face)
    skin = [obj[k] for k in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R")]
    for o in skin:
        o.data.materials[0] = skin_mat

    if robe_like:
        hide_under_robe(rig, obj)
    else:
        base.delete_faces(obj["bottom"], lambda vs: all(v.z > 0.995 * base.KS for v in vs))
    bpy.data.objects.remove(obj.pop("hair_low_tied"), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    for o in outfit + [hair] + [x for x in (worn, hand) if x is not None]:
        triangulate(o)

    if cfg.get("child"):
        nari.CHILD = cfg["child"]
        meshes = [o for o in bpy.data.objects if o.type == "MESH"]
        nari.make_child(rig, meshes, [head, hair])

    groups = {"skin": skin, "hair": [hair], "trousers": [obj["bottom"]], "shoe_L": [obj["shoe_L"]],
              "shoe_R": [obj["shoe_R"]]}
    if shirt is not None:
        groups["shirt"] = [shirt]
    if outfit:
        groups["outfit"] = outfit
    if worn is not None:
        groups["worn_weapon"] = [worn]
        groups["hand_weapon"] = [hand]
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_res_" + key + "_" + VERSION + ".blend"),
                                compress=True)
    exported, tris = [], 0
    for set_name, objs in groups.items():
        copies = []
        for src in objs:
            c = src.copy()
            c.data = src.data.copy()
            bpy.context.scene.collection.objects.link(c)
            bpy.context.view_layer.objects.active = c
            for mod in list(c.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(c)
        merged = mw.join(copies, "hum_res_" + key + "_" + set_name + "_game_" + VERSION)
        tris += mw.triangles(merged)
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_res_" + key + "_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    walk, run = SPEEDS[cfg["kit"]]
    scale = cfg.get("child", 1.0)
    info = {"key": key, "job": cfg["job"], "body": ("child " if cfg.get("child") else "") + cfg["kit"],
            "triangles": tris, "primitives": sum(len(o.data.materials) for o in exported),
            "speed_mps": [round(walk * scale, 2), round(run * scale, 2)],
            "clips": sorted(a.name for a in bpy.data.actions),
            "weapon_nodes": ({"hand": "hum_res_" + key + "_hand_weapon_game_" + VERSION,
                              "worn": "hum_res_" + key + "_worn_weapon_game_" + VERSION} if worn else None)}
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "res_" + key + "_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump(info, f, ensure_ascii=False, indent=2)
    print("RESIDENT_DONE", key, tris, info["primitives"], flush=True)


if __name__ == "__main__":
    main()
