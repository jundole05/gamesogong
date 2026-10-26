"""Author hum_sprint_fwd and hum_dodge on the common adult rig.

Run headless on the LODW assembly (it is saved back with the new actions):
  blender -b <lodw_assembly.blend> --python tools/blender/make_sprint_dodge.py -- <config.json>

Sprint: hum_run_fwd resampled to a shorter cycle, every bone's swing amplified
around its cycle mean, torso leaned forward, pelvis height corrected so the
planted foot meets the ground as in the run. The leg gain is tuned until the
measured ground speed (planted-foot slide, see measure_gait.py) hits the target.

Dodge: a short dash between two copies of the armed reference pose (first frame
of hum_hit_react). Legs borrow run stance/push-off phases, the pelvis drops and
the torso leans; the sword arm and fingers keep the reference grip throughout.
"""

import json
import math
import os
import sys

import bpy
import mathutils

# Reuse the gait measurement without running its command-line entry point.
HERE = os.path.dirname(os.path.abspath(__file__))
gait = {}
exec(open(os.path.join(HERE, "measure_gait.py"), encoding="utf-8").read().replace("\nmain()\n", "\n"), gait)

LEGS = ("thigh", "shin", "foot", "toe")
ARMS = ("clavicle", "upperarm", "forearm", "hand")
TORSO = ("spine_01", "spine_02", "chest", "neck", "head")
FINGERS = ("index", "middle", "ring", "little", "thumb")


def group_of(name):
    base = name.split(".")[0]
    if base.startswith(FINGERS):
        return "finger"
    if base in LEGS:
        return "leg"
    if base in ARMS:
        return "arm"
    if base in TORSO:
        return "torso"
    if base == "pelvis":
        return "pelvis"
    return "other"


def sprint_gain_key(name, sword_side):
    """Finer split than group_of: the stride comes from the thigh swing, the
    shin and foot keep near-run bend (no squat), the sword arm keeps the run
    swing so the blade does not whirl."""
    base = name.split(".")[0]
    side = name.split(".")[-1] if "." in name else ""
    if base == "thigh":
        return "thigh"
    if base == "shin":
        return "shin"
    if base in ("foot", "toe"):
        return "foot"
    if base in ARMS:
        return "sword_arm" if side == sword_side else "arm"
    if base.startswith(FINGERS):
        return "finger"
    if base in TORSO:
        return "torso"
    if base == "pelvis":
        return "pelvis"
    return "other"


def read_pose(rig, action, frame):
    scene = bpy.context.scene
    rig.animation_data.action = action
    scene.frame_set(int(math.floor(frame)), subframe=frame - math.floor(frame))
    return {
        pb.name: (pb.rotation_quaternion.copy(), pb.location.copy())
        for pb in rig.pose.bones
    }


def align(q, ref):
    return q if q.dot(ref) >= 0 else -q


def quat_pow(q, g):
    angle = 2.0 * math.acos(max(-1.0, min(1.0, q.w)))
    if angle < 1e-8:
        return mathutils.Quaternion()
    axis = mathutils.Vector((q.x, q.y, q.z)).normalized()
    return mathutils.Quaternion(axis, angle * g)


def world_to_local(rig, bone_name, axis, degrees):
    """A rotation about an armature-space axis, expressed in the bone's rest frame."""
    rest = rig.data.bones[bone_name].matrix_local.to_quaternion()
    world = mathutils.Quaternion(axis, math.radians(degrees))
    return rest.inverted() @ world @ rest


def write_action(rig, name, frames):
    """frames: list of {bone: (quat, loc)} for frames 1..N."""
    old = bpy.data.actions.get(name)
    if old:
        bpy.data.actions.remove(old)
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    for i, pose in enumerate(frames, start=1):
        for pb in rig.pose.bones:
            q, loc = pose[pb.name]
            pb.rotation_quaternion = q
            pb.location = loc
            pb.keyframe_insert("rotation_quaternion", frame=i)
            pb.keyframe_insert("location", frame=i)
    return action


def fcurves(action):
    out = []
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                out.extend(bag.fcurves)
    return out


def lowest_sole(depsgraph):
    return min(h for h, _ in gait["sole_points"](depsgraph))


