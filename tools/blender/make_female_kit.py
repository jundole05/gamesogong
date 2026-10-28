"""Derive the adult female game kit from the adult LODW v010 kit.

Run headless (the v010 assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_female_kit.py -- <out_dir>

Every part (skin, clothes, shoes, hair) and every bone head/tail goes through
the same position-only deformation, so coincident seam vertices between parts
stay coincident and the shared clips keep working on the reshaped rig:
narrower shoulders and ribcage, bust, waist, wider hips, slimmer arms, legs,
hands and neck, overall height x 0.955 (about 1.67 m).
The head also gets a head-only field (zero at the neck seam): narrower jaw,
shorter lower face, larger eyes, smaller nose, softer brow.
Front is +Y, the character's left is +X, rest pose is the rig A-pose.
"""

import json
import math
import os
import sys

import bpy
from mathutils import Vector

ROOT = "C:/GitGit/gamesogong/"
SRC = ROOT + "Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend"
RIG = "rig_hum_adult_common_v001"
HEAD = "hum_adult_head_resident_calm_lodw_v010"
HAIR = "hum_adult_hair_low_tied_lodw_v010"
HEIGHT_SCALE = 0.955
EYES = (Vector((0.033, 0.06, 1.624)), Vector((-0.033, 0.06, 1.624)))
NOSE = Vector((0.0, 0.085, 1.59))


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def bump(x, centre, width):
    return math.exp(-((x - centre) / width) ** 2)


