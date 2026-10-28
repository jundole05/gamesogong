#include "WorldSet.h"
#include "WorldCamera.h"
#include <windows.h>
#include <random>
#include <sstream>

namespace tutorial
{
    namespace
    {
        const char* ResourceKeys[] = {
            "wolf",         "tree_broadleaf",   "rock_fieldstone", "grass_clump",       "soil_tile_2m",
            "cottage_4x4",  "cottage_4x6",      "grass_ground_2m", "bridge_deck_1m",    "bridge_rail_1m",
            "camp_tent",    "campfire",         "loot_coin_pile",  "loot_potion",       "loot_armour",
            "loot_weapon",  "herb_marker",      "seraph_relic",    "festival_lanterns", "shore_edge_a",
            "shore_edge_b", "shore_corner_out", "shore_corner_in", "reed_clump",        "tree_conifer"};
        constexpr int ChunkSize = 16, ChunkColumns = (LevelMap::Width + 15) / 16,
                      ChunkRows = (LevelMap::Height + 15) / 16;

        std::wstring Wide(const std::string& text)
        {
            int n =
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
            if (n <= 0)
            {
                throw std::runtime_error("manifest UTF-8");
            }
            std::wstring result(n, 0);
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), &result[0], n);
            return result;
        }

        float Distance(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return std::sqrt(d.x * d.x + d.y * d.y);
        }
    } // namespace

    std::wstring WorldSet::ResourcePath(const ManifestJson& config) const
    {
        std::string path = config.At("glb").String();
        if (path.find("Resources/") != 0 || path.find("..") != std::string::npos ||
            path.find(':') != std::string::npos || path.find('\\') != std::string::npos)
        {
            throw std::runtime_error("manifest resource path");
        }
        return root + L"/" + Wide(path);
    }

    std::wstring WorldSet::PlayerPath() const
    {
        return ready ? ResourcePath(manifest.At("resources").At("player_adult_sword")) : L"";
    }

    bool WorldSet::Initialize(std::wstring& error, bool layoutOnly)
    {
        Shutdown();
        renderEnabled = !layoutOnly;
        try
        {
            wchar_t executable[32768] = {};
            DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
            if (!size || size >= 32768)
            {
                throw std::runtime_error("executable path");
            }
            root.assign(executable, size);
            root.resize(root.find_last_of(L"\\/"));
            std::wstring file = root + L"/Resources/Game/WorldSet_v013/world_set_manifest_v013.json";
            HANDLE handle = CreateFileW(file.c_str(),
                                        GENERIC_READ,
                                        FILE_SHARE_READ,
                                        nullptr,
                                        OPEN_EXISTING,
                                        FILE_ATTRIBUTE_NORMAL,
                                        nullptr);
            if (handle == INVALID_HANDLE_VALUE)
            {
                throw std::runtime_error("manifest missing");
            }
            DWORD bytes = GetFileSize(handle, nullptr), read = 0;
            if (bytes == INVALID_FILE_SIZE || bytes < 2 || bytes > 1024 * 1024)
            {
                CloseHandle(handle);
                throw std::runtime_error("manifest size");
            }
            std::string source(bytes, 0);
            bool ok = ReadFile(handle, &source[0], bytes, &read, nullptr) != 0;
            CloseHandle(handle);
            if (!ok || read != bytes)
            {
                throw std::runtime_error("manifest read");
            }
            manifest = ManifestJson::Parse(source);
            if (manifest.At("version").String() != "world_set_v013")
            {
                throw std::runtime_error("manifest version");
            }
            ResourcePath(manifest.At("resources").At("player_adult_sword"));
            for (int i = 0; i < ResourceCount; ++i)
            {
                resources[i] = std::make_unique<Resource>();
                auto& r = *resources[i];
                r.config = manifest.At("resources").At(ResourceKeys[i]);
                const auto& bounds = r.config.At("bounds_m");
                r.width = bounds.At("width_x").Number();
                r.depth = bounds.At("depth_front_back").Number();
                r.height = bounds.At("height").Number();
                if (r.width <= 0 || r.depth <= 0 || r.height < 0)
                {
                    throw std::runtime_error("manifest bounds");
                }
                if (i >= Tree && i <= Grass)
                {
                    const auto& range = r.config.At("scale_range").array;
                    if (range.size() != 2 || range[0].Number() <= 0 || range[1].Number() < range[0].Number())
                    {
                        throw std::runtime_error("manifest scale range");
                    }
                }
                if (layoutOnly)
                {
                    r.loaded = true;
                    continue;
                }
                std::wstring issue;
                if (!r.asset.Load(ResourcePath(r.config), issue))
                {
                    error += Wide(ResourceKeys[i]) + L": " + issue + L"\n";
                    continue;
                }
                if (r.asset.primitives.size() != size_t(r.config.At("primitives").Number()) ||
                    r.asset.triangles != size_t(r.config.At("triangles").Number()))
                {
                    error += Wide(ResourceKeys[i]) + L": 매니페스트와 메시 수량이 다릅니다.\n";
                    continue;
                }
                r.asset.BindPose(r.bind);
                if (i == Soil || i == GroundMesh)
                {
                    // Reuse only the GLB material; runtime unit planes carry world-space UVs.
                    for (auto& texture : r.asset.textures)
                    {
                        texture.wrapS = texture.wrapT = 10497;
                    }
                    auto& plane = r.asset.primitives[0];
                    plane.vertices.resize(4);
                    plane.indices = {0, 2, 1, 0, 3, 2};
                    const skeletal::Vec3 positions[] = {{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}};
                    for (int v = 0; v < 4; ++v)
                    {
                        plane.vertices[v] = {};
                        plane.vertices[v].position = positions[v];
                        plane.vertices[v].normal = {0, 1, 0};
                        plane.vertices[v].tangent[0] = 1;
                        plane.vertices[v].tangent[3] = -1;
                    }
                    plane.node = 0;
                    plane.skin = -1;
                    plane.referencedVertices = 4;
                    r.bind.global[0] = skeletal::Mat4();
                }
                if (!r.renderer.Initialize(r.asset, issue))
                {
                    error += Wide(ResourceKeys[i]) + L": " + issue + L"\n";
                    continue;
                }
                r.loaded = true;
            }
            auto& wolf = *resources[Wolf];
            if (wolf.loaded && !layoutOnly)
            {
                const auto& mapping = wolf.config.At("clip_map");
                const char* roles[] = {"idle", "walk", "run", "attack", "hit", "death"};
                for (int i = 0; i < 6; ++i)
                {
                    const auto& entry = mapping.At(roles[i]);
                    std::string name =
                        entry.type == ManifestJson::Type::String ? entry.String() : entry.At("clip").String();
                    wolfClips[i] = -1;
                    for (size_t j = 0; j < wolf.asset.clips.size(); ++j)
                    {
                        if (wolf.asset.clips[j].name == name)
                        {
                            wolfClips[i] = int(j);
                        }
                    }
                    if (wolfClips[i] < 0)
                    {
                        throw std::runtime_error("manifest wolf clip missing");
                    }
                }
                walkSpeed = mapping.At("walk").At("speed_mps").Number();
                runSpeed = mapping.At("run").At("speed_mps").Number();
                contact = mapping.At("attack").At("contact_seconds").Number();
                if (walkSpeed <= 0 || runSpeed <= walkSpeed || contact < 0 || contact > .72f)
                {
                    throw std::runtime_error("manifest gait");
                }
                for (int i = 0; i < 3; ++i)
                {
                    const auto& kind = wolf.config.At("enemy_kinds").At(std::to_string(i));
                    wolfScale[i] = kind.At("scale").Number();
                    if (wolfScale[i] <= 0 || kind.At("tint").array.size() != 3)
                    {
                        throw std::runtime_error("manifest wolf variant");
                    }
                    wolfTint[i] = {{1, 1, 1, 1}};
                    for (int c = 0; c < 3; ++c)
                    {
                        wolfTint[i][c] = kind.At("tint").array[c].Number();
                    }
                }
            }
            for (int i = 0; i < ResourceCount; ++i)
            {
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"world_resource_load\",\"resource\":\"" + std::string(ResourceKeys[i]) +
                    "\",\"loaded\":" + (resources[i]->loaded ? "true" : "false") + "}");
            }
            if (!layoutOnly)
            {
                LoadNpcs(error);
            }
            ready = true;
            return error.empty();
        }
        catch (const std::exception& issue)
        {
            error = L"월드 매니페스트를 읽지 못했습니다: " + Wide(issue.what());
            Shutdown();
            return false;
        }
    }

    void WorldSet::Shutdown()
    {
        occluderAlphas.clear();
        npcStates.clear();
        treeCategories.clear();
        festival.clear();
        placements.clear();
        decorations.clear();
        wolves.clear();
        chunks.clear();
        for (auto& r : resources)
        {
            if (r)
            {
                r->renderer.Shutdown();
            }
        }
        for (auto& entry : npcAssets)
        {
            entry.second->data.renderer.Shutdown();
        }
        npcAssets.clear();
        resources = {};
        ready = false;
    }

    bool WorldSet::Enabled(int category) const
    {
        if (!renderEnabled || !ready || category < 0 || category >= CategoryCount || !enabled[category])
        {
            return false;
        }
        if (category == Conifers && !enabled[Tree])
        {
            return false;
        }
        for (int i = 0; i < ResourceCount; ++i)
        {
            if (Category(i) == category && !resources[i]->loaded)
            {
                return false;
            }
        }
        return true;
    }

    bool WorldSet::Toggle(unsigned char key)
    {
        if (key == '`')
        {
            occluderFadeEnabled = !occluderFadeEnabled;
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"occluder_fade_toggle\",\"enabled\":" +
                                                  std::string(occluderFadeEnabled ? "true" : "false") + "}");
            return true;
        }
        const char* keys = "67890-=[]\\,./;\'";
        for (int i = 0; i < CategoryCount; ++i)
        {
            if (key == keys[i])
            {
                enabled[i] = !enabled[i];
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"world_resource_toggle\",\"category\":" + std::to_string(i) +
                    ",\"enabled\":" + (Enabled(i) ? "true" : "false") + "}");
                return true;
            }
        }
        return false;
    }

    bool WorldSet::HousePlaced(size_t index) const
    {
        return Enabled(House) && index < housePlaced.size() && housePlaced[index];
    }

    bool WorldSet::HouseEntrance(size_t index, Vec2& point) const
    {
        if (index >= entranceValid.size() || !entranceValid[index])
        {
            return false;
        }
        point = houseEntrances[index];
        return true;
    }

    float WorldSet::RoofHeight() const
    {
        return ready ? resources[House]->config.At("bounds_m").At("max_xyz_blender").array.at(2).Number() : 0;
    }

    float WorldSet::WolfHeight(int kind) const
    {
        return Enabled(Wolf) ? resources[Wolf]->height * wolfScale[kind] : 1.4f;
    }

    std::uint64_t WorldSet::BufferBytes() const
    {
        std::uint64_t bytes = 0;
        for (const auto& r : resources)
        {
            if (r)
            {
                bytes += r->renderer.BufferBytes();
            }
        }
        for (const auto& entry : npcAssets)
        {
            bytes += entry.second->data.renderer.BufferBytes();
        }
        return bytes;
    }

    void WorldSet::VisitDecorationActors(const ActorVisitor& visitor)
    {
        for (auto& actor : decorations)
        {
            visitor(actor);
        }
    }

    void WorldSet::Build(LevelMap& map,
                         std::vector<Actor>& buildings,
                         const std::vector<Vec2>& protectedPoints,
                         const std::vector<const Actor*>& scenery,
                         Vec2 herb,
                         Vec2 relic)
    {
        if (!ready)
        {
            return;
        }
        occluderAlphas.clear();
        npcStates.clear();
        treeCategories.clear();
        festival.clear();
        placements.clear();
        decorations.clear();
        decorations.reserve(LevelMap::CellCount);
        wolves.clear();
        map.ClearHousePlots(HouseCollisionEnabled);
        housePlaced.assign(buildings.size(), false);
        std::mt19937 random(map.Seed() ^ 0x574f524cU);
        auto unit = [&]()
        {
            return float(random() >> 8) / 16777216.f;
        };
        unsigned placed = 0;
        for (size_t index = 0; index < buildings.size() && resources[House]->loaded && resources[6]->loaded;
             ++index)
        {
            auto& building = buildings[index];
            Vec2 original = building.GetPosition();
            std::wstring name = building.GetName();
            bool large = (name.find(L"빵집") != std::wstring::npos &&
                          resources[6]->config.At("replaces").String().find("bakery") != std::string::npos) ||
                         (name.find(L"여행자 숙소") != std::wstring::npos &&
                          resources[6]->config.At("replaces").String().find("inn") != std::string::npos);
            int village = NearestVillage(original);
            // Prefer the named assembly, then the manifest's smaller alternative if space is tight.
            for (int variant = 0; variant < (large ? 2 : 1) && !housePlaced[index]; ++variant)
            {
                int resource = large && variant == 0 ? 6 : 5;
                const auto& r = *resources[resource];
                for (int radius = 0; radius <= 18 && !housePlaced[index]; ++radius)
                {
                    for (int dy = -radius; dy <= radius && !housePlaced[index]; ++dy)
                    {
                        for (int dx = -radius; dx <= radius && !housePlaced[index]; ++dx)
                        {
                            if ((std::max)(std::abs(dx), std::abs(dy)) != radius)
                            {
                                continue;
                            }
                            Vec2 centre = original + Vec2(float(dx), float(dy));
                            if (VillageAt(centre, 18) != village)
                            {
                                continue;
                            }
                            Vec2 direction = VillageDefinitions()[village].centre - centre;
                            int preferred =
                                int(std::round(std::atan2(-direction.x, -direction.y) / (skeletal::Pi / 2)));
                            for (int turn = 0; turn < 2; ++turn)
                            {
                                int quarter = preferred + turn;
                                float yaw = quarter * skeletal::Pi / 2;
                                Vec2 half = (quarter % 2) != 0 ? Vec2(r.depth / 2, r.width / 2)
                                                               : Vec2(r.width / 2, r.depth / 2);
                                if (!map.ReserveHouse(centre, half, protectedPoints))
                                {
                                    continue;
                                }
                                building.SetPosition(centre);
                                housePlaced[index] = true;
                                ++placed;
                                Placement item;
                                item.owner = &building;
                                item.centre = centre;
                                item.resource = resource;
                                item.yaw = yaw;
                                Color tint(VillageDefinitions()[village].tint);
                                item.tint = {{tint.r, tint.g, tint.b, 1}};
                                placements.push_back(item);
                                break;
                            }
                        }
                    }
                }
            }
        }
        houseEntrances.assign(buildings.size(), {});
        entranceValid.assign(buildings.size(), false);
        for (const auto& item : placements)
        {
            if (item.resource == House || item.resource == 6)
            {
                size_t index = size_t(item.owner - buildings.data());
                float distance = resources[item.resource]->depth / 2 + .9f;
                Vec2 door = item.centre + Vec2(-std::sin(item.yaw), -std::cos(item.yaw)) * distance;
                float best = 1e9f;
                for (int y = -4; y <= 4; ++y)
                {
                    for (int x = -4; x <= 4; ++x)
                    {
                        Vec2 point(std::floor(door.x) + .5f + x, std::floor(door.y) + .5f + y);
                        if (!map.CanStand(point))
                        {
                            continue;
                        }
                        float score = Distance(door, point);
                        if (score < best)
                        {
                            best = score;
                            houseEntrances[index] = point;
                            entranceValid[index] = true;
                        }
                    }
                }
            }
        }
        for (const Actor* actor : scenery)
        {
            Vec2 position = actor->GetPosition();
            int resource = map.At(int(position.x), int(position.y)) == Ground::Tree ? Tree : Rock;
            if (resource == Tree && (Distance(position, {152.5f, 18.5f}) <= 14 || unit() < .15f))
            {
                resource = Conifer;
            }
            const auto& config = resources[resource]->config;
            Placement item;
            if (resource == Tree || resource == Conifer)
            {
                treeCategories[actor->GetId()] = Category(resource);
            }
            item.owner = actor;
            item.centre = position;
            item.resource = resource;
            item.scale = config.At("scale_range").array[0].Number() +
                         unit() * (config.At("scale_range").array[1].Number() -
                                   config.At("scale_range").array[0].Number());
            item.yaw = (!config.Has("random_yaw") || config.At("random_yaw").boolean)
                           ? unit() * 2 * skeletal::Pi
                           : 0;
            if (resource == Tree || resource == Conifer)
            {
                item.jitter = {(unit() - .5f) * .5f, (unit() - .5f) * .5f};
            }
            placements.push_back(item);
        }
        for (int y = 1; y < LevelMap::Height - 1; ++y)
        {
            for (int x = 1; x < LevelMap::Width - 1; ++x)
            {
                Ground tile = map.At(x, y);
                Placement item;
                item.centre = {float(x), float(y)};
                if (tile == Ground::Path)
                {
                    item.resource = Soil;
                    item.edges = {{map.At(x - 1, y) != Ground::Path ? 1.f : 0,
                                   map.At(x + 1, y) != Ground::Path ? 1.f : 0,
                                   map.At(x, y - 1) != Ground::Path ? 1.f : 0,
                                   map.At(x, y + 1) != Ground::Path ? 1.f : 0}};
                    placements.push_back(item);
                }
                if (tile != Ground::Water && tile != Ground::Bridge)
                {
                    Placement ground;
                    ground.resource = GroundMesh;
                    ground.centre = {float(x), float(y)};
                    ground.edges[0] = tile == Ground::Path ? -1.f : 0;
                    placements.push_back(ground);
                }
                if (tile == Ground::Bridge)
                {
                    Placement deck;
                    deck.resource = BridgeDeck;
                    deck.centre = {x + .5f, y + .5f};
                    int horizontal = 0, vertical = 0;
                    for (int side : {-1, 1})
                    {
                        for (int step = 1; map.At(x + side * step, y) == Ground::Bridge; ++step)
                        {
                            ++horizontal;
                        }
                        for (int step = 1; map.At(x, y + side * step) == Ground::Bridge; ++step)
                        {
                            ++vertical;
                        }
                    }
                    bool alongX = horizontal > vertical;
                    if (horizontal == vertical)
                    {
                        alongX = map.At(x - 1, y) == Ground::Path || map.At(x + 1, y) == Ground::Path;
                    }
                    deck.yaw = alongX ? skeletal::Pi / 2 : 0;
                    placements.push_back(deck);
                    for (int side : {-1, 1})
                    {
                        int nx = x + (alongX ? 0 : side), ny = y + (alongX ? side : 0);
                        if (map.At(nx, ny) != Ground::Water)
                        {
                            continue;
                        }
                        Placement rail = deck;
                        rail.resource = BridgeRail;
                        rail.centre = deck.centre + (alongX ? Vec2(0, side * .45f) : Vec2(side * .45f, 0));
                        placements.push_back(rail);
                    }
                }
                bool edge = false;
                for (Vec2 d : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
                {
                    Ground adjacent = map.At(x + int(d.x), y + int(d.y));
                    edge = edge || adjacent == Ground::Path || adjacent == Ground::Water ||
                           adjacent == Ground::Bridge || map.HousePlot(x + int(d.x), y + int(d.y));
                }
                if (Distance({x + .5f, y + .5f}, herb) < 1.3f ||
                    (std::abs(x + .5f - relic.x) < 1.8f && std::abs(y + .5f - relic.y) < 1.7f) || edge ||
                    tile != Ground::Grass || map.HousePlot(x, y) ||
                    Distance({x + .5f, y + .5f}, {6.5f, 14.5f}) < 5 ||
                    unit() >= resources[Grass]->config.At("density_per_tile").Number())
                {
                    continue;
                }
                item.resource = Grass;
                item.centre = {x + .2f + unit() * .6f, y + .2f + unit() * .6f};
                const auto& config = resources[Grass]->config;
                item.scale = config.At("scale_range").array[0].Number() +
                             unit() * (config.At("scale_range").array[1].Number() -
                                       config.At("scale_range").array[0].Number());
                item.yaw = (!config.Has("random_yaw") || config.At("random_yaw").boolean)
                               ? unit() * 2 * skeletal::Pi
                               : 0;
                decorations.emplace_back(ActorKind::Prop, item.centre, L"풀 군집");
                item.owner = &decorations.back();
                placements.push_back(item);
            }
        }
        auto land = [&](int x, int y)
        {
            return x >= 0 && y >= 0 && x < LevelMap::Width && y < LevelMap::Height &&
                   map.At(x, y) != Ground::Water && map.At(x, y) != Ground::Bridge;
        };
        const int directions[4][4] = {{-1, 0, 0, -1}, {0, 1, -1, 0}, {1, 0, 0, 1}, {0, -1, 1, 0}};
        for (int y = 0; y < LevelMap::Height; ++y)
        {
            for (int x = 0; x < LevelMap::Width; ++x)
            {
                if (map.At(x, y) != Ground::Water)
                {
                    continue;
                }
                bool bridge = false;
                for (int dy = -1; dy <= 1; ++dy)
                {
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        bridge = bridge || map.At(x + dx, y + dy) == Ground::Bridge;
                    }
                }
                for (int q = 0; q < 4; ++q)
                {
                    const auto& d = directions[q];
                    bool a = land(x + d[0], y + d[1]), b = land(x + d[2], y + d[3]);
                    int resource = a && b                                   ? ShoreOut
                                   : b                                      ? ShoreA
                                   : a                                      ? ShoreB
                                   : land(x + d[0] + d[2], y + d[1] + d[3]) ? ShoreIn
                                                                            : -1;
                    if (resource < 0)
                    {
                        continue;
                    }
                    Placement piece;
                    piece.centre = {x + .5f, y + .5f};
                    piece.resource = resource;
                    piece.yaw = q * skeletal::Pi / 2;
                    placements.push_back(piece);
                    if (!bridge && (resource == ShoreA || resource == ShoreB) &&
                        unit() < resources[Reed]->config.At("density_per_edge_quarter").Number())
                    {
                        float c = std::cos(piece.yaw), sn = std::sin(piece.yaw);
                        piece.centre = piece.centre + Vec2(-.25f * (c + sn), .25f * (sn - c));
                        piece.resource = Reed;
                        const auto& range = resources[Reed]->config.At("scale_range").array;
                        piece.scale = range[0].Number() + unit() * (range[1].Number() - range[0].Number());
                        piece.yaw = unit() * 2 * skeletal::Pi;
                        placements.push_back(piece);
                    }
                }
            }
        }
        unsigned skipped = 0;
        for (const auto& house : placements)
        {
            if ((house.resource != House && house.resource != 6) || NearestVillage(house.centre) != 0)
            {
                continue;
            }
            bool placed = false;
            float c = std::cos(house.yaw), sn = std::sin(house.yaw);
            float front = resources[house.resource]->depth / 2 + 1.1f;
            for (int step : {0, 1, -1, 2, -2, 3, -3, 4, -4})
            {
                Vec2 offset(c * step - sn * front, -sn * step - c * front), centre = house.centre + offset;
                bool safe = true;
                for (float side : {-1.5f, 1.5f})
                {
                    Vec2 post = centre + Vec2(c * side, -sn * side);
                    int x = int(std::floor(post.x)), y = int(std::floor(post.y));
                    safe = safe && land(x, y) && map.At(x, y) != Ground::Path && !map.HousePlot(x, y);
                }
                if (!safe)
                {
                    continue;
                }
                festival.push_back({size_t(house.owner - buildings.data()), house.owner, offset, house.yaw});
                placed = true;
                break;
            }
            if (!placed)
            {
                ++skipped;
            }
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"festival_lantern_placement\",\"skipped_houses\":" + std::to_string(skipped) + "}");
        chunks.assign(ChunkColumns * ChunkRows, {});
        for (size_t i = 0; i < placements.size(); ++i)
        {
            int x = int(placements[i].centre.x) / ChunkSize, y = int(placements[i].centre.y) / ChunkSize;
            if (x >= 0 && y >= 0 && x < ChunkColumns && y < ChunkRows)
            {
                chunks[y * ChunkColumns + x].push_back(i);
            }
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"world_set_placement\",\"seed\":" + std::to_string(map.Seed()) +
            ",\"houses_placed\":" + std::to_string(placed) + ",\"houses_total\":" +
            std::to_string(buildings.size()) + ",\"walkable\":" + std::to_string(map.WalkableCount()) +
            ",\"reachable\":" + std::to_string(map.ReachableCount()) +
            ",\"grass_instances\":" + std::to_string(decorations.size()) +
            ",\"house_collision\":" + (HouseCollisionEnabled ? "true" : "false") + "}");
    }

    void WorldSet::Prepare(Vec2 camera, Vec2 player)
    {
        for (auto& list : visible)
        {
            list.clear();
        }
        faded.clear();
        if (!ready)
        {
            return;
        }
        occlusionCamera = camera;
        cameraMatrix = skeletal::WorldCamera(camera.x, camera.y);
        eye = {camera.x + 100, 81.64966f, camera.y + 100};
        int x0 = (std::max)(0, int(camera.x - 42) / ChunkSize),
            x1 = (std::min)(ChunkColumns - 1, int(camera.x + 42) / ChunkSize);
        int y0 = (std::max)(0, int(camera.y - 42) / ChunkSize),
            y1 = (std::min)(ChunkRows - 1, int(camera.y + 42) / ChunkSize);
        for (int cy = y0; cy <= y1; ++cy)
        {
            for (int cx = x0; cx <= x1; ++cx)
            {
                for (size_t index : chunks[cy * ChunkColumns + cx])
                {
                    auto p = placements[index];
                    int category = Category(p.resource);
                    if (p.resource == GroundMesh && p.edges[0] < 0 && !Enabled(Soil))
                    {
                        continue;
                    }
                    if (!Enabled(category) || (p.owner && !p.owner->IsVisible()))
                    {
                        continue;
                    }
                    Vec2 centre = (p.owner ? p.owner->GetPosition() : p.centre) + p.jitter;
                    const auto& r = *resources[p.resource];
                    Vec2 relative = centre - camera;
                    float sx = 640 + (relative.x - relative.y) * 39,
                          sy = 365 + (relative.x + relative.y) * 19.5f;
                    float radius = (r.width + r.depth) * p.scale * 39, top = r.height * p.scale * 48;
                    if (sx + radius < 0 || sx - radius > 1280 || sy + radius < 0 || sy - radius - top > 720)
                    {
                        continue;
                    }
                    skeletal::MeshInstance instance;
                    instance.transform =
                        skeletal::TRS({centre.x,
                                       p.resource == Soil ? .003f : (p.resource == GroundMesh ? .001f : 0),
                                       centre.y},
                                      {0, std::sin(p.yaw / 2), 0, std::cos(p.yaw / 2)},
                                      {p.scale, p.scale, p.scale});
                    instance.tint = p.tint;
                    instance.edges = p.resource == GroundMesh ? std::array<float, 4>{{0, 0, 0, 0}} : p.edges;
                    if (!FadeInstance(p.resource, index, centre, p.scale, p.yaw, instance))
                    {
                        visible[p.resource].push_back(instance);
                    }
                    PerformanceProfiler::Get().WorldResource(category, 1, 0, 0);
                }
            }
        }
    }

    void WorldSet::DrawBatch(int resource,
                             int primitive,
                             const std::vector<skeletal::MeshInstance>& list,
                             bool alpha,
                             bool soil)
    {
        if (list.empty())
        {
            return;
        }
        auto& r = *resources[resource];
        const auto& material = r.asset.primitives[primitive];
        bool tint =
            r.config.Has("tint_material") && material.materialName == r.config.At("tint_material").String();
        tint = tint || resource == Weapon ||
               (resource == Armour &&
                material.materialName == r.config.At("materials").array.at(0).At("name").String());
        r.renderer.DrawInstances(r.asset, r.bind, primitive, list, cameraMatrix, eye, tint, alpha, soil);
        PerformanceProfiler::Get().WorldResource(Category(resource),
                                                 0,
                                                 1,
                                                 material.indices.size() / 3 * list.size());
    }

    void WorldSet::GroundPass()
    {
        if (Enabled(GroundMaterial))
        {
            for (size_t i = 0; i < resources[GroundMesh]->asset.primitives.size(); ++i)
            {
                DrawBatch(GroundMesh, int(i), visible[GroundMesh], false, true);
            }
        }
        if (Enabled(Soil))
        {
            DrawBatch(Soil, 0, visible[Soil], true, true);
        }
    }

    void WorldSet::OpaquePass()
    {
        struct Batch
        {
            int resource, primitive;
            std::string material;
        };

        std::vector<Batch> batches;
        for (int i = 1; i < ResourceCount; ++i)
        {
            if (i != Soil && i != GroundMesh && Enabled(Category(i)))
            {
                for (size_t p = 0; p < resources[i]->asset.primitives.size(); ++p)
                {
                    batches.push_back({i, int(p), resources[i]->asset.primitives[p].materialName});
                }
            }
        }
        std::stable_sort(batches.begin(),
                         batches.end(),
                         [](const Batch& a, const Batch& b)
                         {
                             return a.material < b.material;
                         });
        for (const auto& batch : batches)
        {
            DrawBatch(batch.resource, batch.primitive, visible[batch.resource], false);
        }
    }

    void WorldSet::AppendTransparent(std::vector<WorldTransparentDraw>& draws)
    {
        for (const auto& item : faded)
        {
            draws.push_back({item.depth,
                             [this, item]()
                             {
                                 const auto& r = *resources[item.resource];
                                 glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                                 for (size_t p = 0; p < r.asset.primitives.size(); ++p)
                                 {
                                     DrawBatch(item.resource, int(p), {item.instance}, false);
                                 }
                                 glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                                 for (size_t p = 0; p < r.asset.primitives.size(); ++p)
                                 {
                                     DrawBatch(item.resource, int(p), {item.instance}, true);
                                 }
                             },
                             true});
        }
    }
} // namespace tutorial

