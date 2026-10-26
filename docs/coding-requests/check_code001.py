"""Read-only CODE-001 input/project/projection checks. Does not build or run the game."""
import hashlib
import json
import math
from pathlib import Path
import random
import re
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'SimpleGame'
path = ROOT / 'Resources/Characters/Human/GameLODW_v010/Exports/hum_adult_lodw_worn_sword_v010.glb'
data = path.read_bytes()
assert struct.unpack_from('<III', data) == (0x46546C67, 2, len(data))
length, kind = struct.unpack_from('<II', data, 12)
assert kind == 0x4E4F534A
glb = json.loads(data[20:20 + length])
bin_length, bin_kind = struct.unpack_from('<II', data, 20 + length)
assert bin_kind == 0x004E4942
binary = memoryview(data)[28 + length:28 + length + bin_length]
assert not glb.get('extensionsRequired')

def accessor(index):
    a = glb['accessors'][index]
    assert 'sparse' not in a
    v = glb['bufferViews'][a['bufferView']]
    size = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
    fmt = '<' + {5121: 'B', 5123: 'H', 5125: 'I', 5126: 'f'}[a['componentType']] * size
    stride = v.get('byteStride', struct.calcsize(fmt))
    offset = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    assert offset + (a['count'] - 1) * stride + struct.calcsize(fmt) <= len(binary)
    return [struct.unpack_from(fmt, binary, offset + i * stride) for i in range(a['count'])]

assert len(glb['skins']) == 1 and len(glb['skins'][0]['joints']) == 49
nodes = {n.get('name') for n in glb['nodes']}
fingers = {f'{f}_{n:02d}.R' for f in ('index', 'middle', 'ring', 'little', 'thumb') for n in (1, 2)}
assert fingers <= nodes
durations = {}
expected = {'hum_idle_relaxed': 3, 'hum_walk_fwd': 1, 'hum_run_fwd': 2/3,
            'hum_sprint_fwd': 14/30, 'hum_attack_sword': .8, 'hum_dodge': 14/30,
            'hum_hit_react': .6, 'hum_death': 2}
for clip in glb['animations']:
    times = [v[0] for s in clip['samplers'] for v in accessor(s['input'])]
    # v010 includes Blender frame 1 offset; the shared loader samples relative to startTime.
    assert abs(min(times) - 1/30) < 1e-6
    durations[clip['name']] = max(times) - min(times)
    assert abs(durations[clip['name']] - expected[clip['name']]) < 1e-5
assert durations.keys() == expected.keys()
vertices = triangles = primitives = 0
for mesh in glb['meshes']:
    for primitive in mesh['primitives']:
        attrs = primitive['attributes']
        count = glb['accessors'][attrs['POSITION']]['count']
        indices = accessor(primitive['indices'])
        assert len(indices) % 3 == 0 and max(v[0] for v in indices) < count
        if 'WEIGHTS_0' in attrs:
            for weights, joints in zip(accessor(attrs['WEIGHTS_0']), accessor(attrs['JOINTS_0'])):
                assert abs(sum(weights) - 1) < .001 and min(weights) >= 0 and max(joints) < 49
        else:
            assert 'JOINTS_0' not in attrs  # Rigid sword follows its animated parent node.
        assert glb['materials'][primitive['material']]['doubleSided']
        vertices += count
        triangles += len(indices) // 3
        primitives += 1
assert triangles == 31634 and primitives == 7 and len(glb['images']) == 21
for image in glb['images']:
    assert 'uri' not in image and image['mimeType'] == 'image/png'
    view = glb['bufferViews'][image['bufferView']]
    start = view.get('byteOffset', 0)
    assert binary[start:start + 8] == b'\x89PNG\r\n\x1a\n'

# Evaluate the matrix assignments from the actual C++ header, rounding storage to float32.
camera_source = (SOURCE / 'WorldCamera.h').read_text(encoding='utf-8')
assignments = re.findall(r'm\.m\[\d+\]\s*=[^;]+;', camera_source)
def matrix(x, z):
    values = [0.] * 16
    for statement in assignments:
        indices = [int(i) for i in re.findall(r'm\.m\[(\d+)\]', statement)]
        expression = statement.rsplit('=', 1)[1].strip(' ;\n')
        expression = re.sub(r'(?<=[\d.])f\b', '', expression)
        result = eval(expression, {'__builtins__': {}}, {'x': x, 'z': z})
        for index in indices:
            values[index] = struct.unpack('<f', struct.pack('<f', result))[0]
    return values

rng = random.Random(1001)
maximum = 0
for _ in range(1000):
    cx, cz = rng.uniform(0, 400), rng.uniform(0, 400)
    x, z = cx + rng.uniform(-25, 25), cz + rng.uniform(-25, 25)
    m = matrix(cx, cz)
    screen = ((m[0]*x + m[8]*z + m[12] + 1)*640,
              (1 - m[1]*x - m[9]*z - m[13])*360)
    expected_screen = (640 + (x-cx-z+cz)*39, 365 + (x-cx+z-cz)*19.5)
    maximum = max(maximum, math.dist(screen, expected_screen))
    depth = m[2]*x + m[10]*z + m[14]
    assert abs(depth + (screen[1]-365)*.612372436/(19.5*256)) < 1e-6
assert maximum < .01

ns = {'ms': 'http://schemas.microsoft.com/developer/msbuild/2003'}
project = ET.parse(SOURCE / 'SimpleGame.vcxproj')
filters = ET.parse(SOURCE / 'SimpleGame.vcxproj.filters')
compiled = [n.attrib['Include'] for n in project.findall('.//ms:ClCompile[@Include]', ns)]
assert len(compiled) == len(set(compiled))
for name in ('SkinnedAsset', 'SkinnedTextures', 'SkinnedRenderer', 'WorldPlayer'):
    assert f'{name}.cpp' in compiled
    assert filters.find(f'.//ms:ClCompile[@Include="{name}.cpp"]', ns) is not None
assert 'Test3DAsset.cpp' not in compiled and 'Test3DTextures.cpp' not in compiled
for name in compiled:
    assert (SOURCE / name).is_file(), name
for node in project.findall('.//ms:Copy', ns):
    assert (SOURCE / node.attrib['SourceFiles'].replace('$(ProjectDir)', '').replace('\\', '/')).is_file()
profiler = (SOURCE / 'PerformanceProfiler.cpp').read_text(encoding='utf-8')
header = (SOURCE / 'PerformanceProfiler.h').read_text(encoding='utf-8')
for enum, array in [('PerfStage', 'StageNames'), ('PerfCounter', 'CounterNames')]:
    entries = re.search(r'enum class ' + enum + r'\s*\{(.*?)\}', header, re.S)[1]
    names = re.search(array + r'\[\]\s*=\s*\{(.*?)\}', profiler, re.S)[1]
    assert len([e for e in entries.split(',') if e.strip() != 'Count']) == len(re.findall(r'"[^"]+"', names))
print(json.dumps({'result': 'passed', 'sha256': hashlib.sha256(data).hexdigest(),
                  'vertices': vertices, 'triangles': triangles, 'primitives': primitives,
                  'clips': durations, 'projection_cases': 1000, 'maximum_projection_error_px': maximum,
                  'not_run': ['C++ compilation', 'GLSL driver compilation', 'game', 'visual QA', 'performance']}, indent=2))
