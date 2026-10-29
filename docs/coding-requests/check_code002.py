"""Read-only manifest/GLB audit and an independent village-layout feasibility fixture.

This is not a game build or execution. The fixture uses unobstructed land outside villages;
actual random maps are checked by ReserveHouse and world_navigation_validation at runtime.
"""
import collections
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
manifest = json.loads((ROOT / globals().get('MANIFEST_RELATIVE', 'Resources/Game/WorldSet_v001/world_set_manifest_v001.json')).read_text(encoding='utf-8'))
reports, texture_hashes = {}, {}
for key, resource in manifest['resources'].items():
    relative = resource['glb']
    assert relative.startswith('Resources/') and '..' not in relative and ':' not in relative
    data = (ROOT / relative).read_bytes()
    assert struct.unpack_from('<III', data) == (0x46546C67, 2, len(data))
    length = struct.unpack_from('<I', data, 12)[0]
    glb = json.loads(data[20:20 + length])
    binary = memoryview(data)[28 + length:]
    assert not glb.get('extensionsRequired')
    def read(index):
        a = glb['accessors'][index]
        assert 'sparse' not in a
        v = glb['bufferViews'][a['bufferView']]
        width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        fmt = '<' + {5121: 'B', 5123: 'H', 5125: 'I', 5126: 'f'}[a['componentType']] * width
        stride = v.get('byteStride', struct.calcsize(fmt))
        offset = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        assert offset + (a['count']-1)*stride + struct.calcsize(fmt) <= len(binary)
        return [struct.unpack_from(fmt, binary, offset+i*stride) for i in range(a['count'])]
    triangles = primitives = 0
    for node in glb['nodes']:
        if 'mesh' not in node:
            continue
        for primitive in glb['meshes'][node['mesh']]['primitives']:
            attrs = primitive['attributes']
            count = glb['accessors'][attrs['POSITION']]['count']
            indices = read(primitive['indices'])
            assert len(indices) % 3 == 0 and max(i[0] for i in indices) < count
            material = glb['materials'][primitive['material']] if 'material' in primitive else {}
            pbr = material.get('pbrMetallicRoughness', {})
            textures = [entry for entry in (pbr.get('baseColorTexture'),
                                            pbr.get('metallicRoughnessTexture'),
                                            material.get('normalTexture')) if entry is not None]
            # Match the runtime loader: untextured PBR meshes do not require tangents.
            if textures:
                assert 'TEXCOORD_0' in attrs
                assert all(texture.get('texCoord', 0) == 0 for texture in textures)
            if 'normalTexture' in material:
                # CODE-018: Asset::Load generates missing tangents from NORMAL/UV0.
                assert 'NORMAL' in attrs and 'TEXCOORD_0' in attrs
            for semantic, kind in [('TEXCOORD_0', 'VEC2'), ('TANGENT', 'VEC4')]:
                if semantic in attrs:
                    attribute = glb['accessors'][attrs[semantic]]
                    assert attribute['type'] == kind and attribute['count'] == count
            if 'skin' in node:
                joints = len(glb['skins'][node['skin']]['joints'])
                assert joints <= 56
                for w, j in zip(read(attrs['WEIGHTS_0']), read(attrs['JOINTS_0'])):
                    assert min(w) >= 0 and abs(sum(w)-1) < .001 and max(j) < joints
            triangles += len(indices)//3
            primitives += 1
    assert (triangles, primitives) == (resource['triangles'], resource['primitives'])
    names = {m.get('name') for m in glb['materials']}
    assert names == {m['name'] for m in resource['materials']}
    for field in ['foliage_material', 'tint_material']:
        if field in resource:
            assert resource[field] in names
    clips = {}
    for clip in glb.get('animations', []):
        times = [t[0] for s in clip['samplers'] for t in read(s['input'])]
        clips[clip['name']] = {'start': min(times), 'duration': max(times)-min(times)}
        declared = next(c['seconds'] for c in resource['clips'] if c['name'] == clip['name'])
        assert abs(max(times)-declared) < .0001
    if key == 'wolf':
        for role, mapping in resource['clip_map'].items():
            assert (mapping if isinstance(mapping, str) else mapping['clip']) in clips
    texture_hashes[key] = set()
    for image in glb.get('images', []):
        view = glb['bufferViews'][image['bufferView']]
        start = view.get('byteOffset', 0)
        png = binary[start:start+view['byteLength']]
        assert png[:8] == b'\x89PNG\r\n\x1a\n'
        texture_hashes[key].add(hashlib.sha256(png).hexdigest())
    reports[key] = {'triangles': triangles, 'primitives': primitives, 'clips': clips,
                    'sha256': hashlib.sha256(data).hexdigest()}
assert texture_hashes['grass_clump'] <= texture_hashes['tree_broadleaf']