namespace tutorial
{
    int WorldSet::Category(int resource)
    {
        if (resource <= 6)
        {
            return (std::min)(resource, 5);
        }
        if (resource == GroundMesh)
        {
            return GroundMaterial;
        }
        if (resource <= BridgeRail)
        {
            return Bridge;
        }
        if (resource <= Fire)
        {
            return Camp;
        }
        if (resource <= Weapon)
        {
            return Loot;
        }
        if (resource <= Relic)
        {
            return Markers;
        }
        if (resource == Lantern)
        {
            return Lanterns;
        }
        if (resource <= Reed)
        {
            return Shore;
        }
        return Conifers;
    }

    skeletal::Vec3 WorldSet::FlameAnchor() const
    {
        if (!Enabled(Camp))
        {
            return {};
        }
        const auto& a = resources[Fire]->config.At("flame_anchor_m").array;
        return {a.at(0).Number(), a.at(1).Number(), a.at(2).Number()};
    }

    void WorldSet::AddDynamic(int resource,
                              const Actor& actor,
                              float height,
                              float yaw,
                              Color tint,
                              Vec2 offset)
    {
        if (!Enabled(Category(resource)) || !actor.IsVisible() || !actor.IsActive())
        {
            return;
        }
        Vec2 p = actor.GetPosition() + offset;
        const auto& r = *resources[resource];
        auto projected = cameraMatrix;
        float sx = (projected.m[0] * p.x + projected.m[8] * p.y + projected.m[12] + 1) * 640;
        float sy = (1 - projected.m[1] * p.x - projected.m[9] * p.y - projected.m[13]) * 360;
        if (sx < -200 || sx > 1480 || sy < -200 || sy > 920)
        {
            return;
        }
        float scale = r.config.Has("display_scale") ? r.config.At("display_scale").Number() : 1;
        Vec2 actorScale = actor.GetScale();
        height += actor.GetElevation() / 47.76505f;
        yaw += actor.GetRotation();
        skeletal::MeshInstance instance;
        instance.transform =
            skeletal::TRS({p.x, height, p.y},
                          {0, std::sin(yaw / 2), 0, std::cos(yaw / 2)},
                          {scale * actorScale.x, scale * actorScale.y, scale * actorScale.x});
        if (resource == Weapon)
        {
            instance.transform =
                instance.transform *
                skeletal::TRS({}, {std::sin(skeletal::Pi / 4), 0, 0, std::cos(skeletal::Pi / 4)}, {1, 1, 1});
        }
        instance.tint = {{tint.r, tint.g, tint.b, 1}};
        if (!FadeInstance(resource,
                          (1ULL << 63) | (std::uint64_t(actor.GetId()) << 8) | resource,
                          p,
                          scale,
                          yaw,
                          instance))
        {
            visible[resource].push_back(instance);
        }
        PerformanceProfiler::Get().WorldResource(Category(resource), 1, 0, 0);
    }
} // namespace tutorial