def ground_correct(rig, action, targets, scene, planted=None):
    """Shift the pelvis so each frame's lowest sole sits at the target height.

    planted marks frames with a foot on the ground. Other frames (flight) take
    the shift interpolated between the nearest planted frames, so the body keeps
    its own airborne path instead of being pulled down to a lifted foot.
    """
    rig.animation_data.action = action
    start, end = (int(x) for x in action.frame_range)
    frames = list(range(start, end + 1))
    pelvis_axis = rig.data.bones["pelvis"].matrix_local.to_3x3().inverted() @ mathutils.Vector((0, 0, 1))
    raw = []
    for frame in frames:
        scene.frame_set(frame)
        raw.append(targets[len(raw)] - lowest_sole(bpy.context.evaluated_depsgraph_get()))
    planted = planted or [True] * len(frames)
    keyed = [i for i, p in enumerate(planted) if p]
    shifts = []
    for i in range(len(frames)):
        if planted[i]:
            shifts.append(raw[i])
            continue
        n = len(frames)
        before = max((k for k in keyed if k < i), default=keyed[-1] - n)
        after = min((k for k in keyed if k > i), default=keyed[0] + n)
        t = (i - before) / (after - before)
        shifts.append(raw[before % n] * (1 - t) + raw[after % n] * t)
    for frame, delta in zip(frames, shifts):
        for fc in fcurves(action):
            if fc.data_path == 'pose.bones["pelvis"].location':
                k = next(k for k in fc.keyframe_points if int(round(k.co.x)) == frame)
                k.co.y += pelvis_axis[fc.array_index] * delta
                fc.update()  # recompute the auto handles around the moved key
    return shifts


def sole_heights(rig, action, frames, scene):
    rig.animation_data.action = action
    out = []
    for f in frames:
        scene.frame_set(int(math.floor(f)), subframe=f - math.floor(f))
        out.append(lowest_sole(bpy.context.evaluated_depsgraph_get()))
    return out


def build_sprint(rig, cfg, leg_gain, scene):
    run = bpy.data.actions[cfg["run_action"]]
    start, end = run.frame_range
    n = cfg["frames"]
    samples = [start + (end - start) * k / n for k in range(n)]
    poses = [read_pose(rig, run, f) for f in samples]
    run_heights = sole_heights(rig, run, samples, scene)

    gains = dict(cfg["gains"], thigh=leg_gain)
    lean = cfg["lean_deg"]
    out = [{} for _ in poses]
    for pb in rig.pose.bones:
        name = pb.name
        g = gains.get(sprint_gain_key(name, cfg["sword_side"]), 1.0)
        qs = [p[name][0] for p in poses]
        ref = qs[0]
        qs = [align(q, ref) for q in qs]
        mean = mathutils.Quaternion((sum(q.w for q in qs), sum(q.x for q in qs), sum(q.y for q in qs), sum(q.z for q in qs)))
        mean.normalize()
        locs = [p[name][1] for p in poses]
        loc_mean = sum(locs, mathutils.Vector()) / len(locs)
        extra = mathutils.Quaternion()
        if name in lean:
            extra = world_to_local(rig, name, (1, 0, 0), -lean[name])
        flex = cfg.get("shin_flex_scale", 1.0) if name.startswith("shin") else 1.0
        for i in range(n):
            delta = mean.inverted() @ qs[i]
            q = extra @ mean @ quat_pow(delta, g)
            if flex != 1.0:
                # Bend measured from the rest pose: < 1 straightens the knee.
                q = quat_pow(q, flex)
            q.normalize()
            loc = loc_mean + (locs[i] - loc_mean) * gains.get("pelvis_bob", 1.0) if name == "pelvis" else locs[i]
            out[i][name] = (q, loc)
    out.append(out[0])  # closing key equals the first: seamless loop
    action = write_action(rig, cfg["name"], out)
    floor = min(run_heights)
    planted = [h < floor + cfg["planted_eps_m"] for h in run_heights]
    shifts = ground_correct(rig, action, run_heights + [run_heights[0]], scene, planted + [planted[0]])
    return action, shifts


def blend_pose(a, b, t):
    out = {}
    for name in a:
        qa, la = a[name]
        qb, lb = b[name]
        out[name] = (qa.slerp(align(qb, qa), t), la.lerp(lb, t))
    return out


def build_dodge(rig, cfg, scene):
    ref_action = bpy.data.actions[cfg["reference_action"]]
    ref = read_pose(rig, ref_action, ref_action.frame_range[0])
    run = bpy.data.actions[cfg["run_action"]]
    r0, r1 = run.frame_range
    keys = []
    for key in cfg["keys"]:
        pose = dict(ref)
        if key.get("run_phase") is not None:
            runpose = read_pose(rig, run, r0 + (r1 - r0) * key["run_phase"])
            mixed = blend_pose(ref, runpose, key["run_weight"])
            for name in pose:
                grp = group_of(name)
                side = name.split(".")[-1] if "." in name else ""
                held = side == cfg["sword_side"] and grp in ("arm", "finger")
                if grp in ("leg", "pelvis") or (grp in ("arm", "finger") and not held):
                    pose[name] = mixed[name]
        for bone, deg in key.get("lean_deg", {}).items():
            q, loc = pose[bone]
            pose[bone] = ((world_to_local(rig, bone, (1, 0, 0), -deg) @ q).normalized(), loc)
        keys.append((key["frame"], pose))
    frames = []
    for f in range(1, keys[-1][0] + 1):
        for (fa, pa), (fb, pb) in zip(keys, keys[1:]):
            if fa <= f <= fb:
                t = (f - fa) / (fb - fa)
                frames.append(blend_pose(pa, pb, t * t * (3 - 2 * t)))
                break
    action = write_action(rig, cfg["name"], frames)
    # Keep a planted foot on the ground every frame: the crouch then comes from
    # the bent stance legs instead of the whole body sinking into the floor.
    rig.animation_data.action = ref_action
    scene.frame_set(int(ref_action.frame_range[0]))
    ground = lowest_sole(bpy.context.evaluated_depsgraph_get())
    shifts = ground_correct(rig, action, [ground] * len(frames), scene)
    return action, shifts


