#include "WorldMonitor.h"
#include "FirstLevel.h"
#include "PerformanceProfiler.h"
#include "VillageEconomy.h"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

namespace tutorial
{
    namespace
    {
        std::string Quote(const std::string& value)
        {
            std::ostringstream json;
            json << '"';
            for (unsigned char c : value)
            {
                if (c == '"' || c == '\\')
                {
                    json << '\\' << c;
                }
                else if (c < 32)
                {
                    json << "\\u" << std::hex << std::setw(4) << std::setfill('0') << int(c);
                }
                else
                {
                    json << c;
                }
            }
            json << '"';
            return json.str();
        }

        std::string Quote(const std::wstring& value)
        {
            int size = WideCharToMultiByte(CP_UTF8,
                                           0,
                                           value.data(),
                                           int(value.size()),
                                           nullptr,
                                           0,
                                           nullptr,
                                           nullptr);
            std::string text(size, '\0');
            if (size > 0)
            {
                WideCharToMultiByte(CP_UTF8,
                                    0,
                                    value.data(),
                                    int(value.size()),
                                    &text[0],
                                    size,
                                    nullptr,
                                    nullptr);
            }
            return Quote(text);
        }
    } // namespace

    std::string FirstLevel::MonitoringSnapshot(bool focused) const
    {
        std::ostringstream json;
        json.imbue(std::locale::classic());
        int npcAlive = keeper.IsDestroyed() ? 0 : 1, mobAlive = 0;
        for (const auto& npc : residents)
        {
            if (npc.health > 0)
            {
                ++npcAlive;
            }
        }
        for (const auto& mob : enemies)
        {
            if (mob.health > 0)
            {
                ++mobAlive;
            }
        }
        const char* status = opening.Playing()        ? "opening"
                             : !sessionActive         ? "intro"
                             : cutscene.kind != 0     ? "cutscene"
                             : Paused()               ? "paused"
                             : screen != Screen::Play ? "menu"
                                                      : "running";
        int mobsByKind[3] = {}, mobsAliveByKind[3] = {};
        for (const auto& mob : enemies)
        {
            if (IsBoss(mob.kind))
            {
                continue;
            }
            int kind = (std::max)(0, mob.kind);
            ++mobsByKind[kind];
            mobsAliveByKind[kind] += mob.health > 0 ? 1 : 0;
        }
        json << "{\"world_id\":\"WORLD_ERMARIN\",\"name\":" << Quote(std::wstring(L"에르마린"))
             << ",\"simulation_status\":" << Quote(std::string(status))
             << ",\"window_focused\":" << (focused ? "true" : "false") << ",\"world_day\":" << world.day
             << ",\"world_seconds\":" << world.elapsed << ",\"time_segment\":" << world.segment
             << ",\"player_region_id\":" << Quote(world.region)
             << ",\"counts\":{\"npc_total\":" << residents.size() + 1 << ",\"npc_alive\":" << npcAlive
             << ",\"npc_dead\":" << residents.size() + 1 - npcAlive << ",\"mob_total\":" << enemies.size()
             << ",\"mob_alive\":" << mobAlive << ",\"mob_respawning\":" << enemies.size() - mobAlive << "}"
             << ",\"mobs_by_kind\":[";
        for (int k = 0; k < 3; ++k)
        {
            json << (k ? "," : "") << "{\"kind\":" << k << ",\"name\":" << Quote(std::wstring(MonsterName(k)))
                 << ",\"total\":" << mobsByKind[k] << ",\"alive\":" << mobsAliveByKind[k] << '}';
        }
        Vec2 hero = player.GetPosition();
        int nextExperience = progress.NextLevelExperience();
        const Enemy* boss = world.bossKind >= 0 ? Boss() : nullptr;
        json << "],\"monster_growth\":" << MonsterGrowth(world.day, progress.level)
             << ",\"boss\":{\"active\":" << (boss ? "true" : "false")
             << ",\"name\":" << Quote(boss ? boss->GetName() : std::wstring())
             << ",\"place\":" << Quote(boss ? PlaceName(boss->GetPosition()) : std::wstring())
             << ",\"level\":" << (boss ? boss->level : 0) << ",\"health\":" << (boss ? boss->health : 0)
             << ",\"max_health\":" << (boss ? boss->maxHealth : 0)
             << ",\"seconds_left\":" << (boss ? (std::max)(0, int(world.bossUntil - world.elapsed)) : 0)
             << ",\"next_in\":" << (boss ? 0 : (std::max)(0, int(world.nextBoss - world.elapsed)))
             << ",\"defeated\":" << world.bossesDefeated << "}";
        json << ",\"player\":{\"level\":" << progress.level << ",\"experience\":" << progress.experience
             << ",\"next_experience\":" << nextExperience << ",\"health\":" << health
             << ",\"max_health\":" << progress.MaxHealth() << ",\"attack\":" << progress.AttackPower()
             << ",\"defense\":" << progress.Defense() << ",\"unspent_points\":" << progress.points
             << ",\"coins\":" << progress.coins << ",\"shop_spent\":" << progress.shopSpent
             << ",\"shop_earned\":" << progress.shopEarned << ",\"shop_trades\":" << progress.shopTrades
             << ",\"potions\":" << progress.potions << ",\"herbs\":" << world.herbs
             << ",\"kills\":" << progress.kills << ",\"bag_used\":"
             << (int(progress.bag.size()) - std::count_if(progress.bag.begin(),
                                                          progress.bag.end(),
                                                          [](const EquipmentItem& item)
                                                          {
                                                              return item.Empty();
                                                          }))
             << ",\"bag_size\":" << progress.bag.size() << ",\"weapon\":"
             << Quote(progress.equipped[0].Empty() ? std::wstring(L"없음") : progress.equipped[0].Name())
             << ",\"armor\":"
             << Quote(progress.equipped[1].Empty() ? std::wstring(L"없음") : progress.equipped[1].Name())
             << ",\"region_id\":" << Quote(RegionAt(hero)) << ",\"position\":{\"x\":" << hero.x
             << ",\"y\":" << hero.y << "}},\"quests\":[";
        static const char* questStates[] = {"active", "turn_in", "done", "failed"};
        bool firstQuest = true;
        for (const auto& line : QuestLines())
        {
            json << (firstQuest ? "" : ",") << "{\"title\":" << Quote(std::wstring(line.title))
                 << ",\"objective\":" << Quote(line.objective) << ",\"state\":\""
                 << questStates[static_cast<int>(line.state)] << "\"}";
            firstQuest = false;
        }
        json << (firstQuest ? "" : ",") << "{\"title\":" << Quote(std::wstring(L"모험가의 성장"))
             << ",\"objective\":" << Quote(GrowthObjective()) << ",\"state\":\""
             << (progress.level >= 5 && allocatedPoint ? "done" : "active") << "\"}]"
             << ",\"map\":{\"width_tiles\":" << LevelMap::Width << ",\"height_tiles\":" << LevelMap::Height
             << ",\"adjacent_road_tiles\":" << int(RoadPaths()[0].Length())
             << ",\"base_travel_seconds\":" << int(RoadPaths()[0].Length() / 4.8f) << "}"
             << ",\"villages\":[";
        for (int i = 0; i < 5; ++i)
        {
            if (i)
            {
                json << ',';
            }
            const auto& definition = VillageDefinitions()[i];
            const auto& village = world.villages[i];
            int population = i == 0 && !keeper.IsDestroyed() ? 1 : 0;
            int present = i == VillageAt(keeper.GetPosition()) && !keeper.IsDestroyed() ? 1 : 0;
            int traveling = 0;
            for (const auto& npc : residents)
            {
                if (npc.health > 0 && npc.IsActive() && npc.homeVillage == i)
                {
                    ++population;
                }
                if (npc.health > 0 && npc.IsActive() && VillageAt(npc.GetPosition()) == i)
                {
                    ++present;
                }
                if (npc.health > 0 && npc.courier && npc.homeVillage == i && npc.destinationVillage >= 0)
                {
                    ++traveling;
                }
            }
            const Resident* chief = VillageChief(i);
            std::ostringstream techs;
            for (int t = 0; t < VillageTechCount; ++t)
            {
                techs << (t ? "," : "") << "{\"name\":" << Quote(std::wstring(VillageTechs()[t].name))
                      << ",\"level\":" << village.techs[t] << ",\"max\":" << VillageTechMaxLevel << '}';
            }
            json << "{\"village_id\":" << Quote(std::string(definition.id))
                 << ",\"name\":" << Quote(std::wstring(definition.name)) << ",\"safety\":" << village.safety
                 << ",\"food\":" << village.food << ",\"medicine\":" << village.medicine
                 << ",\"border_tension\":" << village.tension << ",\"morale\":" << village.morale
                 << ",\"forest_corruption\":" << village.corruption
                 << ",\"mood\":" << Quote(VillageMood(village)) << ",\"residents_alive\":" << population
                 << ",\"present_npcs\":" << present << ",\"traveling_couriers\":" << traveling
                 << ",\"treasury\":" << village.treasury << ",\"tax_rate\":" << village.taxRate
                 << ",\"last_tax\":" << village.lastTax << ",\"sales_tax_today\":" << village.salesTax
                 << ",\"raid_lost\":" << village.raidLost
                 << ",\"under_raid\":" << (world.raidVillage == i ? "true" : "false")
                 << ",\"player_wanted\":" << (PlayerWanted(i) ? "true" : "false")
                 << ",\"plan\":" << Quote(VillagePlanText(i))
                 << ",\"chief\":" << Quote(chief ? chief->GetName() : std::wstring(L"공석")) << ",\"techs\":["
                 << techs.str() << "],\"news_known_count\":" << village.knownNews.size()
                 << ",\"last_news_arrival_seconds\":" << village.lastArrival
                 << ",\"last_carrier_npc_id\":" << Quote(village.lastCarrier)
                 << ",\"centre\":{\"x\":" << definition.centre.x << ",\"y\":" << definition.centre.y << '}'
                 << ",\"festival_status\":" << Quote(i == 0 ? world.festivalStatus : std::string("none"))
                 << ",\"path_access\":" << Quote(i == 0 ? world.pathAccess : std::string("open"))
                 << ",\"known_news\":[";
            bool firstNews = true;
            int shown = 0;
            for (auto it = world.news.rbegin(); it != world.news.rend() && shown < 6; ++it)
            {
                if (!village.knownNews.count(it->id))
                {
                    continue;
                }
                if (!firstNews)
                {
                    json << ',';
                }
                firstNews = false;
                ++shown;
                json << "{\"news_id\":" << it->id
                     << ",\"origin_village_id\":" << Quote(std::string(VillageDefinitions()[it->origin].id))
                     << ",\"created_at_seconds\":" << it->createdAt << ",\"kind\":" << Quote(it->kind)
                     << ",\"title\":" << Quote(it->title) << '}';
            }
            json << "]}";
        }
        int chestsOpened = 0;
        for (char opened : chestOpened)
        {
            chestsOpened += opened ? 1 : 0;
        }
        int waystonesActive = 0;
        for (size_t i = 0; i < waystones.size(); ++i)
        {
            waystonesActive += WaystoneActive(i) ? 1 : 0;
        }
        int questsDone = 0;
        for (int r = 0; r < int(RegionDefinitions().size()); ++r)
        {
            questsDone += RegionQuestStage(r) == "done" ? 1 : 0;
        }
        json << "],\"exploration\":{\"chests_total\":" << chests.size()
             << ",\"chests_opened\":" << chestsOpened << ",\"waystones_total\":" << waystones.size()
             << ",\"waystones_active\":" << waystonesActive
             << ",\"region_quests_total\":" << RegionDefinitions().size()
             << ",\"region_quests_done\":" << questsDone << "},\"regions\":[";
        for (int r = 0; r < int(RegionDefinitions().size()); ++r)
        {
            const auto& definition = RegionDefinitions()[r];
            int regionChests = 0, regionOpened = 0;
            for (size_t c = 0; c < chests.size() && c < chestRegions.size(); ++c)
            {
                if (chestRegions[c] == r)
                {
                    ++regionChests;
                    regionOpened += c < chestOpened.size() && chestOpened[c] ? 1 : 0;
                }
            }
            bool waystoneActive = false;
            for (size_t i = 0; i < waystones.size(); ++i)
            {
                if (waystones[i].village < 0 && waystones[i].region == r)
                {
                    waystoneActive = WaystoneActive(i);
                }
            }
            json << (r ? "," : "") << "{\"region_id\":" << Quote(std::string(definition.id))
                 << ",\"name\":" << Quote(std::wstring(definition.name)) << ",\"from_village_id\":"
                 << Quote(std::string(VillageDefinitions()[definition.fromVillage].id))
                 << ",\"centre\":{\"x\":" << definition.centre.x << ",\"y\":" << definition.centre.y << '}'
                 << ",\"landmark\":{\"x\":" << LandmarkSites()[r].position.x
                 << ",\"y\":" << LandmarkSites()[r].position.y << '}'
                 << ",\"quest_title\":" << Quote(std::wstring(RegionQuestTitle(r)))
                 << ",\"quest_stage\":" << Quote(RegionQuestStage(r)) << ",\"quest_found\":"
                 << (world.memories.count("region_quest_" + std::to_string(r) + "_found") ? "true" : "false")
                 << ",\"quest_kills\":" << (std::min)(RegionQuestKills(r), RegionQuestTarget())
                 << ",\"quest_kill_target\":" << RegionQuestTarget()
                 << ",\"quest_ready\":" << (RegionQuestReady(r) ? "true" : "false")
                 << ",\"chests_total\":" << regionChests << ",\"chests_opened\":" << regionOpened
                 << ",\"waystone_active\":" << (waystoneActive ? "true" : "false") << '}';
        }
        json << "],\"waystones\":[";
        for (size_t i = 0; i < waystones.size(); ++i)
        {
            const auto& stone = waystones[i];
            Vec2 p = stone.actor.GetPosition();
            json << (i ? "," : "") << "{\"name\":" << Quote(stone.name) << ",\"kind\":\""
                 << (stone.village >= 0 ? "village" : "region")
                 << "\",\"active\":" << (WaystoneActive(i) ? "true" : "false")
                 << ",\"position\":{\"x\":" << p.x << ",\"y\":" << p.y << "}}";
        }
        json << "],\"events\":[";
        bool comma = false;
        for (const auto& event : world.events)
        {
            if (comma)
            {
                json << ',';
            }
            comma = true;
            json << "{\"event_id\":" << Quote(event.first) << ",\"state\":" << Quote(event.second) << '}';
        }
        json << "],\"npcs\":[";
        static const wchar_t* jobs[] =
            {L"촌장", L"조사관", L"사냥꾼·길잡이", L"치료사", L"상인", L"주민", L"목수", L"약탈자"};
        comma = false;
        for (const auto& npc : residents)
        {
            if (comma)
            {
                json << ',';
            }
            comma = true;
            Vec2 p = npc.GetPosition();
            std::wstring activity = npc.health <= 0     ? L"사망 · 활동 중단"
                                    : npc.attack.active ? npc.attack.weapon == AttackWeapon::Bow
                                                              ? L"활 조준·발사·복귀"
                                                          : npc.job == Profession::Raider ? L"단검 공격·복귀"
                                                                                          : L"돌 던지기"
                                                        : npc.activity;
            std::string region = RegionAt(p);
            json << "{\"npc_id\":" << Quote(npc.storyId) << ",\"name\":" << Quote(npc.GetName())
                 << ",\"home_village_id\":" << Quote(std::string(VillageDefinitions()[npc.homeVillage].id))
                 << ",\"region_id\":" << Quote(region) << ",\"known_news_count\":" << npc.knownNews.size()
                 << ",\"courier\":" << (npc.courier ? "true" : "false") << ",\"destination_village_id\":"
                 << (npc.destinationVillage >= 0
                         ? Quote(std::string(VillageDefinitions()[npc.destinationVillage].id))
                         : "null")
                 << ",\"profession\":" << Quote(std::wstring(jobs[static_cast<int>(npc.job)]))
                 << ",\"alive\":" << (npc.health > 0 ? "true" : "false")
                 << ",\"active\":" << (npc.IsActive() ? "true" : "false") << ",\"health\":" << npc.health
                 << ",\"max_health\":" << ResidentHealthLimit(npc)
                 << ",\"weapon\":" << Quote(ResidentWeaponName(npc.job, npc.weaponTier))
                 << ",\"weapon_tier\":" << (npc.job == Profession::Child ? 0 : npc.weaponTier)
                 << ",\"wealth\":" << npc.wealth << ",\"goods\":" << npc.goods
                 << ",\"insight\":" << npc.insight << ",\"raid_index\":" << npc.raidIndex
                 << ",\"affinity\":" << npc.affinity << ",\"trust\":" << npc.trust << ",\"fear\":" << npc.fear
                 << ",\"resentment\":" << npc.resentment << ",\"activity\":" << Quote(activity)
                 << ",\"attack_active\":" << (npc.attack.active ? "true" : "false")
                 << ",\"attack_phase\":" << npc.attack.Phase() << ",\"attack_weapon\":"
                 << Quote(std::string(npc.job == Profession::Hunter   ? "bow"
                                      : npc.job == Profession::Raider ? "dagger"
                                                                      : "none"))
                 << ",\"position\":{\"x\":" << p.x << ",\"y\":" << p.y << "}}";
        }
        if (comma)
        {
            json << ',';
        }
        Vec2 position = keeper.GetPosition();
        std::string keeperRegion = RegionAt(position);
        json
            << "{\"npc_id\":\"NPC_CAMP_KEEPER\",\"name\":" << Quote(keeper.GetName())
            << ",\"home_village_id\":\"REGION_RIVERFORD\",\"region_id\":" << Quote(keeperRegion)
            << ",\"profession\":" << Quote(std::wstring(L"고정 회복 관리인"))
            << ",\"alive\":" << (keeper.IsDestroyed() ? "false" : "true")
            << ",\"active\":" << (keeper.IsActive() ? "true" : "false")
            << ",\"health\":null,\"max_health\":null,\"wealth\":null,\"goods\":null,\"insight\":null,"
            << "\"raid_index\":null,\"affinity\":null,\"trust\":null,\"fear\":null,\"resentment\":null,\"activity\":"
            << Quote(std::wstring(L"고정 위치 · 회복 지원")) << ",\"position\":{\"x\":" << position.x
            << ",\"y\":" << position.y << "}}]}";
        return json.str();
    }

