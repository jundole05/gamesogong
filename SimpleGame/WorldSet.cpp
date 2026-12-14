#include "WorldSet.h"
#include "WorldCamera.h"
#include "RpgProgress.h"
#include <windows.h>
#include <random>
#include <sstream>

namespace tutorial
{
    namespace
    {
        const char* ResourceKeys[] = {"wolf",
                                      "tree_broadleaf",
                                      "rock_fieldstone",
                                      "grass_clump",
                                      "soil_tile_2m",
                                      "cottage_4x4",
                                      "cottage_4x6",
                                      "grass_ground_2m",
                                      "bridge_deck_1m",
                                      "bridge_rail_1m",
                                      "camp_tent",
                                      "campfire",
                                      "loot_coin_pile",
                                      "loot_potion",
                                      "loot_armour",
                                      "loot_weapon",
                                      "herb_marker",
                                      "seraph_relic",
                                      "festival_lanterns",
                                      "shore_edge_a",
                                      "shore_edge_b",
                                      "shore_corner_out",
                                      "shore_corner_in",
                                      "reed_clump",
                                      "tree_conifer",
                                      "bld_pine_house_a",
                                      "bld_pine_house_b",
                                      "bld_pine_landmark",
                                      "bld_amber_house_a",
                                      "bld_amber_house_b",
                                      "bld_amber_landmark",
                                      "bld_mist_house_a",
                                      "bld_mist_house_b",
                                      "bld_mist_landmark",
                                      "bld_ember_house_a",
                                      "bld_ember_house_b",
                                      "bld_ember_landmark",
                                      "prop_pine_mushrooms",
                                      "prop_pine_log_bench",
                                      "prop_pine_vine_lantern",
                                      "prop_pine_birdhouse",
                                      "prop_pine_firewood",
                                      "prop_amber_reeds",
                                      "prop_amber_rowboat",
                                      "prop_amber_stepping_stones",
                                      "prop_amber_fish_rack",
                                      "prop_amber_hay_bales",
                                      "prop_mist_sailboat",
                                      "prop_mist_net_rack",
                                      "prop_mist_rope_coils",
                                      "prop_mist_buoys",
                                      "prop_mist_mooring_post",
                                      "prop_ember_well",
                                      "prop_ember_forge",
                                      "prop_ember_banner",
                                      "prop_ember_stone_wall",
                                      "prop_ember_cart",
                                      "field_sign_post",
                                      "field_sign_arrow",
                                      "field_cairn",
                                      "field_rest_stop",
                                      "field_ruined_tower",
                                      "field_stone_circle",
                                      "field_abandoned_cart",
                                      "field_shrine",
                                      "landmark_old_fortress",
                                      "landmark_seraph_fall",
                                      "landmark_mist_marsh",
                                      "landmark_ember_highland",
                                      "region_fortress_wall",
                                      "region_fortress_catapult",
                                      "region_seraph_crystal",
                                      "region_seraph_shard",
                                      "region_marsh_tree",
                                      "region_marsh_hut",
                                      "region_ember_vent",
                                      "region_ember_pillars",
                                      "chest_closed",
                                      "chest_open",
                                      "waystone",
                                      "quest_board",
                                      "village_treasury",
                                      "loot_weapon_guardian_t1",
                                      "loot_weapon_guardian_t2",
                                      "loot_weapon_guardian_t3",
                                      "loot_weapon_guardian_t4",
                                      "loot_weapon_tracker_t1",
                                      "loot_weapon_tracker_t2",
                                      "loot_weapon_tracker_t3",
                                      "loot_weapon_tracker_t4",
                                      "loot_weapon_vanguard_t1",
                                      "loot_weapon_vanguard_t2",
                                      "loot_weapon_vanguard_t3",
                                      "loot_weapon_vanguard_t4",
                                      "loot_weapon_breaker_t1",
                                      "loot_weapon_breaker_t2",
                                      "loot_weapon_breaker_t3",
                                      "loot_weapon_breaker_t4",
                                      "loot_weapon_warden_t1",
                                      "loot_weapon_warden_t2",
                                      "loot_weapon_warden_t3",
                                      "loot_weapon_warden_t4",
                                      "loot_weapon_wanderer_t1",
                                      "loot_weapon_wanderer_t2",
                                      "loot_weapon_wanderer_t3",
                                      "loot_weapon_wanderer_t4",
                                      "loot_weapon_king_t5",
                                      "loot_weapon_shadow_t5",
                                      "loot_weapon_ember_t5",
                                      "loot_armor_guardian_t1",
                                      "loot_armor_guardian_t2",
                                      "loot_armor_guardian_t3",
                                      "loot_armor_guardian_t4",
                                      "loot_armor_tracker_t1",
                                      "loot_armor_tracker_t2",
                                      "loot_armor_tracker_t3",
                                      "loot_armor_tracker_t4",
                                      "loot_armor_vanguard_t1",
                                      "loot_armor_vanguard_t2",
                                      "loot_armor_vanguard_t3",
                                      "loot_armor_vanguard_t4",
                                      "loot_armor_breaker_t1",
                                      "loot_armor_breaker_t2",
                                      "loot_armor_breaker_t3",
                                      "loot_armor_breaker_t4",
                                      "loot_armor_warden_t1",
                                      "loot_armor_warden_t2",
                                      "loot_armor_warden_t3",
                                      "loot_armor_warden_t4",
                                      "loot_armor_wanderer_t1",
                                      "loot_armor_wanderer_t2",
                                      "loot_armor_wanderer_t3",
                                      "loot_armor_wanderer_t4",
                                      "loot_armor_king_t5",
                                      "loot_armor_shadow_t5",
                                      "loot_armor_ember_t5"};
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

