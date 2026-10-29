"""Read-only assets/source audit and independent spatial feasibility fixtures.

Real bounds, CODE-018 flat village layout and NPC home coordinates are used.
This does not compile C++, execute the game or validate random terrain/rendered pixels.
"""

from collections import Counter, deque
import contextlib
import io
import json
import math
from pathlib import Path
import re
import runpy
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v017/world_set_manifest_v017.json"
helpers = runpy.run_path(str(ROOT / "docs/coding-requests/check_code018_layout.py"))
W, H, CENTRES = helpers["W"], helpers["H"], helpers["CENTRES"]
water, road, rotate = helpers["water"], helpers["road"], helpers["rotate"]


def hash_value(seed, village, slot, tile):
    value = seed ^ 0x50524f50
    for n in (village, slot, tile):
        value = ((value ^ n) * 16777619) & 0xffffffff
    return value


def box(resource, p, quarter):
    b = resource["bounds_m"]
    lo, hi = b["min_xyz_blender"], b["max_xyz_blender"]
    d = rotate(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2), quarter)
    half = (b["width_x"] / 2, b["depth_front_back"] / 2)
    return p[0] + d[0], p[1] + d[1], *(half[::-1] if quarter % 2 else half)


def tile_box(b):
    x, y, hx, hy = b
    lo, hi = (math.floor(x - hx + 1e-7), math.floor(y - hy + 1e-7)), (math.ceil(x + hx - 1e-7), math.ceil(y + hy - 1e-7))
    return (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (hi[0] - lo[0]) / 2, (hi[1] - lo[1]) / 2


def tiles(b):
    x, y, hx, hy = tile_box(b)
    return {(tx, ty) for ty in range(int(y - hy), int(y + hy)) for tx in range(int(x - hx), int(x + hx))}


def distance(b, p):
    return math.hypot(max(0, abs(p[0] - b[0]) - b[2]), max(0, abs(p[1] - b[1]) - b[3]))


def npc_safe(b, height, npcs):
    for x, y in npcs:
        if distance(tile_box(b), (x, y)) < 1.5:
            return False
        dx, dy = b[0] - x, b[1] - y
        along, side, extent = (dx + dy) / math.sqrt(2), abs(dx - dy) / math.sqrt(2), (b[2] + b[3]) / math.sqrt(2)
        if height > 1 and along + extent > 0:
            if along - extent < 3 and side < 1.5 + extent:
                return False
            sx, sy, half = 39 * (dx - dy), 19.5 * (dx + dy), b[2] + b[3]
            if abs(sx) < 24 + 39 * half and sy + 19.5 * half > -2 * 47.76505 and sy - 19.5 * half - height * 47.76505 < 0:
                return False
    return True


def npc_fixture(layout, seed):
    # Exercise the final-spacing principle with real homes; IDs are fixture IDs, not game save IDs.
    people = [(7.5, 16.5)] + list(layout["homes"])
    for npc, slot in ((4, 2), (5, 1), (7, 0)):
        people[npc] = layout["houses"][slot]["entrance"]
    accepted = []
    for i, anchor in enumerate(people):
        def overlap(p):
            return any(abs(p[0] - q[0] - p[1] + q[1]) / math.sqrt(2) < 1.5 and
                       abs(p[0] - q[0] + p[1] - q[1]) / math.sqrt(2) < 2 for q in accepted)
        village = 0 if i < 20 else 1 + (i - 20) // 20
        chosen = anchor
        if overlap(anchor):
            options = []
            cx, cy = CENTRES[village]
            for y in range(max(1, int(cy) - 14), int(cy) + 15):
                for x in range(max(1, int(cx) - 14), min(W - 1, int(cx) + 15)):
                    p = x + .5, y + .5
                    d = math.dist(p, anchor)
                    if (math.dist(p, (cx, cy)) > 14 or (i <= 10 and d > 2) or road(x, y) or water(x, y) or
                            y * W + x in layout["blocked"] or overlap(p) or
                            any(math.dist(p, h["entrance"]) < .8 for h in layout["houses"]) or
                            any(math.dist(p, q) < radius for q, radius in [((6.5, 14.5), 3), ((10.5, 18.5), 1.2),
                                                                        ((28.5, 18.5), 1.2), ((44.5, 18.5), 1.2)])):
                        continue
                    options.append((d, hash_value(seed, village, i, y * W + x), p))
            # Match CODE-018: preserve a constrained story anchor when no legal tile exists.
            # Props must still avoid this anchor; they cannot repair or move the NPC.
            if options:
                chosen = min(options)[2]
        accepted.append(chosen)
    assert len(accepted) == 100
    return accepted


def fixture(layout, resources, seed):
    blocked = {(n % W, n // W) for n in layout["blocked"]}
    npcs = npc_fixture(layout, seed)
    protected = npcs + layout["homes"]
    entrances = [h["entrance"] for h in layout["houses"]]
    valid = {(x, y) for y in range(1, H - 1) for x in range(1, W - 1) if not water(x, y) and (x, y) not in blocked}
    water_cells = {(x, y) for y in range(H) for x in range(W) if water(x, y)}

    def field(seeds):
        result = dict.fromkeys(seeds, 0)
        queue = deque(seeds)
        while queue:
            x, y = queue.popleft()
            for q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if 0 <= q[0] < W and 0 <= q[1] < H and q not in result:
                    result[q] = result[x, y] + 1
                    queue.append(q)
        return result
    to_water, to_land = field(water_cells), field(valid)
    occupied, placed, reports = set(), [], []

    def connected(extra):
        seen, queue = {(8, 18)}, deque([(8, 18)])
        while queue:
            x, y = queue.popleft()
            for q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if q in valid and q not in extra and q not in seen:
                    seen.add(q)
                    queue.append(q)
        return len(seen) == len(valid - extra)

    themes = ("pine", "amber", "mist", "ember")
    for village in range(1, 5):
        centre = CENTRES[village]
        keys = [k for k in resources if k.startswith(f"prop_{themes[village - 1]}_")]
        # Follow the runtime resource order, independent of JSON object order.
        keys = [["prop_pine_" + k for k in ("mushrooms", "log_bench", "vine_lantern", "birdhouse", "firewood")],
                ["prop_amber_" + k for k in ("reeds", "rowboat", "stepping_stones", "fish_rack", "hay_bales")],
                ["prop_mist_" + k for k in ("sailboat", "net_rack", "rope_coils", "buoys", "mooring_post")],
                ["prop_ember_" + k for k in ("well", "forge", "banner", "stone_wall", "cart")]][village - 1]
        target = 12 + hash_value(seed, village, 0, 0) % 7
        counts, before = Counter(), len(placed)
        homes = [dict(h, box=tile_box(h["box"])) for h in layout["houses"] if h["village"] == village]
        for slot in range(target):
            kind = 2 + (slot - 5) % 3 if village == 4 and slot >= 5 else slot % 5
            done = False
            for attempt in range(5):
                key = keys[(kind + attempt) % 5]
                if key in ("prop_ember_well", "prop_ember_forge") and counts[key]:
                    continue
                r = resources[key]
                surface, candidates = r["placement"], []
                for y in range(max(1, int(centre[1]) - 32), min(H - 2, int(centre[1]) + 32) + 1):
                    for x in range(max(1, int(centre[0]) - 32), min(W - 2, int(centre[0]) + 32) + 1):
                        p = x + .5, y + .5
                        wet = water(x, y)
                        if math.dist(p, centre) > 32 or (surface == "land" and (wet or (x, y) not in valid)):
                            continue
                        if surface in ("water", "sea", "shallow water") and not wet:
                            continue
                        if surface == "sea" and not (124 <= x <= 180 and y >= 180):
                            continue
                        if surface == "shallow water" and to_land[x, y] > 2 + math.ceil(max(r["bounds_m"]["width_x"], r["bounds_m"]["depth_front_back"]) / 2):
                            continue
                        if surface == "water edge" and (to_land if wet else to_water)[x, y] != 1:
                            continue
                        role = 3 if key.endswith("forge") else 2 if key.endswith("cart") else 0 if key.endswith("banner") else -1
                        house = min((h for h in homes if role < 0 or h["slot"] == role), key=lambda h: distance(h["box"], p))
                        building = distance(house["box"], p)
                        road_choices = [(p[0], 18.5), (152.5, p[1]), (296.5, p[1]), (max(140.5, p[0]), 162.5),
                                        (max(centre[0] - 3, min(centre[0] + 3, p[0])), max(centre[1] - 3, min(centre[1] + 3, p[1])))]
                        rp = min(road_choices, key=lambda q: math.dist(p, q))
                        direction = house["box"][0] - p[0], house["box"][1] - p[1]
                        rd, score = math.dist(rp, p), abs(building - 2)
                        if key.endswith(("log_bench", "vine_lantern")):
                            direction, score = (rp[0] - p[0], rp[1] - p[1]), abs(rd - 2) + building * .25
                        if key.endswith(("reeds", "mooring_post")):
                            score = building * .2
                        if key.endswith("fish_rack"):
                            score += .5 * abs(to_water[x, y] - 2)
                        if key.endswith("rowboat"):
                            direction = p[1] - 33.5, -(p[0] - 310.5)
                        if key.endswith("stepping_stones"):
                            direction, score = (310.5 - p[0], 33.5 - p[1]), abs(to_land[x, y] - 2) + building * .1
                        if surface == "sea":
                            direction = 1, 0
                            dock = distance(next(h for h in homes if h["slot"] == 0)["box"], p)
                            score = abs(dock - (4 if key.endswith("sailboat") else 7))
                        if key.endswith("well"):
                            direction, score = (centre[0] - p[0], centre[1] - p[1]), abs(math.dist(p, centre) - 7)
                        if key.endswith("banner") and slot % 2:
                            direction, score = (rp[0] - p[0], rp[1] - p[1]), abs(rd - 2) + building * .1
                        if key.endswith("stone_wall"):
                            direction, score = (centre[0] - p[0], centre[1] - p[1]), abs(math.dist(p, centre) - 26)
                        quarter = helpers["rounded"](math.atan2(-direction[0], -direction[1]) / (math.pi / 2))
                        b = box(r, p, quarter)
                        def align(value, half):
                            offset = .5 if math.ceil(half * 2) % 2 else 0
                            return helpers["rounded"](value - offset) + offset
                        shift = align(b[0], b[2]) - b[0], align(b[1], b[3]) - b[1]
                        p = p[0] + shift[0], p[1] + shift[1]
                        b = b[0] + shift[0], b[1] + shift[1], b[2], b[3]
                        cover = tiles(b)
                        if any(not (0 < tx < W - 1 and 0 < ty < H - 1) or ty * W + tx in layout["blocked"] or
                               math.dist((tx + .5, ty + .5), centre) > 32 or
                               (surface == "land" and water(tx, ty)) or
                               (surface not in ("land", "water edge") and not water(tx, ty)) or
                               (not water(tx, ty) and road(tx, ty)) for tx, ty in cover):
                            continue
                        tie = hash_value(seed, village, slot, y * W + x)
                        candidates.append((score + (tie & 65535) / 65535 * 3, tie, p, b, cover, quarter))
                for _, _, p, b, cover, quarter in sorted(candidates):
                    collider = tile_box(b)
                    if cover & occupied or any(distance(collider, q) < 2 for q in entrances) or any(distance(collider, q) < .35 for q in protected):
                        continue
                    if any((oldkey == key and math.dist(p, oldp) < 3) or
                           (abs(collider[0] - oldb[0]) < collider[2] + oldb[2] + .25 and
                            abs(collider[1] - oldb[1]) < collider[3] + oldb[3] + .25)
                           for oldkey, oldp, oldb, _, _ in placed):
                        continue
                    if not npc_safe(b, r["bounds_m"]["height"], npcs):
                        continue
                    if cover & valid and not connected(cover):
                        continue
                    valid -= cover
                    occupied |= cover
                    counts[key] += 1
                    placed.append((key, p, collider, quarter, b))
                    done = True
                    break
                if done:
                    break
            assert done, (seed, village, slot, counts)
        assert len(placed) - before == target and all(counts[k] for k in keys), (seed, village, counts)
        if village == 4:
            assert counts["prop_ember_well"] == counts["prop_ember_forge"] == 1
        reports.append({"village": village, "target": target, "counts": dict(counts)})
    assert connected(set())
    assert all(npc_safe(b, resources[k]["bounds_m"]["height"], npcs) for k, p, cb, q, b in placed)
    return reports, [(k, p, q) for k, p, b, q, precise in placed]


def source_contracts():
    source = ROOT / "SimpleGame"
    world = (source / "WorldSet.cpp").read_text(encoding="utf-8")
    active = re.search(r'WorldSet_v0(17|18|19|20)/world_set_manifest_v0\1\.json', world)
    assert active
    assert f'world_set_manifest_v0{active[1]}.json' in (source / 'CopyWorldSet.ps1').read_text()
    first = (source / "FirstLevelWorldSet.cpp").read_text(encoding="utf-8")
    assert first.index("ResolveNpcSpacing();") < first.index("worldSet.BuildVillageProps(") < first.index("flow = map.Distances(")
    props = (source / "WorldSetVillageProps.cpp").read_text(encoding="utf-8")
    assert 'for (int village = 1; village <= 4;' in props and '12 + int(Hash(map.Seed()' in props
    assert 'villageProps.reserve(4 * 18)' in props and 'counts[local]' in props
    assert 'Squared(candidate.point, other.origin) >= 9' in props and 'collider.Distance(entrance) >= 2' in props
    assert 'NpcSafe(candidate.box, r.height, standingNpcs)' in props and 'collider.Distance(npc) < 1.5f' in props
    assert 'along - extent < 3' in props and '"shallow water"' in props and '"sea"' in props
    assert 'map.ReserveProp(' in props and 'npc_violations' in props and 'npcRelocated += avoidedNpc' in props
    assert 'npc.SetPosition' not in props and 'standingNpcs' in props
    assert 'RebuildChunks();' in props and 'item.owner = &actor' in props
    assert 'tallProp' in world and '|| tallProp)' in world
    level = (source / "LevelMap.cpp").read_text(encoding="utf-8")
    reserve = level[level.index('bool LevelMap::ReserveProp'):level.index('bool LevelMap::CanStand')]
    assert 'Distances(Camp())' in reserve and 'reachable != walkable' in reserve and 'propPlots[y * Width + x] = 0' in reserve
    assert 'HousePlot(x, y)' in reserve and 'ProtectedRoad(x, y)' in reserve
    assert 'propPlots.assign(CellCount, 0)' in level
    profiler = (source / "PerformanceProfiler.cpp").read_text(encoding="utf-8")
    for word in ('instances', 'draws', 'triangles'):
        assert 'world_village_props_' + word in profiler
    ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    for name in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        assert len(ET.parse(source / name).findall('.//m:ClCompile[@Include="WorldSetVillageProps.cpp"]', ns)) == 1


def main():
    manifest = json.loads((ROOT / MANIFEST).read_text())
    old = json.loads((ROOT / "Resources/Game/WorldSet_v016/world_set_manifest_v016.json").read_text())
    resources = manifest["resources"]
    assert len(resources) == 88 and all(resources[k] == v for k, v in old["resources"].items())
    source_contracts()
    with contextlib.redirect_stdout(io.StringIO()):
        audit = runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"), init_globals={"MANIFEST_RELATIVE": MANIFEST})
    assert len(audit["reports"]) == 88
    layout = helpers["fixture"](True)
    results = {}
    for seed in (12345, 12346):
        reports, placements = fixture(layout, resources, seed)
        assert (reports, placements) == fixture(layout, resources, seed)
        results[seed] = reports
    assert fixture(layout, resources, 12345)[1] != fixture(layout, resources, 12346)[1]
    print(json.dumps({"result": "passed", "assets": 88, "previous_unchanged": 68,
                      "scope": "independent flat village feasibility and source checks, NOT C++/game",
                      "fixtures": results, "not_run": ["C++ build", "game", "actual random maps", "visual QA", "GPU performance"]}, indent=2))


if __name__ == "__main__":
    main()
