"""The slime enemy: a glossy jelly blob with its own small rig and clips.

Run headless:
  blender -b --factory-startup --python tools/blender/make_slime.py -- <out_dir> [king]

`king` makes the field boss enemy_slime_king: violet jelly, a gold crown with gems and an angry brow.

Rig (7 bones): root (ground, moves the whole blob), body (scales about the base
for squash and stretch), top (the crown) and four side bones (bulge the lower
rim). Clips at 60 fps, all from bone location and scale keys (the game skins
translation, rotation and scale):
  slime_idle    3.0 s  slow breathing wobble
  slime_move    0.8 s  one hop: squash, launch, apex, land (loops)
  slime_attack  0.9 s  squash back, lunge forward (contact at 0.43 s), recover
  slime_hit     0.6 s  sideways squash and wobble, pushed back a little
  slime_death   1.8 s  stretch up, melt into a puddle (held from 1.4 s)
Front is +Y, up +Z, origin on the ground.
"""

import json
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_game_props as v1  # noqa: E402

VERSION = "v001"
NAME = "enemy_slime_" + VERSION
JELLY = "#5fc96e"
EYE = "#13261a"
SHINE = "#f4fff6"
RADIUS, HEIGHT = 0.3, 0.46
FPS = 60


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def build_rig():
    arm = bpy.data.armatures.new("rig_slime_" + VERSION)
    rig = bpy.data.objects.new("rig_slime_" + VERSION, arm)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    bones = {}

    def bone(name, head, tail, parent=None):
        b = arm.edit_bones.new(name)
        b.head, b.tail = Vector(head), Vector(tail)
        if parent:
            b.parent = bones[parent]
        bones[name] = b

    bone("root", (0, 0, 0), (0, 0.1, 0))
    bone("body", (0, 0, 0), (0, 0, 0.24), "root")
    bone("top", (0, 0, 0.24), (0, 0, 0.42), "body")
    for name, d in (("side.L", (1, 0)), ("side.R", (-1, 0)), ("front", (0, 1)), ("back", (0, -1))):
        bone(name, (d[0] * 0.12, d[1] * 0.12, 0.12), (d[0] * 0.26, d[1] * 0.26, 0.12), "body")
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in rig.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return rig


def build_body(material):
    """Rounded blob, flat underneath, a little narrower toward a soft crown."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=28, v_segments=16, radius=1.0)
    for v in bm.verts:
        t = (v.co.z + 1) / 2  # 0 bottom .. 1 top
        r = math.sqrt(max(0.0, 1 - v.co.z * v.co.z))
        squash = 1.0 + 0.12 * math.sin(math.pi * min(t / 0.55, 1.0)) - 0.25 * smooth((t - 0.6) / 0.4)
        x, y = v.co.x / max(r, 1e-6) * r * squash, v.co.y / max(r, 1e-6) * r * squash
        z = (max(t, 0.06) - 0.06) / 0.94 * HEIGHT  # flat sole on the ground
        if t < 0.06:  # flat sole
            x, y = x * (0.9 + t), y * (0.9 + t)
        v.co = Vector((x * RADIUS, y * RADIUS, z))
    mesh = bpy.data.meshes.new("slime_body")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("slime_body", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj


def surface_front(body, x, z):
    from mathutils.bvhtree import BVHTree
    bvh = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
    hit, n, _, _ = bvh.ray_cast(Vector((x, 1.0, z)), Vector((0, -1, 0)))
    return hit, n


def blob(name, material, centre, size):
    o = bpy.data.objects.new(name, bpy.data.meshes.new(name))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.translate(bm, vec=centre, verts=bm.verts)
    bm.to_mesh(o.data)
    bm.free()
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(material)
    return o


def build_face(body, eye_mat, shine_mat):
    parts = []
    for sd in (1, -1):
        hit, n = surface_front(body, sd * 0.085, 0.27)
        c = hit - n * 0.006
        parts.append(blob("eye", eye_mat, c, (0.03, 0.02, 0.042)))
        parts.append(blob("shine", shine_mat, c + n * 0.012 + Vector((sd * -0.008, 0, 0.014)), (0.009, 0.006, 0.009)))
    pts = []
    for i in range(9):  # small smile
        s = i / 8 * 2 - 1
        hit, n = surface_front(body, s * 0.04, 0.2 - 0.012 * (1 - s * s))
        pts.append(hit + n * 0.002)
    import npc_archery  # noqa: E402
    parts.append(npc_archery.tube("mouth", eye_mat, pts, [0.003] + [0.006] * 7 + [0.003], segments=6))
    # Big highlight on the crown.
    hit, n = surface_front(body, 0.09, 0.36)
    parts.append(blob("gloss", shine_mat, hit - n * 0.004, (0.035, 0.012, 0.022)))
    return parts


def build_crown(body):
    """A gold crown resting on the slime's head: a band, eight points and gems."""
    gold = v1.constant_material(NAME + "_gold", "#e0a52c", 0.28, 0.9)
    gem = v1.constant_material(NAME + "_gem", "#e2304a", 0.12)
    import npc_archery  # noqa: E402
    z, r = 0.405, 0.135
    ring = [Vector((math.cos(a / 24 * math.tau) * r, math.sin(a / 24 * math.tau) * r, z)) for a in range(25)]
    parts = [npc_archery.tube("band", gold, ring, [0.016] * 25, segments=8),
             npc_archery.tube("band", gold, [p + Vector((0, 0, 0.03)) for p in ring], [0.011] * 25, segments=6)]
    for i in range(8):
        d = Vector((math.cos(i / 8 * math.tau + math.pi / 2), math.sin(i / 8 * math.tau + math.pi / 2), 0))
        tall = 0.125 if i % 2 == 0 else 0.085
        base = d * r + Vector((0, 0, z))
        parts.append(npc_archery.tube("point", gold, [base, base + d * 0.014 + Vector((0, 0, tall * 0.5)),
                                                      base + d * 0.03 + Vector((0, 0, tall))],
                                      [0.034, 0.02, 0.004], segments=6))
        parts.append(blob("pearl", gold, base + d * 0.03 + Vector((0, 0, tall + 0.008)), (0.013,) * 3))
        if i % 2 == 0:
            parts.append(blob("gem", gem, base + d * 0.03 + Vector((0, 0, 0.018)), (0.017, 0.017, 0.022)))
    return parts


