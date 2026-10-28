"""Paint a stylised face into the shared skin atlas of a LODW head.

Used inside Blender by the NPC build scripts:
    import face_paint
    material = face_paint.paint_head(head_obj, out_dir, "npc_mira", FACE_PARAMS)

How it works: the head is baked into atlas-sized float maps (object-space
position, normal and a region code: skin / eyeball / lips / nostril) with
Cycles EMIT. numpy then repaints every head texel from those maps - skin tone
with soft cheek and lip colour, eyeliner and lashes on the lid rims, brows on
the brow ridge, iris, pupil and a catch-light on the eyeball - and keeps a
little of the old texture's shading. Texels of other parts (body, hands) are
left as they were. The eyeball centres come from a sphere fit of the small
closed islands near the eyes, so the result follows any head reshaping.
"""

import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Vector

REGION_SKIN, REGION_SCLERA, REGION_LIPS, REGION_NOSTRIL, REGION_IRIS, REGION_PUPIL, REGION_LID = 0.0, 0.15, 0.3, 0.45, 0.6, 0.75, 0.9
LO, SPAN = np.array([-0.25, -0.25, 1.2]), 0.75  # position encoding for the bake


def srgb(hex_colour):
    h = hex_colour.lstrip("#")
    return np.array([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)], dtype=np.float32)


def islands(bm):
    seen, result = set(), []
    for f in bm.faces:
        if f.index in seen:
            continue
        stack, comp = [f], []
        seen.add(f.index)
        while stack:
            g = stack.pop()
            comp.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h.index not in seen:
                        seen.add(h.index)
                        stack.append(h)
        result.append(comp)
    return result


def fit_sphere(points):
    a = np.c_[2 * points, np.ones(len(points))]
    b = (points ** 2).sum(1)
    sol, *_ = np.linalg.lstsq(a, b, rcond=None)
    centre = sol[:3]
    radius = math.sqrt(max(sol[3] + (centre ** 2).sum(), 1e-12))
    residual = np.abs(np.linalg.norm(points - centre, axis=1) - radius).mean()
    return centre, radius, residual


# After enlarge_iris by about 1.4 or more the iris disc outgrows the fixed 8 mm split
# below and the enlarged pupil is taken for the iris, so the painted iris comes out
# pupil-sized. True picks the iris and pupil per side by size instead. The NPCs made
# before this switch (Mira v002, Yena v001, Leon v001) keep the old split so their
# textures regenerate unchanged.
IRIS_BY_SIZE = False


def eye_islands(bm):
    """Per side: iris disc, pupil disc, sclera patch and the two lids, found from
    the small islands around each iris (this head has no eyeball spheres)."""
    parts = islands(bm)
    info = []
    for comp in parts:
        verts = {v for f in comp for v in f.verts}
        pts = np.array([v.co[:] for v in verts])
        info.append((comp, verts, pts.mean(0), fit_sphere(pts) if len(verts) > 6 else (None, 1.0, 1.0)))
    eyes = {}
    if IRIS_BY_SIZE:
        # Per side the larger disc is the iris and the smaller the pupil.
        discs = {}
        for comp, verts, c, (centre, r, res) in info:
            if c[1] > 0.02 and len(comp) < 30 and r < 0.012 and res < 0.0005 and c[2] > 1.0:
                discs.setdefault(c[0] > 0, []).append((r, comp, verts, c))
        for side, found in discs.items():
            found.sort(key=lambda d: -d[0])
            entry = eyes.setdefault(side, {})
            for key, (r, comp, verts, c) in zip(("iris", "pupil"), found):
                if key == "pupil" or r > 0.004:
                    entry[key] = (comp, verts, c, r)
    else:
        for comp, verts, c, (centre, r, res) in info:
            if c[1] > 0.02 and len(comp) < 30 and r < 0.008 and res < 0.0005 and c[2] > 1.0:
                side = c[0] > 0
                entry = eyes.setdefault(side, {})
                key = "iris" if r > 0.004 else "pupil"
                entry[key] = (comp, verts, c, r)
    result = {}
    for side, entry in eyes.items():
        if "iris" not in entry:
            continue
        centre = entry["iris"][2]
        near = sorted((np.linalg.norm(c - centre), comp, verts, c) for comp, verts, c, _ in info
                      if comp is not entry["iris"][0] and comp is not entry.get("pupil", (None,))[0]
                      and 15 < len(comp) < 120 and np.linalg.norm(c - centre) < 0.008)
        # Every small island around the iris is eyeball surface (it is split in pieces).
        entry["sclera_parts"] = [n[1:] for n in near]
        entry["sclera"] = near[0][1:] if near else None
        entry["lids"] = []
        result[side] = entry
    return parts, result


