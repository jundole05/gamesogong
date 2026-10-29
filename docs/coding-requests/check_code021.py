"""Read-only GLB/source audit and independent random-terrain field-placement fixtures.

The fixture uses real bounds, road topology and placement constraints, with Python's
seeded terrain RNG. It is NOT C++ map generation, a game build or visual/performance QA.
"""

from collections import Counter, deque
import contextlib
import hashlib
import io
import json
import math
from pathlib import Path
import random
import re
import runpy
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = 'Resources/Game/WorldSet_v019/world_set_manifest_v019.json'
geometry = runpy.run_path(str(ROOT / 'docs/coding-requests/check_code019.py'))
W, H, CENTRES = geometry['W'], geometry['H'], geometry['CENTRES']
box, tiles, tile_box, distance = (geometry[n] for n in ('box', 'tiles', 'tile_box', 'distance'))
road, fixed_water = geometry['road'], geometry['water']
ROADS = [(0, 1), (1, 2), (1, 3), (2, 4), (3, 4)]
KEYS = ['field_sign_post', 'field_sign_arrow', 'field_cairn', 'field_rest_stop', 'field_ruined_tower',
        'field_stone_circle', 'field_abandoned_cart', 'field_shrine']


def add(a, b):
    return a[0] + b[0], a[1] + b[1]


def mul(a, b):
    return a[0] * b, a[1] * b


def unit(a):
    length = math.hypot(*a)
    return a[0] / length, a[1] / length


def hash_value(seed, kind, tile):
    value = (seed ^ kind * 73856093 ^ tile * 19349663) & 0xffffffff
    value = ((value ^ value >> 16) * 0x7feb352d) & 0xffffffff
    value = ((value ^ value >> 15) * 0x846ca68b) & 0xffffffff
    return value ^ value >> 16


def sign_sites():
    result = []
    for i, (first, second) in enumerate(ROADS):
        a, b = CENTRES[first], CENTRES[second]
        d = unit((b[0] - a[0], b[1] - a[1]))
        side = -d[1], d[0]
        for point, side_sign in ((add(a, mul(d, 17)), [1, -1, 1, 1, -1][i]),
                                 (add(b, mul(d, -17)), [1, 1, -1, -1, -1][i]),
                                 (mul(add(a, b), .5), [1, 1, -1, -1, -1][i])):
            result.append((add(point, mul(side, 3 * side_sign)), first, second))
    return result


def village(p):
    return any(math.dist(p, c) <= 32 for c in CENTRES)


def nearest_road(p):
    candidates = []
    for first, second in ROADS:
        a, b = CENTRES[first], CENTRES[second]
        d = b[0] - a[0], b[1] - a[1]
        t = max(0, min(1, ((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1]) / (d[0] ** 2 + d[1] ** 2)))
        candidates.append(add(a, mul(d, t)))
    return min(candidates, key=lambda q: math.dist(q, p))