def build_brow(body, material):
    import npc_archery  # noqa: E402
    parts = []
    for sd in (1, -1):
        pts = []
        for i in range(5):
            t = i / 4
            hit, n = surface_front(body, sd * (0.035 + 0.09 * t), 0.302 + 0.035 * t)
            pts.append(hit + n * 0.004)
        parts.append(npc_archery.tube("brow", material, pts, [0.006, 0.011, 0.012, 0.009, 0.003], segments=6))
    return parts


def weights_for(co):
    t = co.z / HEIGHT
    top = smooth((t - 0.5) / 0.3)
    r = math.hypot(co.x, co.y)
    rim = smooth((r - 0.08) / 0.18) * (1 - top) * smooth((0.7 - t) / 0.3)
    w = {"top": top}
    if r > 1e-6:
        a = math.atan2(co.y, co.x)
        for name, ang in (("side.L", 0.0), ("front", math.pi / 2), ("side.R", math.pi), ("back", -math.pi / 2)):
            d = max(0.0, math.cos(a - ang)) ** 2
            if d > 0:
                w[name] = rim * d
    w["body"] = max(0.0, 1.0 - sum(w.values()))
    return w


def skin(obj, rig, fixed=None):
    groups = {}
    for v in obj.data.vertices:
        wmap = fixed or weights_for(obj.matrix_world @ v.co)
        total = sum(wmap.values()) or 1.0
        for bone, w in wmap.items():
            if w > 1e-4:
                groups.setdefault(bone, obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone))
                groups[bone].add([v.index], w / total, "REPLACE")
    obj.parent = rig
    mod = obj.modifiers.new("armature", "ARMATURE")
    mod.object = rig


def clip(rig, name, keys, length):
    """keys: {frame: {bone: (location, scale)}}; bones not named rest at identity."""
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    for frame in sorted(keys):
        pose = keys[frame]
        for pb in rig.pose.bones:
            loc, scale = pose.get(pb.name, ((0, 0, 0), (1, 1, 1)))
            pb.location = loc
            pb.scale = scale
            pb.rotation_quaternion = (1, 0, 0, 0)
            pb.keyframe_insert("location", frame=frame)
            pb.keyframe_insert("scale", frame=frame)
            pb.keyframe_insert("rotation_quaternion", frame=frame)
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for fc in bag.fcurves:
                    for kp in fc.keyframe_points:
                        kp.interpolation = "BEZIER"
                        kp.easing = "AUTO"
    rig.animation_data.action = None
    action.frame_range = (1, length)
    return action


def body_key(sx, sy, sz, root=(0, 0, 0), top=(0, 0, 0), rim=1.0):
    """World-axis scale of the blob (x across, y front, z up), root move and crown
    move. The body and top bones point up, so their local axes are x, z(up), -y."""
    tx, ty, tz = top
    pose = {"body": ((0, 0, 0), (sx, sz, sy)), "root": (root, (1, 1, 1)), "top": ((tx, tz, -ty), (1, 1, 1))}
    for b in ("side.L", "side.R", "front", "back"):
        pose[b] = ((0, 0, 0), (rim, rim, rim))
    return pose