namespace tutorial
{
    Vec2 WorldSet::GlowOffset(int resource) const
    {
        if (!Enabled(Category(resource)))
        {
            return {};
        }
        const auto& a = resources[resource]->config.At("glow_anchor_m").array;
        return {39 * (a[0].Number() - a[2].Number()),
                19.5f * (a[0].Number() + a[2].Number()) - 47.76505f * a[1].Number()};
    }

    void WorldSet::PrepareFestival(bool held)
    {
        if (!held || !Enabled(Lanterns))
        {
            return;
        }
        for (const auto& f : festival)
        {
            if (HousePlaced(f.house))
            {
                AddDynamic(Lantern, *f.owner, 0, f.yaw, Color(0xffffff), f.offset);
            }
        }
    }

    bool WorldSet::LanternOffsets(size_t house, std::vector<Vec2>& offsets) const
    {
        if (!Enabled(Lanterns) || !HousePlaced(house))
        {
            return false;
        }
        for (const auto& f : festival)
        {
            if (f.house == house)
            {
                float c = std::cos(f.yaw), s = std::sin(f.yaw);
                for (const auto& a : resources[Lantern]->config.At("light_anchors_m").array)
                {
                    float x = f.offset.x + c * a.array[0].Number() + s * a.array[2].Number();
                    float z = f.offset.y - s * a.array[0].Number() + c * a.array[2].Number();
                    offsets.push_back({39 * (x - z), 19.5f * (x + z) - 47.76505f * a.array[1].Number()});
                }
            }
        }
        return true;
    }
} // namespace tutorial