def fixture(resources, seed):
    rng = random.Random(seed)
    # 0 grass, 1 road, 2 water, 3 tree, 4 rock, 5 bridge. Baseline land is repaired below.
    cells = [0] * (W * H)
    for _ in range(24):
        cx, cy, rx, ry = rng.randrange(20, W - 20), rng.randrange(8, H - 8), rng.randrange(3, 11), rng.randrange(2, 7)
        for y in range(max(1, cy - ry), min(H - 2, cy + ry) + 1):
            for x in range(max(1, cx - rx), min(W - 2, cx + rx) + 1):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 < 1:
                    cells[y * W + x] = 2
    for y in range(H):
        for x in range(W):
            at = y * W + x
            if x in (0, W - 1) or y in (0, H - 1):
                cells[at] = 3
            elif not cells[at]:
                roll = rng.randrange(100)
                cells[at] = 3 if roll < 4 else 4 if roll < 8 else 0
            if 0 < x < W - 1 and 0 < y < H - 1:
                if any(abs(x + .5 - cx) <= (14 if i == 0 else 28) and abs(y + .5 - cy) <= (14 if i == 0 else 28)
                       for i, (cx, cy) in enumerate(CENTRES)):
                    cells[at] = 0
                if road(x, y):
                    cells[at] = 5 if cells[at] == 2 else 1
            if fixed_water(x, y):
                cells[at] = 2
    pads = set()
    for p, _, _ in sign_sites():
        for y in range(int(p[1]) - 1, int(p[1]) + 2):
            for x in range(int(p[0]) - 1, int(p[0]) + 2):
                assert not fixed_water(x, y) and not road(x, y)
                cells[y * W + x] = 0
                pads.add((x, y))
    occupied = set()
    walk = bytearray(tile in (0, 1, 5) for tile in cells)

    def flood():
        start = 18 * W + 8
        seen = bytearray(W * H)
        seen[start] = 1
        queue, count = deque([start]), 1
        while queue:
            at = queue.popleft()
            for n in (at - 1, at + 1, at - W, at + W):
                if walk[n] and not seen[n]:
                    seen[n] = 1
                    count += 1
                    queue.append(n)
        return seen, count

    # Fixture-only repair: close disconnected old pockets. The C++ generator carves connecting paths.
    reached, _ = flood()
    for at in range(W * H):
        if walk[at] and not reached[at]:
            cells[at], walk[at] = 4, 0
    protected = list(CENTRES)
    spawn = [(x + .5, y + .5) for y in range(1, H - 1) for x in range(1, W - 1)
             if cells[y * W + x] == 0 and not village((x + .5, y + .5)) and (x, y) not in pads]
    rng.shuffle(spawn)
    for p in spawn:
        if all(math.dist(p, q) >= 3.5 for q in protected):
            protected.append(p)
        if len(protected) == 105:
            break
    assert len(protected) == 105
    placed, cleared = [], 0

    def valid(key, p, b, sight):
        collider = tile_box(b)
        if any(distance(collider, q) < 1.5 for q in protected):
            return False
        for oldkey, oldp, oldb, oldq, old_sight in placed:
            cb = tile_box(oldb)
            if ((abs(collider[0] - cb[0]) < collider[2] + cb[2] + .25 and
                 abs(collider[1] - cb[1]) < collider[3] + cb[3] + .25) or
                    (sight and old_sight and math.dist(p, oldp) < 40)):
                return False
        for x, y in tiles(b):
            if not (0 < x < W - 1 and 0 < y < H - 1) or road(x, y):
                return False
            at = y * W + x
            if cells[at] not in ((0, 3) if sight else (0,)) or (x, y) in occupied:
                return False
        return True

    def place(key, p, quarter, sight=False):
        nonlocal cleared
        b = box(resources[key], p, quarter)
        if not valid(key, p, b, sight):
            return False
        cover, trees = tiles(b), []
        if sight:
            for y in range(min(y for x, y in cover) - 2, max(y for x, y in cover) + 3):
                for x in range(min(x for x, y in cover) - 2, max(x for x, y in cover) + 3):
                    if not (0 < x < W - 1 and 0 < y < H - 1) or road(x, y) or village((x + .5, y + .5)):
                        return False
                    if cells[y * W + x] in (2, 5) or (x, y) in occupied:
                        return False
                    if cells[y * W + x] == 3:
                        trees.append(y * W + x)
        for at in trees:
            cells[at], walk[at] = 0, 1
        for x, y in cover:
            walk[y * W + x] = 0
        _, count = flood()
        if count != sum(walk):
            for x, y in cover:
                walk[y * W + x] = 1
            for at in trees:
                cells[at], walk[at] = 3, 0
            return False
        occupied.update(cover)
        cleared += len(trees)
        placed.append((key, p, b, quarter, sight))
        return True

    for p, _, _ in sign_sites():
        assert place('field_sign_post', p, 0), ('sign blocked', seed, p)
    for i, (first, second) in enumerate(ROADS):
        a, b = CENTRES[first], CENTRES[second]
        tangent = unit((b[0] - a[0], b[1] - a[1]))
        side = -tangent[1], tangent[0]
        previous = -1
        for n in range(5):
            key = 'field_cairn' if n < 4 else 'field_rest_stop'
            along, extent, serial = (36 + n * 24, 6, i * 4 + n) if n < 4 else (72, 8, 100 + i)
            candidates = []
            for shift in range(-extent, extent + 1):
                for offset in range(4 if n < 4 else 5, 13 if n < 4 else 12):
                    for sign in (-1, 1):
                        d = along + shift
                        if n < 4 and previous >= 0 and not 20 <= d - previous <= 30:
                            continue
                        p = add(add(a, mul(tangent, d)), mul(side, offset * sign))
                        if village(p):
                            continue
                        facing = (nearest_road(p)[0] - p[0], nearest_road(p)[1] - p[1])
                        quarter = geometry['helpers']['rounded'](math.atan2(-facing[0], -facing[1]) / (math.pi / 2))
                        tie = hash_value(seed, serial, int(p[1]) * W + int(p[0]))
                        candidates.append((abs(shift) * .2 + (tie & 65535) / 65535 * 3 + (10 if offset > (7 if n < 4 else 9) else 0), tie, p, quarter, d))
            found = False
            for _, _, p, quarter, d in sorted(candidates):
                if place(key, p, quarter):
                    found = True
                    if n < 4:
                        previous = d
                    break
            assert found, ('roadside missing', seed, i, n)
    target = 6 + hash_value(seed, 61, 0) % 5
    pools = []
    for kind, key in enumerate(KEYS[4:]):
        candidates = []
        for y in range(3, H - 3):
            for x in range(3, W - 3):
                if cells[y * W + x] != 0:
                    continue
                p = x + .5, y + .5
                r = nearest_road(p)
                d = math.dist(p, r)
                if village(p) or not (4 if kind == 2 else 6) <= d <= (8 if kind == 2 else 15):
                    continue
                facing = r[0] - p[0], r[1] - p[1]
                quarter = geometry['helpers']['rounded'](math.atan2(-facing[0], -facing[1]) / (math.pi / 2))
                b = box(resources[key], p, quarter)
                if valid(key, p, b, True):
                    candidates.append((hash_value(seed, 61 + kind, y * W + x), p, quarter))
        pools.append(sorted(candidates))
    counts = Counter()
    for n in range(target):
        found = False
        for attempt in range(4):
            kind = (n % 4 + attempt) % 4
            key = KEYS[4 + kind]
            if counts[key] < 3 and any(place(key, p, q, True) for _, p, q in pools[kind]):
                counts[key] += 1
                found = True
                break
        assert found, ('sight missing', seed, n)
    sights = [entry for entry in placed if entry[4]]
    assert len(sights) == target and all(n <= 3 for n in Counter(k for k, *_ in sights).values())
    assert all(math.dist(a[1], b[1]) >= 40 for i, a in enumerate(sights) for b in sights[i + 1:])
    assert all(walk[int(p[1]) * W + int(p[0])] for p in protected)
    assert flood()[1] == sum(walk)
    assert all(not road(x, y) for x, y in occupied)
    return {'seed': seed, 'posts': 15, 'cairns': 20, 'rests': 5, 'sights': target, 'cleared_trees': cleared,
            'protected_anchor_count': len(protected), 'signature': hashlib.sha256(json.dumps(placed).encode()).hexdigest()}