    void WorldMonitor::Publish(const FirstLevel& level, bool focused, bool force, bool running)
    {
        auto now = std::chrono::steady_clock::now();
        if (!force && now < nextPublish)
        {
            return;
        }
        nextPublish = now + std::chrono::seconds(1);
        ProfileScope monitoringScope(PerfStage::Monitoring);
        wchar_t executable[32768]{};
        DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
        if (size == 0 || size >= 32768)
        {
            return;
        }
        std::wstring path(executable, size);
        path = path.substr(0, path.find_last_of(L"\\/")) + L"\\monitoring";
        if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        {
            return;
        }
        std::wstring target = path + L"\\world-state.json";
        std::wstring temporary = path + L"\\world-state-" + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
        std::ostringstream payload;
        payload.imbue(std::locale::classic());
        payload
            << "{\"schema_version\":1,\"message_type\":\"world_snapshot\",\"source_id\":\"ermarin-local\","
            << "\"session_id\":\"" << GetCurrentProcessId() << "\",\"sequence\":" << ++sequence
            << ",\"published_at_unix_ms\":" << milliseconds << ",\"running\":" << (running ? "true" : "false")
            << ",\"worlds\":[" << level.MonitoringSnapshot(focused) << "]}";
        {
            std::ofstream file(temporary.c_str(), std::ios::binary | std::ios::trunc);
            if (!file)
            {
                return;
            }
            file << payload.str();
            file.flush();
            if (!file)
            {
                file.close();
                DeleteFileW(temporary.c_str());
                return;
            }
        }
        // Readers see either the old complete message or the new complete message.
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            DeleteFileW(temporary.c_str());
        }
    }

    namespace
    {
        // Prefer the Python launcher, then a plain python on PATH.
        const wchar_t* const ViewerInterpreters[] = {L"py -3", L"python"};
        constexpr int ViewerInterpreterCount = 2;
    } // namespace

    void WorldMonitor::OpenViewer()
    {
        if (!viewerOpened)
        {
            viewerOpened = true;
            LaunchViewer(0);
            return;
        }
        WatchViewer();
    }

    bool WorldMonitor::TakeViewerFailure()
    {
        bool failed = viewerFailed;
        viewerFailed = false;
        return failed;
    }

    void WorldMonitor::LaunchViewer(int firstInterpreter)
    {
        wchar_t executable[32768]{};
        DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
        if (size == 0 || size >= 32768)
        {
            return;
        }
        std::wstring folder(executable, size);
        folder = folder.substr(0, folder.find_last_of(L"\\/")) + L"\\monitoring";
        std::wstring script = folder + L"\\serve.py";
        if (GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            viewerFailed = true;
            return;
        }
        if (!viewerJob)
        {
            HANDLE job = CreateJobObjectW(nullptr, nullptr);
            if (job)
            {
                JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
                limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
                viewerJob = job;
            }
        }
        std::wstring arguments =
            L" \"" + script + L"\" --open --snapshot \"" + folder + L"\\world-state.json\"";
        for (int i = firstInterpreter; i < ViewerInterpreterCount; ++i)
        {
            std::wstring command = std::wstring(ViewerInterpreters[i]) + arguments;
            STARTUPINFOW startup{sizeof(startup)};
            PROCESS_INFORMATION process{};
            if (CreateProcessW(nullptr,
                               command.data(),
                               nullptr,
                               nullptr,
                               FALSE,
                               CREATE_NO_WINDOW | CREATE_SUSPENDED,
                               nullptr,
                               folder.c_str(),
                               &startup,
                               &process))
            {
                if (viewerJob)
                {
                    AssignProcessToJobObject(static_cast<HANDLE>(viewerJob), process.hProcess);
                }
                ResumeThread(process.hThread);
                CloseHandle(process.hThread);
                viewerProcess = process.hProcess;
                viewerInterpreter = i;
                viewerLaunched = std::chrono::steady_clock::now();
                return;
            }
        }
        viewerFailed = true; // no interpreter could even be started
    }

    void WorldMonitor::WatchViewer()
    {
        if (!viewerProcess)
        {
            return;
        }
        HANDLE process = static_cast<HANDLE>(viewerProcess);
        if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0)
        {
            DWORD code = 1;
            GetExitCodeProcess(process, &code);
            CloseHandle(process);
            viewerProcess = nullptr;
            // serve.py exits with 0 when an earlier monitor already serves the page (it opens that one).
            // Any other early exit means this interpreter cannot run it: try the next one.
            if (code != 0)
            {
                LaunchViewer(viewerInterpreter + 1);
            }
            return;
        }
        if (std::chrono::steady_clock::now() - viewerLaunched > std::chrono::seconds(6))
        {
            CloseHandle(process); // still serving: the job object ends it with the game
            viewerProcess = nullptr;
        }
    }

    WorldMonitor::~WorldMonitor()
    {
        if (viewerJob)
        {
            CloseHandle(static_cast<HANDLE>(viewerJob)); // ends the monitor server with the game
        }
        if (viewerProcess)
        {
            CloseHandle(static_cast<HANDLE>(viewerProcess));
        }
    }
} // namespace tutorial