source = ROOT / 'SimpleGame'
layout = (source / 'WorldLayout.h').read_text(encoding='utf-8')
centres = [(float(x), float(y)) for x, y in re.findall(r'\{(\d+\.\d+)f, (\d+\.\d+)f\}, 0x', layout)]
assert len(centres) == 5
world = (source / 'FirstLevelWorld.cpp').read_text(encoding='utf-8')
homes = [(float(x), float(y)) for x, y in re.findall(r'residents.emplace_back\([^;]*?Vec2\((\d+\.\d+)f, (\d+\.\d+)f\)', world)]
assert len(homes) == 10
buildings = [(float(x), float(y), name) for x, y, name in re.findall(r'villageBuildings.emplace_back\(ActorKind::Prop, Vec2\((\d+\.\d+)f, (\d+\.\d+)f\), L"([^"]+)"', world)]
assert len(buildings) == 5
for v, (cx, cy) in enumerate(centres):
    for i in range(10 if v == 0 else 0, 19 if v == 0 else 20):
        homes.append((14.5+(i-10)%2*3, 8.5+(i-10)//2*4) if v == 0 else (max(2.5, cx-6+i%5*3), cy-8+i//5*4))
    if v:
        for i, name in enumerate(['공동 회관', '진료소', '교역소', '공방', '여행자 숙소', '창고']):
            buildings.append((cx+(8 if i%2 else -8), cy-8+i//2*8, name))
assert len(homes) == 99 and len(buildings) == 29
protected = homes + [(8.5,18.5),(7.5,16.5),(10.5,18.5),(28.5,18.5),(44.5,18.5)]
protected += [(6.5+x,14.5+y) for x in range(-3,4) for y in range(-2,3)]
W, H = 328, 194
def road(x, y):
    return abs(y-18)<=1 or abs(x-152)<=1 or abs(x-296)<=1 or (x>=140 and abs(y-162)<=1) or any(abs(x+.5-cx)<=3 and abs(y+.5-cy)<=3 for cx,cy in centres)
def connected(blocked):
    start = 18*W+8
    seen = {start}
    queue = collections.deque([start])
    while queue:
        at = queue.popleft()
        for n in (at-1,at+1,at-W,at+W):
            x,y=n%W,n//W
            if 0<x<W-1 and 0<y<H-1 and n not in blocked and n not in seen:
                seen.add(n);queue.append(n)
    return len(seen) == (W-2)*(H-2)-len(blocked)
blocked, placed, fallback = set(), [], []
for ox,oy,name in buildings:
    village = min(range(5), key=lambda v: math.dist((ox,oy),centres[v]))
    large = '빵집' in name or '여행자 숙소' in name
    result = None
    for key in (['cottage_4x6','cottage_4x4'] if large else ['cottage_4x4']):
        bounds = manifest['resources'][key]['bounds_m']
        for radius in range(19):
            for dy in range(-radius,radius+1):
                for dx in range(-radius,radius+1):
                    if max(abs(dx),abs(dy)) != radius:
                        continue
                    cx,cy=ox+dx,oy+dy
                    if math.dist((cx,cy),centres[village]) > 18:
                        continue
                    angle=math.atan2(cx-centres[village][0],cy-centres[village][1])/(math.pi/2)
                    preferred=math.floor(angle+.5) if angle>=0 else math.ceil(angle-.5)
                    for quarter in (preferred,preferred+1):
                        hx,hy=bounds['width_x']/2,bounds['depth_front_back']/2
                        if quarter%2: hx,hy=hy,hx
                        x0,x1=math.floor(cx-hx),math.ceil(cx+hx)-1
                        y0,y1=math.floor(cy-hy),math.ceil(cy+hy)-1
                        if x0<1 or y0<1 or x1>=W-1 or y1>=H-1:
                            continue
                        cells={y*W+x for y in range(y0,y1+1) for x in range(x0,x1+1)}
                        if any(road(c%W,c//W) for c in cells): continue
                        if any(y*W+x in blocked for y in range(y0-1,y1+2) for x in range(x0-1,x1+2)): continue
                        if any(x0-.3<=x<=x1+1.3 and y0-.3<=y<=y1+1.3 for x,y in protected): continue
                        if not connected(blocked|cells): continue
                        result=(cx,cy,key);blocked |= cells;break
                    if result: break
                if result: break
            if result: break
        if result: break
    if result: placed.append(result)
    else: fallback.append(name)
assert len(placed) == 29, fallback
assert connected(blocked)
assert all(int(y)*W+int(x) not in blocked for x,y in homes+centres)
assert not any(road(c%W,c//W) for c in blocked)
# Adversarial proof fixture: a complete wall must be rejected by the same reachability criterion.
assert not connected({y*W+100 for y in range(1,H-1)})
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
project=ET.parse(source/'SimpleGame.vcxproj')
assert project.find('.//m:Target[@Name="CopyWorldSetAssets"]/m:Exec',ns) is not None
print(json.dumps({'assets':reports,'shared_tree_grass_pngs':len(texture_hashes['grass_clump']),
                  'layout_fixture':{'placed':len(placed),'npc_homes_preserved':len(homes),'road_tiles_blocked':0,'connected':True,
                                    'scope':'unobstructed-land fixture, NOT an executed random game map'},
                  'not_run':['C++ build','game','actual generated-map navigation','visual QA','GPU performance']},indent=2))
