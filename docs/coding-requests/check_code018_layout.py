"""Read-only CODE-018 layout feasibility fixture. Not C++ or game execution.

Uses real manifest bounds and protected NPC homes, flat village ground, fixed water.
Random field obstacles and actual GLB pixels remain runtime checks.
"""

from collections import deque
import json
import math
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
W, H = 328, 194
CENTRES = [(8.5, 18.5), (152.5, 18.5), (296.5, 18.5), (152.5, 162.5), (296.5, 162.5)]
LAKE = (310.5, 33.5)
MODELS = [[f"bld_{theme}_{suffix}" for suffix in suffixes] for theme, suffixes in (
    ("pine", ["landmark", "house_a", "house_b", "house_a", "house_b", "house_a"]),
    ("amber", ["landmark", "house_a", "house_b", "house_a", "house_a", "house_b"]),
    ("mist", ["landmark", "house_a", "house_b", "house_a", "house_a", "house_b"]),
    ("ember", ["landmark", "house_a", "house_b", "house_a", "house_b", "house_b"]))]


def road(x, y):
    return (abs(y - 18) <= 1 or abs(x - 152) <= 1 or abs(x - 296) <= 1 or
            (x >= 140 and abs(y - 162) <= 1) or
            any(abs(x + .5 - cx) <= 3 and abs(y + .5 - cy) <= 3 for cx, cy in CENTRES))


def water(x, y):
    return (0 <= x < W and 0 <= y < H and
            (124 <= x <= 180 and y >= 180 or
             ((x + .5 - LAKE[0]) ** 2 + (y + .5 - LAKE[1]) ** 2 < 64 and not road(x, y))))


def rotate(point, quarter):
    c, s = round(math.cos(quarter * math.pi / 2)), round(math.sin(quarter * math.pi / 2))
    return c * point[0] - s * point[1], -s * point[0] - c * point[1]


def add(a, b):
    return a[0] + b[0], a[1] + b[1]


def rounded(value):
    return math.floor(value + .5) if value >= 0 else math.ceil(value - .5)


