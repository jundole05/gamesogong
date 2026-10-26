"""Render every frame of chosen clips as a contact sheet (side and game views).

Run headless:
  blender -b <assembly.blend> --python tools/blender/render_clip_sheet.py -- <out.png> <action> [<action> ...]

SHEET_FRAME_PX and SHEET_PER_ROW (environment) set the tile size and wrap.
Uses the Workbench engine for speed: it shows pose, contact and silhouette,
not final materials. Each action gets two rows: side view, then game view
(orthographic, pitch 30°). A thin line marks the ground (z = 0).
"""

import math
import os
import sys

import bpy
import mathutils
import numpy as np


def camera(scene, target, yaw, pitch, scale):
    data = bpy.data.cameras.new("sheet_cam")
    data.type = "ORTHO"
    data.ortho_scale = scale
    cam = bpy.data.objects.new("sheet_cam", data)
    scene.collection.objects.link(cam)
    cam.rotation_euler = (math.radians(90 - pitch), 0, math.radians(yaw))
    view = cam.rotation_euler.to_matrix() @ mathutils.Vector((0, 0, -1))
    cam.location = mathutils.Vector(target) - view * 10
    scene.camera = cam
    return cam


def render(scene, path, size):
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(size, size, 4)
    bpy.data.images.remove(img)
    return px


def main():
    args = sys.argv[sys.argv.index("--") + 1 :]
    # Absolute: Blender resolves a bare relative render path against its own base.
    out, actions = os.path.abspath(args[0]), args[1:]
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = False
    rig = next(o for o in scene.objects if o.type == "ARMATURE")
    # Ground marker: a thin dark plane edge seen from the side.
    bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, -0.002))
    ground = bpy.context.active_object
    mat = bpy.data.materials.new("ground")
    mat.diffuse_color = (0.25, 0.27, 0.3, 1)
    ground.data.materials.append(mat)
    tmp = os.path.join(os.path.dirname(out), "_sheet_frame.png")
    size = int(os.environ.get("SHEET_FRAME_PX", "220"))
    per_row = int(os.environ.get("SHEET_PER_ROW", "0"))
    rows = []
    for name in actions:
        action = bpy.data.actions[name]
        rig.animation_data.action = action
        start, end = (int(x) for x in action.frame_range)
        for yaw, pitch in ((90, 0), (135, 30)):
            cam = camera(scene, (0, 0.2, 0.85), yaw, pitch, 2.4)
            tiles = []
            for f in range(start, end + 1):
                scene.frame_set(f)
                tiles.append(render(scene, tmp, size))
            step = per_row or len(tiles)
            for i in range(0, len(tiles), step):
                rows.append(np.concatenate(tiles[i : i + step], axis=1))
            bpy.data.objects.remove(cam, do_unlink=True)
    width = max(r.shape[1] for r in rows)
    padded = []
    for r in rows:
        canvas = np.ones((r.shape[0], width, 4), dtype=np.float32)
        canvas[..., :3] = 0.15
        canvas[:, : r.shape[1]] = r
        padded.append(canvas)
    sheet = np.concatenate(padded[::-1], axis=0)
    img = bpy.data.images.new("sheet", sheet.shape[1], sheet.shape[0], alpha=True)
    img.pixels[:] = sheet.ravel()
    img.filepath_raw = out
    img.file_format = "PNG"
    img.save()
    os.remove(tmp)
    print("SHEET_DONE", out)


main()
