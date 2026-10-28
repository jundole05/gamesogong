"""Preview sheets for a game NPC assembly built on the adult LODW rig.

Run headless on the NPC blend:
  blender -b <npc.blend> --python tools/blender/render_npc_preview.py -- <preview_dir> <prefix>

Sheets:
  <prefix>_views.png   idle pose: front, game angle (yaw 135, pitch 30), side, back
  <prefix>_game.png    game camera at 55.15 px/m, zoom 1.0 and 1.5, pixels upscaled x4,
                       next to the player for scale when the player GLB is found
  <prefix>_motion.png  rows idle / walk / run / attack / hit / death at four phases (game angle)
"""

import math
import os
import sys

import bpy
import mathutils

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render_lodw_assembly as ra  # noqa: E402

CLIPS = ["hum_idle_relaxed", "hum_walk_fwd", "hum_run_fwd", "hum_attack_sword", "hum_hit_react", "hum_death"]
PHASES = [0.0, 0.25, 0.5, 0.9]


def main():
    preview_dir, prefix = sys.argv[sys.argv.index("--") + 1:][:2]
    preview_dir = os.path.abspath(preview_dir)
    tmp = os.path.join(preview_dir, "_tmp")
    os.makedirs(tmp, exist_ok=True)
    scene = bpy.context.scene
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    ra.setup_render(scene, 48)
    bpy.ops.mesh.primitive_plane_add(size=12, location=(0, 0, -0.001))
    floor = bpy.context.active_object
    floor.data.materials.append(ra.clay("floor", (0.34, 0.36, 0.33)))
    rig.animation_data_create()

    def pose(name, phase):
        action = bpy.data.actions[name]
        rig.animation_data.action = action
        if action.slots:
            rig.animation_data.action_slot = action.slots[0]
        start, end = action.frame_range
        scene.frame_set(int(round(start + (end - start) * phase)))

    pose(CLIPS[0], 0.0)
    row = []
    for yaw, pitch in ((180, 5), (135, 30), (90, 5), (0, 5)):
        cam = ra.camera(scene, (0, 0, 0.9), yaw, pitch, 2.2)
        row.append(ra.render(scene, tmp, 420, 640))
        bpy.data.objects.remove(cam, do_unlink=True)
    ra.save(ra.grid([row]), os.path.join(preview_dir, prefix + "_views.png"))
    print("SHEET views", flush=True)

    rows = []
    crop = 2.4
    for zoom in (1.0, 1.5):
        size = int(round(crop * ra.PX_PER_M * zoom))
        cam = ra.camera(scene, (0, 0, 0.9), 135, 30, crop)
        rows.append([ra.upscale(ra.render(scene, tmp, size, size), 4)])
        bpy.data.objects.remove(cam, do_unlink=True)
    ra.save(ra.grid(rows), os.path.join(preview_dir, prefix + "_game.png"))
    print("SHEET game", flush=True)

    scene.cycles.samples = 24
    cam = ra.camera(scene, (0, 0, 0.85), 135, 30, 2.4)
    rows = []
    for clip in CLIPS:
        row = []
        for phase in PHASES:
            pose(clip, phase)
            row.append(ra.render(scene, tmp, 300, 300))
        rows.append(row)
    ra.save(ra.grid(rows), os.path.join(preview_dir, prefix + "_motion.png"))
    for f in os.listdir(tmp):
        os.remove(os.path.join(tmp, f))
    os.rmdir(tmp)
    print("PREVIEW_DONE", flush=True)


if __name__ == "__main__":
    main()