def make_clips(rig):
    rest = body_key(1, 1, 1)
    idle = {}
    for i in range(0, 181, 15):
        s = math.sin(i / 180 * 2 * math.tau)
        idle[1 + i] = body_key(1 - 0.025 * s, 1 - 0.025 * s, 1 + 0.05 * s, top=(0, 0, 0.01 * s))
    clips = [clip(rig, "slime_idle", idle, 181)]
    clips.append(clip(rig, "slime_move", {
        1: body_key(1.12, 1.12, 0.82, rim=1.08),
        12: body_key(0.9, 0.9, 1.2, root=(0, 0, 0.1)),
        24: body_key(0.97, 0.97, 1.06, root=(0, 0, 0.17), top=(0, 0, 0.02)),
        37: body_key(1.18, 1.18, 0.78, rim=1.1),
        49: body_key(1.12, 1.12, 0.82, rim=1.08)}, 49))
    clips.append(clip(rig, "slime_attack", {
        1: rest,
        18: body_key(1.12, 0.95, 0.8, root=(0, -0.06, 0), rim=1.08),
        26: body_key(0.88, 1.3, 0.95, root=(0, 0.34, 0.08), top=(0, 0.04, 0)),
        32: body_key(0.95, 1.15, 1.0, root=(0, 0.3, 0.02)),
        44: body_key(1.06, 1.0, 0.93, root=(0, 0.06, 0)),
        55: rest}, 55))
    clips.append(clip(rig, "slime_hit", {
        1: rest,
        5: body_key(1.25, 1.2, 0.7, root=(0, -0.05, 0), rim=1.12),
        13: body_key(0.9, 0.92, 1.15, root=(0, -0.07, 0)),
        22: body_key(1.07, 1.05, 0.93, root=(0, -0.05, 0)),
        37: rest}, 37))
    clips.append(clip(rig, "slime_death", {
        1: rest,
        20: body_key(0.88, 0.88, 1.2, top=(0, 0, 0.02)),
        50: body_key(1.4, 1.4, 0.32, rim=1.1),
        84: body_key(1.55, 1.55, 0.1, rim=1.12),
        109: body_key(1.55, 1.55, 0.1, rim=1.12)}, 109))
    return clips


def main():
    global NAME
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir = os.path.abspath(args[0])
    king = "king" in args[1:]
    if king:
        NAME = "enemy_slime_king_" + VERSION
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = FPS
    jelly = v1.constant_material(NAME + "_jelly", "#7d3fc4" if king else JELLY, 0.12)
    eye_mat = v1.constant_material(NAME + "_eye", EYE, 0.3)
    shine = v1.constant_material(NAME + "_shine", SHINE, 0.1)
    rig = build_rig()
    rig.animation_data_create()
    body = build_body(jelly)
    face = build_face(body, eye_mat, shine)
    crown = build_crown(body) if king else []
    if king:
        face += build_brow(body, eye_mat)
    for p in face + crown:
        p["grain"] = ""
    body["grain"] = ""
    v1.world_uv(body)
    skin(body, rig)
    for p in face:
        v1.world_uv(p)
        skin(p, rig, fixed={"body": 0.7, "top": 0.3})
    for p in crown:  # rides on the crown of the head
        v1.world_uv(p)
        skin(p, rig, fixed={"top": 1.0})
    face += crown
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in [body] + face:
        p.select_set(True)
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.join()
    slime = bpy.context.view_layer.objects.active
    slime.name = slime.data.name = NAME + "_game"
    bm = bmesh.new()
    bm.from_mesh(slime.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(slime.data)
    bm.free()
    for p in slime.data.polygons:
        p.use_smooth = True
    clips = make_clips(rig)

    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", NAME + ".blend"), compress=True)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    slime.select_set(True)
    glb = os.path.join(out_dir, "Exports", NAME + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_animations=True, export_animation_mode="ACTIONS",
                              export_yup=True)
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", NAME + ".json"), "w", encoding="utf-8") as f:
        json.dump({"triangles": len(slime.data.polygons), "materials": [m.name for m in slime.data.materials],
                   "bones": [b.name for b in rig.data.bones], "fps": FPS,
                   "clips": {a.name: (a.frame_range[1] - 1) / FPS for a in clips}}, f, ensure_ascii=False, indent=2)
    print("SLIME_DONE", len(slime.data.polygons), flush=True)


if __name__ == "__main__":
    main()
