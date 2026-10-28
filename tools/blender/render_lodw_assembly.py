"""Render LOD0 vs LODW comparison sheets for a whole adult assembly.

Run headless on the LOD0 assembly:
  blender -b <assembly.blend> --python tools/blender/render_lodw_assembly.py -- <render_config.json>

Sheets: full body in four views (LOD0 | LODW | LODW wire), game camera at zoom
1.0 / 1.5, every game clip at four phases, and close-ups of neck, hands and feet.
"""

import json
import math
import os
import shutil
import sys

import bpy
import mathutils
import numpy as np

PX_PER_M = 55.15


def load_config():
    path = sys.argv[sys.argv.index("--") + 1]
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def append_lods(path, rig):
    # Clips authored on the LODW assembly (sprint, dodge) come along too; both
    # sets share the common rig, so LOD0 plays them as well.
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n.endswith("_lodw_v010")]
        dst.actions = [n for n in src.actions if n not in bpy.data.actions]
    lods = []
    for obj in dst.objects:
        bpy.context.scene.collection.objects.link(obj)
        obj.parent = rig
        for mod in obj.modifiers:
            if mod.type == "ARMATURE":
                mod.object = rig
        lods.append(obj)
    return lods


def emission(name, color):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color, 1)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs[0], out.inputs[0])
    return mat


def clay(name, color):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = 0.8
    return mat


def wire_copies(lods):
    clay_mat = clay("clay", (0.62, 0.6, 0.57))
    wire_mat = emission("wire_dark", (0.02, 0.05, 0.09))
    made = []
    for lod in lods:
        for kind in ("clay", "wire"):
            obj = lod.copy()
            obj.data = lod.data.copy()
            bpy.context.scene.collection.objects.link(obj)
            obj.data.materials.clear()
            obj.data.materials.append(clay_mat if kind == "clay" else wire_mat)
            if kind == "wire":
                mod = obj.modifiers.new("wire", "WIREFRAME")
                mod.thickness = 0.0006
                mod.use_replace = True
                mod.use_even_offset = False
            made.append(obj)
    return made


def setup_render(scene, samples):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    world = scene.world or bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background") or world.node_tree.nodes.new("ShaderNodeBackground")
    if not bg.outputs[0].links:
        out = world.node_tree.nodes.get("World Output") or world.node_tree.nodes.new("ShaderNodeOutputWorld")
        world.node_tree.links.new(bg.outputs[0], out.inputs[0])
    bg.inputs["Color"].default_value = (0.42, 0.45, 0.48, 1)
    bg.inputs["Strength"].default_value = 0.7
    sun_data = bpy.data.lights.new("key", "SUN")
    sun_data.energy = 3.2
    sun_data.angle = math.radians(8)
    sun = bpy.data.objects.new("key", sun_data)
    sun.rotation_euler = (math.radians(50), 0, math.radians(150))
    scene.collection.objects.link(sun)


def camera(scene, target, yaw_deg, pitch_deg, ortho_scale):
    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = ortho_scale
    cam_data.clip_start = 0.01
    cam_data.clip_end = 100
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    cam.rotation_euler = (math.radians(90 - pitch_deg), 0, math.radians(yaw_deg))
    view = cam.rotation_euler.to_matrix() @ mathutils.Vector((0, 0, -1))
    cam.location = mathutils.Vector(target) - view * 10
    scene.camera = cam
    return cam


def render(scene, tmp, width, height):
    path = os.path.join(tmp, "frame.png")
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    scene.render.image_settings.file_format = "PNG"
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(height, width, 4)
    bpy.data.images.remove(img)
    return px


def save(px, path):
    h, w = px.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=True)
    img.pixels[:] = px.ravel()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def upscale(px, k):
    return np.repeat(np.repeat(px, k, axis=0), k, axis=1)


def grid(rows):
    """rows: list (top first) of lists of equally sized tiles."""
    strips = [np.concatenate(r, axis=1) for r in rows]
    width = max(s.shape[1] for s in strips)
    padded = []
    for s in strips:
        out = np.ones((s.shape[0], width, 4), dtype=np.float32)
        out[..., :3] = 0.12
        out[:, : s.shape[1]] = s
        padded.append(out)
    # Blender images start at the bottom row, so the first strip goes last.
    return np.concatenate(padded[::-1], axis=0)


