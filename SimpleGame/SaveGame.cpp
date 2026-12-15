#include "stdafx.h"
#include "SaveGame.h"
#include "MonsterGrowth.h"
#include "LevelMap.h"
#include "ManifestJson.h"
#include <cmath>
#include <windows.h>
#include <charconv>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <type_traits>

namespace tutorial
{
    namespace
    {
        constexpr char Format[] = "ermarin_save";
        // v2 records the map size; v1 saves always came from the 328x194 map.
        constexpr int Version = 2;

        void Require(bool condition)
        {
            if (!condition)
            {
                throw std::runtime_error("invalid save data");
            }
        }

        std::wstring FromUtf8(const std::string& text)
        {
            if (text.empty())
            {
                return {};
            }
            int size = static_cast<int>(text.size());
            int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
            Require(count > 0);
            std::wstring result(count, L'\0');
            Require(
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, result.data(), count) ==
                count);
            return result;
        }

        std::string ToUtf8(const std::wstring& text)
        {
            if (text.empty())
            {
                return {};
            }
            int size = static_cast<int>(text.size());
            int count = WideCharToMultiByte(CP_UTF8,
                                            WC_ERR_INVALID_CHARS,
                                            text.data(),
                                            size,
                                            nullptr,
                                            0,
                                            nullptr,
                                            nullptr);
            Require(count > 0);
            std::string result(count, '\0');
            Require(WideCharToMultiByte(CP_UTF8,
                                        WC_ERR_INVALID_CHARS,
                                        text.data(),
                                        size,
                                        result.data(),
                                        count,
                                        nullptr,
                                        nullptr) == count);
            return result;
        }

        // Keep the read and write field lists in one place.
#define FIELD(name) archive.Field(#name, value.name)

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const SaveGame*)
        {
            FIELD(summary);
            FIELD(mapWidth);
            FIELD(mapHeight);
            FIELD(worldSeed);
            FIELD(player);
            FIELD(progress);
            FIELD(world);
            FIELD(herbRegrow);
            FIELD(allocatedPoint);
            FIELD(residents);
            FIELD(explored);
            FIELD(openedChests);
            FIELD(droppedLoot);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const SaveSummary*)
        {
            FIELD(level);
            FIELD(region);
            FIELD(day);
            FIELD(segment);
            FIELD(coins);
            FIELD(village);
            FIELD(playSeconds);
            FIELD(savedAt);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const SavedPlayer*)
        {
            FIELD(position);
            FIELD(facing);
            FIELD(health);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const RpgProgress*)
        {
            FIELD(level);
            FIELD(experience);
            FIELD(totalExperience);
            FIELD(points);
            FIELD(strength);
            FIELD(vitality);
            FIELD(agility);
            FIELD(coins);
            FIELD(potions);
            FIELD(bag);
            FIELD(equipped);
            FIELD(kills);
            FIELD(shopSpent);
            FIELD(shopEarned);
            FIELD(shopTrades);
        }

        template <class Archive, class Value>
        void Fields(Archive& archive, Value& value, const EquipmentItem*)
        {
            FIELD(kind);
            FIELD(tier);
            FIELD(variant);
            FIELD(attack);
            FIELD(defense);
            FIELD(strength);
            FIELD(vitality);
            FIELD(agility);
        }

        template <class Archive, class Value>
        void Fields(Archive& archive, Value& value, const OpenWorldState*)
        {
            FIELD(elapsed);
            FIELD(simulationAccumulator);
            FIELD(herbDeadline);
            FIELD(festivalDeadline);
            FIELD(reopenAt);
            FIELD(day);
            FIELD(segment);
            FIELD(safety);
            FIELD(corruption);
            FIELD(food);
            FIELD(medicine);
            FIELD(tension);
            FIELD(morale);
            FIELD(reputationArkhel);
            FIELD(reputationVarka);
            FIELD(karma);
            FIELD(herbs);
            FIELD(playerRaidIndex);
            FIELD(pkEnabled);
            FIELD(promised);
            FIELD(promiseSettled);
            FIELD(region);
            FIELD(pathAccess);
            FIELD(festivalStatus);
            FIELD(events);
            FIELD(memories);
            FIELD(journal);
            FIELD(villages);
            FIELD(news);
            FIELD(nextNews);
            FIELD(playerKnownNews);
            FIELD(nextVillageUpdate);
            FIELD(nextVillageNews);
            FIELD(taxDay);
            FIELD(nextRaid);
            FIELD(raidVillage);
            FIELD(raidStolen);
            FIELD(monsterGrowth);
            FIELD(nextBoss);
            FIELD(bossUntil);
            FIELD(bossKind);
            FIELD(bossHealth);
            FIELD(bossX);
            FIELD(bossY);
            FIELD(bossesSeen);
            FIELD(bossesDefeated);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const VillageState*)
        {
            FIELD(safety);
            FIELD(food);
            FIELD(medicine);
            FIELD(tension);
            FIELD(morale);
            FIELD(corruption);
            FIELD(knownNews);
            FIELD(lastNews);
            FIELD(lastArrival);
            FIELD(lastCarrier);
            FIELD(mood);
            FIELD(treasury);
            FIELD(taxRate);
            FIELD(lastTax);
            FIELD(salesTax);
            FIELD(techs);
            FIELD(raidLost);
            FIELD(playerLoot);
            FIELD(playerRaidDay);
            FIELD(wantedUntil);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const WorldNews*)
        {
            FIELD(id);
            FIELD(origin);
            FIELD(createdAt);
            FIELD(kind);
            FIELD(title);
        }

        template <class Archive, class Value>
        void Fields(Archive& archive, Value& value, const SavedResident*)
        {
            FIELD(position);
            FIELD(home);
            FIELD(destination);
            FIELD(heading);
            FIELD(health);
            FIELD(wealth);
            FIELD(goods);
            FIELD(insight);
            FIELD(raidIndex);
            FIELD(affinity);
            FIELD(trust);
            FIELD(fear);
            FIELD(resentment);
            FIELD(weaponTier);
            FIELD(raidPhase);
            FIELD(raidVillage);
            FIELD(stolenTax);
            FIELD(actionTimer);
            FIELD(thinkTimer);
            FIELD(visitUntil);
            FIELD(activity);
            FIELD(homeVillage);
            FIELD(destinationVillage);
            FIELD(knownNews);
        }

        template <class Archive, class Value> void Fields(Archive& archive, Value& value, const Vec2*)
        {
            FIELD(x);
            FIELD(y);
        }

