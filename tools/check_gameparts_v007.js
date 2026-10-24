// Read-only input-contract/static-wiring audit. Not a C++ build, GPU test or benchmark.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const zlib = require('node:zlib');
const root = path.resolve(__dirname, '..');
const files = [
    ['worn_v007', 'GameParts_v007/Exports/hum_adult_game_worn_test_v007.glb', 440720, 740971, 24],
    ['body_v007', 'GameParts_v007/Exports/hum_adult_game_body_test_v007.glb', 537174, 1020964, 12],
    ['worn_v006', 'GameParts_v006/Exports/hum_adult_game_hands_test_v006.glb', 986495, 1842253, 21]
];
const dims = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16};
const formats = {5121: [1, 'readUInt8', 255], 5123: [2, 'readUInt16LE', 65535],
                 5125: [4, 'readUInt32LE', 4294967295], 5126: [4, 'readFloatLE', 1]};
const sha = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const contracts = [];
for (const [id, relative, expectedVertices, expectedTriangles, expectedImages] of files) {
    const data = fs.readFileSync(path.join(root, 'Resources/Characters/Human', relative));
    assert.equal(data.readUInt32LE(0), 0x46546c67);
    assert.equal(data.readUInt32LE(4), 2);
    assert.equal(data.readUInt32LE(8), data.length);
    let gltf, binary;
    for (let at = 12; at < data.length;) {
        const length = data.readUInt32LE(at), type = data.readUInt32LE(at+4);
        assert(at+8+length <= data.length);
        if (type === 0x4e4f534a) gltf = JSON.parse(data.subarray(at+8, at+8+length));
        if (type === 0x004e4942) binary = data.subarray(at+8, at+8+length);
        at += length+8;
    }
    assert(gltf && binary && !gltf.extensionsRequired?.length);
    assert.equal(gltf.buffers.length, 1);
    assert(!gltf.buffers[0].uri);
    assert.equal(gltf.skins.length, 1);
    assert.equal(gltf.skins[0].joints.length, 49);
    function accessor(index) {
        const a = gltf.accessors[index], view = gltf.bufferViews[a.bufferView];
        assert(!a.sparse && view.buffer === 0);
        const [size, method, divisor] = formats[a.componentType], components = dims[a.type];
        const stride = view.byteStride ?? size*components, start = a.byteOffset ?? 0;
        assert(stride >= size*components && start+(a.count-1)*stride+size*components <= view.byteLength);
        return {count: a.count, components, get(i, k=0) {
            const value = binary[method]((view.byteOffset ?? 0)+start+i*stride+k*size);
            assert(Number.isFinite(value));
            return a.normalized ? value/divisor : value;
        }};
    }
    const skin = gltf.skins[0], bind = accessor(skin.inverseBindMatrices);
    assert.equal(bind.count, 49);
    for (let i=0; i<bind.count; i++) for (let k=0; k<16; k++) bind.get(i,k);
    const joints = new Set(skin.joints.map(i => gltf.nodes[i].name));
    assert.equal(joints.size, 49);
    let vertices=0, triangles=0, primitives=0, maxWeightError=0;
    const indexTypes = new Set();
    for (const node of gltf.nodes.filter(n => n.mesh !== undefined)) {
        assert.equal(node.skin, 0);
        for (const p of gltf.meshes[node.mesh].primitives) {
            assert.equal(p.mode ?? 4, 4);
            const attrs = p.attributes, pos = accessor(attrs.POSITION), normal = accessor(attrs.NORMAL);
            const weights = accessor(attrs.WEIGHTS_0), joint = accessor(attrs.JOINTS_0), indices = accessor(p.indices);
            assert.equal(pos.count, normal.count); assert.equal(pos.count, joint.count); assert.equal(pos.count, weights.count);
            const used = new Uint8Array(pos.count);
            for (let i=0; i<indices.count; i++) { const v=indices.get(i); assert(v < pos.count); used[v]=1; }
            assert(used.every(v=>v===1));
            for (let i=0; i<pos.count; i++) {
                let sum=0;
                for (let k=0; k<3; k++) { pos.get(i,k); normal.get(i,k); }
                for (let k=0; k<4; k++) { assert(joint.get(i,k)<49); const w=weights.get(i,k); assert(w>=0); sum+=w; }
                maxWeightError=Math.max(maxWeightError,Math.abs(sum-1));
            }
            const material=gltf.materials[p.material], pbr=material.pbrMetallicRoughness ?? {};
            assert.equal(material.alphaMode ?? 'OPAQUE','OPAQUE');
            for (const view of [pbr.baseColorTexture,pbr.metallicRoughnessTexture,material.normalTexture].filter(Boolean)) {
                assert.equal(view.texCoord ?? 0,0); assert(!view.extensions);
                assert(attrs.TEXCOORD_0!==undefined && gltf.textures[view.index]);
            }
            if (material.normalTexture) assert(attrs.TANGENT!==undefined);
            for (const attribute of ['TEXCOORD_0','TANGENT'].filter(a=>attrs[a]!==undefined)) {
                const decoded=accessor(attrs[attribute]); assert.equal(decoded.count,pos.count);
                for(let i=0;i<decoded.count;i++) for(let k=0;k<decoded.components;k++) decoded.get(i,k);
            }
            vertices+=pos.count; triangles+=indices.count/3; primitives++;
            indexTypes.add(gltf.accessors[p.indices].componentType);
        }
    }
    assert.equal(vertices,expectedVertices); assert.equal(triangles,expectedTriangles); assert(maxWeightError<1e-6);
    assert.equal(gltf.images.length,expectedImages);
    const images=gltf.images.map(image=>{
        assert.equal(image.mimeType,'image/png'); assert(!image.uri);
        const view=gltf.bufferViews[image.bufferView], png=binary.subarray(view.byteOffset,view.byteOffset+view.byteLength);
        assert.equal(png.subarray(0,8).toString('hex'),'89504e470d0a1a0a');
        const width=png.readUInt32BE(16),height=png.readUInt32BE(20),depth=png[24],type=png[25];
        assert(width>0 && width<=8192 && height>0 && height<=8192 && depth===8 && png[28]===0);
        const channels=({0:1,2:3,4:2,6:4})[type]; assert(channels);
        const compressed=[];
        for(let at=8;at<png.length;) {
            const size=png.readUInt32BE(at),tag=png.toString('ascii',at+4,at+8);
            assert(at+12+size<=png.length);
            if(tag==='IDAT') compressed.push(png.subarray(at+8,at+8+size));
            at+=size+12;
        }
        const decoded=zlib.inflateSync(Buffer.concat(compressed),{maxOutputLength:height*(1+width*channels)});
        assert.equal(decoded.length,height*(1+width*channels));
        return {name:image.name,width,height,sha256:sha(png)};
    });
    for (const texture of gltf.textures) assert(images[texture.source]);
    const clips=[];
    const tracks=new Map();
    for(const clip of gltf.animations) {
        const expected={hum_idle_relaxed:3,hum_walk_fwd:1,hum_run_fwd:2/3}[clip.name]; assert(expected);
        let first=Infinity,end=0;
        for(const channel of clip.channels) {
            const sampler=clip.samplers[channel.sampler], times=accessor(sampler.input), values=accessor(sampler.output);
            assert(['LINEAR','STEP'].includes(sampler.interpolation ?? 'LINEAR'));
            first=Math.min(first,times.get(0)); end=Math.max(end,times.get(times.count-1));
            const sequence=[];
            for(let i=0;i<times.count;i++) {
                assert(i===0 || times.get(i)>times.get(i-1)); sequence.push(times.get(i));
                for(let k=0;k<values.components;k++) sequence.push(values.get(i,k));
            }
            const name=gltf.nodes[channel.target.node].name;
            if(joints.has(name)) tracks.set(`${clip.name}/${name}/${channel.target.path}`,sequence);
        }
        assert.equal(first,0); assert(Math.abs(end-expected)<1e-6);
        clips.push({name:clip.name,start_seconds:first,duration_seconds:end});
    }
    assert.equal(clips.length,3);
    contracts.push({id,sha256:sha(data),bytes:data.length,vertices,triangles,primitives,images:images.length,index_types:[...indexTypes],max_weight_error:maxWeightError,clips,tracks,imageDetails:images});
}
const reference=contracts[2];
for(const asset of contracts.slice(0,2)) {
    let delta=0;
    for(const [key,sequence] of reference.tracks) {
        const other=asset.tracks.get(key); assert(other); assert.equal(sequence.length,other.length);
        sequence.forEach((v,i)=>{delta=Math.max(delta,Math.abs(v-other[i]));});
    }
    assert(delta<1e-5); asset.max_clip_sample_delta_vs_v006=delta;
    const oldImages=new Map(reference.imageDetails.map(i=>[i.name,i.sha256]));
    for(const image of asset.imageDetails) if(oldImages.has(image.name)) assert.equal(image.sha256,oldImages.get(image.name));
}
const shaders=fs.readFileSync(path.join(root,'SimpleGame/Test3DShaders.h'),'utf8');
assert(shaders.includes('r *= mr.g') && shaders.includes('m *= mr.b'));
assert(!/mr\.r\b/.test(shaders));
const scene=fs.readFileSync(path.join(root,'SimpleGame/Test3DScene.cpp'),'utf8');
for(const count of [1,10,20,40,100]) assert(scene.includes(`SetCount(${count})`));
assert(scene.includes('gpu_resident_memory_bytes\\":null'));
console.log(JSON.stringify({assets:contracts.map(({tracks,imageDetails,...report})=>report),
    note:'Read-only GLB/static audit. No game build, execution, GPU rendering or performance measurement.'},null,2));
