#include "FirstLevel.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace tutorial
{
    namespace
    {
        float Distance(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return std::sqrt(d.x * d.x + d.y * d.y);
        }

        int Clamp(int value)
        {
            return (std::max)(0, (std::min)(100, value));
        }
    } // namespace

    void FirstLevel::SyncStoryVillage(bool fromStory)
    {
        auto& village = world.villages[0];
        auto sync = [&](int& local, int& story)
        {
            if (fromStory)
            {
                local = story;
            }
            else
            {
                story = local;
            }
        };
        sync(village.safety, world.safety);
        sync(village.food, world.food);
        sync(village.medicine, world.medicine);
        sync(village.tension, world.tension);
        sync(village.morale, world.morale);
        sync(village.corruption, world.corruption);
    }

    Resident* FirstLevel::VillageBuyer(int village)
    {
        for (auto& npc : residents)
        {
            if (npc.homeVillage == village && npc.job == Profession::Merchant && npc.staysAtHome &&
                npc.health > 0 && npc.IsActive())
            {
                return &npc;
            }
        }
        return nullptr;
    }

    void FirstLevel::InitializeExpandedVillages()
    {
        residents.reserve(99);
        const Profession jobs[] = {
            Profession::Mayor,        Profession::Healer,       Profession::Artisan,  Profession::Child,
            Profession::Merchant,     Profession::Merchant,     Profession::Merchant, Profession::Hunter,
            Profession::Hunter,       Profession::Investigator, Profession::Artisan,  Profession::Hunter,
            Profession::Child,        Profession::Merchant,     Profession::Hunter,   Profession::Artisan,
            Profession::Investigator, Profession::Healer,       Profession::Child,    Profession::Raider};
        const wchar_t* names[] = {L"라온", L"소윤", L"이든", L"하루", L"서진", L"유하", L"태오",
                                  L"가람", L"도하", L"시온", L"우진", L"해솔", L"아린", L"로운",
                                  L"노을", L"지안", L"단아", L"수빈", L"해나", L"무영"};
        for (int village = 0; village < 5; ++village)
        {
            const auto& definition = VillageDefinitions()[village];
            int first = village == 0 ? 10 : 0;
            int count = village == 0 ? 19 : 20; // The existing camp keeper is Riverford resident #20.
            for (int i = first; i < count; ++i)
            {
                std::string id = "NPC_" + std::string(definition.id + 7) + "_" + std::to_string(i + 1);
                std::wstring name = std::wstring(definition.name) + L" " + names[i];
                Vec2 home = definition.centre + Vec2(-6.f + i % 5 * 3, -8.f + i / 5 * 4);
                home.x = (std::max)(2.5f, home.x);
                if (village == 0)
                {
                    home = RiverfordPlace({14.5f + (i - first) % 2 * 3, 8.5f + (i - first) / 2 * 4});
                }
                residents.emplace_back(id.c_str(), name.c_str(), jobs[i], home);
                auto& npc = residents.back();
                npc.homeVillage = village;
                npc.courier = npc.job == Profession::Merchant && (village == 0 || i != 4);
                npc.staysAtHome = !npc.courier && npc.job != Profession::Hunter &&
                                  npc.job != Profession::Raider && npc.job != Profession::Investigator;
                npc.raidIndex = npc.job == Profession::Raider ? 80 : 0;
                npc.wealth = npc.job == Profession::Merchant ? 180 : 40;
            }
            auto& state = world.villages[village];
            state.safety = 70 - village * 6;
            state.food = village == 2 ? 85 : 55 - village * 3;
            state.medicine = village == 3 ? 65 : 40 - village * 3;
            state.morale = 60 + village * 3;
            state.tension = 35 + village * 8;
            state.corruption = 20 + village * 8;
            if (village == 1)
            {
                state.tension = 78;
            }
            if (village == 2)
            {
                state.morale = 80;
                state.safety = 72;
            }
            if (village == 3)
            {
                state.corruption = 64;
            }
            if (village == 4)
            {
                state.food = 26;
            }
            if (village == 0)
            {
                continue;
            }
            const wchar_t* buildings[] =
                {L"공동 회관", L"진료소", L"교역소", L"공방", L"여행자 숙소", L"창고"};
            const wchar_t* landmarks[] = {L"", L"큰 나무 신전", L"물레방아", L"등대", L"성채"};
            for (int i = 0; i < 6; ++i)
            {
                villageBuildings.emplace_back(ActorKind::Prop,
                                              definition.centre + Vec2(i % 2 ? 8.f : -8.f, -8.f + i / 2 * 8),
                                              std::wstring(definition.name) + L" " +
                                                  (i == 0 ? landmarks[village] : buildings[i]));
            }
        }
        for (std::size_t i = 0; i < residents.size(); ++i)
        {
            auto& npc = residents[i];
            if (npc.storyId == "NPC_TRADER_A")
            {
                npc.courier = true;
            }
            npc.thinkTimer = float(i % 25) * .24f;
            npc.visitUntil = 2 + float(i % 12);
        }
        routeBudget = 4;
        SyncStoryVillage(true);
        for (int village = 0; village < 5; ++village)
        {
            PublishVillageNews("VILLAGE_NOTICE",
                               std::wstring(VillageDefinitions()[village].name) +
                                   L"의 교역소가 오늘의 소식을 기다립니다.",
                               village);
        }
        std::ostringstream configuration;
        configuration << "{\"event\":\"world_population_initialized\",\"map_width_tiles\":" << LevelMap::Width
                      << ",\"map_height_tiles\":" << LevelMap::Height
                      << ",\"village_count\":5,\"npc_count\":" << residents.size() + 1
                      << ",\"monster_slots\":" << enemies.size() << ",\"map_seed\":" << map.Seed() << '}';
        PerformanceProfiler::Get().WorldEvent(configuration.str());
    }

    void FirstLevel::PublishVillageNews(const std::string& kind,
                                        const std::wstring& title,
                                        int origin,
                                        Resident* witness)
    {
        if (origin < 0 || origin >= 5)
        {
            return;
        }
        if (world.news.size() >= 256)
        {
            auto old = world.news.front().id;
            world.news.erase(world.news.begin());
            for (auto& village : world.villages)
            {
                village.knownNews.erase(old);
            }
            for (auto& npc : residents)
            {
                npc.knownNews.erase(old);
            }
            world.playerKnownNews.erase(old);
        }
        WorldNews news;
        news.id = world.nextNews++;
        news.origin = origin;
        news.createdAt = world.elapsed;
        news.kind = kind;
        news.title = title;
        world.news.push_back(news);
        if (witness)
        {
            witness->knownNews.insert(news.id);
            for (auto& npc : residents)
            {
                if (npc.health > 0 && Distance(npc.GetPosition(), witness->GetPosition()) < 6)
                {
                    npc.knownNews.insert(news.id);
                }
            }
        }
        else
        {
            world.villages[origin].knownNews.insert(news.id);
        }
        if ((witness && Distance(player.GetPosition(), witness->GetPosition()) < 10) ||
            (!witness && VillageAt(player.GetPosition()) == origin))
        {
            world.playerKnownNews.insert(news.id);
        }
    }

    void FirstLevel::UpdateVillageNetwork(float dt)
    {
        for (auto& npc : residents)
        {
            if (npc.health <= 0 || !npc.IsActive())
            {
                continue;
            }
            int at = VillageAt(npc.GetPosition());
            if (at >= 0)
            {
                auto& village = world.villages[at];
                for (auto id : npc.knownNews)
                {
                    if (!village.knownNews.insert(id).second)
                    {
                        continue;
                    }
                    village.lastNews = id;
                    village.lastArrival = world.elapsed;
                    village.lastCarrier = npc.storyId;
                    auto found = std::find_if(world.news.begin(),
                                              world.news.end(),
                                              [&](const WorldNews& news)
                                              {
                                                  return news.id == id;
                                              });
                    if (found != world.news.end() && found->origin != at)
                    {
                        PerformanceProfiler::Get().Count(PerfCounter::NewsDeliveries);
                        std::ostringstream record;
                        record << "{\"event\":\"village_news_delivery\",\"news_id\":" << id
                               << ",\"source_village_id\":\"" << VillageDefinitions()[found->origin].id
                               << "\",\"destination_village_id\":\"" << VillageDefinitions()[at].id
                               << "\",\"carrier_npc_id\":\"" << npc.storyId
                               << "\",\"world_seconds\":" << int(world.elapsed) << '}';
                        PerformanceProfiler::Get().WorldEvent(record.str());
                        if (found->kind == "NPC_RAID" || found->kind.find("DEATH_") == 0)
                        {
                            village.tension = Clamp(village.tension + 2);
                            village.morale = Clamp(village.morale - 2);
                        }
                        else if (found->kind.find("FESTIVAL") != std::string::npos)
                        {
                            village.morale = Clamp(village.morale + 2);
                        }
                    }
                }
                npc.knownNews.insert(village.knownNews.begin(), village.knownNews.end());
            }
            if (!npc.courier || npc.health < 35 || npc.attack.active)
            {
                continue;
            }
            if (npc.destinationVillage >= 0)
            {
                if (Distance(npc.GetPosition(), VillageDefinitions()[npc.destinationVillage].centre) <= 1)
                {
                    auto& destination = world.villages[npc.destinationVillage];
                    auto* buyer = VillageBuyer(npc.destinationVillage);
                    int price = npc.goods * 2;
                    if (npc.goods > 0 && buyer && buyer->wealth >= price)
                    {
                        destination.food = Clamp(destination.food + npc.goods);
                        buyer->wealth -= price;
                        npc.wealth += price;
                        npc.goods = 0;
                    }
                    ++npc.insight;
                    npc.visitUntil = world.elapsed + 10 + float(random() % 6);
                    npc.destinationVillage = -1;
                    npc.activity = L"교역소에서 소식과 물자 교환";
                }
                else if (npc.routeIndex >= npc.route.size())
                {
                    PlanRoute(npc, VillageDefinitions()[npc.destinationVillage].centre);
                }
                continue;
            }
            if (world.elapsed < npc.visitUntil)
            {
                continue;
            }
            static const int links[5][3] = {{1, -1, -1}, {0, 2, 3}, {1, 4, -1}, {1, 4, -1}, {2, 3, -1}};
            int current = at >= 0 ? at : npc.homeVillage;
            int count = links[current][2] >= 0 ? 3 : links[current][1] >= 0 ? 2 : 1;
            int target = links[current][random() % count];
            if (routeBudget <= 0)
            {
                continue;
            }
            npc.destinationVillage = target;
            if (at >= 0 && npc.goods == 0 && world.villages[at].food >= 2)
            {
                world.villages[at].food -= 2;
                npc.goods = 2;
            }
            PlanRoute(npc, VillageDefinitions()[target].centre);
            npc.activity = std::wstring(VillageDefinitions()[target].name) + L"행 교역 · 소식 운반";
        }
        int playerVillage = VillageAt(player.GetPosition());
        if (playerVillage >= 0)
        {
            const auto& known = world.villages[playerVillage].knownNews;
            world.playerKnownNews.insert(known.begin(), known.end());
        }
        if (world.elapsed >= world.nextVillageUpdate)
        {
            world.nextVillageUpdate = world.elapsed + 12;
            for (int i = 0; i < 5; ++i)
            {
                auto& village = world.villages[i];
                int fear = 0, alive = 0;
                for (const auto& npc : residents)
                {
                    if (npc.health > 0 && npc.homeVillage == i)
                    {
                        fear += npc.fear;
                        ++alive;
                    }
                }
                village.food = Clamp(village.food - 1);
                if (fear > alive * 20)
                {
                    village.morale = Clamp(village.morale - 1);
                }
                village.mood = VillageMood(village);
            }
        }
        UpdateVillageEconomy();
        if (world.elapsed >= world.nextVillageNews)
        {
            world.nextVillageNews = world.elapsed + 45;
            int origin = int(world.elapsed / 45) % 5;
            PublishVillageNews("VILLAGE_MOOD",
                               std::wstring(VillageDefinitions()[origin].name) + L": " +
                                   VillageMood(world.villages[origin]),
                               origin);
        }
        SyncStoryVillage(false);
        (void)dt;
    }
} // namespace tutorial