def source_contracts():
    source = ROOT / 'SimpleGame'
    world = (source / 'WorldSet.cpp').read_text(encoding='utf-8')
    assert re.search(r'WorldSet_v0(19|20)/world_set_manifest_v0\1\.json', world)
    assert re.search(r'world_set_manifest_v0(?:19|20)\.json', (source / 'CopyWorldSet.ps1').read_text())
    first = (source / 'FirstLevelWorldSet.cpp').read_text(encoding='utf-8')
    assert first.index('RoadSignSites()') < first.index('worldSet.Build(map,')
    assert first.index('ResolveNpcSpacing();') < first.index('worldSet.BuildVillageProps(') < first.index('worldSet.BuildFieldProps(') < first.index('flow = map.Distances(')
    assert 'fieldProtected.push_back(enemy.home)' in first and 'blocked_positions_or_homes' in first
    assert 'actor.SetActive(false)' in first and 'actor.SetVisible(false)' in first and 'scenery.erase' not in first
    field = (source / 'WorldSetFieldProps.cpp').read_text(encoding='utf-8')
    for token in ('arrow_heights_m', 'std::atan2(-direction.y, direction.x)', 'maximum[0].Number() + .12f',
                  'maximum[2].Number() + .1f', 'Squared(p, other.point) < 1600', 'n % 4', '6 + int(Hash(',
                  'map.ReserveFieldProp(', 'map.RefreshSpawnCells()', 'RebuildChunks();', '<= 36', 'sightCounts[type] >= 3'):
        assert token in field, token
    assert 'p.elevation +' in world and 'boundsResource = resource == SignArrow ? SignPost' in world
    assert 'occlusionUpdated.insert(key).second' in world and '(1ULL << 62) | p.owner->GetId()' in world
    level = (source / 'LevelMap.cpp').read_text(encoding='utf-8')
    assert 'cells[at] = Ground::Tree' in level and 'if (!ReserveProp(centre, halfSize))' in level
    assert '!RoadSignPad(x, y)' in level and 'return !CanStand(point)' in level
    ui = (source / 'FirstLevel.cpp').read_text(encoding='utf-8')
    assert 'VillageDefinitions()[sign.village].name' in ui and 'worldSet.SignLabels(player.GetPosition())' in ui
    layout = (source / 'WorldLayout.h').read_text(encoding='utf-8')
    assert 'std::array<RoadSignSite, 15>' in layout and 'd * 17' in layout
    ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    for filename in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        assert len(ET.parse(source / filename).findall('.//m:ClCompile[@Include="WorldSetFieldProps.cpp"]', ns)) == 1


