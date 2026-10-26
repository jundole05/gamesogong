"""Measure the ground speed and foot contacts of in-place locomotion clips.

Run headless on an assembly that has shoe meshes:
  blender -b <assembly.blend> --python tools/blender/measure_gait.py -- <report.json> <action> [<action> ...]

In an in-place clip the planted foot slides backward at the travel speed. Each
sub-frame sample finds the lowest shoe; while it is within contact_eps of the
ground its sole-point velocity along -Y is the speed. Contact and flight
phases are reported on the normalised cycle.
"""

import json
import sys

import bpy
import numpy as np

SHOES = ("hum_adult_shoe_L_lodw_v010", "hum_adult_shoe_R_lodw_v010")
SAMPLES_PER_FRAME = 4
CONTACT_EPS = 0.025  # 25 mm: a planted sole rolls heel to toe; tighter splits stance into fragments


def sole_points(depsgraph):
    out = []
    for name in SHOES:
        ev = bpy.data.objects[name].evaluated_get(depsgraph)
        co = np.array([(ev.matrix_world @ v.co)[:] for v in ev.data.vertices])
        low = co[co[:, 2] <= co[:, 2].min() + 0.01]
        out.append((float(co[:, 2].min()), low.mean(axis=0)))
    return out


def measure(action, rig, scene):
    rig.animation_data.action = action
    start, end = action.frame_range
    frames = np.arange(start, end, 1.0 / SAMPLES_PER_FRAME)
    heights = []
    points = []
    for f in frames:
        scene.frame_set(int(f), subframe=float(f - int(f)))
        dg = bpy.context.evaluated_depsgraph_get()
        s = sole_points(dg)
        heights.append([s[0][0], s[1][0]])
        points.append([s[0][1], s[1][1]])
    heights = np.array(heights)
    points = np.array(points)
    ground = heights.min()
    fps = scene.render.fps
    dt = 1.0 / (fps * SAMPLES_PER_FRAME)
    speeds = []
    contact = (heights - ground) < CONTACT_EPS
    for i in range(len(frames)):
        j = (i + 1) % len(frames)
        for foot in (0, 1):
            if contact[i, foot] and contact[j, foot]:
                speeds.append(-(points[j, foot, 1] - points[i, foot, 1]) / dt)
    phase = (frames - start) / (end - start)
    def spans(mask):
        return [round(float(p), 3) for p, m0, m1 in zip(phase, mask, np.roll(mask, 1)) if m0 != m1]
    return {
        "seconds": float((end - start) / fps),
        "ground_z": float(ground),
        "speed_median_mps": float(np.median(speeds)) if speeds else None,
        "speed_p10_p90_mps": [float(np.percentile(speeds, 10)), float(np.percentile(speeds, 90))] if speeds else None,
        "contact_L_changes_at_phase": spans(contact[:, 0]),
        "contact_R_changes_at_phase": spans(contact[:, 1]),
        "flight_fraction": float((~contact.any(axis=1)).mean()),
        "step_length_m": float(np.median(speeds) * (end - start) / fps / 2) if speeds else None,
    }


def main():
    args = sys.argv[sys.argv.index("--") + 1 :]
    scene = bpy.context.scene
    rig = next(o for o in scene.objects if o.type == "ARMATURE")
    report = {name: measure(bpy.data.actions[name], rig, scene) for name in args[1:]}
    with open(args[0], "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    print("GAIT", json.dumps(report, ensure_ascii=False))


main()