def enlarge_iris(obj, factor):
    """Scale the iris and pupil discs about their centres (bigger, friendlier eyes)."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    _, eyes = eye_islands(bm)
    for entry in eyes.values():
        centre = Vector(entry["iris"][2])
        for key in ("iris", "pupil"):
            if key in entry:
                for v in entry[key][1]:
                    v.co = centre + (v.co - centre) * factor
    bm.to_mesh(obj.data)
    bm.free()


def make_eye_material(obj, out_dir, prefix, params, px=256, half=0.016):
    """Move the sclera, iris and pupil faces to their own small eye material with a
    front-projected UV per eye (the atlas UVs of the two eyes overlap). Returns the
    material, appended as slot 1 of `obj`."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    _, eyes = eye_islands(bm)
    uv = bm.loops.layers.uv.active
    radius = []
    for entry in eyes.values():
        c = Vector(entry["iris"][2])
        side = math.copysign(1, c.x)
        iris_pts = [v.co for v in entry["iris"][1]]
        radius.append(max((p_ - c).length for p_ in iris_pts))
        comps = [entry["iris"][0]] + ([entry["pupil"][0]] if "pupil" in entry else [])
        comps += [part[0] for part in entry["sclera_parts"]]
        faces = {f for comp in comps for f in comp}
        pts = np.array([v.co[:] for comp in comps[2:] for f in comp for v in f.verts]) if len(comps) > 2 else None
        hx = float(np.ptp(pts[:, 0])) / 2 if pts is not None else 0.011
        hz = float(np.ptp(pts[:, 2])) / 2 if pts is not None else 0.006
        # Skin faces that cover the eyeball (decimated lid edges) also show the eye.
        for f in bm.faces:
            fc = f.calc_center_median()
            if f not in faces and abs(fc.x - c.x) < hx * 0.85 and abs(fc.z - c.z) < hz * 0.7 and fc.y > c.y - 0.003:
                faces.add(f)
        for f in faces:
            f.material_index = 1
            for loop in f.loops:
                co = loop.vert.co
                loop[uv].uv = (0.5 + (co.x - c.x) * side / (2 * half), 0.5 + (co.z - c.z) / (2 * half))
    bm.to_mesh(obj.data)
    bm.free()
    r = (sum(radius) / len(radius)) if radius else 0.004
    # Paint the eye image in eye-local metres.
    lin = (np.arange(px) + 0.5) / px
    lx = (lin[None, :] - 0.5) * 2 * half
    lz = (lin[:, None] - 0.5) * 2 * half
    lx, lz = np.broadcast_arrays(lx, lz)
    d = np.hypot(lx, lz) / r
    col = np.broadcast_to(srgb("#eee7dd"), (px, px, 3)).copy()
    # Upper lid shadow over the top of the eye, darker corners: softer, less staring.
    col *= np.clip(1 - 0.3 * np.clip(np.abs(lx) / half - 0.35, 0, 1) - 0.55 * np.clip((lz + r * 0.2) / (half * 0.35), 0, 1), 0.35, 1)[..., None]
    iris_c = srgb(params["iris"])
    grad = np.clip(d, 0, 1)[..., None]
    iris_col = iris_c * (1.2 - 0.5 * grad)
    iris_col = np.where((d > 0.82)[..., None], iris_c * 0.45, iris_col)
    iris_col *= (1 - 0.5 * np.clip((lz + r * 0.1) / r, 0, 1))[..., None]
    col = np.where((d < 1)[..., None], iris_col, col)
    col = np.where((d < 0.42)[..., None], srgb("#120e10"), col)
    hl = np.hypot(lx + r * 0.3, lz - r * 0.38) < r * 0.2
    col[hl] = srgb("#fbf8f2")
    rgba = np.ones((px, px, 4), dtype=np.float32)
    rgba[..., :3] = col
    img = bpy.data.images.new(prefix + "_eye_basecolor", px, px, alpha=False)
    img.colorspace_settings.name = "sRGB"
    img.pixels[:] = rgba.ravel()
    img.filepath_raw = os.path.join(out_dir, "Textures", img.name + ".png")
    os.makedirs(os.path.dirname(img.filepath_raw), exist_ok=True)
    img.file_format = "PNG"
    img.save()
    img.pack()
    mat = bpy.data.materials.new(prefix + "_eye")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    bsdf.inputs["Roughness"].default_value = 0.25
    while len(obj.data.materials) > 1:
        obj.data.materials.pop()
    obj.data.materials.append(mat)
    return mat


