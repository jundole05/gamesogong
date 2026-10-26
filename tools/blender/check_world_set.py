"""Verify the packaged world set and render a scale line-up.

Run headless:
  blender -b --factory-startup --python tools/blender/check_world_set.py -- <manifest.json> <config.json> <out_dir>

1. Each merged cottage is rendered next to its original kit GLB (shifted by the
   same centring offset) from the game camera; the mean pixel difference is
   reported (0 = identical look).
2. Every manifest resource stands in a row beside the player at game scale.
"""

import json
import math
import os
import sys

import bpy
import mathutils
import numpy as np

GITROOT = "C:/GitGit/gamesogong/"
PX_PER_M = 55.15


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    shapes = {pb.custom_shape for o in new if o.type == "ARMATURE" for pb in o.pose.bones}
    return [o for o in new if o not in shapes], [o for o in new if o.parent is None and o not in shapes]


def setup(scene):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    bg = world.node_tree.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.5, 0.55, 0.6, 1)
    world.node_tree.links.new(bg.outputs[0], world.node_tree.nodes.new("ShaderNodeOutputWorld").inputs[0])
    scene.world = world
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.data.use_shadow = False
    sun.rotation_euler = (math.radians(45), 0, math.radians(160))
    scene.collection.objects.link(sun)


def camera(scene, target, scale):
    data = bpy.data.cameras.new("cam")
    data.type = "ORTHO"
    data.ortho_scale = scale
    cam = bpy.data.objects.new("cam", data)
    scene.collection.objects.link(cam)
    cam.rotation_euler = (math.radians(60), 0, math.radians(135))
    view = cam.rotation_euler.to_matrix() @ mathutils.Vector((0, 0, -1))
    cam.location = mathutils.Vector(target) - view * 40
    scene.camera = cam
    return cam


def render(scene, path, w, h):
    scene.render.resolution_x, scene.render.resolution_y = w, h
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    bpy.data.images.remove(img)
    return px


def main():
    args = sys.argv[sys.argv.index("--") + 1 :]
    manifest = json.load(open(args[0], encoding="utf-8"))
    cfg = json.load(open(args[1], encoding="utf-8"))
    out = args[2]
    os.makedirs(out, exist_ok=True)
    report = {}

    for house in cfg["merge_houses"]:
        diffs = []
        images = []
        for path in (house["src"], house["dst"]):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            scene = bpy.context.scene
            setup(scene)
            objs, roots = import_glb(GITROOT + path)
            meshes = [o for o in objs if o.type == "MESH"]
            if path == house["src"]:
                # Same centring the packager applied to the merged house.
                lo = [min((o.matrix_world @ mathutils.Vector(c))[i] for o in meshes for c in o.bound_box) for i in range(2)]
                hi = [max((o.matrix_world @ mathutils.Vector(c))[i] for o in meshes for c in o.bound_box) for i in range(2)]
                for r in roots:
                    r.location.x -= (lo[0] + hi[0]) / 2
                    r.location.y -= (lo[1] + hi[1]) / 2
            camera(scene, (0, 0, 1.8), 9.0)
            images.append(render(scene, os.path.join(out, "_house.png"), 480, 480))
        diff = float(np.abs(images[0][..., :3] - images[1][..., :3]).mean())
        report[os.path.basename(house["dst"])] = {"mean_abs_pixel_diff": round(diff, 5)}
        np_pair = np.concatenate(images, axis=1)
        img = bpy.data.images.new("pair", np_pair.shape[1], np_pair.shape[0], alpha=True)
        img.pixels[:] = np_pair.ravel()
        img.filepath_raw = os.path.join(out, os.path.basename(house["dst"]).replace(".glb", "_vs_kit.png"))
        img.file_format = "PNG"
        img.save()
        print("HOUSE_DIFF", house["dst"], diff, flush=True)

    # Line-up: every resource in a row, the player first for scale.
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    setup(scene)
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=40, y_subdivisions=6, size=1, location=(0, 0, -0.002))
    x = 0.0
    order = ["player_adult_sword", "wolf", "rock_fieldstone", "grass_clump", "tree_broadleaf", "cottage_4x4", "cottage_4x6"]
    for key in order:
        info = manifest["resources"][key]
        width = max(info["bounds_m"]["width_x"], 0.6)
        x += width / 2 + 0.6
        objs, roots = import_glb(GITROOT + info["glb"])
        for r in roots:
            r.location.x += x
        x += width / 2
    grid = next(o for o in scene.objects if o.name.startswith("Grid"))
    grid.scale = (x + 2, 8, 1)
    grid.location.x = x / 2
    camera(scene, (x / 2, 0, 1.5), x + 3)
    render(scene, os.path.join(out, "world_set_lineup_v001.png"), 1600, 640)
    os.remove(os.path.join(out, "_house.png"))
    with open(os.path.join(GITROOT, cfg["manifest"]).replace("world_set_manifest_v001.json", "Specifications/world_set_check_v001.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    print("CHECK_DONE", json.dumps(report))


main()
