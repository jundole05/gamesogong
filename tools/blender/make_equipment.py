"""Equipment of the hero: weapons held in the hand and armour worn on the body.

Run headless on the hero's assembly blend (it is opened, never saved over):
  blender -b --factory-startup Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend \
      --python tools/blender/make_equipment.py -- models|icons|portraits|sheet [key ...]

models     Resources/Characters/Human/Equipment_v001/Exports/worn_<key>_v001.glb
           weapons: in the local space of the hero's sword node (blade +Z, grip at 0)
           armour:  skinned to the hero's rig; replaces the top, trousers and shoes
                    (and the hair where there is a helmet, see "hides" in the index)
           Resources/UI/Items_v002/Exports/loot_<key>_v002.glb  the same item on the ground
icons      Resources/UI/Items_v002/Icons/icon_<key>.png
portraits  Resources/UI/Portrait_v001/Armor/portrait_<armour key>.png  the dressed hero
sheet      contact sheet of the dressed hero in the idle and run poses (for checking)

Keys follow RpgProgress.h: <weapon|armor>_<variant>_t<tier>. Variants guardian, tracker, vanguard,
breaker, warden, wanderer have tiers 1-4; the field bosses' legendary pieces are tier 5:
king (slime king), shadow (shadow lord), ember (ember horn).
"""

import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_materials as gm  # noqa: E402
import make_game_props as v1  # noqa: E402
import make_item_icons as items  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

ROOT = "C:/GitGit/gamesogong/"
OUT = ROOT + "Resources/Characters/Human/Equipment_v001"
ITEMS = ROOT + "Resources/UI/Items_v002"
PORTRAITS = ROOT + "Resources/UI/Portrait_v001/Armor"
VARIANTS = ("guardian", "tracker", "vanguard", "breaker", "warden", "wanderer")
LEGENDS = ("king", "shadow", "ember")
GRIP_SHIFT = 0.085  # item weapons have the guard at 0 and the grip below; the hand holds the sword node at 0

STEEL = {1: "#8a8d90", 2: "#c3cad0", 3: "#93b0da", 4: "#7c6ea8"}
DARK = {1: "#4c4a48", 2: "#5c6468", 3: "#3d4c6c", 4: "#352c4c"}
CLOTH = {1: "#74614a", 2: "#3f7350", 3: "#345a98", 4: "#57367e"}
HIDE = {1: "#6b4a32", 2: "#7a5436", 3: "#4a4038", 4: "#372a3c"}
GEM = {2: "#65bf82", 3: "#679fe7", 4: "#b47be2"}

BODY = {}  # source meshes of the hero
RIG = None
DEFORM = set()
PIECES = []
TEXTURES = {}


# ---------------------------------------------------------------- materials

def flat(name, colour, rough=0.5, metal=0.0):
    return items.m(name, colour, rough, metal)


def tone(colour, f):
    c = gm.srgb(colour) * f
    return "#" + "".join("%02x" % int(round(min(max(v, 0), 1) * 255)) for v in c)


def pattern(kind, colour, accent=None, n=256):
    """Small tiling colour maps: the game's light is simple, so the detail is painted."""
    rng = np.random.default_rng(7)
    y, x = np.mgrid[0:n, 0:n] / n
    soft = gm.periodic_noise(n, rng, beta=2.4, low=2, high=30)
    fine = gm.periodic_noise(n, rng, beta=0.8, low=20, high=n / 3)
    if kind == "mail":  # rows of rings
        k = 14
        row = np.floor(y * k * 2)
        u = (x * k + 0.5 * (row % 2)) % 1 - 0.5
        v = (y * k * 2) % 1 - 0.5
        ring = np.exp(-((np.hypot(u, v * 0.8) - 0.33) / 0.11) ** 2)
        shade = 0.38 + 0.85 * ring * (0.75 - 0.5 * v)
    elif kind == "scale":  # overlapping scales
        k = 8
        shade = np.full((n, n), 0.4)
        for s in range(2):
            u = (x * k + 0.5 * s) % 1 - 0.5
            v = (y * k + 0.5 * s) % 1
            inside = np.hypot(u * 1.9, np.maximum(v - 0.45, 0) * 1.9) < 0.95
            lit = 0.55 + 0.55 * v - 0.25 * np.abs(u)
            top = inside & (v < 0.96) & ((v > 0.5) | (s == 1))
            shade = np.where(top, lit, shade)
    elif kind == "leather":
        shade = 0.82 + 0.22 * soft + 0.16 * (fine - 0.5)
    elif kind == "cloth":
        weave = np.sin(x * math.tau * 64) * np.sin(y * math.tau * 64)
        shade = 0.86 + 0.2 * soft + 0.05 * weave
    elif kind == "fur":
        strand = gm.periodic_noise(n, rng, beta=0.9, low=6, high=n / 3, aspect=(1.0, 0.12))
        shade = 0.55 + 0.75 * strand
    elif kind == "jelly":
        shade = 0.85 + 0.35 * soft
    else:  # plate: hammered, with a few scratches
        shade = 0.9 + 0.16 * soft + 0.05 * (fine - 0.5)
    rgb = np.clip(gm.srgb(colour) * shade[..., None], 0, 1)
    if accent:  # glowing veins
        a, b = gm.periodic_noise(n, rng, beta=2.2, low=3, high=24), gm.periodic_noise(n, rng, beta=2.2, low=3, high=24)
        vein = np.clip(1 - np.abs(a - b) / 0.035, 0, 1) ** 1.2
        rgb = rgb * (1 - vein[..., None]) + gm.srgb(accent) * vein[..., None]
    return rgb


SIZE = {"mail": 0.12, "scale": 0.16, "leather": 0.35, "cloth": 0.3, "fur": 0.16, "jelly": 0.4, "plate": 0.45}


def tex(kind, colour, rough=0.6, metal=0.0, accent=None):
    key = "_".join([kind, colour[1:]] + ([accent[1:]] if accent else []))
    if key not in TEXTURES:
        img = v1.image_from_array("equip_" + key, pattern(kind, colour, accent), "sRGB", OUT)
        mat = bpy.data.materials.new("equip_" + key)
        mat.use_nodes = True
        nt = mat.node_tree
        bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        node = nt.nodes.new("ShaderNodeTexImage")
        node.image = img
        nt.links.new(node.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
        mat["world_size_m"] = SIZE[kind]
        TEXTURES[key] = mat
    return TEXTURES[key]


def plate(colour, accent=None):
    return tex("plate", colour, 0.32, 0.6, accent)


def gold():
    return flat("gold", "#e0b452", 0.28, 0.7)


# ---------------------------------------------------------------- pieces and weights

def clamp01(t):
    return min(max(t, 0.0), 1.0)


def smooth(t):
    t = clamp01(t)
    return t * t * (3 - 2 * t)


def keep(obj, weights):
    """weights: {bone: w} for all vertices, a function of the position, or a piece to follow."""
    if isinstance(weights, dict):
        lists = [weights] * len(obj.data.vertices)
    elif callable(weights):
        lists = [weights(v.co) for v in obj.data.vertices]
    else:
        lists = npc_gear.follow_weights(obj, weights, DEFORM, DEFORM, n=3)
    for g in list(obj.vertex_groups):
        obj.vertex_groups.remove(g)
    groups = {}
    for i, wmap in enumerate(lists):
        total = sum(wmap.values()) or 1.0
        for bone, w in wmap.items():
            if w > 1e-3:
                groups.setdefault(bone, obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone))
                groups[bone].add([i], w / total, "REPLACE")
    v1.world_uv(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    PIECES.append(obj)
    return obj


def mesh_object(name, bm, mat):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return v1.new_object(name, bm, mat)


def thicken(obj, depth):
    mod = obj.modifiers.new("s", "SOLIDIFY")
    mod.thickness = depth
    mod.offset = 1
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)


def simplify(obj, ratio):
    """The hero's clothes are denser than a game armour needs."""
    mod = obj.modifiers.new("d", "DECIMATE")
    mod.ratio = ratio
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)


def cut(bm, planes):
    """Cut cleanly along planes (point, normal) and drop the side the normal points to."""
    for co, no in planes:
        bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), dist=1e-5, plane_co=Vector(co),
                               plane_no=Vector(no).normalized(), clear_outer=True)