def fixture(details=False, resource_override=None):
    manifest = json.loads((ROOT / "Resources/Game/WorldSet_v016/world_set_manifest_v016.json").read_text())
    previous = json.loads((ROOT / "Resources/Game/WorldSet_v015/world_set_manifest_v015.json").read_text())
    resources = manifest["resources"]
    assert all(resources[key] == value for key, value in previous["resources"].items())
    assert len(resources) - len(previous["resources"]) == 12
    if resource_override is not None:
        resources = resource_override
    source = (ROOT / "SimpleGame/FirstLevelWorld.cpp").read_text(encoding="utf-8")
    homes = [(float(x), float(y)) for x, y in re.findall(
        r'residents.emplace_back\([^;]*?Vec2\((\d+\.\d+)f, (\d+\.\d+)f\)', source)]
    buildings = [(float(x), float(y), name) for x, y, name in re.findall(
        r'villageBuildings.emplace_back\(ActorKind::Prop, Vec2\((\d+\.\d+)f, (\d+\.\d+)f\), L"([^"]+)"', source)]
    assert len(homes) == 10 and len(buildings) == 5
    for v, (cx, cy) in enumerate(CENTRES):
        for i in range(10 if v == 0 else 0, 19 if v == 0 else 20):
            homes.append((14.5 + (i - 10) % 2 * 3, 8.5 + (i - 10) // 2 * 4) if v == 0
                         else (max(2.5, cx - 6 + i % 5 * 3), cy - 8 + i // 5 * 4))
        if v:
            for i, name in enumerate(["상징", "진료소", "교역소", "공방", "여행자 숙소", "창고"]):
                buildings.append((cx + (8 if i % 2 else -8), cy - 8 + i // 2 * 8, name))
    protected = homes + [(8.5, 18.5), (7.5, 16.5), (10.5, 18.5), (28.5, 18.5), (44.5, 18.5)]
    protected += [(6.5 + x, 14.5 + y) for x in range(-3, 4) for y in range(-2, 3)]
    blocked, results, slots = set(), [], [0] * 5

    def stand(p):
        for dx in (-.22, .22):
            for dy in (-.22, .22):
                x, y = math.floor(p[0] + dx), math.floor(p[1] + dy)
                if not (0 < x < W - 1 and 0 < y < H - 1) or water(x, y) or y * W + x in blocked:
                    return False
        return True

    def connected(extra):
        queue, seen = deque([18 * W + 8]), {18 * W + 8}
        while queue:
            at = queue.popleft()
            for nx, ny in ((at % W - 1, at // W), (at % W + 1, at // W),
                           (at % W, at // W - 1), (at % W, at // W + 1)):
                n = ny * W + nx
                if (0 < nx < W - 1 and 0 < ny < H - 1 and n not in seen and
                        n not in blocked and n not in extra and not water(nx, ny)):
                    seen.add(n)
                    queue.append(n)
        expected = sum(not water(x, y) and y * W + x not in blocked and y * W + x not in extra
                       for y in range(1, H - 1) for x in range(1, W - 1))
        return len(seen) == expected

    for ox, oy, name in buildings:
        v = min(range(5), key=lambda i: math.dist((ox, oy), CENTRES[i]))
        slot = slots[v]
        slots[v] += 1
        choices = (["cottage_4x6", "cottage_4x4"] if "빵집" in name or "여행자 숙소" in name
                   else ["cottage_4x4"]) if v == 0 else list(dict.fromkeys(
                       [MODELS[v - 1][slot], f"bld_{['', 'pine', 'amber', 'mist', 'ember'][v]}_house_a",
                        f"bld_{['', 'pine', 'amber', 'mist', 'ember'][v]}_house_b"]))
        original = (ox, oy) if v == 0 or slot != 0 else add(CENTRES[v], (10, 10))
        if v == 2:
            original = add(LAKE, [(-9, 0), (-5, -8), (9, 0), (4, 8), (3, -8), (-4, 8)][slot])
        if v == 3:
            original = (CENTRES[v][0] + [6, -18, -8, 17, -26, 26][slot], 180 - (2.5 if slot == 0 else 5.5))
        result = None
        for key in choices:
            b = resources[key]["bounds_m"]
            lo, hi = b["min_xyz_blender"], b["max_xyz_blender"]
            limit = 18 if v == 0 else 32
            for radius in range(limit + 1):
                for dy in range(-radius, radius + 1):
                    for dx in range(-radius, radius + 1):
                        if max(abs(dx), abs(dy)) != radius:
                            continue
                        p = add(original, (dx, dy))
                        if math.dist(p, CENTRES[v]) > limit:
                            continue
                        direction = ((p[0] - LAKE[0], p[1] - LAKE[1]) if v == 2 else
                                     (0, 1) if v == 3 else (CENTRES[v][0] - p[0], CENTRES[v][1] - p[1]))
                        angle = math.atan2(-direction[0], -direction[1])
                        if key == "bld_amber_landmark":
                            angle = math.atan2(p[1] - LAKE[1], LAKE[0] - p[0])
                        preferred = rounded(angle / (math.pi / 2))
                        for quarter in range(preferred, preferred + (2 if v == 0 else 1 if v in (2, 3) else 4)):
                            hx, hy = b["width_x"] / 2, b["depth_front_back"] / 2
                            if quarter % 2:
                                hx, hy = hy, hx
                            offset = rotate(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2), quarter) if v else (0, 0)
                            cx, cy = add(p, offset)
                            front = lo[1] - 1.5 if key == "bld_mist_landmark" else hi[1] + 1.5 if v else b["depth_front_back"] / 2 + .9
                            door = add(p, rotate((0, front), quarter))
                            if v and not stand(door):
                                continue
                            def wet(local):
                                a = add(p, rotate(local, quarter))
                                return water(math.floor(a[0]), math.floor(a[1]))
                            if key == "bld_amber_landmark" and not wet((hi[0], 0)):
                                continue
                            if key in ("bld_amber_house_a", "bld_amber_house_b") and not wet((0, lo[1] - .2)):
                                continue
                            if key == "bld_mist_landmark" and not wet((0, hi[1])):
                                continue
                            if key in ("bld_mist_house_a", "bld_mist_house_b") and not wet((0, hi[1] + 3.5)):
                                continue
                            x0, x1 = math.floor(cx - hx + 1e-7), math.ceil(cx + hx - 1e-7) - 1
                            y0, y1 = math.floor(cy - hy + 1e-7), math.ceil(cy + hy - 1e-7) - 1
                            if x0 < 1 or y0 < 1 or x1 >= W - 1 or y1 >= H - 1:
                                continue
                            cells = {y * W + x for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)}
                            if any(road(c % W, c // W) or
                                   (water(c % W, c // W) and not (v == 2 or key == "bld_mist_landmark")) for c in cells):
                                continue
                            if any(y * W + x in blocked for y in range(y0 - 1, y1 + 2) for x in range(x0 - 1, x1 + 2)):
                                continue
                            if any(x0 - .3 <= x <= x1 + 1.3 and y0 - .3 <= y <= y1 + 1.3 for x, y in protected):
                                continue
                            if not connected(cells):
                                continue
                            blocked |= cells
                            entrances = [(math.dist(door, q), q) for y in range(-4, 5) for x in range(-4, 5)
                                         if stand(q := (math.floor(door[0]) + .5 + x, math.floor(door[1]) + .5 + y))]
                            assert entrances
                            if v:
                                protected.append(min(entrances)[1])
                            result = {"village": v, "slot": slot, "key": key, "origin": p, "quarter": quarter,
                                      "entrance": min(entrances)[1], "box": (cx, cy, hx, hy)}
                            break
                        if result:
                            break
                    if result:
                        break
                if result:
                    break
            if result:
                break
        assert result, (v, slot, name)
        results.append(result)
    assert len(results) == 29 and connected(set())
    assert all(stand(p) for p in homes + CENTRES)
    assert all(water(x, H - 1) for x in range(124, 181))
    assert not any(road(x, y) and water(x, y) for y in range(180) for x in range(W))
    world = (ROOT / "SimpleGame/WorldSet.cpp").read_text(encoding="utf-8")
    header = (ROOT / "SimpleGame/WorldSet.h").read_text(encoding="utf-8")
    keys = re.findall(r'"([^"\n]+)"', world[world.index("ResourceKeys[]"):world.index("constexpr int ChunkSize")])
    assert len(keys) >= 37 and len(set(keys)) == len(keys)
    enums = re.findall(r"\b(?:Pine|Amber|Mist|Ember)(?:HouseA|HouseB|Landmark)\b",
                       header[header.index("enum ResourceIndex"):header.index("void UpdateNpc")])
    rows = re.findall(r"\{((?:(?:Pine|Amber|Mist|Ember)\w+,?\s*){6})\}", world)
    assert len(rows) == 4 and len(enums) == 12
    index = dict(zip(enums, keys[25:37]))
    assert [[index[entry.strip()] for entry in row.split(",")] for row in rows] == MODELS
    assert re.search(r"world_set_manifest_v0(?:16|17|18|19|20)\.json", world)
    assert re.search(r"world_set_manifest_v0(?:16|17|18|19|20)\.json", (ROOT / "SimpleGame/CopyWorldSet.ps1").read_text())
    for name in ("FirstLevel.cpp", "FirstLevelWorld.cpp"):
        assert "RoofHeight()" not in (ROOT / "SimpleGame" / name).read_text(encoding="utf-8")
    assert "!BuildingResource(house.resource)" in world
    assert "footprintCentre = centre +" in world
    assert "half, protectedEntrances, overWater" in world
    asset = (ROOT / "SimpleGame/SkinnedAsset.cpp").read_text(encoding="utf-8")
    assert "primitive.normalTexture >= 0 && !tangent" in asset and "GenerateTangents(primitive)" in asset
    return {"houses": results, "blocked": blocked, "homes": homes} if details else results


if __name__ == "__main__":
    print(json.dumps({"result": "passed", "scope": "flat village feasibility, NOT generated game map",
                      "buildings": fixture()}, ensure_ascii=False, indent=2))