    std::wstring WorldSet::EquipmentFolder() const
    {
        return root + L"/Resources/Characters/Human/Equipment_v001/Exports/";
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
            std::wstring file = root + L"/Resources/Game/WorldSet_v026/world_set_manifest_v026.json";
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
            if (manifest.At("version").String() != "world_set_v026")
            {
                throw std::runtime_error("manifest version");
            }
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"world_set_manifest\",\"version\":\"" +
                                                  manifest.At("version").String() + "\"}");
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
                if (i >= PineHouseA && i <= EmberLandmark &&
                    (r.config.At("village").Number() != (i - PineHouseA) / 3 + 1 ||
                     r.config.At("role").String() != ((i - PineHouseA) % 3 == 2 ? "landmark" : "house")))
                {
                    error += Wide(ResourceKeys[i]) + L": 마을 또는 건물 역할이 맞지 않습니다.\n";
                    continue;
                }
                if (i >= PineMushrooms && i <= EmberCart)
                {
                    std::string placement = r.config.At("placement").String();
                    if (r.config.At("village").Number() != (i - PineMushrooms) / 5 + 1 ||
                        (placement != "land" && placement != "water" && placement != "shallow water" &&
                         placement != "water edge" && placement != "sea"))
                    {
                        error += Wide(ResourceKeys[i]) + L": 소품의 마을 또는 배치 규격이 맞지 않습니다.\n";
                        continue;
                    }
                }
                if (i >= SignPost && i <= Shrine)
                {
                    if (r.config.At("use").String() != (i <= RestStop ? "road" : "field"))
                    {
                        throw std::runtime_error("field resource use");
                    }
                    if (i == SignArrow)
                    {
                        const auto& heights = r.config.At("arrow_heights_m").array;
                        if (heights.size() < 2 || heights.size() > 4)
                        {
                            throw std::runtime_error("sign arrow heights");
                        }
                        for (const auto& height : heights)
                        {
                            if (height.Number() <= 0 || height.Number() > resources[SignPost]->height)
                            {
                                throw std::runtime_error("sign arrow height range");
                            }
                        }
                    }
                }
                if (i >= LandmarkFortress && i <= LandmarkEmber &&
                    (r.config.At("use").String() != "landmark" ||
                     r.config.At("region").Number() != i - LandmarkFortress))
                {
                    throw std::runtime_error("landmark resource region");
                }
                if (i >= RegionFortressWall && i <= RegionEmberPillars &&
                    (r.config.At("use").String() != "region" ||
                     r.config.At("region").Number() != (i - RegionFortressWall) / 2))
                {
                    throw std::runtime_error("region prop resource region");
                }
                if ((i == ChestClosed || i == ChestOpen) && r.config.At("use").String() != "chest")
                {
                    throw std::runtime_error("chest resource use");
                }
                if ((i == Waystone || i == QuestBoard) && r.config.At("use").String() != "travel")
                {
                    throw std::runtime_error("travel resource use");
                }
                if (i == VillageTreasury && r.config.At("use").String() != "economy")
                {
                    throw std::runtime_error("economy resource use");
                }
                if (i >= LootWeaponFirst)
                {
                    const int offset = (i - LootWeaponFirst) % LootPerKind;
                    const bool legend = offset >= LootPerKind - EquipmentItem::LegendVariants;
                    const int first = LootPerKind - EquipmentItem::LegendVariants;
                    if (r.config.At("kind").String() != (i < LootArmorFirst ? "weapon" : "armor") ||
                        r.config.At("variant").Number() != (legend ? offset - first : offset / 4) ||
                        r.config.At("tier").Number() != (legend ? EquipmentItem::LegendTier : offset % 4 + 1))
                    {
                        throw std::runtime_error("equipment loot identity");
                    }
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
            if (!layoutOnly)
            {
                LoadEnemies(error);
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
        villageProps.clear();
        fieldProps.clear();
        chestSites.clear();
        waystoneSites.clear();
        questBoardSites.clear();
        treasurySites.clear();
        signLabels.clear();
        occlusionUpdated.clear();
        wolves.clear();
        chunks.clear();
        for (auto& enemy : enemyAssets)
        {
            if (enemy)
            {
                enemy->data.renderer.Shutdown();
            }
        }
        enemyAssets = {};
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
        if (category == Wolf)
        {
            for (int kind = 0; kind < 3; ++kind)
            {
                if (EnemyResource(kind).resource)
                {
                    return true;
                }
            }
            return false;
        }
        if (category == Loot)
        {
            for (int i = Coin; i < ResourceCount; ++i)
            {
                if (Category(i) == Loot && resources[i]->loaded)
                {
                    return true;
                }
            }
            return false;
        }
        if (category == House || category == VillageProps || category == FieldProps)
        {
            for (int i = 0; i < ResourceCount; ++i)
            {
                if ((category == House          ? BuildingResource(i)
                     : category == VillageProps ? i >= PineMushrooms && i <= EmberCart
                                                : i >= SignPost && i <= VillageTreasury) &&
                    resources[i]->loaded)
                {
                    return true;
                }
            }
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

    int WorldSet::LootResource(ItemKind kind, const EquipmentItem& item) const
    {
        if (!Enabled(Loot))
        {
            return -1;
        }
        int fallback = kind == ItemKind::Coin     ? Coin
                       : kind == ItemKind::Potion ? Potion
                       : kind == ItemKind::Armor  ? Armour
                                                  : Weapon;
        if ((kind == ItemKind::Weapon || kind == ItemKind::Armor) && !item.Empty())
        {
            const int offset = item.Legendary()
                                   ? LootPerKind - EquipmentItem::LegendVariants + item.variant
                                   : item.variant * (EquipmentItem::LegendTier - 1) + item.tier - 1;
            const int resource = (kind == ItemKind::Armor ? LootArmorFirst : LootWeaponFirst) + offset;
            if (offset >= 0 && offset < LootPerKind && resources[resource]->loaded)
            {
                return resource;
            }
        }
        return resources[fallback]->loaded ? fallback : -1;
    }

    bool WorldSet::HousePlaced(size_t index) const
    {
        return Enabled(House) && index < housePlaced.size() && housePlaced[index] &&
               houseResources[index] >= 0 && resources[houseResources[index]]->loaded;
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

    bool WorldSet::IsDockLanding(Vec2 position) const
    {
        for (size_t i = 0; i < houseResources.size(); ++i)
        {
            Vec2 entrance;
            if (houseResources[i] != MistLandmark || !HousePlaced(i) || !HouseEntrance(i, entrance))
            {
                continue;
            }
            Vec2 delta = position - entrance;
            if (delta.x * delta.x + delta.y * delta.y < 1.25f * 1.25f)
            {
                return true;
            }
        }
        return false;
    }

    float WorldSet::RoofHeight(size_t house) const
    {
        return HousePlaced(house) ? resources[houseResources[house]]
                                        ->config.At("bounds_m")
                                        .At("max_xyz_blender")
                                        .array.at(2)
                                        .Number()
                                  : 0;
    }

    float WorldSet::WolfHeight(int kind) const
    {
        auto visual = EnemyResource(kind);
        return EnemyMeshEnabled(kind) ? visual.resource->height * visual.scale : 1.4f;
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
        for (const auto& enemy : enemyAssets)
        {
            if (enemy)
            {
                bytes += enemy->data.renderer.BufferBytes();
            }
        }
        return bytes;
    }

    void WorldSet::VisitDecorationActors(const ActorVisitor& visitor)
    {
        for (auto& actor : decorations)
        {
            visitor(actor);
        }
        for (auto& actor : villageProps)
        {
            visitor(actor);
        }
        for (auto& actor : fieldProps)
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
        villageProps.clear();
        fieldProps.clear();
        chestSites.clear();
        waystoneSites.clear();
        questBoardSites.clear();
        treasurySites.clear();
        signLabels.clear();
        occlusionUpdated.clear();
        decorations.reserve(LevelMap::CellCount);
        wolves.clear();
        map.ClearHousePlots(HouseCollisionEnabled);
        housePlaced.assign(buildings.size(), false);
        std::mt19937 random(map.Seed() ^ 0x574f524cU);
        auto unit = [&]()
        {
            return float(random() >> 8) / 16777216.f;
        };
        static_assert(sizeof(ResourceKeys) / sizeof(*ResourceKeys) == ResourceCount, "resource keys");
        std::vector<Vec2> protectedEntrances = protectedPoints;
        unsigned placed = 0;
        houseResources.assign(buildings.size(), -1);
        houseEntrances.assign(buildings.size(), {});
        entranceValid.assign(buildings.size(), false);
        std::array<int, 5> villageSlots{};
        // Columns: landmark, clinic, trade, workshop, inn, storehouse.
        const int villageModels[4][6] = {
            {PineLandmark, PineHouseA, PineHouseB, PineHouseA, PineHouseB, PineHouseA},
            {AmberLandmark, AmberHouseA, AmberHouseB, AmberHouseA, AmberHouseA, AmberHouseB},
            {MistLandmark, MistHouseA, MistHouseB, MistHouseA, MistHouseA, MistHouseB},
            {EmberLandmark, EmberHouseA, EmberHouseB, EmberHouseA, EmberHouseB, EmberHouseB}};
        auto rotate = [](Vec2 point, float yaw)
        {
            float c = std::cos(yaw), sn = std::sin(yaw);
            return Vec2(c * point.x - sn * point.y, -sn * point.x - c * point.y);
        };
        auto water = [&](Vec2 point)
        {
            return map.At(int(std::floor(point.x)), int(std::floor(point.y))) == Ground::Water;
        };
        for (size_t index = 0; index < buildings.size(); ++index)
        {
            auto& building = buildings[index];
            Vec2 original = building.GetPosition();
            int village = NearestVillage(original), slot = villageSlots[village]++;
            std::wstring name = building.GetName();
            bool large =
                name.find(L"빵집") != std::wstring::npos || name.find(L"여행자 숙소") != std::wstring::npos;
            int primary = village == 0 ? (large ? 6 : House) : villageModels[village - 1][slot % 6];
            std::vector<int> choices{primary};
            if (village == 0)
            {
                if (large)
                {
                    choices.push_back(House);
                }
            }
            else
            {
                int base = PineHouseA + (village - 1) * 3;
                for (int alternate : {base, base + 1})
                {
                    if (std::find(choices.begin(), choices.end(), alternate) == choices.end())
                    {
                        choices.push_back(alternate);
                    }
                }
                if (slot == 0)
                {
                    original = VillageDefinitions()[village].centre + Vec2(10, 10);
                }
                if (village == 2)
                {
                    const Vec2 offsets[] = {{-9, 0}, {-5, -8}, {9, 0}, {4, 8}, {3, -8}, {-4, 8}};
                    original = LevelMap::AmberLake() + offsets[slot % 6];
                }
                if (village == 3)
                {
                    const float offsets[] = {6, -18, -8, 17, -26, 26};
                    original = {VillageDefinitions()[village].centre.x + offsets[slot % 6],
                                float(LevelMap::SeaStart) - (slot == 0 ? 2.5f : 5.5f)};
                }
            }
            for (int resource : choices)
            {
                if (housePlaced[index] || !resources[resource]->loaded)
                {
                    continue;
                }
                const auto& r = *resources[resource];
                bool themed = resource >= PineHouseA;
                int limit = village == 0 ? 18 : 32;
                const auto& bounds = r.config.At("bounds_m");
                const auto& minimum = bounds.At("min_xyz_blender").array;
                const auto& maximum = bounds.At("max_xyz_blender").array;
                for (int radius = 0; radius <= limit && !housePlaced[index]; ++radius)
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
                            if (VillageAt(centre, float(limit)) != village)
                            {
                                continue;
                            }
                            Vec2 direction = VillageDefinitions()[village].centre - centre;
                            if (village == 2)
                            {
                                direction = centre - LevelMap::AmberLake(); // Door toward land.
                            }
                            if (village == 3)
                            {
                                direction = {0, 1}; // Harbour fronts/dock toward the sea.
                            }
                            int preferred =
                                int(std::round(std::atan2(-direction.x, -direction.y) / (skeletal::Pi / 2)));
                            if (resource == AmberLandmark)
                            {
                                Vec2 d = LevelMap::AmberLake() - centre;
                                preferred =
                                    int(std::round(std::atan2(-d.y, d.x) / (skeletal::Pi / 2))); // +X wheel.
                            }
                            for (int turn = 0; turn < (village == 0 ? 2 : 4); ++turn)
                            {
                                int quarter = preferred + turn;
                                if ((village == 2 || village == 3) && turn != 0)
                                {
                                    continue;
                                }
                                float yaw = quarter * skeletal::Pi / 2;
                                Vec2 half = quarter % 2 ? Vec2(r.depth / 2, r.width / 2)
                                                        : Vec2(r.width / 2, r.depth / 2);
                                Vec2 offset = themed
                                                  ? rotate({(minimum[0].Number() + maximum[0].Number()) / 2,
                                                            (minimum[1].Number() + maximum[1].Number()) / 2},
                                                           yaw)
                                                  : Vec2();
                                float front = themed ? maximum[1].Number() + 1.5f : r.depth / 2 + .9f;
                                if (resource == MistLandmark)
                                {
                                    front = minimum[1].Number() - 1.5f; // Land side of the dock.
                                }
                                Vec2 door = centre + rotate({0, front}, yaw);
                                if (themed && !map.CanStand(door))
                                {
                                    continue;
                                }
                                if (resource == AmberLandmark &&
                                    !water(centre + rotate({maximum[0].Number(), 0}, yaw)))
                                {
                                    continue;
                                }
                                if ((resource == AmberHouseA || resource == AmberHouseB) &&
                                    !water(centre + rotate({0, minimum[1].Number() - .2f}, yaw)))
                                {
                                    continue;
                                }
                                if (resource == MistLandmark &&
                                    !water(centre + rotate({0, maximum[1].Number()}, yaw)))
                                {
                                    continue;
                                }
                                if ((resource == MistHouseA || resource == MistHouseB) &&
                                    !water(centre + rotate({0, maximum[1].Number() + 3.5f}, yaw)))
                                {
                                    continue;
                                }
                                bool overWater = village == 2 || resource == MistLandmark;
                                if (!map.ReserveHouse(centre + offset, half, protectedEntrances, overWater))
                                {
                                    continue;
                                }
                                building.SetPosition(centre);
                                building.SetRenderHalfExtent(
                                    {(r.width + r.depth) * 39,
                                     r.height * 47.76505f + (r.width + r.depth) * 19.5f + 24});
                                housePlaced[index] = true;
                                houseResources[index] = resource;
                                ++placed;
                                Placement item;
                                item.owner = &building;
                                item.centre = centre;
                                item.resource = resource;
                                item.villageSlot = slot;
                                item.yaw = yaw;
                                if (village == 0)
                                {
                                    Color tint(VillageDefinitions()[village].tint);
                                    item.tint = {{tint.r, tint.g, tint.b, 1}};
                                }
                                placements.push_back(item);
                                float best = 1e9f;
                                for (int y = -4; y <= 4; ++y)
                                {
                                    for (int x = -4; x <= 4; ++x)
                                    {
                                        Vec2 point(std::floor(door.x) + .5f + x,
                                                   std::floor(door.y) + .5f + y);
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
                                if (entranceValid[index] && village != 0)
                                {
                                    protectedEntrances.push_back(houseEntrances[index]);
                                }
                                PerformanceProfiler::Get().WorldEvent(
                                    "{\"event\":\"village_building_placement\",\"village\":" +
                                    std::to_string(village) + ",\"slot\":" + std::to_string(slot) +
                                    ",\"resource\":\"" + ResourceKeys[resource] +
                                    "\",\"x\":" + std::to_string(centre.x) +
                                    ",\"z\":" + std::to_string(centre.y) + ",\"yaw\":" + std::to_string(yaw) +
                                    ",\"alternate\":" + (resource == primary ? "false" : "true") + "}");
                                break;
                            }
                        }
                    }
                }
            }
            if (!housePlaced[index])
            {
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"village_building_unplaced\",\"village\":" + std::to_string(village) +
                    ",\"slot\":" + std::to_string(slot) + "}");
            }
        }
        for (const Actor* actor : scenery)
        {
            Vec2 position = actor->GetPosition();
            int resource = map.At(int(position.x), int(position.y)) == Ground::Tree ? Tree : Rock;
            if (resource == Tree &&
                (Distance(position, VillageDefinitions()[1].centre) <= 14 || unit() < .15f))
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
            if (!BuildingResource(house.resource) || NearestVillage(house.centre) != 0)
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
        RebuildChunks();
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"world_set_placement\",\"seed\":" + std::to_string(map.Seed()) +
            ",\"houses_placed\":" + std::to_string(placed) + ",\"houses_total\":" +
            std::to_string(buildings.size()) + ",\"walkable\":" + std::to_string(map.WalkableCount()) +
            ",\"reachable\":" + std::to_string(map.ReachableCount()) +
            ",\"grass_instances\":" + std::to_string(decorations.size()) +
            ",\"house_collision\":" + (HouseCollisionEnabled ? "true" : "false") + "}");
    }

    const char* WorldSet::ResourceKey(int resource)
    {
        return ResourceKeys[resource];
    }

    void WorldSet::RebuildChunks()
    {
        chunks.assign(ChunkColumns * ChunkRows, {});
        for (size_t i = 0; i < placements.size(); ++i)
        {
            int x = int(placements[i].centre.x) / ChunkSize, y = int(placements[i].centre.y) / ChunkSize;
            if (x >= 0 && y >= 0 && x < ChunkColumns && y < ChunkRows)
            {
                chunks[y * ChunkColumns + x].push_back(i);
            }
        }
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
        int x0 = (std::max)(0, int(camera.x - 64) / ChunkSize),
            x1 = (std::min)(ChunkColumns - 1, int(camera.x + 64) / ChunkSize);
        int y0 = (std::max)(0, int(camera.y - 64) / ChunkSize),
            y1 = (std::min)(ChunkRows - 1, int(camera.y + 64) / ChunkSize);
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
                    const auto& r = *resources[p.resource];
                    if (!r.loaded || !Enabled(category) || (p.owner && !p.owner->IsVisible()))
                    {
                        continue;
                    }
                    Vec2 centre = (p.owner ? p.owner->GetPosition() : p.centre) + p.jitter;
                    Vec2 relative = centre - camera;
                    float sx = 640 + (relative.x - relative.y) * 39,
                          sy = 365 + (relative.x + relative.y) * 19.5f;
                    float radius = (r.width + r.depth) * p.scale * 39,
                          top = (r.height * p.scale + p.elevation) * 48;
                    if (sx + radius < 0 || sx - radius > 1280 || sy + radius < 0 || sy - radius - top > 720)
                    {
                        continue;
                    }
                    skeletal::MeshInstance instance;
                    instance.transform = skeletal::TRS(
                        {centre.x,
                         p.elevation + (p.resource == Soil ? .003f : (p.resource == GroundMesh ? .001f : 0)),
                         centre.y},
                        {0, std::sin(p.yaw / 2), 0, std::cos(p.yaw / 2)},
                        {p.scale, p.scale, p.scale});
                    instance.tint = p.tint;
                    instance.edges = p.resource == GroundMesh ? std::array<float, 4>{{0, 0, 0, 0}} : p.edges;
                    std::uint64_t fadeKey = (p.resource == SignPost || p.resource == SignArrow) && p.owner
                                                ? (1ULL << 62) | p.owner->GetId()
                                                : index;
                    if (!FadeInstance(p.resource, fadeKey, centre, p.scale, p.yaw, instance))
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
        auto draw = [&]()
        {
            r.renderer.DrawInstances(r.asset, r.bind, primitive, list, cameraMatrix, eye, tint, alpha, soil);
        };
        if (resource >= PineHouseA && resource <= EmberLandmark)
        {
            // CPU submission, including both passes of a faded building; this is not GPU elapsed time.
            auto stage = static_cast<PerfStage>(int(PerfStage::PineBuildings) + (resource - PineHouseA) / 3);
            ProfileScope scope(stage);
            draw();
        }
        else
        {
            draw();
        }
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
            if (i != Soil && i != GroundMesh && resources[i]->loaded && Enabled(Category(i)))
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
        if (resource >= LootWeaponFirst && resource < ResourceCount)
        {
            return Loot;
        }
        if (resource >= SignPost && resource <= VillageTreasury)
        {
            return FieldProps;
        }
        if (resource >= PineMushrooms && resource <= EmberCart)
        {
            return VillageProps;
        }
        if (BuildingResource(resource))
        {
            return House;
        }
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

    bool WorldSet::BuildingResource(int resource)
    {
        return resource == House || resource == 6 || (resource >= PineHouseA && resource <= EmberLandmark);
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
        // Enabled() is false until the manifest has loaded; check it before touching the resource slot.
        if (resource < 0 || resource >= ResourceCount || !Enabled(Category(resource)) ||
            !resources[resource] || !resources[resource]->loaded || !actor.IsVisible() || !actor.IsActive())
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
        occlusionUpdated.clear();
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
        int boundsResource = resource == SignArrow ? SignPost : resource;
        if (resource == SignArrow)
        {
            yaw = 0; // Arrow boards inherit the post's footprint and fade, not their thin rotated bounds.
        }
        bool tallProp = ((boundsResource >= PineMushrooms && boundsResource <= EmberCart) ||
                         (boundsResource >= SignPost && boundsResource <= VillageTreasury)) &&
                        resources[boundsResource]->height > 2;
        if (!(tallProp || BuildingResource(resource) || resource == Tree || resource == Conifer ||
              resource == Tent || resource == Lantern))
        {
            return false;
        }
        ProfileScope scope(PerfStage::Occlusion);
        const auto& r = *resources[boundsResource];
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
                    Vec2 footprintCentre = centre;
                    if ((resource >= PineHouseA && resource <= EmberLandmark) || tallProp)
                    {
                        const auto& bounds = r.config.At("bounds_m");
                        float x = (bounds.At("min_xyz_blender").array[0].Number() +
                                   bounds.At("max_xyz_blender").array[0].Number()) /
                                  2;
                        float y = (bounds.At("min_xyz_blender").array[1].Number() +
                                   bounds.At("max_xyz_blender").array[1].Number()) /
                                  2;
                        footprintCentre = centre + Vec2(c * x - s * y, -s * x - c * y) * scale;
                    }
                    Vec2 offset = target.position - footprintCentre;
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
        if (occlusionUpdated.insert(key).second)
        {
            alpha = alpha > target ? (std::max)(target, alpha - step) : (std::min)(target, alpha + step);
        }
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
