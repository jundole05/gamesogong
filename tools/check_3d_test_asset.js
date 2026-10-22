// Read-only GLB contract audit. This does not execute the C++ loader or render a frame.
'use strict';
const fs = require('node:fs');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const path = require('node:path');

const filename = process.argv[2] ?? path.join(__dirname, '../Resources/Characters/Human/Animations/Locomotion_v001/hum_adult_walk_run_test_v001.glb');
const file = fs.readFileSync(filename);
assert.equal(file.readUInt32LE(0), 0x46546c67);
assert.equal(file.readUInt32LE(4), 2);
assert.equal(file.readUInt32LE(8), file.length);
let json, bin;
for (let at = 12; at < file.length;) {
    const size = file.readUInt32LE(at), type = file.readUInt32LE(at + 4);
    assert(at + 8 + size <= file.length);
    if (type === 0x4e4f534a) json = JSON.parse(file.subarray(at + 8, at + 8 + size).toString('utf8'));
    if (type === 0x004e4942) bin = file.subarray(at + 8, at + 8 + size);
    at += 8 + size;
}
assert(json && bin);
assert.equal(json.buffers.length, 1);
assert(!json.buffers[0].uri && !json.images?.length && !json.extensionsRequired?.length);
assert.equal(json.skins.length, 1);
assert.equal(json.skins[0].joints.length, 49);
assert.equal(json.meshes.length, 3);