def main():
    resources = json.loads((ROOT / MANIFEST).read_text())['resources']
    old = json.loads((ROOT / 'Resources/Game/WorldSet_v018/world_set_manifest_v018.json').read_text())['resources']
    assert len(resources) == 96 and all(resources[k] == v for k, v in old.items())
    source_contracts()
    with contextlib.redirect_stdout(io.StringIO()):
        audit = runpy.run_path(str(ROOT / 'docs/coding-requests/check_code002.py'), init_globals={'MANIFEST_RELATIVE': MANIFEST})
    assert len(audit['reports']) == 96
    sites = sign_sites()
    assert len(set(p for p, _, _ in sites)) == 15
    assert min(math.dist(p, q) for i, (p, _, _) in enumerate(sites) for q, _, _ in sites[i + 1:]) > 12
    heights = resources['field_sign_arrow']['arrow_heights_m']
    assert heights == [1.75, 1.45, 1.15, .85]
    for p, first, second in sites:
        d = unit((CENTRES[second][0] - CENTRES[first][0], CENTRES[second][1] - CENTRES[first][1]))
        for direction, target in ((mul(d, -1), CENTRES[first]), (d, CENTRES[second])):
            yaw = math.atan2(-direction[1], direction[0])
            assert math.dist((math.cos(yaw), -math.sin(yaw)), direction) < 1e-6
            delta = target[0] - p[0], target[1] - p[1]
            assert delta[0] * direction[0] + delta[1] * direction[1] > 0
    results = []
    for seed in (12345, 12346):
        result = fixture(resources, seed)
        assert result == fixture(resources, seed)
        results.append(result)
    assert results[0]['signature'] != results[1]['signature']
    print(json.dumps({'result': 'passed', 'assets': 96, 'unchanged_resources': 88,
                      'fixed_signs': 15, 'arrow_bearings_checked': 30, 'fixtures': results,
                      'scope': 'independent seeded terrain fixtures, NOT C++ map generation or game',
                      'not_run': ['C++ build', 'game', 'actual random maps', 'visual QA', 'CPU/GPU performance']}, indent=2))


if __name__ == '__main__':
    main()