def show(groups, visible):
    for name, objs in groups.items():
        for obj in objs:
            obj.hide_render = name not in visible


def bone_point(rig, bone):
    pb = rig.pose.bones[bone]
    return rig.matrix_world @ ((pb.head + pb.tail) * 0.5)


def main():
    cfg = load_config()
    scene = bpy.context.scene
    rig = bpy.data.objects[cfg["rig_object"]]
    out_dir = cfg["preview_dir"]
    tmp = os.path.join(out_dir, "_tmp")
    os.makedirs(tmp, exist_ok=True)

    shared = [bpy.data.objects[n] for n in cfg["shared_objects"]]
    lod0 = [o for o in scene.objects if o.type == "MESH" and o not in shared]
    lodw = append_lods(cfg["assembly_blend"], rig)
    wires = wire_copies(lodw)
    groups = {"lod0": lod0, "lodw": lodw, "wire": wires, "shared": shared}
    setup_render(scene, cfg["samples"])
    actions = [bpy.data.actions[n] for n in cfg["actions"]]

    def pose(action, phase):
        rig.animation_data.action = action
        start, end = action.frame_range
        scene.frame_set(int(round(start + (end - start) * phase)))

    # 1. Full body, four views.
    pose(bpy.data.actions[cfg["actions"][0]], 0.0)
    rows = []
    for yaw, pitch in cfg["body_views"]:
        cam = camera(scene, cfg["body_centre"], yaw, pitch, cfg["body_ortho"])
        row = []
        for visible in (("lod0", "shared"), ("lodw", "shared"), ("wire",)):
            show(groups, visible)
            row.append(render(scene, tmp, 450, 700))
        rows.append(row)
        bpy.data.objects.remove(cam, do_unlink=True)
    save(grid(rows), os.path.join(out_dir, cfg["sheets"]["body"]))
    print("SHEET body", flush=True)

    # 2. Game camera at zoom 1.0 and 1.5.
    rows = []
    for zoom in (1.0, 1.5):
        size = int(round(cfg["game_crop_m"] * PX_PER_M * zoom))
        cam = camera(scene, cfg["game_centre"], cfg["game_yaw"], 30, cfg["game_crop_m"])
        row = []
        for visible in (("lod0", "shared"), ("lodw", "shared")):
            show(groups, visible)
            row.append(upscale(render(scene, tmp, size, size), 4))
        rows.append(row)
        bpy.data.objects.remove(cam, do_unlink=True)
    save(grid(rows), os.path.join(out_dir, cfg["sheets"]["game"]))
    print("SHEET game", flush=True)

    # 3. Every clip at four phases, LOD0 / LODW pairs at game zoom 1.5.
    scene.cycles.samples = cfg["motion_samples"]
    size = int(round(cfg["game_crop_m"] * PX_PER_M * 1.5))
    cam = camera(scene, cfg["game_centre"], cfg["game_yaw"], 30, cfg["game_crop_m"])
    rows = []
    for action in actions:
        row = []
        for phase in cfg["phases"]:
            pose(action, phase)
            for visible in (("lod0", "shared"), ("lodw", "shared")):
                show(groups, visible)
                row.append(upscale(render(scene, tmp, size, size), 2))
        rows.append(row)
    bpy.data.objects.remove(cam, do_unlink=True)
    save(grid(rows), os.path.join(out_dir, cfg["sheets"]["motion"]))
    print("SHEET motion", flush=True)

    # 4. Close-ups that follow bones: seams, grip and shoe contact.
    scene.cycles.samples = cfg["samples"]
    rows = []
    for action_name, phase in cfg["detail_poses"]:
        pose(bpy.data.actions[action_name], phase)
        row = []
        for bone, scale in cfg["detail_bones"]:
            cam = camera(scene, bone_point(rig, bone), cfg["game_yaw"], 30, scale)
            for visible in (("lod0", "shared"), ("lodw", "shared")):
                show(groups, visible)
                row.append(render(scene, tmp, 300, 300))
            bpy.data.objects.remove(cam, do_unlink=True)
        rows.append(row)
    save(grid(rows), os.path.join(out_dir, cfg["sheets"]["detail"]))
    print("SHEET detail", flush=True)

    shutil.rmtree(tmp, ignore_errors=True)
    print("PREVIEWS_DONE")


if __name__ == "__main__":
    main()