namespace tutorial
{
    bool WorldSet::TreeMeshEnabled(ActorId id) const
    {
        if (!ready)
        {
            return false;
        }
        auto found = treeCategories.find(id);
        return found != treeCategories.end() && Enabled(found->second);
    }
} // namespace tutorial

namespace tutorial
{
    void WorldSet::SetOcclusionTargets(std::vector<OcclusionTarget> targets, float time)
    {
        occlusionTargets = std::move(targets);
        occlusionDelta = (std::max)(0.f, (std::min)(.1f, time - occlusionTime));
        occlusionTime = time;
    }

    bool WorldSet::FadeInstance(int resource,
                                std::uint64_t key,
                                Vec2 centre,
                                float scale,
                                float yaw,
                                skeletal::MeshInstance& instance)
    {
        if (!(resource == House || resource == 6 || resource == Tree || resource == Conifer ||
              resource == Tent || resource == Lantern))
        {
            return false;
        }
        ProfileScope scope(PerfStage::Occlusion);
        const auto& r = *resources[resource];
        Vec2 d = centre - occlusionCamera;
        float sx = 640 + 39 * (d.x - d.y), sy = 365 + 19.5f * (d.x + d.y);
        float c = std::cos(yaw), s = std::sin(yaw);
        float extentX = (std::abs(c) * r.width + std::abs(s) * r.depth) * scale / 2;
        float extentZ = (std::abs(s) * r.width + std::abs(c) * r.depth) * scale / 2;
        float radius = 39 * (extentX + extentZ), bottom = 19.5f * (extentX + extentZ),
              top = r.height * scale * 47.76505f;
        bool hidden = false;
        if (occluderFadeEnabled)
        {
            for (const auto& target : occlusionTargets)
            {
                Vec2 t = target.position - occlusionCamera;
                float tx = 640 + 39 * (t.x - t.y), ty = 365 + 19.5f * (t.x + t.y);
                bool overlaps = sx - radius < tx + target.halfWidth && sx + radius > tx - target.halfWidth &&
                                sy + bottom > ty - target.height && sy - top - bottom < ty;
                if (!overlaps)
                {
                    continue;
                }
                if (resource == Tree || resource == Conifer || resource == Lantern)
                {
                    if (centre.x + centre.y <= target.position.x + target.position.y + .1f)
                    {
                        continue;
                    }
                    // Crown bounds, independent of the trunk's front/back test.
                    float crownRadius = r.width * .5f * scale;
                    float crownPixels = 39 * 1.41421356f * crownRadius;
                    float crownBottom = sy - top * .35f + 19.5f * 1.41421356f * crownRadius;
                    float crownTop = sy - top - 19.5f * 1.41421356f * crownRadius;
                    if (resource == Lantern)
                    {
                        crownBottom = sy;
                        crownTop = sy - top;
                    }
                    hidden = sx - crownPixels < tx + target.halfWidth &&
                             sx + crownPixels > tx - target.halfWidth && crownBottom > ty - target.height &&
                             crownTop < ty;
                }
                else
                {
                    // Transform the camera-directed segment into the rotated footprint's local frame.
                    Vec2 offset = target.position - centre;
                    float origin[2] = {c * offset.x - s * offset.y, s * offset.x + c * offset.y};
                    float rayLength = r.height * scale * OccluderRayMetresPerHeight;
                    float direction[2] = {(c - s) * .70710678f * rayLength, (s + c) * .70710678f * rayLength};
                    float half[2] = {r.width * scale * .5f + OccluderBodyMargin,
                                     r.depth * scale * .5f + OccluderBodyMargin};
                    float enter = 0, exit = 1;
                    bool hit = true;
                    for (int axis = 0; axis < 2; ++axis)
                    {
                        if (std::abs(direction[axis]) < .00001f)
                        {
                            if (std::abs(origin[axis]) > half[axis])
                            {
                                hit = false;
                            }
                            continue;
                        }
                        float a = (-half[axis] - origin[axis]) / direction[axis],
                              b = (half[axis] - origin[axis]) / direction[axis];
                        if (a > b)
                        {
                            std::swap(a, b);
                        }
                        enter = (std::max)(enter, a);
                        exit = (std::min)(exit, b);
                    }
                    hidden = hit && enter <= exit && exit > .001f;
                }
                if (hidden)
                {
                    break;
                }
            }
        }
        auto entry = occluderAlphas.emplace(key, 1.f);
        float& alpha = entry.first->second;
        float target = hidden ? OccluderFadeAlpha : 1.f;
        float step = (1 - OccluderFadeAlpha) * occlusionDelta /
                     (hidden ? OccluderFadeOutSeconds : OccluderFadeInSeconds);
        alpha = alpha > target ? (std::max)(target, alpha - step) : (std::min)(target, alpha + step);
        if (alpha >= .999f)
        {
            return false;
        }
        instance.tint[3] = alpha;
        float depth = cameraMatrix.m[2] * centre.x + cameraMatrix.m[10] * centre.y + cameraMatrix.m[14] -
                      r.height * scale * .25f / 256;
        faded.push_back({instance, depth, resource});
        PerformanceProfiler::Get().Count(PerfCounter::OccludersFaded);
        return true;
    }
} // namespace tutorial
