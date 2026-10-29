"""Shadow enemies on the combat wolf rig: the shadow beast and the big shadow (brute).

Run headless on the wolf blend (it is opened, never saved over):
  blender -b Resources/Creatures/Canine/WolfCombat_v001/Parts/canine_wolf_combat_v001.blend \
      --python tools/blender/make_shadow_beasts.py -- <out_dir> shadow|brute

Both keep the wolf's 33-bone rig and its six clips (idle, walk, run, bite, hit,
death), so the game's wolf timing (bite contact, death hold) still applies.
  - shadow: the coat repainted as dark violet smoke (light streaks from the wolf
    fur, noise wisps), flame-like smoke wisps rising along the neck, back and tail,
    glowing cyan eyes
  - brute: the chest, neck and shoulders swollen, coal-black hide with red cracks,
    two curved horns, bone spikes along the spine, red eyes
The game shader is opaque only, so the smoke is shape and colour, not alpha.
Front is +Y (wolf rest), up +Z.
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
import game_materials as gm  # noqa: E402
import hair_gen  # noqa: E402
import make_game_props as v1  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
KINDS = {
    "shadow": dict(name="enemy_shadow", low="#120e18", high="#5a4a78", streak="#8a78b0", wisp="#2a2238",
                   eye="#a8f6ff", wisps=True),
    "brute": dict(name="enemy_brute", low="#0c0a0a", high="#3a2a2a", streak="#c8341e", wisp="#3a1418",
                  eye="#ff5a3a", bulk=0.035, horns=True, spikes=True),
}
EYES = (Vector((0.045, 0.745, 0.93)), Vector((-0.045, 0.745, 0.93)))


def recolour(body, cfg, out_dir, prefix):
    """Dark coat from the wolf texture: its luminance picks a colour between `low`
    and `high`; noise adds streaks of `streak`."""
    mat = body.data.materials[0].copy()
    mat.name = prefix + "_hide"
    node = next(n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and "basecolor" in n.image.name)
    src = node.image
    w, h = src.size
    px = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    lum = px[..., :3] @ np.array([0.3, 0.55, 0.15], dtype=np.float32)
    lum = np.clip((lum - lum.min()) / max(float(np.ptp(lum)), 1e-3), 0, 1) ** 1.6
    n = max(w, h)
    noise = gm.periodic_noise(n, np.random.default_rng(5), beta=1.6, low=3, high=n / 12, aspect=(1.0, 0.25))
    noise = noise[:h, :w].astype(np.float32)
    streak = np.clip((noise - 0.6) / 0.25, 0, 1) * (0.4 + 0.6 * lum)
    low, high, hot = (np.array(face_paint.srgb(c), dtype=np.float32) for c in (cfg["low"], cfg["high"], cfg["streak"]))
    col = low * (1 - lum[..., None]) + high * lum[..., None]
    col = col * (1 - streak[..., None]) + hot * streak[..., None]
    px[..., :3] = np.clip(col, 0, 1)
    img = bpy.data.images.new(prefix + "_hide_basecolor", w, h, alpha=True)
    img.colorspace_settings.name = src.colorspace_settings.name
    img.pixels[:] = px.ravel()
    img.filepath_raw = os.path.join(out_dir, "Textures", img.name + ".png")
    os.makedirs(os.path.dirname(img.filepath_raw), exist_ok=True)
    img.file_format = "PNG"
    img.save()
    img.pack()
    node.image = img
    body.data.materials[0] = mat


def bulk_up(body, amount):
    """Swell the chest, neck and shoulders along the vertex normals."""
    names = {g.index: g.name for g in body.vertex_groups}
    keys = ("chest", "neck_01", "neck_02", "scapula", "fore_upper", "spine_01")
    for v in body.data.vertices:
        w = sum(g.weight for g in v.groups if names[g.group].startswith(keys))
        v.co += v.normal * amount * min(w, 1.0)
    body.data.update()


def spine_points(body, step=0.05):
    """Points on the top line of the body from the neck to the tail tip, with the
    surface normal, found by rays straight down."""
    bvh = hair_gen.bvh_of([body])
    out = []
    y = 0.62
    while y > -1.12:
        hit, n, _, _ = bvh.ray_cast(Vector((0, y, 2.0)), Vector((0, 0, -1)))
        if hit is not None:
            out.append((hit, n))
        y -= step
    return out


def wisps(body, cfg, material, rng):
    """Smoke wisps: tapered curved strands leaning back from the top line, longer
    toward the tail."""
    parts = []
    for i, (p, n) in enumerate(spine_points(body)):
        tail = max(0.0, (-0.55 - p.y) / 0.55)
        for k in range(2 + int(tail * 2)):
            x = rng.uniform(-0.05, 0.05)
            base = p + Vector((x, 0, -0.012))
            length = rng.uniform(0.09, 0.16) * (1 + 1.2 * tail)
            up = (n + Vector((x * 4, 0, 0))).normalized()
            back = Vector((0, -1, 0))
            pts = [base + up * (length * t) + back * (length * 0.7 * t * t) + Vector((math.sin(t * 5 + i) * 0.01, 0, 0))
                   for t in np.linspace(0, 1, 5)]
            parts.append(npc_archery.tube("wisp", material, pts, [0.028, 0.024, 0.016, 0.008, 0.002], segments=6))
    return parts


def spikes(body, material, rng):
    parts = []
    for p, n in spine_points(body, step=0.09)[1:-2]:
        if p.y < -0.62:
            continue
        length = rng.uniform(0.07, 0.12) * (1.3 if -0.1 < p.y < 0.4 else 1.0)
        tip = p + (n + Vector((0, -0.6, 0))).normalized() * length
        parts.append(npc_archery.tube("spike", material, [p - n * 0.01, p + (tip - p) * 0.5, tip],
                                      [0.028, 0.016, 0.002], segments=7))
    return parts


def horns(material):
    parts = []
    for sd in (1, -1):
        b = Vector((sd * 0.06, 0.62, 0.99))
        pts = [b, b + Vector((sd * 0.04, -0.05, 0.07)), b + Vector((sd * 0.08, -0.15, 0.1)),
               b + Vector((sd * 0.1, -0.25, 0.06)), b + Vector((sd * 0.09, -0.3, 0.0))]
        parts.append(npc_archery.tube("horn", material, pts, [0.048, 0.04, 0.028, 0.014, 0.003], segments=8))
    return parts


def eyes(body, material):
    """Eye domes half sunk into the head surface where a side ray meets it."""
    bvh = hair_gen.bvh_of([body])
    parts = []
    for e in EYES:
        sd = 1 if e.x > 0 else -1
        hit, n, _, _ = bvh.ray_cast(Vector((sd * 0.5, e.y, e.z)), Vector((-sd, 0, 0)))
        c = hit - n * 0.004 if hit is not None else e
        o = bpy.data.objects.new("eye", bpy.data.meshes.new("eye"))
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.02)
        bmesh.ops.scale(bm, vec=Vector((1.2, 0.7, 0.8)), verts=bm.verts)
        bmesh.ops.translate(bm, vec=c, verts=bm.verts)
        bm.to_mesh(o.data)
        bm.free()
        bpy.context.scene.collection.objects.link(o)
        o.data.materials.append(material)
        parts.append(o)
    return parts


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


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir, kind = os.path.abspath(args[0]), args[1]
    cfg = KINDS[kind]
    prefix = cfg["name"] + "_" + VERSION
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    body = next(o for o in bpy.data.objects if o.type == "MESH")
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    deform = {b.name for b in rig.data.bones if b.use_deform}
    rng = np.random.default_rng(11)

    recolour(body, cfg, out_dir, prefix)
    if cfg.get("bulk"):
        bulk_up(body, cfg["bulk"])
    wisp_mat = v1.constant_material(prefix + "_wisp", cfg["wisp"], 0.8)
    eye_mat = v1.constant_material(prefix + "_eye", cfg["eye"], 0.2)
    extra = []
    if cfg.get("wisps"):
        extra += wisps(body, cfg, wisp_mat, rng)
    if cfg.get("spikes"):
        extra += spikes(body, wisp_mat, rng)
    if cfg.get("horns"):
        extra += horns(wisp_mat)
    for p in extra:
        p["grain"] = ""
        v1.world_uv(p)
    gear = join(extra, prefix + "_gear")
    weights = npc_gear.follow_weights(gear, body, deform, deform, n=4)
    # A part hangs off one bone at most two: keep the two strongest so it moves rigidly with the body.
    weights = [dict(sorted(w.items(), key=lambda kv: -kv[1])[:2]) for w in weights]
    from make_npc_mira import rig_mesh  # noqa: E402
    rig_mesh(gear, rig, weights)
    eye = join(eyes(body, eye_mat), prefix + "_eyes")
    rig_mesh(eye, rig, [{"head": 1.0}] * len(eye.data.vertices))
    body.name = body.data.name = prefix + "_body"
    for o in (gear, eye):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.to_mesh(o.data)
        bm.free()
        for p in o.data.polygons:
            p.use_smooth = True

    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", prefix + ".blend"), compress=True)
    copies = []
    for src in (body, gear, eye):
        c = src.copy()
        c.data = src.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    merged = join(copies, prefix + "_game")
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    merged.select_set(True)
    glb = os.path.join(out_dir, "Exports", prefix + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    deps = bpy.context.evaluated_depsgraph_get()
    ev = merged.evaluated_get(deps)
    mesh = ev.to_mesh()
    mesh.calc_loop_triangles()
    tris = len(mesh.loop_triangles)
    ev.to_mesh_clear()
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", prefix + ".json"), "w", encoding="utf-8") as f:
        json.dump({"kind": kind, "triangles": tris, "materials": [m.name for m in merged.data.materials],
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("BEAST_DONE", kind, tris, flush=True)


if __name__ == "__main__":
    main()