def region(src, mat, select, offset=0.0, relax=0, depth=0.0, shape=None, trim=None, trim_radius=0.006, cuts=()):
    """A copy of part of the hero's clothes or skin, lifted off the surface: fits by construction.
    select works on whole faces; cuts then give straight edges."""
    obj = bpy.data.objects.new("region", BODY[src].data.copy())
    bpy.context.scene.collection.objects.link(obj)
    names = {g.index: g.name for g in obj.vertex_groups}
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    deform = bm.verts.layers.deform.active
    bones = {i for i, n in names.items() if n in DEFORM}
    chosen = {}
    for v in bm.verts:
        w = v[deform]
        for i in [i for i in w.keys() if i not in bones]:
            del w[i]
        chosen[v] = bool(select(v.co, {names[i]: x for i, x in w.items()}))
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not all(chosen[v] for v in f.verts)], context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0004)
    cut(bm, cuts)
    for layer in list(bm.loops.layers.uv)[1:]:
        bm.loops.layers.uv.remove(layer)
    if shape:
        for v in bm.verts:
            v.co = Vector(shape(v.co.copy(), arm_of({names[i]: x for i, x in v[deform].items()})))
    for _ in range(relax):
        bmesh.ops.smooth_vert(bm, verts=[v for v in bm.verts if not v.is_boundary], factor=0.5, use_axis_x=True,
                              use_axis_y=True, use_axis_z=True)
    bm.normal_update()
    for v, n in [(v, v.normal.copy()) for v in bm.verts]:
        v.co += n * (offset(v.co) if callable(offset) else offset)
    for f in bm.faces:
        f.material_index = 0
    loops = boundary_loops([e for e in bm.edges if len(e.link_faces) == 1])
    bm.to_mesh(obj.data)
    bm.free()
    for g in list(obj.vertex_groups):
        if g.name not in DEFORM:
            obj.vertex_groups.remove(g)
    simplify(obj, 0.42)
    if depth:
        thicken(obj, depth)
    v1.world_uv(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    PIECES.append(obj)
    if trim:
        for loop in loops:
            if len(loop) > 12:
                keep(tube_object(trim, loop + loop[:1], [trim_radius] * (len(loop) + 1), 5), obj)
    return obj


def boundary_loops(edges):
    link = {}
    for e in edges:
        a, b = e.verts
        link.setdefault(a, []).append(b)
        link.setdefault(b, []).append(a)
    loops, seen = [], set()
    for start in link:
        if start in seen:
            continue
        loop, at, before = [], start, None
        while at is not None and at not in seen:
            seen.add(at)
            loop.append(at.co.copy())
            following = [v for v in link[at] if v is not before and v not in seen]
            before, at = at, (following[0] if following else None)
        # Even out the jagged edge of the triangles.
        for _ in range(4):
            loop = [(loop[i - 1] + loop[i] * 2 + loop[(i + 1) % len(loop)]) / 4 for i in range(len(loop))]
        loops.append(loop[::max(1, len(loop) // 40)])
    return loops


def tube_object(mat, pts, radii, seg=8):
    return npc_archery.tube("t", mat, [Vector(p) for p in pts], radii, segments=seg)


def tube(mat, pts, radii, weights, seg=8):
    return keep(tube_object(mat, pts, radii, seg), weights)


def ball(mat, centre, size, weights, sub=2):
    items.sphere(mat, centre, size, sub)
    return keep(items.PARTS.pop(), weights)


def block(mat, centre, size, weights, bevel=0.004, right=(1, 0, 0), up=(0, 0, 1)):
    return keep(npc_gear.rounded_box("b", mat, Vector(centre), Vector(right), Vector(up), size, bevel), weights)


def shell(mat, centre, radii, select, weights, depth=0.006, columns=28, rows=16, trim=None, shape=None,
          cuts=()):
    """Part of an ellipsoid: helmets, hoods and shoulder plates."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=columns, v_segments=rows, radius=1.0)
    drop = [f for f in bm.faces if not select(f.calc_center_median())]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    cut(bm, cuts)
    for v in bm.verts:
        p = Vector((v.co.x * radii[0], v.co.y * radii[1], v.co.z * radii[2]))
        v.co = Vector(centre) + (Vector(shape(p)) if shape else p)
    loops = boundary_loops([e for e in bm.edges if len(e.link_faces) == 1])
    obj = mesh_object("shell", bm, mat)
    if depth:
        thicken(obj, depth)
    keep(obj, weights)
    if trim:
        for loop in loops:
            tube(trim, loop + loop[:1], [0.0055] * (len(loop) + 1), weights, 5)
    return obj


def arc_plate(mat, a, b, r0, r1, out, spread, weights, depth=0.006, trim=None, steps=12):
    """A curved plate round the line a-b, facing `out`, covering `spread` radians."""
    a, b, out = Vector(a), Vector(b), Vector(out)
    axis = (b - a).normalized()
    e1 = (out - axis * out.dot(axis)).normalized()
    e2 = axis.cross(e1)
    bm = bmesh.new()
    rows = []
    for k in range(4):
        t = k / 3
        c, r = a.lerp(b, t), r0 + (r1 - r0) * t + 0.004 * math.sin(math.pi * t)
        rows.append([bm.verts.new(c + (e1 * math.cos(g) + e2 * math.sin(g)) * r)
                     for g in np.linspace(-spread / 2, spread / 2, steps + 1)])
    for p, q in zip(rows, rows[1:]):
        for k in range(steps):
            bm.faces.new([p[k], p[k + 1], q[k + 1], q[k]])
    edge = [[v.co.copy() for v in rows[-1]], [v.co.copy() for v in rows[0]]]
    obj = mesh_object("arc", bm, mat)
    thicken(obj, depth)
    keep(obj, weights)
    if trim:
        tube(trim, edge[0], [0.005] * len(edge[0]), weights, 5)
    return obj


def sides():
    return ((1, "L"), (-1, "R"))


# ---------------------------------------------------------------- body zones (rest pose, front +Y)

def arm_point(sd, t):
    return Vector((sd * 0.185, 0, 1.39)).lerp(Vector((sd * 0.351, 0, 1.185)), t)


def fore_point(sd, t):
    return Vector((sd * 0.351, 0, 1.185)).lerp(Vector((sd * 0.475, 0, 0.997)), t)


def slim_sleeves(limit):
    """The shirt has wide puffed sleeves; under armour they lie closer to the arm."""
    def shape(p, arm):
        sd = 1 if p.x > 0 else -1
        a, b = arm_point(sd, 0), arm_point(sd, 1)
        axis = (b - a).normalized()
        along = (p - a).dot(axis)
        if along < -0.05:
            return p
        c = a + axis * along
        out = p - c
        r = out.length
        k = smooth((along + 0.05) / 0.09) * smooth(arm * 1.6)
        return c + out * ((1 - k) + k * min(1.0, limit / max(r, 1e-6)))
    return shape


def shirt(mat, limit=0.077):
    return region("top", mat, lambda p, w: True, 0.002, relax=1, shape=slim_sleeves(limit))


def trousers(mat):
    return region("bottom", mat, lambda p, w: True, 0.001)


def boots(mat, top=0.0, cuff=None):
    for key in ("shoe_L", "shoe_R"):
        region(key, mat, lambda p, w: True, 0.002)
    if top:
        for sd, _ in sides():
            region("bottom", mat, lambda p, w, s=sd: p.x * s > 0 and p.z < top + 0.08, 0.011, relax=2, trim=cuff,
                   cuts=[((0, 0, top), (0, 0, 1))])


def gloves(mat):
    for key in ("hand_L", "hand_R"):
        region(key, mat, lambda p, w: True, 0.0025)


def arm_of(w):
    return sum(v for k, v in w.items() if k.startswith(("upperarm", "forearm")))


def slab(low, high, side=None, half=None):
    """Planes that leave a band of the torso; side: armhole cut, half: front panel of this half width."""
    planes = [((0, 0, low), (0, 0, -1)), ((0, 0, high), (0, 0, 1))]
    for sd, _ in sides():
        if side:
            planes.append(((sd * side, 0, 1.2), (sd, 0, 0.16)))
        if half:
            planes.append(((sd * half, 0, 0), (sd, 0, 0)))
    return planes


def chest(mat, low=1.03, high=1.425, offset=0.013, depth=0.006, trim=None, side=0.172, relax=3, half=None):
    """A breast- and backplate cut from the shirt without the sleeves."""
    return region("top", mat, lambda p, w: arm_of(w) < 0.97, offset, relax=relax, depth=depth, trim=trim,
                  cuts=slab(low, high, side, half))


def belt(mat, z=1.015, r=0.02, buckle=None, weights=None):
    weights = weights or {"pelvis": 0.5, "spine_01": 0.5}
    pts = [(math.cos(a) * 0.168, math.sin(a) * 0.137, z) for a in np.linspace(0, math.tau, 33)]
    obj = tube(mat, pts, [r] * 33, weights, 8)
    if buckle:
        block(buckle, (0, 0.155, z), (0.06, 0.045, 0.016), weights, 0.005)
    return obj


def hip_weights(top, strength=0.85, length=0.45):
    def weights(p):
        k = strength * smooth((top - p.z) / length)
        left = smooth(p.x / 0.2 + 0.5)
        return {"pelvis": 1 - k, "thigh.L": k * left, "thigh.R": k * (1 - left)}
    return weights


def skirt(mat, top, bottom, flare=0.06, gap=0.0, arc=(0.0, math.tau), depth=0.006, hem=None, rx=0.178, ry=0.146,
          columns=40, wave=0.0):
    """Cloth or plates round the hips; gap opens it at the front (radians)."""
    bm = bmesh.new()
    rows, n = [], max(3, int((top - bottom) / 0.07))
    for i in range(n + 1):
        t = i / n
        z = top + (bottom - top) * t
        grow = flare * t ** 0.8 + 0.018 * math.sin(math.pi * min(1, t * 1.6))
        row = []
        for k in range(columns + 1):
            a = arc[0] + (arc[1] - arc[0]) * k / columns
            fold = 1 + wave * t * math.sin(a * 9)
            row.append(bm.verts.new((math.cos(a) * (rx + grow) * fold, math.sin(a) * (ry + grow) * fold, z)))
        rows.append(row)
    for p, q in zip(rows, rows[1:]):
        for k in range(columns):
            a = arc[0] + (arc[1] - arc[0]) * (k + 0.5) / columns
            if gap and abs(math.atan2(math.sin(a - math.pi / 2), math.cos(a - math.pi / 2))) < gap / 2:
                continue
            bm.faces.new([p[k], p[k + 1], q[k + 1], q[k]])
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    ends = [v.co.copy() for v in rows[-1] if v.is_valid]
    obj = mesh_object("skirt", bm, mat)
    thicken(obj, depth)
    weights = hip_weights(top)
    keep(obj, weights)
    if hem and len(ends) > 3:
        run = [ends[0]]
        for p in ends[1:] + [None]:
            if p is None or (p - run[-1]).length > 0.08:
                if len(run) > 2:
                    tube(hem, run, [0.006] * len(run), weights, 5)
                run = [p]
            else:
                run.append(p)
    return obj


def tassets(mat, count=3, bottom=0.8, trim=None):
    """Plates hanging over the hips and thighs."""
    top, span = 1.0, 0.92
    for side in (0.0, math.pi):
        for k in range(count):
            z0 = top - (top - bottom) * k / count
            z1 = top - (top - bottom) * (k + 1.25) / count
            skirt(mat, z0, z1, 0.02, arc=(side - span, side + span), rx=0.186 + 0.016 * k, ry=0.152 + 0.014 * k,
                  columns=12, hem=trim)


def pauldron(mat, sd, name, size=1.0, lames=2, trim=None, spikes=0, spike_mat=None):
    out = Vector((sd * 0.62, 0, 0.78))
    w = {"upperarm." + name: 0.62, "clavicle." + name: 0.38}
    centre = Vector((sd * 0.222, 0, 1.37))
    radii = (0.1 * size, 0.115 * size, 0.1 * size)
    shell(mat, centre, radii, lambda p: True, w, 0.007, 24, 14, trim, cuts=[(out * 0.12, -out)])
    for k in range(lames):
        t = 0.2 + 0.2 * k
        arc_plate(mat, arm_point(sd, t), arm_point(sd, t + 0.26), 0.1 * size ** 0.5 - 0.004 * k,
                  0.1 * size ** 0.5 - 0.004 * k, out, 3.4, {"upperarm." + name: 1.0}, trim=trim)
    for k in range(spikes):
        a = (k - (spikes - 1) / 2) * 0.55
        d = (out + Vector((0, math.sin(a) * 1.1, 0))).normalized()
        base = centre + Vector((d.x * radii[0], d.y * radii[1], d.z * radii[2]))
        tube(spike_mat or mat, [base - d * 0.01, base + d * 0.05 * size, base + d * 0.1 * size + Vector((0, 0, 0.02))],
             [0.02 * size, 0.012 * size, 0.002], w, 7)
    return centre, radii, w


def bracers(mat, trim=None, flare=1.0):
    for sd, name in sides():
        axis = fore_point(sd, 1) - fore_point(sd, 0)
        region("arm_" + name, mat, lambda p, w: True, 0.009 * flare, relax=1, depth=0.004, trim=trim, trim_radius=0.005,
               cuts=[(fore_point(sd, 0.2), -axis), (fore_point(sd, 0.97), axis)])


def greaves(mat, trim=None, knees=True):
    for sd, name in sides():
        region("bottom", mat, lambda p, w, s=sd: p.x * s > 0 and p.z < 0.55, 0.015, relax=2, depth=0.005,
               trim=trim, trim_radius=0.005, cuts=slab(0.135, 0.45))
        if knees:
            ball(mat, (sd * 0.1, 0.062, 0.485), (0.058, 0.035, 0.066), {"thigh." + name: 0.5, "shin." + name: 0.5})


def cape(mat, bottom=0.36, width=0.2, trim=None, ragged=0.0, collar=None, top=1.43, push=0.0,
         trim_radius=0.007):
    columns, rows = 18, 15
    bm = bmesh.new()
    grid = []
    for i in range(rows + 1):
        t = i / rows
        z = top + (bottom - top) * t
        half = width * (0.9 + 0.75 * t)
        row = []
        for k in range(columns + 1):
            s = k / columns * 2 - 1
            lower = ragged * t ** 4 * (0.5 + 0.5 * math.sin(k * 2.4)) * (k % 2)
            y = -0.125 - 0.02 * math.sin(math.pi * min(1, t * 2)) - 0.1 * t + 0.07 * s * s * (1 - 0.5 * t)
            y += 0.012 * math.sin(s * 9) * t - 0.022 * smooth(t * 8) - push * smooth(t * 4)
            row.append(bm.verts.new((s * half, y, z + lower)))
        grid.append(row)
    for p, q in zip(grid, grid[1:]):
        for k in range(columns):
            bm.faces.new([p[k], p[k + 1], q[k + 1], q[k]])
    hem = [v.co.copy() for v in grid[-1]]

    def weights(p):
        down = (top - p.z) / (top - 0.3)
        if p.z > 1.2:
            k = smooth((p.z - 1.2) / 0.2)
            return {"chest": k, "spine_02": 1 - k}
        if p.z > 0.95:
            k = smooth((p.z - 0.95) / 0.25)
            return {"spine_02": k, "pelvis": 1 - k}
        k = 0.38 * smooth(down)
        left = smooth(p.x / 0.3 + 0.5)
        return {"pelvis": 1 - k, "thigh.L": k * left, "thigh.R": k * (1 - left)}
    obj = mesh_object("cape", bm, mat)
    thicken(obj, 0.006)
    keep(obj, weights)
    if trim:
        tube(trim, hem, [trim_radius] * len(hem), weights, 5 if trim_radius < 0.02 else 8)
    if collar:
        ring(collar, 1.435, 0.03)
    return obj


def ring(mat, z, r, rx=0.125, ry=0.105, weights=None, tilt=0.02):
    pts = [(math.cos(a) * rx, math.sin(a) * ry - 0.012, z - tilt * math.sin(a)) for a in np.linspace(0, math.tau, 29)]
    return tube(mat, pts, [r] * 29, weights or {"chest": 0.8, "neck": 0.2}, 9)


HEAD = {"head": 1.0}
SKULL = Vector((0, -0.014, 1.655))


def open_helm(mat, trim=None, nasal=True, cheeks=True, crest=None):
    """A helmet that leaves the face free."""
    shell(mat, SKULL, (0.114, 0.137, 0.122),
          lambda p: p.z > -0.78 and not (p.y > 0.2 and p.z < 0.2), HEAD, 0.007, 32, 18, trim)
    if nasal:
        block(trim or mat, (0, 0.125, 1.65), (0.02, 0.085, 0.012), HEAD, 0.003)
    if cheeks:
        for sd, _ in sides():
            arc_plate(mat, (0, -0.005, 1.655), (0, 0.004, 1.565), 0.112, 0.096, (sd * 0.8, 0.6, 0), 0.75, HEAD, trim=trim,
                      steps=6)
    if crest:
        pts = [SKULL + Vector((0, math.cos(a) * 0.13, math.sin(a) * 0.125)) for a in np.linspace(0.35, math.pi - 0.1, 15)]
        tube(crest, pts, [0.01] + [0.02] * 13 + [0.01], HEAD, 7)


def great_helm(mat, trim, slit):
    shell(mat, SKULL + Vector((0, 0.004, -0.01)), (0.12, 0.142, 0.14), lambda p: p.z > -0.92, HEAD, 0.006, 32, 18, None,
          shape=lambda p: (p.x * 1.02, p.y * 1.02, max(min(p.z, 0.112), -0.14)))
    block(slit, (0, 0.139, 1.665), (0.15, 0.016, 0.02), HEAD, 0.004)
    for sd, _ in sides():
        block(slit, (sd * 0.085, 0.118, 1.665), (0.05, 0.016, 0.02), HEAD, 0.004, right=(0.8, -sd * 0.6, 0))
    block(trim, (0, 0.146, 1.632), (0.016, 0.16, 0.014), HEAD, 0.004)
    band = [SKULL + Vector((math.cos(a) * 0.124, math.sin(a) * 0.147 + 0.004, 0.036)) for a in np.linspace(0, math.tau, 33)]
    tube(trim, band, [0.007] * 33, HEAD, 5)
    for k in range(6):
        ball(slit, (0.03 + 0.016 * (k % 3), 0.131 - 0.005 * (k % 3), 1.585 + 0.018 * (k // 3)), (0.005,) * 3, HEAD, 1)


def hood(mat, trim=None, up=True):
    region("top", mat, lambda p, w: True, 0.02, relax=4, depth=0.005, trim=trim, shape=slim_sleeves(0.09),
           cuts=[((0, 0, 1.29), (0, 0, -1))] + [(arm_point(sd, 0.22), arm_point(sd, 1) - arm_point(sd, 0)) for sd, _ in sides()])
    if up:
        def shape(p):
            back = clamp01(-p.y / 0.15)
            return p.x * (1 - 0.12 * back), p.y - 0.05 * back * clamp01(p.z / 0.1 + 0.5), p.z + 0.015 * back
        shell(mat, SKULL + Vector((0, -0.004, -0.004)), (0.128, 0.152, 0.136),
              lambda p: p.z > -0.97 and not (p.y > 0.36 and p.z < 0.58 and abs(p.x) < 0.83), HEAD, 0.007, 32, 20, trim,
              shape)
        ring(mat, 1.5, 0.035, 0.088, 0.1, {"neck": 0.7, "chest": 0.3}, 0.0)
    else:
        ring(mat, 1.465, 0.036, 0.112, 0.105, None, 0.035)


def horn(mat, sd, size, sweep, weights=HEAD, base=(0.092, 0.0, 1.71), radius=0.028):
    b = Vector((sd * base[0], base[1], base[2]))
    pts = [b + Vector((sd * p[0], p[1], p[2])) * size for p in sweep]
    n = len(pts)
    return tube(mat, pts, [radius * size ** 0.5 * (1 - 0.93 * (i / (n - 1)) ** 1.2) for i in range(n)], weights, 9)


BULL = ((-0.02, 0, 0), (0.05, 0.0, 0.01), (0.11, 0.02, 0.045), (0.135, 0.05, 0.11), (0.12, 0.075, 0.17))
RAM = ((-0.02, 0, 0), (0.04, -0.02, 0.05), (0.09, -0.07, 0.07), (0.12, -0.12, 0.03), (0.13, -0.12, -0.04), (0.14, -0.07, -0.07))


def jewel(colour, centre, r=0.02, weights=None):
    weights = weights or {"chest": 0.6, "spine_02": 0.4}
    ball(flat("gem" + colour[1:], colour, 0.08, 0.1), centre, (r, r * 0.55, r), weights)
    tube(gold(), [Vector(centre) + Vector((math.cos(a) * r * 1.2, 0.002, math.sin(a) * r * 1.2))
                  for a in np.linspace(0, math.tau, 15)], [r * 0.2] * 15, weights, 5)


# ---------------------------------------------------------------- armour sets. Each returns True if it has a helmet.

def armour_guardian(t):
    metal, trim = plate(STEEL[t]), gold() if t >= 3 else plate(DARK[t])
    shirt(tex("mail", STEEL[1] if t < 4 else DARK[4], 0.45, 0.5))
    trousers(tex("cloth", tone(CLOTH[t], 0.7)))
    boots(tex("leather", HIDE[t]), 0.34 if t < 2 else 0.0)
    piece = chest(metal, trim=trim)
    tube(trim, [(0, 0.139, 1.05), (0, 0.157, 1.22), (0, 0.15, 1.38)], [0.008] * 3, piece, 6)
    belt(tex("leather", HIDE[t]), buckle=trim)
    for sd, name in sides():
        pauldron(metal, sd, name, 1.0 + 0.05 * t, 1 + (t >= 2), trim)
    bracers(metal, trim)
    if t >= 2:
        greaves(metal, trim)
        tassets(metal, 2 + (t >= 3), 0.82 if t < 4 else 0.76, trim)
        jewel(GEM[t], (0, 0.162, 1.3), 0.02, piece)
    if t >= 3:
        open_helm(metal, trim, crest=tex("fur", CLOTH[t]) if t >= 4 else None)
        gloves(tex("leather", HIDE[t]))
    if t >= 4:
        cape(tex("cloth", CLOTH[4]), trim=gold(), push=0.03)
    return t >= 3


def armour_tracker(t):
    hide = tex("leather", {1: "#7a5636", 2: "#5e6b3c", 3: "#2f5348", 4: "#43305a"}[t])
    dark = tex("leather", tone(HIDE[t], 0.7))
    buckle = gold() if t >= 3 else plate(STEEL[t])
    shirt(tex("cloth", {1: "#a08e6c", 2: "#8d9468", 3: "#54645e", 4: "#4b4358"}[t]), 0.074)
    trousers(tex("cloth", tone(HIDE[t], 0.75)))
    boots(dark, 0.42, buckle if t >= 2 else None)
    piece = chest(hide, 0.97, 1.42, 0.009, 0.005, dark)
    for sd, name in sides():
        pts = [(-sd * 0.13, 0.115, 1.06), (-sd * 0.05, 0.15, 1.18), (sd * 0.06, 0.15, 1.3), (sd * 0.135, 0.08, 1.425)]
        tube(dark, pts, [0.011] * 4, piece, 6)
    block(buckle, (0, 0.158, 1.235), (0.045, 0.045, 0.012), piece)
    belt(dark, buckle=buckle)
    for x in (-0.12, 0.13):
        block(dark, (x, 0.125, 0.965), (0.06, 0.065, 0.035), {"pelvis": 1.0}, 0.012)
    bracers(dark, buckle if t >= 2 else None)
    skirt(hide, 1.0, 0.8 if t < 3 else 0.68, 0.05, gap=0.9, hem=dark)
    cloak = tex("cloth", {1: "#5a4a34", 2: "#3f5a36", 3: "#27453e", 4: "#33244a"}[t])
    hood(cloak, buckle if t >= 4 else None, up=t >= 3)
    if t >= 2:
        for sd, name in sides():
            arc_plate(hide, arm_point(sd, 0.1), arm_point(sd, 0.5), 0.092, 0.088, (sd * 0.62, 0, 0.78), 2.6,
                      {"upperarm." + name: 1.0}, trim=buckle)
        tube(tex("leather", "#8a6a40"), [(-0.1, -0.15, 1.02), (0.11, -0.17, 1.38)], [0.04, 0.05], {"chest": 0.5, "spine_02": 0.5}, 10)
        for k in range(5):  # quiver
            a = Vector((0.11 + 0.015 * (k - 2), -0.17 + 0.012 * (k % 2), 1.36))
            tip = a + Vector((0.045, -0.004, 0.13 + 0.012 * (k % 3)))
            tube(flat("shaft", "#b99a6a", 0.7), [a, tip], [0.004, 0.004], {"chest": 1.0}, 5)
            tube(flat("feather" + str(t), CLOTH[t], 0.8), [a.lerp(tip, 0.6), tip], [0.003, 0.013], {"chest": 1.0}, 4)
    if t >= 4:
        cape(cloak, 0.45, trim=gold(), ragged=0.06, push=0.045)
        jewel(GEM[4], (0, 0.168, 1.235), 0.018, piece)
    return t >= 3


def armour_vanguard(t):
    metal, trim = plate(STEEL[t]), gold() if t >= 3 else plate(DARK[t])
    cloth = tex("cloth", {1: "#8a3a28", 2: "#2e7a4a", 3: "#2a529a", 4: "#5a2f84"}[t])
    mail = tex("mail", STEEL[t] if t < 4 else "#6a6088", 0.4, 0.6)
    shirt(mail, 0.079)
    trousers(tex("cloth", tone(HIDE[t], 0.7)))
    boots(tex("leather", HIDE[t]), 0.36, trim if t >= 3 else None)
    skirt(mail, 1.03, 0.76, 0.045)
    piece = chest(cloth, 0.97, 1.42, 0.012, 0.004, trim if t >= 3 else None, half=0.105)
    for side in (math.pi / 2, -math.pi / 2):
        skirt(cloth, 1.02, 0.6, 0.05, arc=(side - 0.55, side + 0.55), rx=0.19, ry=0.162, columns=8, hem=trim)
    belt(tex("leather", HIDE[1]), buckle=trim)
    for sd, name in sides():
        pauldron(metal, sd, name, 1.04 + 0.05 * t, 1, trim, spikes=1 + min(t, 3), spike_mat=metal)
    ring(tex("fur", "#8a6c4a" if t < 4 else "#4c4056"), 1.45, 0.042)
    bracers(metal if t >= 2 else tex("leather", HIDE[1]), trim)
    if t >= 2:
        jewel(GEM[t], (0, 0.16, 1.3), 0.024, piece)
    if t >= 3:
        greaves(metal, trim)
        open_helm(metal, trim, cheeks=False)
        for sd, _ in sides():
            horn(flat("bone", "#e2d8c0", 0.6), sd, 0.75 + 0.12 * (t - 3), BULL)
        gloves(tex("leather", HIDE[t]))
    if t >= 4:
        cape(cloth, 0.4, trim=gold(), collar=tex("fur", "#4c4056"), push=0.045)
    return t >= 3


def armour_breaker(t):
    scale = tex("scale", {1: "#8a6a4c", 2: "#7f9a78", 3: "#6688b8", 4: "#8460b0"}[t], 0.45, 0.4)
    metal, trim = plate(tone(STEEL[t], 0.85)), gold() if t >= 3 else plate(DARK[t])
    fur = tex("fur", {1: "#7a5c3e", 2: "#8a7250", 3: "#c4c8d0", 4: "#3e3248"}[t])
    hide = tex("leather", HIDE[t])
    shirt(tex("leather", tone(HIDE[t], 1.15)), 0.074)
    trousers(tex("leather", tone(HIDE[t], 0.8)))
    boots(fur, 0.4)
    for z in (0.2, 0.28, 0.36):
        for sd, name in sides():
            tube(hide, [(sd * 0.1 + math.cos(a) * 0.072, 0.002 + math.sin(a) * 0.078, z) for a in np.linspace(0, math.tau, 17)],
                 [0.007] * 17, {"shin." + name: 1.0}, 5)
    piece = chest(scale, 1.0, 1.42, 0.013, 0.006, trim)
    belt(hide, r=0.026, buckle=trim)
    block(metal, (0, 0.162, 1.015), (0.1, 0.07, 0.014), {"pelvis": 0.5, "spine_01": 0.5}, 0.01)
    skirt(fur, 1.0, 0.74, 0.06, gap=0.5, depth=0.014)
    # One great shoulder on the shield side, spiked; a strap holds it.
    pauldron(metal, 1, "L", 1.22 + 0.05 * t, 2, trim, spikes=2 + min(t, 3), spike_mat=flat("bone", "#e2d8c0", 0.6))
    pauldron(scale, -1, "R", 0.98, 1, trim)
    tube(hide, [(0.13, 0.09, 1.4), (0.02, 0.152, 1.28), (-0.1, 0.13, 1.1), (-0.14, 0.06, 1.04)], [0.016] * 4, piece, 6)
    bracers(metal, trim, 1.3)
    ring(fur, 1.445, 0.04)
    if t >= 2:
        jewel(GEM[t], (0.02, 0.166, 1.28), 0.02, piece)
        gloves(hide)
    if t >= 3:
        open_helm(metal, trim, cheeks=True)
        for sd, _ in sides():
            horn(flat("bone", "#e2d8c0", 0.6), sd, 0.95, RAM, radius=0.034)
        greaves(scale, trim)
    if t >= 4:
        cape(fur, 0.55, 0.19, push=0.045)
    return t >= 3


def armour_warden(t):
    metal = plate({1: "#5e6166", 2: "#7d8a88", 3: "#4a5f8c", 4: "#3c3054"}[t])
    trim = gold() if t >= 3 else plate(STEEL[t])
    black = plate("#33353a")
    shirt(tex("mail", "#5c5e64", 0.45, 0.5), 0.08)
    trousers(tex("mail", "#4c4e54", 0.45, 0.5))
    boots(metal, 0.0)
    greaves(metal, trim)
    piece = chest(metal, 1.0, 1.45, 0.018, 0.008, trim, side=0.18)
    for z in (1.08, 1.14):
        region("top", black, lambda p, w: arm_of(w) < 0.97, 0.028, relax=2, cuts=slab(z - 0.012, z + 0.016, 0.18))
    ring(metal, 1.475, 0.026, 0.092, 0.098, {"neck": 0.5, "chest": 0.5}, 0.0)  # gorget
    belt(black, r=0.024, buckle=trim)
    tassets(metal, 3, 0.76, trim)
    for sd, name in sides():
        centre, radii, w = pauldron(metal, sd, name, 1.16 + 0.06 * t, 2, trim)
        arc_plate(metal, (sd * 0.17, 0, 1.46), (sd * 0.19, 0, 1.53 + 0.01 * t), 0.085, 0.1, (sd, 0, 0), 1.9, w, trim=trim)
    bracers(metal, trim, 1.4)
    gloves(black)
    block(tex("cloth", CLOTH[t]), (0, 0.185, 0.83), (0.15, 0.36, 0.01), {"pelvis": 0.9, "thigh.L": 0.05, "thigh.R": 0.05})
    if t >= 2:
        great_helm(metal, trim, flat("slit", "#0c0d10", 0.9))
        jewel(GEM[t], (0, 0.17, 1.3), 0.022, piece)
    if t >= 3:
        cape(tex("cloth", CLOTH[t]), 0.4, trim=trim, push=0.04)
    if t >= 4:
        for k in range(5):  # crown of blades
            a = math.pi / 2 + (k - 2) * 0.55
            base = SKULL + Vector((math.cos(a) * 0.118, math.sin(a) * 0.14, 0.085))
            tube(gold(), [base, base + Vector((math.cos(a) * 0.012, math.sin(a) * 0.012, 0.06 + 0.03 * (k == 2)))],
                 [0.014, 0.002], HEAD, 5)
    return t >= 2


def armour_wanderer(t):
    coat = tex("cloth", {1: "#7c6a4e", 2: "#4d6f58", 3: "#36507c", 4: "#46306a"}[t])
    lining = tex("cloth", {1: "#a3906c", 2: "#b0a670", 3: "#b8c0d0", 4: "#b89850"}[t])
    trim = gold() if t >= 3 else tex("leather", HIDE[t])
    dark = tex("leather", tone(HIDE[t], 0.75))
    shirt(coat, 0.076)
    trousers(tex("cloth", "#4a4238"))
    boots(dark, 0.44, trim)
    vest = chest(lining, 1.0, 1.43, 0.006, 0.003, None, half=0.075)
    for sd, _ in sides():
        region("top", coat, lambda p, w: arm_of(w) < 0.97, 0.014, relax=2, depth=0.005, trim=trim, trim_radius=0.005,
               cuts=slab(0.97, 1.46, 0.185) + [((sd * 0.04, 0, 0), (-sd, 0, 0))])
    skirt(coat, 1.02, 0.5 if t < 4 else 0.4, 0.13, gap=0.75, hem=trim, wave=0.04)
    belt(dark, buckle=trim, r=0.016)
    tube(dark, [(-0.14, 0.09, 1.03), (-0.17, 0.02, 0.93), (-0.12, -0.12, 0.9)], [0.012] * 3, {"pelvis": 1.0}, 6)
    for z in (1.1, 1.18, 1.26, 1.34):
        ball(trim, (0.0, 0.148, z), (0.008, 0.005, 0.008), vest, 1)
    scarf = tex("cloth", {1: "#a8452e", 2: "#c08a34", 3: "#c8d0dc", 4: "#c43a58"}[t])
    ring(scarf, 1.47, 0.034, 0.095, 0.092, {"neck": 0.6, "chest": 0.4}, 0.02)
    ring(scarf, 1.43, 0.026, 0.12, 0.108)
    tail = [(0.07, -0.11, 1.45), (0.1, -0.16, 1.3), (0.12, -0.18, 1.12), (0.12, -0.2, 0.98 - 0.03 * t)]
    tube(scarf, tail, [0.026, 0.034, 0.036, 0.02], {"chest": 0.7, "spine_02": 0.3}, 6)
    bracers(dark, trim)
    if t >= 2:  # half cape over the shield arm
        def over(p):
            return {"clavicle.L": 0.45, "upperarm.L": 0.35, "chest": 0.2}
        shell(coat, (0.195, -0.01, 1.28), (0.118, 0.142, 0.16), lambda p: p.z > -0.8, over, 0.006, 24, 14, trim,
              lambda p: (p.x * (1 + 0.25 * clamp01(-p.z / 0.17)), p.y * (1 + 0.2 * clamp01(-p.z / 0.17)), p.z * 1.1),
              [((-0.3, 0, 0), (-1, 0, 0.25))])
        gloves(dark)
    if t >= 3:  # wide traveller's hat
        felt = tex("cloth", {3: "#2c3c5c", 4: "#2c2040"}[t])
        pts = []
        bm = bmesh.new()
        profile = ((0.0, 0.16), (0.05, 0.155), (0.085, 0.13), (0.1, 0.06), (0.112, 0.03), (0.18, 0.02), (0.235, 0.034), (0.232, 0.026),
                   (0.18, 0.01), (0.1, 0.012))
        for r, h in profile:
            row = []
            for k in range(28):
                a = k / 28 * math.tau
                bend = 0.03 * abs(math.cos(a)) ** 2 * clamp01((r - 0.11) / 0.12)
                row.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r * 1.12 - 0.012, 1.69 + h + bend)))
            pts.append(row)
        for p, q in zip(pts, pts[1:]):
            for k in range(28):
                if len({p[k], p[(k + 1) % 28], q[(k + 1) % 28], q[k]}) == 4:
                    bm.faces.new([p[k], p[(k + 1) % 28], q[(k + 1) % 28], q[k]])
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
        keep(mesh_object("hat", bm, felt), HEAD)
        tube(trim, [(math.cos(a) * 0.111, math.sin(a) * 0.123 - 0.012, 1.728) for a in np.linspace(0, math.tau, 25)],
             [0.011] * 25, HEAD, 6)
        tube(flat("plume" + str(t), GEM[t], 0.8), [(0.1, -0.02, 1.73), (0.15, -0.1, 1.82), (0.13, -0.2, 1.86), (0.09, -0.28, 1.82)],
             [0.008, 0.026, 0.022, 0.003], HEAD, 6)
        jewel(GEM[t], (0.0, 0.12, 1.735), 0.016, HEAD)
    if t >= 4:
        jewel(GEM[4], (0, 0.15, 1.4), 0.02, vest)
        for sd, name in sides():
            arc_plate(gold(), arm_point(sd, -0.05), arm_point(sd, 0.2), 0.098, 0.094, (sd * 0.62, 0, 0.78), 2.2,
                      {"upperarm." + name: 0.7, "clavicle." + name: 0.3})
    return False


def armour_king(_):
    """Slime king: gold plate, violet jelly, an ermine cape and the crown itself."""
    jelly = tex("jelly", "#8a48d8", 0.08, 0.0)
    shine = flat("jellyshine", "#e4ccff", 0.05)
    g = plate("#e8bc58")
    cloth = tex("cloth", "#5a2a92")
    ermine = tex("fur", "#f2ece4")
    shirt(tex("cloth", "#3c2464"), 0.078)
    trousers(tex("cloth", "#3c2464"))
    boots(g, 0.0)
    greaves(g, jelly)
    piece = chest(jelly, 1.02, 1.43, 0.02, 0.008, g, relax=5)
    for sd, name in sides():
        centre, radii, w = pauldron(jelly, sd, name, 1.32, 2, g)
        for k, (dx, dy, dz, r) in enumerate(((0.5, 0.5, 0.8, 0.026), (0.8, -0.2, 0.7, 0.02), (0.2, 0.75, 0.6, 0.015))):
            ball(shine, centre + Vector((sd * dx * radii[0], dy * radii[1], dz * radii[2])), (r, r * 0.8, r * 0.7), w)
        for k in range(3):  # drops running down the arm
            a = arm_point(sd, 0.75) + Vector((sd * 0.075, (k - 1) * 0.045, 0.02))
            ball(jelly, a, (0.016, 0.016, 0.034 + 0.008 * (k % 2)), {"upperarm." + name: 1.0})
    tube(g, [(-0.1, 0.12, 1.38), (-0.05, 0.16, 1.28), (0, 0.172, 1.24), (0.05, 0.16, 1.28), (0.1, 0.12, 1.38)], [0.009] * 5, piece, 6)
    jewel("#e2304a", (0, 0.178, 1.23), 0.034, piece)
    for sd, _ in sides():
        jewel("#e2304a", (sd * 0.07, 0.15, 1.3), 0.015, piece)
    belt(g, r=0.024, buckle=jelly)
    skirt(cloth, 1.02, 0.62, 0.08, gap=0.7, hem=g, wave=0.03)
    tassets(g, 2, 0.84, jelly)
    bracers(g, jelly, 1.4)
    gloves(cloth)
    cape(tex("cloth", "#a3243c"), 0.22, 0.23, trim=ermine, push=0.055, trim_radius=0.034)
    ring(ermine, 1.45, 0.056)
    # The crown: band, ten points, pearls and gems. The hair stays visible under it.
    rx, ry, z = 0.113, 0.134, 1.705
    for dz, r in ((0, 0.011), (0.034, 0.008)):
        tube(g, [(math.cos(a) * rx, math.sin(a) * ry - 0.014, z + dz) for a in np.linspace(0, math.tau, 33)], [r] * 33, HEAD, 7)
    for k in range(10):
        a = math.pi / 2 + k / 10 * math.tau
        base = Vector((math.cos(a) * rx, math.sin(a) * ry - 0.014, z))
        out = Vector((math.cos(a), math.sin(a), 0))
        tall = 0.12 if k % 2 == 0 else 0.08
        tube(g, [base, base + out * 0.01 + Vector((0, 0, tall * 0.5)), base + out * 0.026 + Vector((0, 0, tall))],
             [0.026, 0.016, 0.003], HEAD, 6)
        ball(g, base + out * 0.027 + Vector((0, 0, tall + 0.006)), (0.011,) * 3, HEAD, 1)
        if k % 2 == 0:
            ball(flat("geme2304a", "#e2304a", 0.08, 0.1), base + out * 0.016 + Vector((0, 0, 0.018)), (0.015,) * 3, HEAD, 1)
    return False


def armour_shadow(_):
    """Shadow lord: night-blue plates with glowing seams, antlers and a cape like torn smoke."""
    night = tex("plate", "#2a3468", 0.35, 0.5, accent="#58d8f4")
    cloth = tex("cloth", "#1d2348")
    glow = flat("moonlight", "#8ff0ff", 0.2)
    pale = flat("antler", "#bfe9f6", 0.45)
    shirt(cloth, 0.073)
    trousers(cloth)
    boots(tex("leather", "#1c2040"), 0.42, glow)
    piece = chest(night, 1.0, 1.43, 0.012, 0.006, glow)
    for k in range(3):  # ribs of light
        for sd, _ in sides():
            tube(glow, [(sd * 0.012, 0.152, 1.16 + k * 0.07), (sd * 0.07, 0.146, 1.185 + k * 0.07), (sd * 0.125, 0.1, 1.2 + k * 0.07)],
                 [0.007, 0.006, 0.002], piece, 5)
    for sd, name in sides():
        centre, radii, w = pauldron(night, sd, name, 1.12, 2, glow)
        for k in range(4):  # smoke rising from the shoulders
            b = centre + Vector((sd * 0.055, (k - 1.5) * 0.042, 0.075))
            tube(cloth if k % 2 else glow, [b, b + Vector((sd * 0.05, -0.04, 0.05)), b + Vector((sd * 0.06, -0.12, 0.12 + 0.02 * k))],
                 [0.02, 0.013, 0.002], w, 6)
    belt(tex("leather", "#1c2040"), buckle=glow)
    skirt(cloth, 1.02, 0.46, 0.1, gap=0.8, hem=None, wave=0.07)
    skirt(night, 1.0, 0.82, 0.03, gap=0.5, hem=glow)
    bracers(night, glow, 1.2)
    gloves(tex("leather", "#1c2040"))
    greaves(night, glow, knees=False)
    hood(cloth, glow, up=True)
    cape(cloth, 0.2, 0.2, ragged=0.22, push=0.04)
    for k in range(7):  # glowing shreds in the cape
        s = (k - 3) / 3
        tube(glow if k % 2 else cloth, [(s * 0.2, -0.25, 0.9), (s * 0.27, -0.3, 0.6), (s * 0.31, -0.32 - 0.02 * (k % 2), 0.24 + 0.05 * (k % 3))],
             [0.006, 0.013, 0.001], {"pelvis": 0.7, "thigh.L": 0.15, "thigh.R": 0.15}, 5)
    for sd, _ in sides():
        b = Vector((sd * 0.07, 0.02, 1.765))
        beam = [b, b + Vector((sd * 0.05, -0.02, 0.06)), b + Vector((sd * 0.13, -0.05, 0.12)), b + Vector((sd * 0.16, -0.08, 0.2)),
                b + Vector((sd * 0.13, -0.1, 0.28))]
        tube(pale, beam, [0.018, 0.016, 0.013, 0.009, 0.002], HEAD, 8)
        for i, d in ((1, (0.02, 0.09, 0.05)), (2, (0.085, 0.03, 0.07)), (3, (0.07, 0.02, 0.07))):
            tip = beam[i] + Vector((sd * d[0], d[1], d[2]))
            tube(glow, [beam[i], (beam[i] + tip) / 2 + Vector((0, 0, -0.008)), tip], [0.011, 0.008, 0.002], HEAD, 6)
    jewel("#8ff0ff", (0, 0.163, 1.36), 0.024, piece)
    return True


def armour_ember(_):
    """Ember horn: black plates with burning cracks, great horns and a row of embers down the back."""
    rock = tex("plate", "#3a2c2a", 0.5, 0.3, accent="#ff8a24")
    black = plate("#2a2224")
    fire = flat("fire", "#ff9a2e", 0.3)
    hot = flat("hot", "#ffd45a", 0.3)
    bone = flat("charhorn", "#1e1816", 0.4)
    shirt(tex("scale", "#5a3a30", 0.5, 0.3), 0.08)
    trousers(tex("scale", "#4a302a", 0.5, 0.3))
    boots(black, 0.0)
    greaves(rock, fire)
    piece = chest(rock, 1.0, 1.44, 0.02, 0.009, fire)
    belt(black, r=0.026, buckle=fire)
    tassets(rock, 3, 0.74, fire)
    for sd, name in sides():
        pauldron(rock, sd, name, 1.34, 2, fire, spikes=3, spike_mat=fire)
        horn(bone, sd, 0.8, ((-0.02, 0, 0), (0.06, 0, 0.03), (0.1, 0, 0.1), (0.09, 0, 0.17)),
             {"upperarm." + name: 0.62, "clavicle." + name: 0.38}, (0.3, 0.0, 1.43), 0.034)
    bracers(rock, fire, 1.5)
    gloves(black)
    ring(black, 1.475, 0.028, 0.094, 0.1, {"neck": 0.5, "chest": 0.5}, 0.0)
    for k in range(6):  # spikes down the spine
        z = 1.42 - 0.075 * k
        w = {"chest": 1.0} if z > 1.28 else {"spine_02": 1.0} if z > 1.15 else {"spine_01": 1.0}
        tube(fire if k % 2 == 0 else hot, [(0, -0.13, z), (0, -0.19, z + 0.03), (0, -0.25 + 0.012 * k, z + 0.08)], [0.024, 0.015, 0.002], w, 7)
    open_helm(rock, fire, nasal=True, cheeks=True)
    for sd, _ in sides():
        horn(bone, sd, 1.35, RAM, radius=0.044)
        horn(fire, sd, 0.62, ((0, 0, 0), (0.03, 0.02, 0.07), (0.045, 0.02, 0.14), (0.03, 0.0, 0.2)), HEAD, (0.05, 0.07, 1.745), 0.024)
    jewel("#ffb02e", (0, 0.178, 1.28), 0.03, piece)
    skirt(tex("cloth", "#5a1e14"), 1.0, 0.56, 0.07, arc=(math.pi + 0.35, math.tau - 0.35), columns=20, hem=fire, wave=0.04)
    return True


ARMOUR = {"guardian": armour_guardian, "tracker": armour_tracker, "vanguard": armour_vanguard, "breaker": armour_breaker,
          "warden": armour_warden, "wanderer": armour_wanderer, "king": armour_king, "shadow": armour_shadow,
          "ember": armour_ember}


# ---------------------------------------------------------------- weapons (built with the item kit: guard at z 0, blade up)

def edge_plate(mat, outline, thick, taper=0.18):
    """A flat blade from an outline in x-z, thin at the edge: axe heads and fins."""
    bm = bmesh.new()
    centre = Vector((sum(p[0] for p in outline) / len(outline), 0, sum(p[1] for p in outline) / len(outline)))
    rim = [bm.verts.new((p[0], 0, p[1])) for p in outline]
    for side in (1, -1):
        inner = [bm.verts.new(Vector((centre.x + (p[0] - centre.x) * (1 - taper), side * thick,
                                      centre.z + (p[1] - centre.z) * (1 - taper)))) for p in outline]
        n = len(outline)
        for k in range(n):
            bm.faces.new([rim[k], rim[(k + 1) % n], inner[(k + 1) % n], inner[k]])
        bm.faces.new(inner)
    obj = mesh_object("edge", bm, mat)
    return items.keep(obj)


def shaft(mat, low, high, r=0.014):
    items.tube(mat, [(0, 0, low), (0, 0, high)], [r, r], 9)


def crescent(reach, height, z, sd, bite=0.35, steps=9):
    outer = [(sd * (0.02 + reach * math.cos(a) ** 0.6 if math.cos(a) > 0 else 0.02), z + math.sin(a) * height)
             for a in np.linspace(-1.35, 1.35, steps)]
    inner = [(sd * (0.015 + reach * bite * (abs(math.sin(a)) ** 2)), z + math.sin(a) * height * 0.62)
             for a in np.linspace(1.2, -1.2, 5)]
    return outer + inner


def breaker_axe(t):
    metal, guard = items.metal(t), items.gold() if t >= 3 else plate(DARK[t])
    shaft(flat("wood" + str(t), {1: "#7a5a3a", 2: "#8a6238", 3: "#4e4248", 4: "#32283c"}[t], 0.8), -0.24, 0.62)
    edge_plate(metal, crescent(0.15 + 0.012 * t, 0.15 + 0.012 * t, 0.5, 1), 0.014)
    if t >= 3:
        edge_plate(metal, crescent(0.11, 0.11, 0.5, -1), 0.014)
    else:
        items.tube(metal, [(-0.01, 0, 0.5), (-0.09, 0, 0.49), (-0.13, 0, 0.46)], [0.024, 0.016, 0.003], 6)
    items.rbox(guard, (0, 0, 0.5), (0.05, 0.11, 0.045), 0.008)
    items.tube(guard, [(0, 0, 0.61), (0, 0, 0.7)], [0.016, 0.002], 6)
    for z in (-0.02, -0.07, -0.12, -0.17):
        items.tube(items.m("grip", items.LEATHER[t], 0.8), [(0, 0, z - 0.016), (0, 0, z + 0.016)], [0.018, 0.018], 8)
    items.sphere(guard, (0, 0, -0.25), (0.022, 0.022, 0.026))
    items.gem(t, (0, -0.028, 0.5), 0.02)
    items.gem(t, (0, 0.028, 0.5), 0.02, (0, 1, 0))


def warden_mace(t):
    metal, guard = items.metal(t), items.gold() if t >= 3 else plate(DARK[t])
    shaft(plate(DARK[t]), -0.2, 0.48, 0.015)
    items.sphere(metal, (0, 0, 0.52), (0.06, 0.06, 0.075), 2)
    for k in range(6 + (t >= 3) * 2):  # flanges
        a = k / (6 + (t >= 3) * 2) * math.tau
        d = Vector((math.cos(a), math.sin(a), 0))
        items.tube(metal, [d * 0.045 + Vector((0, 0, 0.43)), d * (0.098 + 0.006 * t) + Vector((0, 0, 0.52)), d * 0.045 + Vector((0, 0, 0.61))],
                   [0.01, 0.018, 0.008], 4)
    items.tube(guard, [(0, 0, 0.58), (0, 0, 0.67)], [0.024, 0.003], 7)
    for z in (0.41, 0.2, 0.0):
        items.tube(guard, [(math.cos(a) * 0.02, math.sin(a) * 0.02, z) for a in np.linspace(0, math.tau, 13)], [0.008] * 13, 5)
    items.tube(items.m("grip", items.LEATHER[t], 0.8), [(0, 0, -0.02), (0, 0, -0.18)], [0.02, 0.019], 8)
    items.sphere(guard, (0, 0, -0.21), (0.03, 0.03, 0.03))
    items.gem(t, (0, -0.03, -0.21), 0.016)
    if t >= 4:
        for k in range(3):
            a = k / 3 * math.tau
            items.sphere(items.m("gem4", GEM[4], 0.08, 0.2), (math.cos(a) * 0.05, math.sin(a) * 0.05, 0.6), (0.014,) * 3, 1)


def wanderer_glaive(t):
    metal, guard = items.metal(t), items.gold() if t >= 3 else plate(DARK[t])
    shaft(flat("wood" + str(t), {1: "#7a5a3a", 2: "#8a6238", 3: "#4e4248", 4: "#32283c"}[t], 0.8), -0.6, 0.5, 0.0135)
    items.blade(metal, 0.52, lambda s: 0.03 + 0.024 * math.sin(math.pi * min(1, s * 1.25)), 0.3, 0.009, curve=0.12, start=0.5)
    items.tube(metal, [(-0.015, 0, 0.6), (-0.07, 0, 0.64), (-0.085, 0, 0.7)], [0.014, 0.01, 0.002], 5)
    items.rbox(guard, (0, 0, 0.5), (0.11, 0.03, 0.035), 0.008)
    items.sphere(guard, (0, 0, -0.6), (0.02, 0.02, 0.045))
    for z in np.linspace(-0.22, 0.02, 7):
        items.tube(items.m("wrap", "#d8c8a0" if t < 3 else "#e0c060", 0.7), [(0, 0, z - 0.01), (0, 0, z + 0.01)], [0.0165] * 2, 7)
    tassel = flat("tassel" + str(t), {1: "#a8452e", 2: "#3f9a5a", 3: "#4a80d8", 4: "#9a58d8"}[t], 0.8)
    for a in (-0.5, 0.2, 0.9):
        items.tube(tassel, [(0, 0, 0.47), (0.03 * math.sin(a) - 0.02, 0.03 * math.cos(a), 0.4), (0.04 * math.sin(a) - 0.03, 0.03 * math.cos(a), 0.31)],
                   [0.008, 0.014, 0.006], 6)
    items.gem(t, (0, -0.018, 0.5), 0.016)
    if t >= 4:
        items.blade(items.m("inlay", GEM[4], 0.2, 0.3), 0.36, lambda s: 0.006, 0.0, 0.0115, curve=0.055, start=0.54, stations=6)


def king_mace(_):
    """The slime king's sceptre: a crowned orb of jelly on a golden shaft."""
    g, jelly = items.gold(), tex("jelly", "#9a54ea", 0.06)
    shaft(g, -0.22, 0.5, 0.016)
    for z in np.linspace(0.04, 0.44, 6):
        items.tube(g, [(math.cos(a) * 0.02, math.sin(a) * 0.02, z) for a in np.linspace(0, math.tau, 13)], [0.007] * 13, 5)
    items.tube(flat("velvet", "#a3243c", 0.9), [(0, 0, -0.03), (0, 0, -0.19)], [0.021, 0.02], 9)
    items.sphere(jelly, (0, 0, 0.6), (0.125, 0.125, 0.115), 3)
    items.sphere(flat("jellyshine", "#e4ccff", 0.05), (0.045, -0.09, 0.65), (0.03, 0.014, 0.018), 2)
    items.sphere(flat("jellyshine", "#e4ccff", 0.05), (-0.045, 0.09, 0.65), (0.03, 0.014, 0.018), 2)
    for k in range(6):  # claws holding the orb
        a = k / 6 * math.tau
        d = Vector((math.cos(a), math.sin(a), 0))
        items.tube(g, [Vector((0, 0, 0.47)), d * 0.095 + Vector((0, 0, 0.5)), d * 0.136 + Vector((0, 0, 0.59)), d * 0.118 + Vector((0, 0, 0.67))],
                   [0.016, 0.013, 0.011, 0.003], 6)
    items.tube(g, [(math.cos(a) * 0.066, math.sin(a) * 0.066, 0.705) for a in np.linspace(0, math.tau, 21)], [0.012] * 21, 6)
    for k in range(8):
        a = k / 8 * math.tau
        d = Vector((math.cos(a), math.sin(a), 0))
        tall = 0.075 if k % 2 == 0 else 0.05
        items.tube(g, [d * 0.066 + Vector((0, 0, 0.705)), d * 0.084 + Vector((0, 0, 0.705 + tall))], [0.017, 0.003], 5)
        items.sphere(flat("geme2304a", "#e2304a", 0.08, 0.1) if k % 2 == 0 else g, d * 0.085 + Vector((0, 0, 0.71 + tall)), (0.011,) * 3, 1)
    items.sphere(flat("geme2304a", "#e2304a", 0.08, 0.1), (0, 0, -0.25), (0.032, 0.032, 0.036), 2)


def shadow_sword(_):
    """The shadow lord's moon blade: a long dark sword with a shining edge and an antler guard."""
    dark = tex("plate", "#28306a", 0.3, 0.6, accent="#4ac8ec")
    glow, pale = flat("moonlight", "#8ff0ff", 0.2), flat("antler", "#bfe9f6", 0.45)
    items.blade(glow, 1.0, lambda s: 0.05 + 0.012 * math.sin(s * 9), 0.2, 0.005, curve=0.05, start=0.02, stations=20)
    items.blade(dark, 0.95, lambda s: 0.036 + 0.01 * math.sin(s * 9), 0.2, 0.0125, curve=0.045, start=0.02, stations=20)
    for sd in (-1, 1):
        beam = [(0, 0, 0.0), (sd * 0.08, 0, 0.0), (sd * 0.15, 0, 0.05), (sd * 0.17, 0, 0.13)]
        items.tube(pale, beam, [0.018, 0.016, 0.012, 0.002], 8)
        items.tube(pale, [beam[1], (sd * 0.1, 0, 0.07)], [0.011, 0.002], 6)
        items.tube(pale, [beam[2], (sd * 0.22, 0, 0.06)], [0.01, 0.002], 6)
    items.tube(flat("nightgrip", "#141836", 0.8), [(0, 0, -0.02), (0, 0, -0.22)], [0.017, 0.016], 9)
    for z in np.linspace(-0.04, -0.2, 5):
        items.tube(glow, [(math.cos(a) * 0.018, math.sin(a) * 0.018, z) for a in np.linspace(0, math.tau, 11)], [0.003] * 11, 4)
    for y in (-0.02, 0.02):
        items.sphere(glow, (0, y, 0.0), (0.026, 0.012, 0.026), 2)
    moon = [(math.cos(a) * 0.045, 0, -0.265 + math.sin(a) * 0.045) for a in np.linspace(-0.4, math.pi + 0.4, 15)]
    items.tube(pale, [(x, y, -0.53 - z) for x, y, z in moon], [0.002] + [0.013] * 13 + [0.002], 7)


def ember_axe(_):
    """The ember horn's axe: two broken crescents of burning stone between the beast's horns."""
    rock = tex("plate", "#3a2a28", 0.5, 0.3, accent="#ff8a24")
    fire, hot = flat("fire", "#ff9a2e", 0.3), flat("hot", "#ffd45a", 0.3)
    bone = flat("charhorn", "#1e1816", 0.4)
    shaft(bone, -0.28, 0.66, 0.0165)
    for sd, size in ((1, 1.0), (-1, 0.72)):
        outline = crescent(0.21 * size, 0.2 * size, 0.52, sd, 0.3, 11)
        jag = [(x * (1 - 0.09 * (k % 2)), z) for k, (x, z) in enumerate(outline)]
        edge_plate(fire, jag, 0.007, 0.1)
        edge_plate(rock, [(x * 0.9, 0.52 + (z - 0.52) * 0.9) for x, z in jag], 0.02, 0.16)
    for sd in (-1, 1):
        items.tube(bone, [(0, 0, 0.64), (sd * 0.07, 0, 0.7), (sd * 0.1, 0, 0.79), (sd * 0.07, 0, 0.88)], [0.024, 0.02, 0.013, 0.002], 8)
    items.tube(hot, [(0, 0, 0.62), (0, 0, 0.8)], [0.022, 0.002], 7)
    items.rbox(bone, (0, 0, 0.52), (0.07, 0.17, 0.06), 0.012)
    for y in (-0.034, 0.034):
        items.sphere(hot, (0, y, 0.52), (0.026, 0.014, 0.026), 2)
    for z in np.linspace(0.0, -0.2, 6):
        items.tube(flat("emberwrap", "#8a2c18", 0.8), [(0, 0, z - 0.014), (0, 0, z + 0.014)], [0.0205] * 2, 8)
    items.tube(fire, [(0, 0, -0.27), (0, 0, -0.36)], [0.022, 0.002], 7)


WEAPONS = {"guardian": items.guardian_sword, "tracker": items.tracker_saber, "vanguard": items.vanguard_greatsword,
           "breaker": breaker_axe, "warden": warden_mace, "wanderer": wanderer_glaive, "king": king_mace,
           "shadow": shadow_sword, "ember": ember_axe}


# ---------------------------------------------------------------- build and export

def all_keys():
    keys = []
    for kind in ("weapon", "armor"):
        keys += ["%s_%s_t%d" % (kind, v, t) for v in VARIANTS for t in (1, 2, 3, 4)]
        keys += ["%s_%s_t5" % (kind, v) for v in LEGENDS]
    return keys


def deselect():
    for o in bpy.context.selected_objects:
        o.select_set(False)


def joined(objects, name):
    deselect()
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    if len(objects) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = p.use_smooth
    return obj


def build(key):
    """Returns (object, helmet)."""
    kind, variant, tier = key.split("_")
    tier = int(tier[1:])
    if kind == "weapon":
        items.PARTS.clear()
        WEAPONS[variant](tier)
        for o in items.PARTS:
            v1.world_uv(o)
            for v in o.data.vertices:
                v.co.z += GRIP_SHIFT
        obj = joined(list(items.PARTS), "worn_" + key)
        items.PARTS.clear()
        return obj, False
    PIECES.clear()
    helmet = ARMOUR[variant](tier)
    obj = joined(list(PIECES), "worn_" + key)
    PIECES.clear()
    if helmet:  # WorldPlayer::Wear hides the hair
        obj.name += "_helmet"
    limit_weights(obj)
    obj.parent = RIG
    mod = obj.modifiers.new("armature", "ARMATURE")
    mod.object = RIG
    return obj, bool(helmet)


def limit_weights(obj):
    deselect()
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)


def export(path, objects, skins=False):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    deselect()
    for o in objects:
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=skins, export_tangents=False, export_animations=False, export_yup=True)


def plain(mat):
    node = next((n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE"), None)
    if not node:
        return mat
    name = mat.name + "_plain"
    if name not in bpy.data.materials:
        bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        px = np.array(node.image.pixels[:]).reshape(-1, 4)[:, :3].mean(0)
        hexed = "#" + "".join("%02x" % int(v * 255) for v in px)
        v1.constant_material(name, hexed, bsdf.inputs["Roughness"].default_value, bsdf.inputs["Metallic"].default_value)
    return bpy.data.materials[name]


def export_loot(obj, key):
    """The item lying on the ground, front up."""
    flatc = bpy.data.objects.new("loot_" + key, obj.data.copy())
    bpy.context.scene.collection.objects.link(flatc)
    weapon = key.startswith("weapon")
    if not weapon:  # the part from the thighs up: boots and trousers stay out of the pile
        bm = bmesh.new()
        bm.from_mesh(flatc.data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_center_median().z < 0.72 and f.calc_center_median().y > -0.16],
                         context="FACES")
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        bm.to_mesh(flatc.data)
        bm.free()
    turn = Matrix.Rotation(math.radians(30), 4, "Z") @ Matrix.Rotation(math.radians(90 if weapon else -84), 4, "X")
    flatc.data.transform(turn)
    pts = np.array([v.co[:] for v in flatc.data.vertices])
    lo, hi = pts.min(0), pts.max(0)
    flatc.data.transform(Matrix.Translation((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2])))
    if not weapon:
        flatc.data.transform(Matrix.Scale(0.8, 4))
    flatc.data.update()
    if len(flatc.data.polygons) > 3600:
        simplify(flatc, 3600 / len(flatc.data.polygons))
    for k, mat in enumerate(list(flatc.data.materials)):  # seen small on the ground: plain colours are enough
        flatc.data.materials[k] = plain(mat)
    export(os.path.join(ITEMS, "Exports", "loot_" + key + "_v002.glb"), [flatc])
    tris = len(flatc.data.polygons)
    bpy.data.objects.remove(flatc, do_unlink=True)
    return tris


def prepare():
    global RIG
    RIG = bpy.data.objects["rig_hum_adult_common_v001"]
    RIG.animation_data.action = None
    for pb in RIG.pose.bones:
        pb.matrix_basis.identity()
    DEFORM.update(b.name for b in RIG.data.bones if b.use_deform)
    for key, name in (("top", "top_work"), ("bottom", "bottom"), ("shoe_L", "shoe_L"), ("shoe_R", "shoe_R"),
                      ("arm_L", "arm_L"), ("arm_R", "arm_R"), ("hand_L", "hand_L"), ("hand_R", "hand_R"),
                      ("hair", "hair_low_tied")):
        BODY[key] = bpy.data.objects["hum_adult_%s_lodw_v010" % name]


def show_body(helmet, dressed=True):
    for key in ("top", "bottom", "shoe_L", "shoe_R"):
        BODY[key].hide_render = dressed
    BODY["hair"].hide_render = helmet


def models(keys):
    path = os.path.join(OUT, "Specifications", "equipment_v001.json")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    index = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    for key in keys:
        obj, helmet = build(key)
        loot = export_loot(obj, key)
        weapon = key.startswith("weapon")
        export(os.path.join(OUT, "Exports", "worn_" + key + "_v001.glb"), [obj] if weapon else [RIG, obj], not weapon)
        index[key] = {"triangles": len(obj.data.polygons), "loot_triangles": loot, "helmet": helmet,
                      "materials": len(obj.data.materials)}
        print("EQUIP_DONE", key, index[key], flush=True)
        bpy.data.objects.remove(obj, do_unlink=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(dict(sorted(index.items())), f, ensure_ascii=False, indent=1)


def icons(keys):
    for o in bpy.data.objects:
        o.hide_render = True
    scene, cam = items.setup_scene()
    scene.cycles.samples = 32
    scene.use_nodes = False
    for key in keys:
        obj, _ = build(key)
        if key.startswith("weapon"):
            obj.data.transform(Matrix.Rotation(math.radians(45), 4, "Y"))
            bpy.context.view_layer.update()
            items.frame([obj], cam, 0, 6)
        else:  # from the hips up, so that it still reads in a small slot
            bm = bmesh.new()
            bm.from_mesh(obj.data)
            cut(bm, [((0, 0, 0.84), (0, 0, -1))])
            bm.to_mesh(obj.data)
            bm.free()
            bpy.context.view_layer.update()
            items.frame([obj], cam, 200, 10, 1.06)
        items.render_icon(scene, os.path.join(ITEMS, "Icons", "icon_" + key + ".png"))
        bpy.data.objects.remove(obj, do_unlink=True)
        print("ICON_DONE", key, flush=True)


def pose(action, t):
    act = bpy.data.actions[action]
    RIG.animation_data.action = act
    if act.slots:
        RIG.animation_data.action_slot = act.slots[0]
    a, b = act.frame_range
    bpy.context.scene.frame_set(int(a + (b - a) * t))


PAINTED = ROOT + "Resources/UI/Portrait_v001/player_portrait_head_v001.png"
PX, CHIN, CHIN_Z = 0.00042, (655, 795), 1.53  # metres per painted pixel; the painted chin and where it goes


def painted_head(name, outline):
    """The painted face of the plain portraits on a card; outline (pixels) leaves out the shirt, and the hair
    where a helmet covers it."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([((CHIN[0] - x) * PX, 0, CHIN_Z + (CHIN[1] - y) * PX) for x, y in outline], [], [range(len(outline))])
    uv = mesh.uv_layers.new()
    for loop, (x, y) in zip(uv.data, outline):
        loop.uv = (x / 1254, 1 - y / 1254)
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    image = nt.nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images.load(PAINTED, check_existing=True)
    glow, clear = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeBsdfTransparent")
    mix, out = nt.nodes.new("ShaderNodeMixShader"), nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(image.outputs["Color"], glow.inputs["Color"])
    nt.links.new(image.outputs["Alpha"], mix.inputs[0])
    nt.links.new(clear.outputs[0], mix.inputs[1])
    nt.links.new(glow.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs["Surface"])
    mesh.materials.append(mat)
    card = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(card)
    card.visible_shadow = card.visible_diffuse = card.visible_glossy = False
    return card


NECK = [(757, 775), (757, 880), (700, 985), (560, 985), (478, 860), (478, 775)]
CARDS = {  # the whole head; the head under a wide hat; in a hood; the face in a helmet
    "hair": [(150, 775), (150, 20), (1100, 20), (1100, 775)] + NECK,
    "hat": [(330, 775), (215, 480), (260, 330), (990, 330), (1000, 480), (880, 775)] + NECK,
    "hood": [(440, 775), (365, 560), (350, 360), (470, 190), (820, 190), (950, 360), (935, 560), (860, 775)] + NECK,
    "face": [(478, 775), (430, 560), (440, 340), (870, 340), (872, 560), (800, 775)] + NECK,
}


def portraits(keys):
    """The painted hero in each armour: whole figure for the bag, head and shoulders for the status bar."""
    scene, cam = items.setup_scene()
    scene.cycles.samples = 40
    scene.view_settings.view_transform = "Standard"
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
    for o in bpy.data.objects:
        if o.name.startswith(("hum_adult_head", "hum_adult_hair", "prop_sword")):
            o.hide_render = True
        elif o.name.startswith(("hum_adult_hand", "hum_adult_arm", "hum_adult_torso", "hum_adult_leg")):
            o.data = o.data.copy()  # bare skin in the colour of the painted face
            o.data.materials.clear()
            o.data.materials.append(v1.constant_material("painted_skin", "#e9b184", 0.8))
    cards = {name: painted_head("painted_" + name, outline) for name, outline in CARDS.items()}
    os.makedirs(PORTRAITS, exist_ok=True)
    for key in keys:
        if not key.startswith("armor"):
            continue
        RIG.animation_data.action = None
        bpy.context.view_layer.update()
        obj, helmet = build(key)
        for part in ("top", "bottom", "shoe_L", "shoe_R"):
            BODY[part].hide_render = True
        variant, tier = key.split("_")[1], int(key[-1])
        style = "hood" if helmet and variant in ("tracker", "shadow") else "face" if helmet else "hat" if variant == "wanderer" and tier >= 3 else "hair"
        # The painted head is larger than the model's: headgear grows with it.
        grow, lift = {"face": (1.17, 0.0), "hood": (1.17, 0.0), "hat": (1.3, -0.02), "hair": (1.36, -0.005)}[style]
        group = obj.vertex_groups.get("head")
        for v in obj.data.vertices:
            if group and any(g.group == group.index and g.weight > 0.9 for g in v.groups):
                v.co = SKULL + (v.co - SKULL) * grow + Vector((0, 0, lift))
        pose("hum_idle_relaxed", 0.0)
        bpy.context.view_layer.update()
        bone = RIG.pose.bones["head"]
        for name, card in cards.items():
            card.hide_render = name != style
            card.location = bone.head - bone.bone.head_local + Vector((0, 0.056, 0))
        cam.rotation_euler = (math.radians(88), 0, math.radians(184))
        view = cam.rotation_euler.to_matrix() @ Vector((0, 0, -1))
        # Room for crowns, hats and antlers; otherwise the figure is as large as in the plain portrait.
        full = {"king": (0.97, 2.04), "shadow": (1.06, 2.24)}.get(variant, (0.95, 1.99) if style == "hat" else (0.92, 1.95))
        face = (1.65, 0.64) if style == "hat" or variant == "king" else (1.615, 0.57)
        for name, size, (centre, scale) in (("portrait_", (440, 740), full), ("head_", (256, 256), face)):
            scene.render.resolution_x, scene.render.resolution_y = size
            scene.render.resolution_percentage = 100
            cam.location = Vector((0, 0, centre)) - view * 10
            cam.data.ortho_scale = scale
            scene.render.filepath = os.path.join(PORTRAITS, name + key + ".png")
            bpy.ops.render.render(write_still=True)
        bpy.data.objects.remove(obj, do_unlink=True)
        print("PORTRAIT_DONE", key, flush=True)


def sheet(keys):
    """keys are drawn as a grid: front, game view, back and running, with the matching weapon in the hand."""
    scene, cam = items.setup_scene()
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "Standard"
    scene.world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.2, 0.25, 0.2, 1)
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.2
    sword = bpy.data.objects["prop_sword_common_v001"]
    out, size, rows = os.environ["SHEET_OUT"], int(os.environ.get("SHEET_PX", "230")), []
    for key in keys:
        RIG.animation_data.action = None
        bpy.context.view_layer.update()
        obj, helmet = build(key)
        weapon, _ = build(key.replace("armor", "weapon"))
        weapon.parent, weapon.parent_type, weapon.parent_bone = sword.parent, sword.parent_type, sword.parent_bone
        weapon.matrix_parent_inverse = sword.matrix_parent_inverse
        weapon.matrix_basis = sword.matrix_basis
        sword.hide_render = True
        show_body(helmet)
        cells = []
        for yaw, pitch, action, t in ((185, 4, "hum_idle_relaxed", 0), (225, 30, "hum_idle_relaxed", 0), (20, 12, "hum_idle_relaxed", 0),
                                      (235, 30, "hum_sprint_fwd", 0.3), (215, 30, "hum_attack_sword", 0.45)):
            pose(action, t)
            cam.rotation_euler = (math.radians(90 - pitch), 0, math.radians(yaw))
            view = cam.rotation_euler.to_matrix() @ Vector((0, 0, -1))
            cam.location = Vector((0, 0, 0.98)) - view * 10
            cam.data.ortho_scale = float(os.environ.get("SHEET_ZOOM", "2.35"))
            scene.render.resolution_x = scene.render.resolution_y = size
            scene.render.filepath = out + "_cell.png"
            bpy.ops.render.render(write_still=True)
            img = bpy.data.images.load(out + "_cell.png")
            cells.append(np.array(img.pixels[:], dtype=np.float32).reshape(size, size, 4))
            bpy.data.images.remove(img)
        rows.append(np.concatenate(cells, 1))
        for o in (obj, weapon):
            bpy.data.objects.remove(o, do_unlink=True)
        print("SHEET", key, flush=True)
    per = int(os.environ.get("SHEET_COLUMNS", "2"))
    while len(rows) % per:
        rows.append(np.zeros_like(rows[0]))
    full = np.concatenate([np.concatenate(rows[i:i + per], 1) for i in range(0, len(rows), per)][::-1], 0)
    img = bpy.data.images.new("sheet", full.shape[1], full.shape[0])
    img.pixels = full.ravel().tolist()
    img.filepath_raw = out
    img.file_format = "PNG"
    img.save()
    os.remove(out + "_cell.png")


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    prepare()
    keys = [k for k in all_keys() if not args[1:] or any(a in k for a in args[1:])]
    {"models": models, "icons": icons, "portraits": portraits, "sheet": sheet}[args[0]](keys)


if __name__ == "__main__":
    main()