const dimensions = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16};
const readers = {
    5120: [1, 'readInt8', 127], 5121: [1, 'readUInt8', 255], 5122: [2, 'readInt16LE', 32767],
    5123: [2, 'readUInt16LE', 65535], 5125: [4, 'readUInt32LE', 4294967295], 5126: [4, 'readFloatLE', 1]
};
function read(index) {
    const a = json.accessors[index], view = json.bufferViews[a.bufferView];
    assert(!a.sparse && view.buffer === 0);
    const [size, method, divisor] = readers[a.componentType], count = dimensions[a.type];
    assert(size && count);
    const stride = view.byteStride ?? count * size;
    assert(stride >= count * size);
    return Array.from({length: a.count}, (_, i) => Array.from({length: count}, (_, k) => {
        const offset = (a.byteOffset ?? 0) + i * stride + k * size;
        assert(offset + size <= view.byteLength);
        let value = bin[method]((view.byteOffset ?? 0) + offset);
        if (a.normalized && a.componentType !== 5126) value = Math.max(-1, value / divisor);
        assert(Number.isFinite(value));
        return value;
    }));
}
const identity = () => [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
function multiply(a, b) {
    const m = Array(16).fill(0);
    for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) for (let k = 0; k < 4; k++) m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
    return m;
}
function transform(m, p) {
    return [0, 1, 2].map(r => m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r]);
}
function trs(t, q, s) {
    const length = Math.hypot(...q);
    const [x, y, z, w] = q.map(v => v / length);
    return [(1-2*y*y-2*z*z)*s[0], (2*x*y+2*z*w)*s[0], (2*x*z-2*y*w)*s[0], 0,
        (2*x*y-2*z*w)*s[1], (1-2*x*x-2*z*z)*s[1], (2*y*z+2*x*w)*s[1], 0,
        (2*x*z+2*y*w)*s[2], (2*y*z-2*x*w)*s[2], (1-2*x*x-2*y*y)*s[2], 0, ...t, 1];
}
function slerp(a, b, t) {
    a = a.map(v => v / Math.hypot(...a)); b = b.map(v => v / Math.hypot(...b));
    let dot = a.reduce((s, v, i) => s + v * b[i], 0), u = 1 - t, v = t;
    if (dot < 0) { b = b.map(x => -x); dot = -dot; }
    if (dot < 0.9995) {
        const angle = Math.acos(Math.min(1, dot));
        u = Math.sin((1-t)*angle) / Math.sin(angle); v = Math.sin(t*angle) / Math.sin(angle);
    }
    const q = a.map((x, i) => x*u + b[i]*v), length = Math.hypot(...q);
    return q.map(x => x / length);
}
const parents = json.nodes.map(() => -1);
json.nodes.forEach((n, i) => (n.children ?? []).forEach(c => { assert.equal(parents[c], -1); parents[c] = i; }));
const bind = json.nodes.map(n => ({translation: n.translation ?? [0,0,0], rotation: n.rotation ?? [0,0,0,1], scale: n.scale ?? [1,1,1]}));
const decoded = json.animations.map(animation => ({name: animation.name, tracks: animation.channels.map(channel => {
    const sampler = animation.samplers[channel.sampler];
    assert(['LINEAR', 'STEP'].includes(sampler.interpolation ?? 'LINEAR'));
    assert(['translation', 'rotation', 'scale'].includes(channel.target.path));
    assert(!json.nodes[channel.target.node].matrix);
    const times = read(sampler.input).map(x => x[0]), values = read(sampler.output);
    assert.equal(times.length, values.length);
    assert(times.every((x, i) => x >= 0 && (i === 0 || x > times[i-1])));
    if (sampler.interpolation === 'STEP') assert(values.every(v => v.every((x,k) => Math.abs(x-values[0][k]) < 1e-6)));
    return {node: channel.target.node, path: channel.target.path, interpolation: sampler.interpolation ?? 'LINEAR', times, values};
})}));
function pose(clip, time) {
    const local = bind.map(t => ({...t}));
    if (clip) for (const track of clip.tracks) {
        let a = 0; while (a+1 < track.times.length && track.times[a+1] <= time) a++;
        const b = Math.min(a+1, track.times.length-1);
        const t = a === b || track.interpolation === 'STEP' ? 0 : Math.max(0, Math.min(1, (time-track.times[a])/(track.times[b]-track.times[a])));
        local[track.node][track.path] = track.path === 'rotation' ? slerp(track.values[a], track.values[b], t) :
            track.values[a].map((v,k) => v*(1-t)+track.values[b][k]*t);
    }
    const global = [], visiting = new Set();
    function visit(i) {
        if (global[i]) return global[i];
        assert(!visiting.has(i)); visiting.add(i);
        const t = local[i], m = json.nodes[i].matrix ?? trs(t.translation, t.rotation, t.scale);
        global[i] = parents[i] < 0 ? m : multiply(visit(parents[i]), m);
        visiting.delete(i); return global[i];
    }
    json.nodes.forEach((_, i) => visit(i)); return global;
}
const primitives = [];
json.nodes.forEach((node, index) => {
    if (node.mesh === undefined) return;
    assert.equal(node.skin, 0);
    for (const p of json.meshes[node.mesh].primitives) {
        assert.equal(p.mode ?? 4, 4);
        const positions = read(p.attributes.POSITION), normals = read(p.attributes.NORMAL);
        const joints = read(p.attributes.JOINTS_0), weights = read(p.attributes.WEIGHTS_0), indices = read(p.indices);
        assert.equal(positions.length, normals.length); assert.equal(joints.length, weights.length);
        assert.equal(positions.length, joints.length); assert.equal(indices.length % 3, 0);
        assert(indices.every(i => i[0] < positions.length));
        joints.forEach((j, i) => { assert(j.every(k => k >= 0 && k < 49)); assert(Math.abs(weights[i].reduce((a,b) => a+b,0)-1) < 1e-5); });
        primitives.push({node: index, positions, joints, weights, triangles: indices.length/3});
    }
});
assert.equal(primitives.length, 6);
const triangles = primitives.reduce((n, p) => n + p.triangles, 0); assert.equal(triangles, 11980);
const skin = json.skins[0], inverseBind = read(skin.inverseBindMatrices), rest = pose(null, 0);
let bindError = 0;
function bounds(global, checkBind = false) {
    const palette = skin.joints.map((joint, i) => multiply(global[joint], inverseBind[i]));
    let low = [Infinity, Infinity, Infinity], high = [-Infinity, -Infinity, -Infinity], lowest;
    for (const primitive of primitives) primitive.positions.forEach((p, i) => {
        const v = [0,0,0];
        primitive.joints[i].forEach((j,k) => {
            const transformed = transform(palette[j], p);
            for (let axis=0; axis<3; axis++) v[axis] += transformed[axis]*primitive.weights[i][k];
        });
        if (v[1] < low[1]) lowest = {mesh_node: json.nodes[primitive.node].name, vertex_index: i,
            dominant_joints: primitive.joints[i].map((j,k) => ({joint: json.nodes[skin.joints[j]].name,
                weight: primitive.weights[i][k]})).filter(x => x.weight > 0.01)};
        const expected = checkBind ? transform(global[primitive.node], p) : null;
        for (let axis=0; axis<3; axis++) {
            low[axis] = Math.min(low[axis], v[axis]); high[axis] = Math.max(high[axis], v[axis]);
            if (expected) bindError = Math.max(bindError, Math.abs(expected[axis]-v[axis]));
        }
    });
    return {low, high, lowest};
}
const restBounds = bounds(rest, true);
assert(bindError < 1e-4); assert(Math.abs(restBounds.high[1] - restBounds.low[1] - 1.75) < 0.01);
const clips = decoded.map(clip => {
    const startTime = Math.min(...clip.tracks.map(t => t.times[0]));
    const endTime = Math.max(...clip.tracks.map(t => t.times.at(-1)));
    const duration = endTime - startTime;
    const expected = clip.name === 'hum_walk_fwd' ? 1 : clip.name === 'hum_run_fwd' ? 2/3 : null;
    assert(expected && Math.abs(duration - expected) < 1e-5);
    const start = pose(clip, startTime), end = pose(clip, endTime);
    let loopError = 0;
    start.forEach((m,i) => m.forEach((v,k) => { loopError = Math.max(loopError, Math.abs(v-end[i][k])); }));
    assert(loopError < 1e-4);
    let minY = Infinity, minAt, lowest;
    for (let sample = 0; sample <= Math.round(duration*60); sample++) {
        const sampled = bounds(pose(clip, startTime+sample/60));
        if (sampled.low[1] < minY) { minY = sampled.low[1]; minAt = sample/60; lowest = sampled.lowest; }
    }
    return {name: clip.name, glb_start_seconds: startTime, glb_end_seconds: endTime,
        duration_seconds: duration, loop_matrix_error: loopError, min_surface_y_m_at_60hz: minY,
        min_relative_time_seconds: minAt, min_glb_time_seconds: startTime+minAt, min_blender_frame_30fps: 1+minAt*30,
        lowest_vertex: lowest};
});
console.log(JSON.stringify({asset_sha256: crypto.createHash('sha256').update(file).digest('hex'), nodes: json.nodes.length,
    joints: 49, primitives: primitives.length, triangles, bind_position_error_m: bindError, bind_bounds: restBounds, clips,
    note: 'Read-only GLB audit; C++ build, GPU skinning and visual QC are not verified.'}, null, 2));
