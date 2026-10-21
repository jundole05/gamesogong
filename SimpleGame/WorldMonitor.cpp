#include "WorldMonitor.h"
#include "FirstLevel.h"
#include "PerformanceProfiler.h"
#include <windows.h>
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
        const char* status = !focused                  ? "unfocused"
                             : screen == Screen::Intro ? "intro"
                             : screen == Screen::Pause ? "paused"
                                                       : "running";
        json << "{\"world_id\":\"WORLD_ERMARIN\",\"name\":" << Quote(std::wstring(L"에르마린"))
             << ",\"simulation_status\":" << Quote(std::string(status)) << ",\"world_day\":" << world.day
             << ",\"world_seconds\":" << world.elapsed << ",\"time_segment\":" << world.segment
             << ",\"player_region_id\":" << Quote(world.region)
             << ",\"counts\":{\"npc_total\":" << residents.size() + 1 << ",\"npc_alive\":" << npcAlive
             << ",\"npc_dead\":" << residents.size() + 1 - npcAlive << ",\"mob_total\":" << enemies.size()
             << ",\"mob_alive\":" << mobAlive << ",\"mob_respawning\":" << enemies.size() - mobAlive << "}"
             << ",\"map\":{\"width_tiles\":" << LevelMap::Width << ",\"height_tiles\":" << LevelMap::Height
             << ",\"adjacent_road_tiles\":144,\"base_travel_seconds\":30}"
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
            json << "{\"village_id\":" << Quote(std::string(definition.id))
                 << ",\"name\":" << Quote(std::wstring(definition.name)) << ",\"safety\":" << village.safety
                 << ",\"food\":" << village.food << ",\"medicine\":" << village.medicine
                 << ",\"border_tension\":" << village.tension << ",\"morale\":" << village.morale
                 << ",\"forest_corruption\":" << village.corruption
                 << ",\"mood\":" << Quote(VillageMood(village)) << ",\"residents_alive\":" << population
                 << ",\"present_npcs\":" << present << ",\"traveling_couriers\":" << traveling
                 << ",\"news_known_count\":" << village.knownNews.size()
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
            std::wstring activity =
                npc.health <= 0 ? L"사망 · 활동 중단"
                : npc.attack.active
                    ? npc.attack.weapon == AttackWeapon::Bow ? L"활 조준·발사·복귀" : L"단검 공격·복귀"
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
                 << ",\"max_health\":100,\"wealth\":" << npc.wealth << ",\"goods\":" << npc.goods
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
} // namespace tutorial