#undef FIELD

        class Writer
        {
        public:
            std::string Encode(const SaveGame& save)
            {
                output.imbue(std::locale::classic());
                output << std::setprecision(std::numeric_limits<float>::max_digits10);
                Object(
                    [&]()
                    {
                        Field("format", std::string(Format));
                        Field("version", Version);
                        Fields(*this, save, &save);
                    });
                output << '\n';
                return output.str();
            }

            template <class T> void Field(const std::string& name, const T& value)
            {
                Element();
                Write(name);
                output << ": ";
                Write(value);
            }

        private:
            std::ostringstream output;
            int depth = 0;
            bool first = true;

            void Element()
            {
                if (!first)
                {
                    output << ',';
                }
                output << '\n' << std::string(depth * 2, ' ');
                first = false;
            }

            template <class Body> void Group(char open, char close, Body body)
            {
                output << open;
                ++depth;
                first = true;
                body();
                --depth;
                if (!first)
                {
                    output << '\n' << std::string(depth * 2, ' ');
                }
                output << close;
                first = false;
            }

            template <class Body> void Object(Body body)
            {
                Group('{', '}', body);
            }

            void Write(const std::string& value)
            {
                constexpr char Hex[] = "0123456789abcdef";
                output << '"';
                for (unsigned char c : value)
                {
                    if (c == '"' || c == '\\')
                    {
                        output << '\\' << static_cast<char>(c);
                    }
                    else if (c < 32)
                    {
                        output << "\\u00" << Hex[c >> 4] << Hex[c & 15];
                    }
                    else
                    {
                        output << static_cast<char>(c);
                    }
                }
                output << '"';
            }

            void Write(const std::wstring& value)
            {
                Write(ToUtf8(value));
            }

            void Write(std::uint64_t value)
            {
                // Keep all bits of IDs and timestamps when other tools read the JSON.
                Write(std::to_string(value));
            }

            void Write(bool value)
            {
                output << (value ? "true" : "false");
            }

            void Write(ItemKind value)
            {
                Write(static_cast<int>(value));
            }

            template <class T> void Write(const std::optional<T>& value)
            {
                if (value)
                {
                    Write(*value);
                }
                else
                {
                    output << "null";
                }
            }

            template <class T> void Write(const std::map<std::string, T>& values)
            {
                Object(
                    [&]()
                    {
                        for (const auto& entry : values)
                        {
                            Field(entry.first, entry.second);
                        }
                    });
            }

            template <class Container> void Sequence(const Container& values)
            {
                Group('[',
                      ']',
                      [&]()
                      {
                          for (const auto& value : values)
                          {
                              Element();
                              Write(value);
                          }
                      });
            }

            template <class T, std::size_t N> void Write(const std::array<T, N>& values)
            {
                Sequence(values);
            }

            template <class T> void Write(const std::vector<T>& values)
            {
                Sequence(values);
            }

            template <class T> void Write(const std::deque<T>& values)
            {
                Sequence(values);
            }

            template <class T> void Write(const std::set<T>& values)
            {
                Sequence(values);
            }

            template <class T> void Write(const T& value)
            {
                if constexpr (std::is_arithmetic_v<T>)
                {
                    output << value;
                }
                else
                {
                    Object(
                        [&]()
                        {
                            Fields(*this, value, &value);
                        });
                }
            }
        };

        class Reader
        {
        public:
            explicit Reader(const ManifestJson& json) : json(json)
            {
                Require(json.type == Type::Object);
            }

            template <class T> void Field(const std::string& name, T& value) const
            {
                auto found = json.object.find(name);
                if (found != json.object.end())
                {
                    Read(found->second, value);
                }
            }

        private:
            using Type = ManifestJson::Type;
            const ManifestJson& json;

            static double Number(const ManifestJson& node)
            {
                Require(node.type == Type::Number && std::isfinite(node.number));
                return node.number;
            }

            static double Integer(const ManifestJson& node, double low, double high)
            {
                double number = Number(node);
                Require(number >= low && number <= high && std::trunc(number) == number);
                return number;
            }

            static void Read(const ManifestJson& node, std::string& value)
            {
                value = node.String();
            }

            static void Read(const ManifestJson& node, std::wstring& value)
            {
                value = FromUtf8(node.String());
            }

            static void Read(const ManifestJson& node, std::uint64_t& value)
            {
                Require(node.type == Type::String);
                const auto* end = node.text.data() + node.text.size();
                auto parsed = std::from_chars(node.text.data(), end, value);
                Require(parsed.ec == std::errc{} && parsed.ptr == end);
            }

            static void Read(const ManifestJson& node, bool& value)
            {
                Require(node.type == Type::Boolean);
                value = node.boolean;
            }

            static void Read(const ManifestJson& node, ItemKind& value)
            {
                value = static_cast<ItemKind>(static_cast<int>(Integer(node, 0, 3)));
            }

            static void Read(const ManifestJson& node, int& value)
            {
                // Leave headroom for signed arithmetic in simulation and combat.
                value = static_cast<int>(Integer(node, -100000000, 100000000));
            }

            static void Read(const ManifestJson& node, std::uint32_t& value)
            {
                value = static_cast<std::uint32_t>(Integer(node, 0, UINT32_MAX));
            }

            static void Read(const ManifestJson& node, float& value)
            {
                double number = Number(node);
                Require(std::abs(number) <= 600000000);
                value = static_cast<float>(number);
            }

            template <class T> static void Read(const ManifestJson& node, std::optional<T>& value)
            {
                if (node.type == Type::Null)
                {
                    value.reset();
                }
                else
                {
                    Read(node, value.emplace());
                }
            }

            template <class T> static void Read(const ManifestJson& node, std::map<std::string, T>& values)
            {
                Require(node.type == Type::Object);
                for (const auto& entry : node.object)
                {
                    Read(entry.second, values[entry.first]);
                }
            }

            template <class T, std::size_t N>
            static void Read(const ManifestJson& node, std::array<T, N>& values)
            {
                Require(node.type == Type::Array && node.array.size() <= N);
                for (std::size_t i = 0; i < node.array.size(); ++i)
                {
                    Read(node.array[i], values[i]);
                }
            }

            template <class T, class Append> static void ReadSequence(const ManifestJson& node, Append append)
            {
                Require(node.type == Type::Array);
                for (const auto& entry : node.array)
                {
                    T value{};
                    Read(entry, value);
                    append(std::move(value));
                }
            }

            template <class T> static void Read(const ManifestJson& node, std::vector<T>& values)
            {
                ReadSequence<T>(node,
                                [&](T value)
                                {
                                    values.push_back(std::move(value));
                                });
            }

            template <class T> static void Read(const ManifestJson& node, std::deque<T>& values)
            {
                ReadSequence<T>(node,
                                [&](T value)
                                {
                                    values.push_back(std::move(value));
                                });
            }

            template <class T> static void Read(const ManifestJson& node, std::set<T>& values)
            {
                ReadSequence<T>(node,
                                [&](T value)
                                {
                                    values.insert(std::move(value));
                                });
            }

            template <class T> static void Read(const ManifestJson& node, T& value)
            {
                Reader object(node);
                Fields(object, value, &value);
            }
        };

        void ValidateEquipment(const EquipmentItem& item)
        {
            Require(item.tier >= 0 && item.tier <= EquipmentItem::LegendTier && item.variant >= 0 &&
                    item.variant <
                        (item.Legendary() ? EquipmentItem::LegendVariants : EquipmentItem::Variants));
            Require(item.Empty() || item.kind == ItemKind::Weapon || item.kind == ItemKind::Armor);
            for (int stat : {item.attack, item.defense, item.strength, item.vitality, item.agility})
            {
                Require(stat >= 0 && stat <= 1000);
            }
        }

        void Validate(const SaveGame& save)
        {
            const auto& progress = save.progress;
            Require(progress.level >= 1 && progress.level <= 50);
            for (int stat : {progress.points, progress.strength, progress.vitality, progress.agility})
            {
                Require(stat >= 0 && stat <= 1000);
            }
            for (const auto& item : progress.bag)
            {
                ValidateEquipment(item);
            }
            for (std::size_t i = 0; i < progress.equipped.size(); ++i)
            {
                const auto& item = progress.equipped[i];
                ValidateEquipment(item);
                Require(item.Empty() || item.Slot() == static_cast<int>(i));
            }
            Require(progress.coins >= 0 && progress.potions >= 0 && progress.kills >= 0 &&
                    progress.experience >= 0 && progress.totalExperience >= 0);
            Require(save.player.health > 0 && save.player.health <= progress.MaxHealth());
            Require(save.summary.level >= 1 && save.summary.level <= 50 && save.summary.day >= 1 &&
                    save.summary.playSeconds >= 0 && save.summary.savedAt <= 253402300799999ULL &&
                    save.summary.segment >= 0 && save.summary.segment < 5 && save.summary.coins >= 0 &&
                    save.summary.village >= 0 && save.summary.village < 5);
            const auto& world = save.world;
            int villageCount = static_cast<int>(world.villages.size());
            Require(world.elapsed >= 0 && world.day >= 1 && world.segment >= 0 && world.segment < 5 &&
                    world.simulationAccumulator >= 0 && world.simulationAccumulator < .2f &&
                    world.news.size() <= 256 && world.journal.size() <= 32 && world.nextNews > 0);
            Require(world.raidVillage >= -1 && world.raidVillage < villageCount && world.raidStolen >= 0);
            Require(
                world.monsterGrowth >= 0 && world.bossHealth >= 0 && world.bossesSeen >= 0 &&
                world.bossesDefeated >= 0 && std::isfinite(world.bossX) && std::isfinite(world.bossY) &&
                (world.bossKind == -1 || (world.bossKind >= MonsterKinds && world.bossKind < EnemyKinds)));
            for (const auto& village : world.villages)
            {
                Require(village.treasury >= 0 && village.taxRate >= 0 && village.taxRate <= 50 &&
                        village.lastTax >= 0 && village.salesTax >= 0 && village.raidLost >= 0 &&
                        village.playerLoot >= 0);
                for (int level : village.techs)
                {
                    Require(level >= 0 && level <= 3);
                }
            }
            for (const auto& news : world.news)
            {
                Require(news.origin >= 0 && news.origin < villageCount && news.id > 0 &&
                        news.id < world.nextNews);
            }
            for (const auto& entry : save.residents)
            {
                const auto& npc = entry.second;
                int home = npc.homeVillage.value_or(0);
                Require(home >= 0 && home < villageCount && npc.destinationVillage >= -1 &&
                        npc.destinationVillage < villageCount && npc.health >= 0 && npc.health <= 200);
                Require(npc.weaponTier >= 1 && npc.weaponTier <= 4 && npc.raidPhase >= 0 &&
                        npc.raidPhase <= 3 && npc.raidVillage >= -1 && npc.raidVillage < villageCount &&
                        npc.stolenTax >= 0 && (npc.raidPhase == 0 || npc.raidVillage >= 0));
            }
        }
    } // namespace

    std::string EncodeSaveGame(const SaveGame& save)
    {
        Validate(save);
        return Writer().Encode(save);
    }

    SaveGame DecodeSaveGame(const std::string& json)
    {
        FromUtf8(json);
        const auto root = ManifestJson::Parse(json);
        const auto& version = root.At("version");
        Require(root.At("format").String() == Format && version.type == ManifestJson::Type::Number &&
                (version.number == 1 || version.number == Version));
        root.At("summary");
        SaveGame save;
        Reader reader(root);
        Fields(reader, save, &save);
        // A save from a map of another size would place everything in the wrong spot: treat it as unreadable.
        Require(save.mapWidth == LevelMap::Width && save.mapHeight == LevelMap::Height);
        Validate(save);
        return save;
    }
} // namespace tutorial
