#include "FirstLevel.h"
#include "GameAudio.h"
#include <algorithm>
#include "ResourceIO.h"
#include "ManifestJson.h"
#include <iomanip>
#include <sstream>

namespace tutorial
{
    namespace
    {
        constexpr int WeaponSlot = RpgProgress::BagSize;
        constexpr int ArmorSlot = WeaponSlot + 1;
        constexpr int PotionSlot = ArmorSlot + 1;
        constexpr int CloseSlot = PotionSlot + 1;

        std::wstring Signed(int value)
        {
            return (value >= 0 ? L"+" : L"") + std::to_wstring(value);
        }
    } // namespace

    void FirstLevel::InitializeInventory()
    {
        inventoryLayout = {{"panel", {130, 70, 1020, 590}},
                           {"title_ribbon", {460, 48, 360, 56}},
                           {"close", {1114, 82, 30, 30}},
                           {"equipment_title", {170, 120, 340, 34}},
                           {"portrait", {255, 168, 170, 230}},
                           {"weapon_slot", {158, 220, 84, 84}},
                           {"armor_slot", {438, 220, 84, 84}},
                           {"stats_box", {150, 428, 400, 136}},
                           {"bag_title", {590, 120, 520, 34}},
                           {"coins", {590, 168, 520, 34}},
                           {"hints", {170, 580, 940, 46}},
                           {"tooltip", {760, 226, 330, 312}}};
        for (int i = 0; i < RpgProgress::BagSize; ++i)
        {
            inventoryLayout["bag_" + std::to_string(i)] = {590.f + i % 6 * 88, 214.f + i / 6 * 88, 80, 80};
        }
        try
        {
            auto json =
                ManifestJson::Parse(ReadResource("Resources/UI/Inventory_v001/inventory_layout_v001.json"));
            auto candidate = inventoryLayout;
            if (json.At("canvas").array.at(0).Number() != 1280 ||
                json.At("canvas").array.at(1).Number() != 720 || json.At("bag_cells").array.size() != 24)
            {
                throw std::runtime_error("inventory canvas");
            }
            for (auto& entry : candidate)
            {
                const auto& values =
                    entry.first.find("bag_") == 0 && entry.first != "bag_title"
                        ? json.At("bag_cells").array.at(size_t(std::stoi(entry.first.substr(4)))).array
                        : json.At(entry.first).array;
                if (values.size() != 4)
                {
                    throw std::runtime_error("inventory rectangle");
                }
                for (int i = 0; i < 4; ++i)
                {
                    entry.second[i] = values[i].Number();
                }
                auto r = entry.second;
                if (r[0] < 0 || r[1] < 0 || r[2] <= 0 || r[3] <= 0 || r[0] + r[2] > 1280 || r[1] + r[3] > 720)
                {
                    throw std::runtime_error("inventory bounds");
                }
            }
            inventoryLayout = std::move(candidate);
        }
        catch (const std::exception&)
        {
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"inventory_layout_fallback\"}");
        }
        inventoryButtons.clear();
        auto button =
            [&](const std::array<float, 4>& r, UIAction action, const wchar_t* title, const wchar_t* key)
        {
            inventoryButtons.emplace_back(action, Vec2(r[0], r[1]), r[2], title, key);
        };
        for (int i = 0; i < 24; ++i)
        {
            button(inventoryLayout.at("bag_" + std::to_string(i)), UIAction::Inventory, L"가방 칸", L"");
        }
        button(inventoryLayout.at("weapon_slot"), UIAction::Inventory, L"무기", L"");
        button(inventoryLayout.at("armor_slot"), UIAction::Inventory, L"갑옷", L"");
        const auto& coins = inventoryLayout.at("coins");
        button({coins[0] + 156, coins[1] - 2, 36, 36}, UIAction::Potion, L"회복 물약", L"Q");
        button(inventoryLayout.at("close"), UIAction::Inventory, L"닫기", L"I / Esc");
    }

    void FirstLevel::FinishInventoryClick(int source)
    {
        if (source < 0 || source >= int(inventoryButtons.size()))
        {
            return;
        }
        int target = -1;
        for (int i = 0; i < int(inventoryButtons.size()); ++i)
        {
            if (inventoryButtons[i].Contains(pointer))
            {
                target = i;
            }
        }
        if (target < 0)
        {
            return;
        }
        GameAudio().Play("ui_click");
        if (source == CloseSlot && target == source)
        {
            ChangeScreen(Screen::Play);
            return;
        }
        if (source == PotionSlot && target == source)
        {
            ActivateAction(UIAction::Potion);
            return;
        }
        if (!player.IsActive() || health <= 0)
        {
            return;
        }
        if (source <= ArmorSlot)
        {
            const auto& held =
                source < WeaponSlot ? progress.bag[source] : progress.equipped[source - WeaponSlot];
            if (held.Empty())
            {
                return;
            }
        }

        bool changed = false;
        bool attempted = false;
        if (!inventoryDragging && source == target)
        {
            attempted = true;
            changed = source < WeaponSlot ? progress.Equip(source) : progress.Unequip(source - WeaponSlot);
        }
        else if (inventoryDragging && source < WeaponSlot)
        {
            if (target < WeaponSlot)
            {
                std::swap(progress.bag[source], progress.bag[target]);
                return;
            }
            if (target == WeaponSlot || target == ArmorSlot)
            {
                attempted = !progress.bag[source].Empty();
                if (attempted && progress.bag[source].Slot() == target - WeaponSlot)
                {
                    changed = progress.Equip(source);
                }
            }
        }
        else if (inventoryDragging && (source == WeaponSlot || source == ArmorSlot) && target < WeaponSlot)
        {
            attempted = true;
            changed = progress.Unequip(source - WeaponSlot, target);
        }
        if (changed)
        {
            GameAudio().Play("equip");
            // Increasing maximum health never heals: repeated swapping cannot create free health.
            health = (std::min)(health, progress.MaxHealth());
        }
        else if (attempted)
        {
            GameAudio().Play("ui_error");
            Notify(L"장비 종류와 빈 가방 칸을 확인하세요.");
        }
    }

    void FirstLevel::DropInventoryItem()
    {
        if (!pointerValid || inventoryDragging || !player.IsActive() || !map.CanStand(player.GetPosition()))
        {
            return;
        }
        for (int i = 0; i < RpgProgress::BagSize && i < int(inventoryButtons.size()); ++i)
        {
            if (!inventoryButtons[i].Contains(pointer))
            {
                continue;
            }
            auto& item = progress.bag[i];
            if (item.Empty())
            {
                GameAudio().Play("ui_error");
                return;
            }
            loot.emplace_back(player.GetPosition(), item.kind, Loot::EquipmentValue(item));
            loot.back().equipment = item;
            item = EquipmentItem{};
            GameAudio().Play("item_drop");
            Notify(L"장비를 바닥에 놓았습니다. E로 다시 주울 수 있습니다.");
            return;
        }
    }

    void FirstLevel::DrawEquipmentIcon(TutorialRenderer& renderer, const EquipmentItem& item, float size)
    {
        if (renderer.ItemIcon(item.IconKey(), 0, 0, size, size))
        {
            return;
        }
        renderer.Rect(3, 3, size - 6, size - 6, Color(0x142331));
        if (item.kind == ItemKind::Weapon)
        {
            float k = size / 58;
            renderer.Quad({17 * k, 42 * k},
                          {39 * k, 12 * k},
                          {45 * k, 9 * k},
                          {43 * k, 17 * k},
                          Color(0xb1c2cd));
            renderer.Line({13 * k, 38 * k}, {24 * k, 47 * k}, 4 * k, Color(0xd0ad6a));
            renderer.Line({13 * k, 48 * k}, {19 * k, 40 * k}, 5 * k, Color(0x73533b));
        }
        float s = size / 58;
        if (item.kind == ItemKind::Armor)
        {
            renderer.Rect(5 * s, 5 * s, 48 * s, 48 * s, Color(0x142331));
            auto p = [&](float x, float y)
            {
                return Vec2(x * s, y * s);
            };
            renderer.Quad(p(16, 16), p(23, 12), p(35, 12), p(42, 16), Color(0xb1c2cd));
            renderer.Quad(p(16, 16), p(42, 16), p(38, 45), p(20, 45), Color(0x6c869b));
            renderer.Quad(p(29, 17), p(40, 18), p(36, 42), p(29, 45), Color(0x3e566d));
            renderer.Quad(p(10, 16), p(20, 13), p(22, 24), p(9, 26), Color(0xc0cbd0));
            renderer.Quad(p(38, 13), p(48, 16), p(49, 26), p(36, 24), Color(0x8199ac));
            renderer.Line(p(21, 29), p(37, 29), 2 * s, Color(item.BorderColor()));
            renderer.Line(p(20, 43), p(38, 43), 3 * s, Color(0xb69860));
            renderer.Line(p(23, 17), p(26, 23), 1 * s, Color(0xf3ead4));
        }
        // Distinct gemstones, trim and rank marks remain readable at inventory slot size.
        unsigned accent = item.BorderColor();
        renderer.Ellipse({29 * s, (item.kind == ItemKind::Weapon ? 39 : 27) * s},
                         (2.f + item.tier * .5f) * s,
                         3 * s,
                         Color(accent),
                         16);
        for (int i = 0; i < item.tier; ++i)
        {
            renderer.Rect((8 + i * 7) * s, 50 * s, 4 * s, 2 * s, Color(accent));
        }
        const wchar_t* marks[] = {L"수", L"민", L"힘", L"파", L"집", L"방"};
        renderer.Text(size - 10, 2, marks[item.variant], int(12 * s), Color(accent), true);
    }

    void FirstLevel::DrawInventory(TutorialRenderer& renderer)
    {
        const std::string root = "Resources/UI/Inventory_v001/";
        auto frame = [&](const std::string& image, const std::array<float, 4>& r, float corner)
        {
            if (!renderer.NineSlice(root + "Frames/" + image, r[0], r[1], r[2], r[3], corner))
            {
                Panel(renderer, r[0], r[1], r[2], r[3]);
            }
        };
        auto title = [&](const std::string& key, const wchar_t* text)
        {
            auto r = inventoryLayout.at(key);
            renderer.Text(r[0], r[1], text, 22, Color(0xf1d39c));
            renderer.Line({r[0], r[1] + 34}, {r[0] + r[2], r[1] + 34}, 1, Color(0x9c8556));
        };
        auto statIcon = [&](const char* name, float x, float y, float size)
        {
            if (!renderer.Image(root + "Icons/stat_" + name + ".png", x, y, size, size))
            {
                renderer.Ellipse({x + size / 2, y + size / 2}, size * .3f, size * .3f, Color(0xd8c18a));
            }
        };
        auto number = [](int n)
        {
            std::wstring s = std::to_wstring(n);
            for (int i = int(s.size()) - 3; i > 0; i -= 3)
            {
                s.insert(size_t(i), L",");
            }
            return s;
        };
        auto seconds = [](float value)
        {
            std::wostringstream out;
            out << std::fixed << std::setprecision(2) << value << L"초";
            return out.str();
        };
        frame("panel_frame.png", inventoryLayout.at("panel"), 40);
        auto ribbon = inventoryLayout.at("title_ribbon");
        if (!renderer.Image(root + "Frames/header_ribbon.png", ribbon[0], ribbon[1], ribbon[2], ribbon[3]))
        {
            renderer.Rect(ribbon[0], ribbon[1], ribbon[2], ribbon[3], Color(0x704728));
        }
        renderer.Text(ribbon[0] + ribbon[2] / 2, ribbon[1] + 8, L"인벤토리", 26, Color(0xf1d39c), true);
        title("equipment_title", L"캐릭터 장비");
        title("bag_title", L"모험가의 가방");
        auto portrait = inventoryLayout.at("portrait");
        frame("tooltip_frame.png", portrait, 20);
        Vec2 feet(portrait[0] + portrait[2] / 2, portrait[1] + portrait[3] - 36);
        renderer.SoftEllipse(feet, 40, 5, Color(0, .45f));
        // With armour on, the portrait shows the hero wearing it.
        const auto& worn = progress.equipped[1];
        if (!renderer.ImageFit(worn.Empty()
                                   ? "Resources/UI/Portrait_v001/player_portrait_full_v001.png"
                                   : "Resources/UI/Portrait_v001/Armor/portrait_" + worn.IconKey() + ".png",
                               portrait[0] + 12,
                               portrait[1] + 12,
                               portrait[2] - 24,
                               portrait[3] - 56))
        {
            renderer.PushActorTransform(feet, {2.1f, 2.1f}, 0, {});
            renderer.Character(feet, progress.BodyColor(), 2, 0);
            renderer.PopActorTransform();
        }
        renderer.Text(feet.x,
                      portrait[1] + portrait[3] - 28,
                      L"레벨 " + std::to_wstring(progress.level) + L" 모험가",
                      15,
                      Color(),
                      true);
        auto stats = inventoryLayout.at("stats_box");
        frame("tooltip_frame.png", stats, 20);
        const char* icons[] = {"attack", "defense", "health", "agility", "strength", "interval"};
        const wchar_t* labels[] = {L"공격력", L"방어력", L"최대 체력", L"민첩", L"힘", L"공격 간격"};
        std::wstring values[] = {
            std::to_wstring(progress.AttackPower()),
            std::to_wstring(progress.Defense()),
            std::to_wstring(progress.MaxHealth()),
            std::to_wstring(progress.agility + progress.Bonus(&EquipmentItem::agility)),
            std::to_wstring(progress.strength + progress.Bonus(&EquipmentItem::strength)),
            seconds(progress.AttackInterval())};
        const float statColumnWidth = (stats[2] - 40) / 2;
        for (int i = 0; i < 6; ++i)
        {
            float x = stats[0] + 20 + i % 2 * statColumnWidth, y = stats[1] + 16 + i / 2 * 36;
            const float valueRight = x + statColumnWidth - 16;
            statIcon(icons[i], x, y, 20);
            renderer.TextFit(x + 26, y + 3, statColumnWidth - 112, 24, labels[i], 15);
            renderer.TextFit(valueRight - 62, y + 3, 62, 24, values[i], 16, Color(0xa7d2b5), true);
        }
        int count = 0;
        for (const auto& item : progress.bag)
        {
            count += !item.Empty();
        }
        auto coins = inventoryLayout.at("coins");
        if (!renderer.ItemIcon("coin", coins[0], coins[1], 30, 30))
        {
            renderer.Ellipse({coins[0] + 15, coins[1] + 15}, 10, 7, Color(0xe6bb54));
        }
        renderer.TextFit(coins[0] + 40, coins[1] + 3, 108, 28, number(progress.coins), 17, Color(0xf1d39c));
        renderer.TextFit(coins[0] + 198,
                         coins[1] + 3,
                         coins[2] - 294,
                         28,
                         L"× " + std::to_wstring(progress.potions),
                         17,
                         Color(0xe5b8bd),
                         true);
        renderer.TextFit(coins[0] + coins[2] - 80,
                         coins[1] + 5,
                         80,
                         24,
                         std::to_wstring(count) + L" / 24칸",
                         15,
                         Color(),
                         true);
        auto hints = inventoryLayout.at("hints");
        renderer.Text(hints[0],
                      hints[1],
                      L"클릭: 장착·해제    드래그: 정리    삭제 키: 바닥에 놓기    Q: 물약    I / Esc: 닫기",
                      15);
        const wchar_t* grades[] = {L"일반", L"고급", L"희귀", L"영웅", L"전설"};
        for (int i = 0; i < EquipmentItem::LegendTier; ++i)
        {
            float x = hints[0] + i * 80;
            renderer.Rect(
                x,
                hints[1] + 30,
                12,
                12,
                Color((i + 1 == EquipmentItem::LegendTier ? EquipmentItem::Legend(ItemKind::Weapon, 0)
                                                          : EquipmentItem::Create(ItemKind::Weapon, i + 1, 0))
                          .BorderColor()));
            renderer.Text(x + 18, hints[1] + 26, grades[i], 14);
        }
        int hovered = -1;
        auto itemAt = [&](int index) -> const EquipmentItem*
        {
            if (index < 24)
            {
                return &progress.bag[index];
            }
            if (index <= ArmorSlot)
            {
                return &progress.equipped[index - 24];
            }
            return nullptr;
        };
        for (int i = 0; i < int(inventoryButtons.size()); ++i)
        {
            const auto& button = inventoryButtons[i];
            const auto* item = itemAt(i);
            bool hover = pointerValid && button.Contains(pointer);
            if (hover)
            {
                hovered = i;
            }
            bool compatible = false;
            if (inventoryDragging && pressedInventory >= 0 && pressedInventory <= ArmorSlot)
            {
                auto* held = itemAt(pressedInventory);
                compatible = held && !held->Empty() &&
                             (i < 24 ? (pressedInventory < 24 || progress.bag[i].Empty() ||
                                        progress.bag[i].Slot() == held->Slot())
                                     : i <= ArmorSlot && i - 24 == held->Slot());
            }
            button.Render(
                renderer,
                {},
                [&]()
                {
                    float size = button.size;
                    if (i == CloseSlot)
                    {
                        renderer.Ellipse({size / 2, size / 2}, size / 2, size / 2, Color(0x39291b));
                        renderer.Text(size / 2, -2, L"×", 26, Color(0xf1d39c), true);
                        return;
                    }
                    if (i == PotionSlot)
                    {
                        if (!renderer.ItemIcon("potion", 0, 0, size, size))
                        {
                            DrawActionIcon(renderer, UIAction::Potion, size);
                        }
                        return;
                    }
                    int tier = item && !item->Empty() ? item->tier : 0;
                    std::string texture = "slot_t" + std::to_string(tier) + ".png";
                    if ((i == WeaponSlot || i == ArmorSlot) && !tier)
                    {
                        texture = i == WeaponSlot ? "slot_weapon_empty.png" : "slot_armor_empty.png";
                    }
                    if (!renderer.Image(root + "Frames/" + texture, 0, 0, size, size))
                    {
                        renderer.Rect(0, 0, size, size, Color(tier ? item->BorderColor() : 0x485a65));
                        renderer.Rect(3, 3, size - 6, size - 6, Color(0x0a151e));
                    }
                    if (tier)
                    {
                        renderer.PushActorTransform({}, {1, 1}, 0, {6, 6});
                        DrawEquipmentIcon(renderer, *item, size - 12);
                        renderer.PopActorTransform();
                        for (int j = 0; j < tier; ++j)
                        {
                            renderer.Rect(7 + j * 7, size - 10, 4, 4, Color(item->BorderColor()));
                        }
                    }
                    if (hover || compatible)
                    {
                        if (!renderer.Image(root + "Frames/slot_hover.png", 0, 0, size, size))
                        {
                            renderer.Rect(3, 3, size - 6, size - 6, Color(0xffffff, .1f));
                        }
                    }
                    if (i == WeaponSlot || i == ArmorSlot)
                    {
                        renderer.Text(size / 2, size + 6, button.GetName(), 15, Color(0xc9b585), true);
                    }
                });
        }
        if (pointerValid && inventoryDragging && pressedInventory >= 0 && pressedInventory <= ArmorSlot)
        {
            auto* held = itemAt(pressedInventory);
            if (held && !held->Empty())
            {
                renderer.PushActorTransform({}, {1, 1}, 0, pointer - Vec2(32, 32));
                DrawEquipmentIcon(renderer, *held, 64);
                renderer.PopActorTransform();
            }
            return;
        }
        if (hovered < 0)
        {
            return;
        }
        auto* item = itemAt(hovered);
        auto tip = inventoryLayout.at("tooltip");
        Vec2 origin = inventoryButtons[hovered].GetPosition();
        float size = inventoryButtons[hovered].size;
        float x = origin.x + size + 12;
        if (x + tip[2] > 1272)
        {
            x = origin.x - tip[2] - 12;
        }
        x = (std::max)(8.f, (std::min)(1280 - tip[2] - 8, x));
        float y = (std::max)(8.f, (std::min)(720 - tip[3] - 8, origin.y));
        tip[0] = x;
        tip[1] = y;
        frame("tooltip_frame.png", tip, 20);
        if (!item || item->Empty())
        {
            renderer.Text(x + 20, y + 20, inventoryButtons[hovered].GetName(), 22, Color(0xf1d39c));
            renderer.TextBlock(x + 20,
                               y + 62,
                               290,
                               hovered == PotionSlot  ? L"클릭 / Q · 최대 체력 50% 회복"
                               : hovered == CloseSlot ? L"클릭 / I / Esc"
                                                      : L"장비를 놓을 수 있는 슬롯",
                               15);
            return;
        }
        renderer.Image(root + "Frames/slot_t" + std::to_string(item->tier) + ".png", x + 18, y + 18, 64, 64);
        renderer.PushActorTransform({}, {1, 1}, 0, {x + 22, y + 22});
        DrawEquipmentIcon(renderer, *item, 56);
        renderer.PopActorTransform();
        renderer.TextFit(x + 96, y + 18, tip[2] - 116, 24, item->Name(), 16, Color(item->BorderColor()));
        renderer.Text(x + 96,
                      y + 44,
                      (item->kind == ItemKind::Weapon ? L"무기 · " : L"방어구 · ") +
                          std::wstring(item->TypeName()),
                      15);
        const wchar_t* families[] = {L"체력 계열",
                                     L"민첩 계열",
                                     L"힘 계열",
                                     item->kind == ItemKind::Weapon ? L"공격력 계열" : L"방어력 계열",
                                     L"힘·체력 계열",
                                     item->kind == ItemKind::Weapon ? L"민첩·힘 계열" : L"민첩·체력 계열"};
        renderer.Text(x + 96, y + 66, item->Legendary() ? L"필드 보스의 유산" : families[item->variant], 15);
        int bonuses[] = {item->attack, item->defense, item->vitality, item->agility, item->strength};
        int used = 0;
        const wchar_t* bonusLabels[] = {L"공격력", L"방어력", L"체력", L"민첩", L"힘"};
        for (int i = 0; i < 5; ++i)
        {
            if (!bonuses[i])
            {
                continue;
            }
            float columnWidth = (tip[2] - 40) / 2;
            float sx = x + 20 + used % 2 * columnWidth, sy = y + 104 + used / 2 * 22;
            statIcon(icons[i], sx, sy, 16);
            renderer.TextFit(sx + 22, sy, 56, 20, bonusLabels[i], 13);
            renderer
                .TextFit(sx + 86, sy, columnWidth - 94, 20, Signed(bonuses[i]), 13, Color(0xa7d2b5), true);
            ++used;
        }
        if (item->Legendary())
        {
            renderer.TextFit(x + 20,
                             y + 148,
                             tip[2] - 40,
                             20,
                             std::wstring(L"◆ ") + item->Passive(),
                             13,
                             Color(item->BorderColor()));
        }
        renderer.Line({x + 18, y + 170}, {x + tip[2] - 18, y + 170}, 1, Color(0x766540));
        renderer.Text(x + 20, y + 178, hovered < 24 ? L"장착 시 변화" : L"해제 시 변화", 15, Color(0xf1d39c));
        RpgProgress preview = progress;
        if (hovered < 24)
        {
            preview.Equip(hovered);
        }
        else
        {
            preview.equipped[hovered - 24] = EquipmentItem();
        }
        int changes[] = {preview.AttackPower() - progress.AttackPower(),
                         preview.MaxHealth() - progress.MaxHealth(),
                         preview.Defense() - progress.Defense(),
                         preview.Bonus(&EquipmentItem::agility) - progress.Bonus(&EquipmentItem::agility),
                         preview.Bonus(&EquipmentItem::strength) - progress.Bonus(&EquipmentItem::strength),
                         int(std::round((preview.AttackInterval() - progress.AttackInterval()) * 1000))};
        const wchar_t* deltaLabels[] = {L"공격력", L"최대 체력", L"방어력", L"민첩", L"힘", L"공격 간격"};
        for (int i = 0; i < 6; ++i)
        {
            float columnWidth = (tip[2] - 40) / 2;
            float sx = x + 20 + i % 2 * columnWidth, sy = y + 202 + i / 2 * 22;
            int d = changes[i];
            renderer.TextFit(sx, sy, columnWidth - 78, 20, deltaLabels[i], 13);
            std::wstring text = d ? (d > 0 ? L"▲ " : L"▼ ") + std::to_wstring(std::abs(d)) : L"＝";
            if (d && i == 5)
            {
                text += L"ms";
            }
            renderer.TextFit(sx + columnWidth - 70,
                             sy,
                             62,
                             20,
                             text,
                             13,
                             Color(d > 0   ? 0x65bf82
                                   : d < 0 ? 0xe56b68
                                           : 0xaeb8be),
                             true);
        }
        renderer.Text(x + 20,
                      y + 280,
                      hovered < 24 ? L"클릭 / 장비 칸으로 끌어 장착" : L"클릭 / 가방으로 끌어 해제",
                      13,
                      Color(0xc9b585));
    }
} // namespace tutorial
