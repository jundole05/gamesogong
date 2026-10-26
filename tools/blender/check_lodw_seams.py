"""Measure seam gaps between skinned LODW parts across every game clip.

Run headless:
  blender -b <assembly.blend> --python tools/blender/check_lodw_seams.py -- <report.json> [frame_step]

Two parts that share a join_* vertex group must keep those vertices together
while animated. MASK modifiers are disabled so hidden seams are measured too.
"""

import json
import sys

import bpy
import mathutils


def group_indices(obj, name):
    gi = obj.vertex_groups[name].index
    return [v.index for v in obj.data.vertices if any(g.group == gi and g.weight > 0 for g in v.groups)]


def main():
    args = sys.argv[sys.argv.index("--") + 1 :]
    report_path = args[0]
    step = int(args[1]) if len(args) > 1 else 1
    scene = bpy.context.scene
    rig = next(o for o in scene.objects if o.type == "ARMATURE")
    meshes = [o for o in scene.objects if o.type == "MESH" and o.vertex_groups]
    for obj in meshes:
        for mod in obj.modifiers:
            if mod.type == "MASK":
                mod.show_viewport = False

    owners = {}
    for obj in meshes:
        for g in obj.vertex_groups:
            if g.name.startswith("join_"):
                owners.setdefault(g.name, []).append(obj)

    pairs = []
    for name, objs in owners.items():
        if len(objs) != 2:
            continue
        a, b = objs
        ia = group_indices(a, name)
        ib = group_indices(b, name)
        kd = mathutils.kdtree.KDTree(len(ib))
        for k, i in enumerate(ib):
            kd.insert(b.data.vertices[i].co, k)
        kd.balance()
        matched = []
        rest_err = 0.0
        for i in ia:
            _, k, d = kd.find(a.data.vertices[i].co)
            matched.append((i, ib[k]))
            rest_err = max(rest_err, d)
        pairs.append({"group": name, "a": a.name, "b": b.name, "matched": matched, "rest_max_m": rest_err})

    actions = [a for a in bpy.data.actions if not a.name.startswith("qc_")]
    for p in pairs:
        p["clips"] = {}
    for action in actions:
        rig.animation_data.action = action
        start, end = (int(round(x)) for x in action.frame_range)
        for frame in range(start, end + 1, step):
            scene.frame_set(frame)
            depsgraph = bpy.context.evaluated_depsgraph_get()
            cache = {}
            for p in pairs:
                for key in ("a", "b"):
                    if p[key] not in cache:
                        ev = bpy.data.objects[p[key]].evaluated_get(depsgraph)
                        cache[p[key]] = [v.co.copy() for v in ev.data.vertices]
                worst = max((cache[p["a"]][i] - cache[p["b"]][j]).length for i, j in p["matched"])
                clip = p["clips"].setdefault(action.name, 0.0)
                p["clips"][action.name] = max(clip, worst)

    report = []
    for p in pairs:
        report.append(
            {
                "group": p["group"],
                "parts": [p["a"], p["b"]],
                "vertices": len(p["matched"]),
                "rest_max_gap_m": p["rest_max_m"],
                "animated_max_gap_m": p["clips"],
            }
        )
    with open(report_path, "w", encoding="utf-8") as f:
        json.dump({"frame_step": step, "seams": report}, f, ensure_ascii=False, indent=2)
    print("SEAM_REPORT", json.dumps(report, ensure_ascii=False))


main()