def pose_difference_deg(a, b, skip_side=None):
    """Largest bone rotation difference; skip_side leaves out one arm and hand."""
    worst = 0.0
    for name in a:
        if skip_side and name.endswith("." + skip_side) and group_of(name) in ("arm", "finger"):
            continue
        qa, _ = a[name]
        qb, _ = b[name]
        worst = max(worst, math.degrees(qa.rotation_difference(align(qb, qa)).angle))
    return worst


def main():
    cfg = json.load(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8"))
    scene = bpy.context.scene
    rig = bpy.data.objects[cfg["rig_object"]]
    report = {}

    sprint_cfg = cfg["sprint"]
    gain = sprint_cfg["leg_gain_start"]
    history = []
    target = sprint_cfg["target_speed_mps"]
    for _ in range(sprint_cfg["tune_iterations"]):
        action, shifts = build_sprint(rig, sprint_cfg, gain, scene)
        m = gait["measure"](action, rig, scene)
        history.append({"leg_gain": gain, "speed_mps": m["speed_median_mps"]})
        print("SPRINT_TRY", gain, m["speed_median_mps"], flush=True)
        if abs(m["speed_median_mps"] - target) <= sprint_cfg["speed_tolerance_mps"]:
            break
        if len(history) < 2:
            gain *= target / m["speed_median_mps"]
        else:
            # Secant step on the last two tries; speed is not proportional to gain.
            (g0, s0), (g1, s1) = ((h["leg_gain"], h["speed_mps"]) for h in history[-2:])
            gain = g1 + (target - s1) * (g1 - g0) / (s1 - s0) if s1 != s0 else g1
    report["sprint"] = {"tuning": history, "gait": m, "pelvis_shift_m": [min(shifts), max(shifts)], "pelvis_shift_per_frame_m": [round(s, 4) for s in shifts]}

    dodge, dshifts = build_dodge(rig, cfg["dodge"], scene)
    ref_action = bpy.data.actions[cfg["dodge"]["reference_action"]]
    ref = read_pose(rig, ref_action, ref_action.frame_range[0])
    start = read_pose(rig, dodge, 1)
    end = read_pose(rig, dodge, dodge.frame_range[1])
    links = {}
    for other, frame in cfg["dodge"]["transition_checks"]:
        act = bpy.data.actions[other]
        target = read_pose(rig, act, act.frame_range[0] if frame == "first" else act.frame_range[1])
        links[other] = {
            "all_bones": round(pose_difference_deg(end, target), 2),
            "without_sword_arm": round(pose_difference_deg(end, target, cfg["dodge"]["sword_side"]), 2),
        }
    report["dodge"] = {
        "seconds": (dodge.frame_range[1] - dodge.frame_range[0]) / scene.render.fps,
        "dash_end_phase": round((cfg["dodge"]["dash_end_frame"] - 1) / (dodge.frame_range[1] - 1), 4),
        "start_vs_reference_max_deg": round(pose_difference_deg(start, ref), 3),
        "end_vs_reference_max_deg": round(pose_difference_deg(end, ref), 3),
        "end_to_clip_start_max_bone_deg": links,
        "pelvis_shift_m": [min(dshifts), max(dshifts)],
    }

    rig.animation_data.action = None
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_mainfile()
    with open(cfg["report"], "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)

    # Clip source file: common rig plus the new actions and the clips they
    # were built from. The assembly saved above already holds the meshes.
    keep = {cfg["sprint"]["name"], cfg["dodge"]["name"], cfg["sprint"]["run_action"], cfg["dodge"]["reference_action"]}
    for obj in list(bpy.data.objects):
        if obj != rig:
            bpy.data.objects.remove(obj, do_unlink=True)
    for action in list(bpy.data.actions):
        if action.name not in keep:
            bpy.data.actions.remove(action)
        else:
            action.use_fake_user = True
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    os.makedirs(os.path.dirname(cfg["clip_blend"]), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=cfg["clip_blend"], copy=True, compress=True)
    print("CLIPS_DONE", json.dumps(report, ensure_ascii=False))


main()
