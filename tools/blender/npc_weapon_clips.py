"""Weapon attack clips and hand-held weapons for archer and raider NPCs.

Used inside Blender on an NPC blend (rig with the eight common clips):
    import npc_weapon_clips as wc
    bow_action, draw = wc.add_bow_clip(rig)        # hum_attack_bow, 25 frames
    dagger_action, thrust = wc.add_dagger_clip(rig) # hum_attack_dagger, 16 frames

Key poses start from the first frame of hum_idle_relaxed. Each key turns the
torso about the vertical axis and then aims the arm bones, parent first, at
directions given in armature space (front +Y, character's left +X, up +Z); the
frames between keys are smoothstep slerps of the local rotations. The legs and
pelvis keep the idle pose, so the feet stay planted. The clips are written on
the rig the NPC was built on, so a scaled body (the child kit) would need its own
location keys scaled; children do not attack, so they get no weapon clips.

The functions also return the pose matrices of the hand at the draw / thrust
key, so a weapon can be modelled where the hand is at that moment and moved back
to the rest pose (rest_from_pose) before it is skinned to the hand bone.
"""

import math

import bpy
from mathutils import Matrix, Quaternion, Vector

FINGERS = ("index", "middle", "ring", "little")


def _update():
    bpy.context.view_layer.update()


def set_pose(rig, pose):
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        q, loc = pose[pb.name]
        pb.rotation_quaternion = q
        pb.location = loc
    _update()


def read_pose(rig):
    return {pb.name: (pb.rotation_quaternion.copy(), pb.location.copy()) for pb in rig.pose.bones}


def idle_pose(rig):
    action = bpy.data.actions["hum_idle_relaxed"]
    rig.animation_data.action = action
    if action.slots:
        rig.animation_data.action_slot = action.slots[0]
    bpy.context.scene.frame_set(int(action.frame_range[0]))
    pose = read_pose(rig)
    rig.animation_data.action = None
    return pose


def turn(rig, bone, axis, degrees):
    """Rotate a bone about an armature-space axis through its head."""
    pb = rig.pose.bones[bone]
    m = pb.matrix.copy()
    r = Quaternion(Vector(axis), math.radians(degrees)).to_matrix().to_4x4()
    t = Matrix.Translation(m.translation)
    pb.matrix = t @ r @ t.inverted() @ m
    _update()


def aim(rig, bone, direction):
    """Point a bone (its +Y axis) along an armature-space direction."""
    pb = rig.pose.bones[bone]
    m = pb.matrix.copy()
    current = (m.to_3x3() @ Vector((0, 1, 0))).normalized()
    r = current.rotation_difference(Vector(direction).normalized()).to_matrix().to_4x4()
    t = Matrix.Translation(m.translation)
    pb.matrix = t @ r @ t.inverted() @ m
    _update()


def curl(rig, side, amount, thumb=0.5):
    """Close the fingers of one hand (amount 0..1)."""
    for pb in rig.pose.bones:
        base, _, s = pb.name.partition(".")
        if s != side:
            continue
        name = base.split("_")[0]
        if name in FINGERS:
            pb.rotation_quaternion = pb.rotation_quaternion @ Quaternion((1, 0, 0), math.radians(75 * amount))
        elif name == "thumb":
            pb.rotation_quaternion = pb.rotation_quaternion @ Quaternion((1, 0, 0), math.radians(40 * amount * thumb))
    _update()


def key_pose(rig, start, torso_deg=0.0, lean_deg=0.0, arms=None, grips=None):
    """start pose, torso turn about +Z (spread over spine_02 and chest), forward
    lean, then {bone: direction} aims in parent-to-child order, then finger curls."""
    set_pose(rig, start)
    for bone in ("spine_02", "chest"):
        if torso_deg:
            turn(rig, bone, (0, 0, 1), torso_deg / 2)
        if lean_deg:
            turn(rig, bone, (1, 0, 0), -lean_deg / 2)
    for bone, d in (arms or {}).items():
        aim(rig, bone, d)
    for side, amount in (grips or {}).items():
        curl(rig, side, amount)
    return read_pose(rig)