def classify(obj):
    """Region code per vertex and per-eye data (iris centre, iris radius, sclera half sizes)."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    parts, eyes = eye_islands(bm)
    code = np.zeros(len(bm.verts), dtype=np.float32)
    data = []
    for entry in eyes.values():
        for v in entry["iris"][1]:
            code[v.index] = REGION_IRIS
        if "pupil" in entry:
            for v in entry["pupil"][1]:
                code[v.index] = REGION_PUPIL
        size = (0.012, 0.007)
        if entry["sclera_parts"]:
            pts = []
            for _, verts, _ in entry["sclera_parts"]:
                for v in verts:
                    code[v.index] = REGION_SCLERA
                    pts.append(v.co[:])
            pts = np.array(pts)
            size = (float(np.ptp(pts[:, 0])) / 2, float(np.ptp(pts[:, 2])) / 2)
        for _, verts, _ in entry["lids"]:
            for v in verts:
                code[v.index] = REGION_LID
        iris_pts = np.array([v.co[:] for v in entry["iris"][1]])
        radius = float(np.linalg.norm(iris_pts - entry["iris"][2], axis=1).max())
        data.append((Vector(entry["iris"][2]), radius, size))
    eye_ids = {id(e["iris"][0]) for e in eyes.values()}
    main = max(parts, key=len)
    zs = [v.co.z for f in main for v in f.verts]
    top, bottom = max(zs), min(zs)
    eye_z = np.mean([d[0].z for d in data]) if data else top
    for comp in parts:
        verts = {v for f in comp for v in f.verts}
        if comp is main or any(code[v.index] for v in verts):
            continue
        c = np.array([v.co[:] for v in verts]).mean(0)
        if c[1] > 0.03 and abs(c[0]) < 0.03 and c[2] < eye_z - 0.01:
            region = REGION_NOSTRIL if len(comp) < 20 else REGION_LIPS
            for v in verts:
                code[v.index] = region
    bm.free()
    return code, data


def bake_maps(obj, size):
    """Float maps (H, W, 4): position (encoded), normal (encoded), region code."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 1
    copy = obj.copy()
    copy.data = obj.data.copy()
    for mod in list(copy.modifiers):
        copy.modifiers.remove(mod)
    scene.collection.objects.link(copy)
    code, eyes = classify(copy)
    attr = copy.data.color_attributes.new("region", "FLOAT_COLOR", "POINT")
    for i, c in enumerate(code):
        attr.data[i].color = (c, c, c, 1)
    # Faces on the eye material use their own UVs; keep them out of the atlas bake.
    bm = bmesh.new()
    bm.from_mesh(copy.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index > 0], context="FACES")
    bm.to_mesh(copy.data)
    bm.free()
    results = {}
    for name in ("position", "normal", "region"):
        img = bpy.data.images.new("bake_" + name, size, size, alpha=True, float_buffer=True)
        img.colorspace_settings.name = "Non-Color"
        img.generated_color = (0, 0, 0, 0)
        mat = bpy.data.materials.new("bake_" + name)
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        em = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(em.outputs[0], out.inputs[0])
        if name == "region":
            src = nt.nodes.new("ShaderNodeAttribute")
            src.attribute_name = "region"
            nt.links.new(src.outputs["Color"], em.inputs["Color"])
        else:
            geo = nt.nodes.new("ShaderNodeNewGeometry")
            vm = nt.nodes.new("ShaderNodeVectorMath")
            vm.operation = "MULTIPLY_ADD"
            if name == "position":
                vm.inputs[1].default_value = (1 / SPAN,) * 3
                vm.inputs[2].default_value = tuple(-LO / SPAN)
                nt.links.new(geo.outputs["Position"], vm.inputs[0])
            else:
                vm.inputs[1].default_value = (0.5,) * 3
                vm.inputs[2].default_value = (0.5,) * 3
                nt.links.new(geo.outputs["Normal"], vm.inputs[0])
            nt.links.new(vm.outputs[0], em.inputs["Color"])
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = img
        nt.nodes.active = tex
        copy.data.materials.clear()
        copy.data.materials.append(mat)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        copy.select_set(True)
        bpy.context.view_layer.objects.active = copy
        bpy.ops.object.bake(type="EMIT", margin=3, use_clear=False)
        px = np.array(img.pixels[:], dtype=np.float32).reshape(size, size, 4)
        results[name] = px
        bpy.data.images.remove(img)
        bpy.data.materials.remove(mat)
    bpy.data.objects.remove(copy, do_unlink=True)
    return results, eyes


