"""Render LOD0 vs LODW comparison sheets for one adult part.

Run headless:
  blender -b <assembly.blend> --python tools/blender/render_lodw_compare.py -- <config.json>

Produces a close-up sheet (front / game angle / side) and a game-camera sheet
(orthographic, yaw 45, pitch 30, 55.15 px/m at zoom 1.0 and 1.5).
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


def append_lod(cfg, rig):
    with bpy.data.libraries.load(cfg["blend_out"], link=False) as (src, dst):
        dst.objects = [cfg["lod_name"]]
    lod = dst.objects[0]
    bpy.context.scene.collection.objects.link(lod)
    lod.parent = rig
    for mod in lod.modifiers:
        if mod.type == "ARMATURE":
            mod.object = rig
    return lod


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


def wire_overlay(lod):
    wire = lod.copy()
    wire.data = lod.data.copy()
    bpy.context.scene.collection.objects.link(wire)
    wire.data.materials.clear()
    mat = bpy.data.materials.new("wire_dark")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.02, 0.05, 0.09, 1)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs[0], out.inputs[0])
    wire.data.materials.append(mat)
    mod = wire.modifiers.new("wire", "WIREFRAME")
    mod.thickness = 0.00035
    mod.use_replace = True
    # Even offset spikes on acute triangle corners; keep the overlay uniform instead.
    mod.use_even_offset = False
    return wire


def setup_render(scene, samples):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    world = scene.world or bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.42, 0.45, 0.48, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.7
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


def render(scene, path, width, height):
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


def pad(px, h, w):
    out = np.ones((h, w, 4), dtype=np.float32)
    out[..., :3] = 0.12
    out[: px.shape[0], : px.shape[1]] = px
    return out


def main():
    cfg = load_config()
    scene = bpy.context.scene
    rig = bpy.data.objects[cfg["rig_object"]]
    src = bpy.data.objects[cfg["source_object"]]
    out_dir = cfg["preview_dir"]
    tmp = os.path.join(out_dir, "_tmp")
    os.makedirs(tmp, exist_ok=True)

    # Idle pose, first frame: both heads are skinned by the same rig.
    rig.animation_data.action = bpy.data.actions["hum_idle_relaxed"]
    scene.frame_set(1)
    lod = append_lod(cfg, rig)
    setup_render(scene, cfg.get("render_samples", 48))

    others = [o for o in scene.objects if o.type == "MESH" and o not in (src, lod)]
    centre = cfg["closeup_centre"]
    spacing = cfg["closeup_spacing"]

    # --- close-up: LOD0 | LODW | LODW clay + wire, three views ---
    for o in others:
        o.hide_render = True
    lod_clay = lod.copy()
    lod_clay.data = lod.data.copy()
    scene.collection.objects.link(lod_clay)
    lod_clay.data.materials.clear()
    lod_clay.data.materials.append(clay("clay", (0.62, 0.6, 0.57)))
    wire = wire_overlay(lod_clay)
    for obj, k in ((src, -1), (lod, 0), (lod_clay, 1), (wire, 1)):
        obj.delta_location = (k * spacing, 0, 0)
    rows = []
    for yaw, pitch in cfg["closeup_views"]:
        cam = camera(scene, centre, yaw, pitch, cfg["closeup_ortho_scale"])
        # Shift the strip of three along the camera's right vector.
        right = cam.rotation_euler.to_matrix() @ mathutils.Vector((1, 0, 0))
        for obj, k in ((src, -1), (lod, 0), (lod_clay, 1), (wire, 1)):
            obj.delta_location = right * (k * spacing)
        rows.append(render(scene, os.path.join(tmp, f"close_{yaw}_{pitch}.png"), 1200, 400))
        bpy.data.objects.remove(cam, do_unlink=True)
    sheet = np.concatenate(rows[::-1], axis=0)
    save(sheet, os.path.join(out_dir, cfg["closeup_sheet"]))
    for obj in (lod_clay, wire):
        bpy.data.objects.remove(obj, do_unlink=True)
    for obj in (src, lod):
        obj.delta_location = (0, 0, 0)

    # --- game camera: full character with LOD0 head vs LODW head ---
    for o in others:
        o.hide_render = False
    tiles = []
    for zoom in (1.0, 1.5):
        size = int(round(cfg["game_crop_m"] * PX_PER_M * zoom))
        cam = camera(scene, cfg["game_centre"], cfg["game_yaw"], 30, cfg["game_crop_m"])
        pair = []
        for show_lod in (False, True):
            src.hide_render = show_lod
            lod.hide_render = not show_lod
            px = render(scene, os.path.join(tmp, f"game_{zoom}_{show_lod}.png"), size, size)
            pair.append(upscale(px, cfg["game_upscale"]))
        tiles.append(np.concatenate(pair, axis=1))
        bpy.data.objects.remove(cam, do_unlink=True)
    width = max(t.shape[1] for t in tiles)
    sheet = np.concatenate([pad(t, t.shape[0], width) for t in tiles[::-1]], axis=0)
    save(sheet, os.path.join(out_dir, cfg["game_sheet"]))
    shutil.rmtree(tmp, ignore_errors=True)
    print("PREVIEWS_DONE")


main()