def closest_on_segment(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
    return a + ab * t


class Field:
    def __init__(self, rig):
        bones = rig.data.bones
        self.arm = {s: [bones["upperarm." + s].head_local.copy(), bones["forearm." + s].head_local.copy(),
                        bones["hand." + s].head_local.copy()] for s in "LR"}
        self.leg = {s: [bones["thigh." + s].head_local.copy(), bones["shin." + s].head_local.copy(),
                        bones["foot." + s].head_local.copy()] for s in "LR"}

    def arm_amount(self, p):
        ax = abs(p.x)
        upper = smooth((p.z - 1.05) / 0.1)
        return smooth((ax - 0.12) / 0.08) * max(upper, smooth((ax - 0.28) / 0.05))

    def body(self, p):
        q = p.copy()
        ax = abs(q.x)
        side = "L" if q.x > 0 else "R"
        arm = self.arm_amount(p)
        # Slimmer arms (toward the bone chain) and smaller hands (about the wrist).
        if arm > 0:
            a, b, c = self.arm[side]
            near = min((closest_on_segment(p, a, b), closest_on_segment(p, b, c)), key=lambda x: (x - p).length)
            wrist_axis = (b - c).normalized()
            beyond = (p - c).dot(wrist_axis) < 0
            if beyond:
                q = c + (p - c) * (1 - 0.08 * arm)
            else:
                q = near + (p - near) * (1 - 0.13 * arm * smooth((p - a).length / 0.04))
        # Narrower shoulders: the whole arm and the shoulder top move inward.
        q.x -= math.copysign(0.03, q.x) * arm
        torso = smooth((0.24 - ax) / 0.04) * (1 - arm)
        # Ribcage and waist narrower, hips wider.
        sx = 1 - 0.08 * bump(p.z, 1.3, 0.1) * torso - 0.11 * bump(p.z, 1.1, 0.07) * torso + 0.07 * bump(p.z, 0.9, 0.08) * smooth((0.27 - ax) / 0.05)
        sy = 1 - 0.07 * bump(p.z, 1.1, 0.07) * torso + 0.05 * bump(p.z, 0.86, 0.07) * smooth((0.27 - ax) / 0.05) * (1 if p.y < 0 else 0.4)
        q.x *= sx
        q.y *= sy
        # Bust on the front of the chest.
        if p.y > 0.02 and torso > 0:
            for cx in (0.088, -0.088):
                d2 = (p.x - cx) ** 2 + ((p.z - 1.285) * 1.15) ** 2
                q.y += 0.038 * math.exp(-d2 / (2 * 0.046 ** 2)) * smooth((p.y - 0.02) / 0.06) * torso
                q.z -= 0.008 * math.exp(-d2 / (2 * 0.05 ** 2)) * torso
        # Slimmer legs toward the thigh/shin axis.
        if p.z < 0.86 and ax < 0.25:
            a, b, c = self.leg["L" if p.x > 0 else "R"]
            near = min((closest_on_segment(p, a, b), closest_on_segment(p, b, c)), key=lambda x: (x - p).length)
            k = 1 - 0.06 * smooth((0.86 - p.z) / 0.1) * smooth((p.z - 0.12) / 0.06)
            q = Vector((near.x + (q.x - near.x) * k, near.y + (q.y - near.y) * k, q.z))
        # Slimmer neck.
        neck = bump(p.z, 1.48, 0.06) * smooth((0.11 - math.hypot(p.x, p.y)) / 0.04)
        if neck > 0:
            q.x *= 1 - 0.12 * neck
            q.y = 0.005 + (q.y - 0.005) * (1 - 0.1 * neck)
        return q * HEIGHT_SCALE

    @staticmethod
    def head(p):
        """Head-only reshaping in v010 coordinates (before the body field). Zero at the neck seam."""
        w = smooth((p.z - 1.52) / 0.05)
        if w <= 0:
            return p.copy()
        q = p.copy()
        front = smooth((p.y + 0.01) / 0.05)
        # Lower face: narrower jaw, slightly shorter, chin a touch forward-rounded.
        jaw = smooth((1.6 - p.z) / 0.06) * w
        q.x *= 1 - 0.13 * jaw * (0.4 + 0.6 * front)
        q.z += (1.6 - p.z) * 0.12 * jaw
        # Whole head a little smaller and rounder at the crown.
        q.x = q.x * (1 - 0.03 * w)
        q.y = q.y * (1 - 0.02 * w)
        # Larger eyes: scale the eye region about each eye centre.
        for c in EYES:
            d = (p - c).length
            k = 0.24 * (1 - smooth((d - 0.012) / 0.016)) * w
            q += (p - c) * k
        # Smaller, lower-profile nose.
        d = (p - NOSE).length
        k = (1 - smooth((d - 0.008) / 0.022)) * w
        q.y -= (p.y - 0.06) * 0.22 * k
        q.x -= p.x * 0.18 * k
        # Lower, rounder crown (the v010 skull reads as a tall egg).
        crown = smooth((p.z - 1.66) / 0.03) * w
        q.z -= (p.z - 1.66) * 0.2 * crown
        # Softer brow ridge.
        brow = bump(p.z, 1.645, 0.012) * front * w
        q.y -= 0.003 * brow
        return q


def deform_object(obj, fn):
    mesh = obj.data
    for v in mesh.vertices:
        v.co = fn(v.co)
    mesh.update()


def main():
    out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    bpy.ops.wm.open_mainfile(filepath=SRC)
    rig = bpy.data.objects[RIG]
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    field = Field(rig)
    for obj in bpy.data.objects:
        if obj.type != "MESH":
            continue
        if obj.name in (HEAD, HAIR):
            deform_object(obj, lambda co: field.body(Field.head(co)))
        else:
            deform_object(obj, field.body)
    # The sword is left out: re-seating a bone-parented prop on the moved hand bone is not solved yet.
    for o in [o for o in bpy.data.objects if o.name.startswith("prop_sword")]:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for eb in rig.data.edit_bones:
        head = Field.head(eb.head) if eb.head.z > 1.52 else eb.head.copy()
        tail = Field.head(eb.tail) if eb.tail.z > 1.52 else eb.tail.copy()
        roll = eb.roll
        eb.head = field.body(head)
        eb.tail = field.body(tail)
        eb.roll = roll
    bpy.ops.object.mode_set(mode="OBJECT")
    for obj in list(bpy.data.objects):  # snapshot: renaming reorders the collection
        if obj.type == "MESH" and obj.name.startswith("hum_adult_"):
            obj.name = obj.name.replace("hum_adult_", "hum_adult_f_", 1).replace("_lodw_v010", "_lodw_v001")
            obj.data.name = obj.name
    rig.name = "rig_hum_adult_f_v001"
    rig.data.name = rig.name
    bones = rig.data.bones
    info = {"height_scale": HEIGHT_SCALE,
            "head_top_m": round(max((o.matrix_world @ v.co).z for o in bpy.data.objects if o.type == "MESH"
                                    and "head" in o.name for v in o.data.vertices), 3),
            "shoulder_x_m": round(bones["upperarm.L"].head_local.x, 3),
            "pelvis_z_m": round(bones["pelvis"].head_local.z, 3)}
    os.makedirs(os.path.join(out_dir, "Examples"), exist_ok=True)
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Examples", "hum_adult_f_lodw_v001.blend"), compress=True)
    with open(os.path.join(out_dir, "Specifications", "female_kit_v001.json"), "w", encoding="utf-8") as f:
        json.dump(info, f, indent=2)
    print("FEMALE_DONE", info, flush=True)


if __name__ == "__main__":
    main()