def _slerp(a, b, t):
    out = {}
    for name in a:
        qa, la = a[name]
        qb, lb = b[name]
        if qb.dot(qa) < 0:
            qb = -qb
        out[name] = (qa.slerp(qb, t), la.lerp(lb, t))
    return out


def write_clip(rig, name, keys):
    """keys: [(frame, pose)], first frame 1."""
    old = bpy.data.actions.get(name)
    if old:
        bpy.data.actions.remove(old)
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    for f in range(1, keys[-1][0] + 1):
        for (fa, pa), (fb, pb_) in zip(keys, keys[1:]):
            if fa <= f <= fb:
                t = (f - fa) / (fb - fa) if fb > fa else 0.0
                pose = _slerp(pa, pb_, t * t * (3 - 2 * t))
                break
        for pb in rig.pose.bones:
            q, loc = pose[pb.name]
            pb.rotation_quaternion = q
            pb.location = loc
            pb.keyframe_insert("rotation_quaternion", frame=f)
            pb.keyframe_insert("location", frame=f)
    rig.animation_data.action = None
    return action


def hand_matrix(rig, pose, side):
    set_pose(rig, pose)
    return rig.pose.bones["hand." + side].matrix.copy()


def rest_from_pose(rig, side, posed):
    """Matrix taking points modelled at a posed hand back to the rest pose."""
    return rig.data.bones["hand." + side].matrix_local @ posed.inverted()


def add_bow_clip(rig):
    """Raise the bow in the left hand, nock, draw the string to the chin, release,
    lower. Returns (action, left hand matrix at full draw)."""
    idle = idle_pose(rig)
    nock = key_pose(rig, idle, torso_deg=20, arms={
        "upperarm.L": (0.15, 1, 0.12), "forearm.L": (0.1, 1, 0.18), "hand.L": (0.05, 1, 0.3),
        "upperarm.R": (0.25, 0.8, -0.3), "forearm.R": (0.6, 0.7, 0.25), "hand.R": (0.6, 0.6, 0.3)},
        grips={"L": 1.0, "R": 0.6})
    draw = key_pose(rig, idle, torso_deg=35, arms={
        "upperarm.L": (0.1, 1, 0.1), "forearm.L": (0.08, 1, 0.12), "hand.L": (0.04, 1, 0.25),
        "upperarm.R": (-0.25, -0.75, 0.18), "forearm.R": (0.5, 0.85, 0.12), "hand.R": (0.45, 0.85, 0.15)},
        grips={"L": 1.0, "R": 0.7})
    release = key_pose(rig, idle, torso_deg=35, arms={
        "upperarm.L": (0.1, 1, 0.1), "forearm.L": (0.08, 1, 0.12), "hand.L": (0.04, 1, 0.25),
        "upperarm.R": (-0.25, -0.8, 0.1), "forearm.R": (0.3, 0.25, 0.2), "hand.R": (0.15, 0.1, 0.3)},
        grips={"L": 1.0, "R": 0.15})
    action = write_clip(rig, "hum_attack_bow", [(1, idle), (7, nock), (14, draw), (16, draw), (18, release),
                                                (21, release), (25, idle)])
    return action, hand_matrix(rig, draw, "L")


def add_dagger_clip(rig):
    """Pull the right hand back to the hip, thrust forward with a small lunge of
    the torso, hold, recover. Returns (action, right hand matrix at the thrust)."""
    idle = idle_pose(rig)
    wind = key_pose(rig, idle, torso_deg=-22, arms={
        "upperarm.R": (-0.25, -0.45, -0.85), "forearm.R": (-0.05, 0.75, -0.3), "hand.R": (0.0, 0.9, -0.1)},
        grips={"R": 1.0})
    thrust = key_pose(rig, idle, torso_deg=15, lean_deg=12, arms={
        "upperarm.R": (-0.05, 0.95, -0.2), "forearm.R": (0.02, 1, -0.02), "hand.R": (0.02, 1, 0.02),
        "upperarm.L": (0.35, -0.2, -0.9)},
        grips={"R": 1.0})
    action = write_clip(rig, "hum_attack_dagger", [(1, idle), (5, wind), (8, thrust), (10, thrust), (16, idle)])
    return action, hand_matrix(rig, thrust, "R")