def stroke(pos, path, half_width):
    """Distance field 0..1 coverage of a polyline `path` [(x, z)] on the face front
    (projected along Y), with a per-point half width."""
    cover = np.zeros(pos.shape[:-1], dtype=np.float32)
    px, pz = pos[..., 0], pos[..., 2]
    for (a, wa), (b, wb) in zip(path, path[1:]):
        ax, az = a
        bx, bz = b
        dx, dz = bx - ax, bz - az
        t = np.clip(((px - ax) * dx + (pz - az) * dz) / (dx * dx + dz * dz), 0, 1)
        d = np.hypot(px - (ax + t * dx), pz - (az + t * dz))
        w = wa + (wb - wa) * t
        cover = np.maximum(cover, np.clip((w - d) / (w * 0.45 + 1e-5), 0, 1))
    return cover


def paint_head(head, out_dir, prefix, params, size=1024):
    """Repaint the head texels of the skin atlas. Returns (new skin material, info).
    params: skin, blush, blush_amount, lips, brow, iris (hex colours), age (0..1),
    keep_shading (0..1), brow_weight (0.6..1.4).
    Optional (defaults give the original female look): brow_arch (1 = arched, 0 = straight),
    liner (0..1 strength), lashes (outer flick on/off), lip_strength (0..1),
    stubble (0..1) with stubble_colour (hex): shaved beard shadow on the jaw, chin and upper lip."""
    maps, eyes = bake_maps(head, size)
    pos = maps["position"][..., :3] * SPAN + LO
    mask = maps["position"][..., :3].sum(-1) > 1e-4
    nrm = maps["normal"][..., :3] * 2 - 1
    region = maps["region"][..., 0]

    def is_region(code):
        return mask & (np.abs(region - code) < 0.06)

    sclera, iris, pupil, lid = (is_region(c) for c in (REGION_SCLERA, REGION_IRIS, REGION_PUPIL, REGION_LID))
    lips, nostril = is_region(REGION_LIPS), is_region(REGION_NOSTRIL)
    skin = mask & ~(sclera | iris | pupil)

    mat = head.data.materials[0].copy()
    mat.name = prefix + "_skin"
    nodes = mat.node_tree.nodes
    base_node = next(n for n in nodes if n.type == "TEX_IMAGE"
                     and any(l.to_socket.name == "Base Color" for l in n.outputs["Color"].links))
    normal_node = next((n for n in nodes if n.type == "TEX_IMAGE" and n is not base_node
                        and any(l.to_node.type == "NORMAL_MAP" for l in n.outputs["Color"].links)), None)
    src = base_node.image
    w, h = src.size
    if (w, h) != (size, size):
        raise ValueError("atlas size %s does not match bake size %d" % ((w, h), size))
    old = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    lum = old[..., :3] @ np.array([0.299, 0.587, 0.114], dtype=np.float32)
    ref = np.median(lum[skin]) if skin.any() else 0.5
    shade = np.clip(lum / max(ref, 1e-3), 0.7, 1.15)

    p = params
    x, y, z = pos[..., 0], pos[..., 1], pos[..., 2]
    colour = np.broadcast_to(srgb(p["skin"]), (h, w, 3)).copy()
    ex = float(np.mean([abs(c.x) for c, _, _ in eyes])) if eyes else 0.03
    ez = float(np.mean([c.z for c, _, _ in eyes])) if eyes else float(z[mask].mean())
    sx = float(np.mean([half[0] for _, _, half in eyes])) if eyes else 0.011
    front = np.clip((nrm[..., 1] - 0.1) / 0.5, 0, 1)

    def gauss(cx, cz, gx, gz):
        return np.exp(-(((x - cx) / gx) ** 2 + ((z - cz) / gz) ** 2))

    # Soft colour: blush on the cheeks, a touch on the nose tip, darker eye sockets.
    warm = (gauss(ex + 0.004, ez - 0.026, 0.02, 0.014) + gauss(-ex - 0.004, ez - 0.026, 0.02, 0.014)) * front
    warm += 0.4 * gauss(0, ez - 0.03, 0.008, 0.008) * front
    a = np.clip(warm * p["blush_amount"], 0, 1)[..., None]
    colour = colour * (1 - a) + srgb(p["blush"]) * a
    socket = (gauss(ex, ez + 0.003, 0.018, 0.011) + gauss(-ex, ez + 0.003, 0.018, 0.011)) * front
    colour *= (1 - 0.08 * socket)[..., None]
    if lips.any():
        lc = pos[lips].mean(0)
        shape = np.clip(1.25 - np.sqrt(((x - lc[0]) / 0.0165) ** 2 + ((z - lc[2]) / 0.0068) ** 2), 0, 1) * front
        ls = p.get("lip_strength", 1.0)
        a = np.clip(shape * 1.6, 0, 0.85 * ls)[..., None]
        colour = colour * (1 - a) + srgb(p["lips"]) * a
        colour[lips] = colour[lips] * (1 - ls) + srgb(p["lips"]) * 0.8 * ls
    colour[nostril] *= 0.5

    # Beard shadow: jaw, chin and upper lip, speckled, fading at the cheeks, ears and neck.
    if p.get("stubble", 0) > 0:
        # Upper edge follows the jaw: high round the mouth, lower toward the ears.
        edge = ez - 0.05 - 0.012 * np.clip(np.abs(x) / 0.06, 0, 1)
        lower = np.clip((edge - z) / 0.016, 0, 1) * np.clip((z - (ez - 0.112)) / 0.014, 0, 1)
        lip_top = gauss(0, ez - 0.047, 0.016, 0.006) * front
        side = np.clip((nrm[..., 1] + 0.35) / 0.5, 0, 1)
        speck = np.random.default_rng(3).uniform(0.55, 1.0, x.shape).astype(np.float32)
        beard = np.clip(np.maximum(lower * side, lip_top), 0, 1) * speck * skin * ~lips
        a = (beard * 0.3 * p["stubble"])[..., None]
        colour = colour * (1 - a) + srgb(p.get("stubble_colour", "#4a3a32")) * a

    # Age lines (faint): crow's feet and smile folds.
    if p.get("age", 0) > 0:
        lines = np.zeros_like(x)
        for sd in (1, -1):
            for k in range(3):
                ang = -0.4 + 0.4 * k
                a0 = (sd * (ex + sx + 0.003), ez)
                b0 = (sd * (ex + sx + 0.014), ez + 0.011 * math.sin(ang))
                lines = np.maximum(lines, stroke(pos, [(a0, 0.0006), (b0, 0.0003)], 0.0006))
            lines = np.maximum(lines, stroke(pos, [((sd * 0.016, ez - 0.033), 0.0008), ((sd * 0.021, ez - 0.054), 0.0005)], 0.0008))
        colour *= (1 - 0.2 * p["age"] * lines * front * skin)[..., None]

    # Brows: tapered arcs above each eye.
    bw = p.get("brow_weight", 1.0)
    brows = np.zeros_like(x)
    arch = p.get("brow_arch", 1.0)
    for sd in (1, -1):
        def hz(dz):  # height above the eye, flattened toward 0.0165 for straight brows
            return ez + 0.0165 + (dz - 0.0165) * arch
        path = [((sd * (ex - sx * 1.1), hz(0.015)), 0.0028 * bw), ((sd * (ex - sx * 0.1), hz(0.019)), 0.0026 * bw),
                ((sd * (ex + sx * 0.9), hz(0.0175)), 0.0019 * bw), ((sd * (ex + sx * 1.5), hz(0.012)), 0.0008 * bw)]
        brows = np.maximum(brows, stroke(pos, path, 0.003))
    brows *= front * skin
    a = (brows * 0.9)[..., None]
    colour = colour * (1 - a) + srgb(p["brow"]) * a

    # Lids: liner along the edge that meets the eye, heavier on the upper lid; lashes flick outward.
    liner = np.zeros_like(x)
    for c, r, (hx, hz) in eyes:
        dx, dz = (x - c.x) / (hx * 1.02), (z - c.z) / (hz * 1.05)
        ell = np.sqrt(dx * dx + dz * dz)
        rim = np.clip(1 - np.abs(ell - 1.05) / 0.3, 0, 1)
        upper = np.clip((z - c.z) / (hz * 0.4), 0, 1)
        liner = np.maximum(liner, rim * (0.25 + 0.75 * upper))
        sd = math.copysign(1, c.x)
        if not p.get("lashes", True):
            continue
        flick = stroke(pos, [((c.x + sd * hx * 0.85, c.z + hz * 0.45), 0.0009),
                             ((c.x + sd * (hx + 0.004), c.z + hz * 0.9), 0.0003)], 0.001)
        liner = np.maximum(liner, flick)
    liner *= (lid | skin) * front
    a = (liner * 0.85 * p.get("liner", 1.0))[..., None]
    colour = colour * (1 - a) + srgb("#2b1e1b") * a

    k = p.get("keep_shading", 0.3)
    colour[skin] = colour[skin] * ((1 - k) + k * shade[skin][..., None])
    new = old.copy()
    new[mask, :3] = np.clip(colour[mask], 0, 1)
    img = bpy.data.images.new(prefix + "_skin_basecolor", w, h, alpha=True)
    img.colorspace_settings.name = "sRGB"
    img.pixels[:] = new.ravel()
    img.filepath_raw = os.path.join(out_dir, "Textures", img.name + ".png")
    os.makedirs(os.path.dirname(img.filepath_raw), exist_ok=True)
    img.file_format = "PNG"
    img.save()
    img.pack()
    base_node.image = img

    # Calm the baked normal detail on the face (it read as blotches on a small face).
    if normal_node is not None:
        npx = np.array(normal_node.image.pixels[:], dtype=np.float32).reshape(h, w, 4)
        flat = np.array([0.5, 0.5, 1.0], dtype=np.float32)
        npx[mask, :3] = npx[mask, :3] * 0.35 + flat * 0.65
        nimg = bpy.data.images.new(prefix + "_skin_normal", w, h, alpha=True)
        nimg.colorspace_settings.name = "Non-Color"
        nimg.pixels[:] = npx.ravel()
        nimg.filepath_raw = os.path.join(out_dir, "Textures", nimg.name + ".png")
        nimg.file_format = "PNG"
        nimg.save()
        nimg.pack()
        normal_node.image = nimg
    return mat, {"eyes": [[round(v, 4) for v in c] + [round(r, 4)] for c, r, _ in eyes],
                 "head_texels": int(mask.sum())}
