#include "FirstLevel.h"
#include <algorithm>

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
        inventoryButtons.clear();
        for (int i = 0; i < RpgProgress::BagSize; ++i)
        {
            inventoryButtons.emplace_back(UIAction::Inventory,
                                          Vec2(624.f + i % 6 * 66, 242.f + i / 6 * 66),
                                          58,
                                          L"가방 칸",
                                          L"");
        }
        inventoryButtons.emplace_back(UIAction::Inventory, Vec2(240, 268), 64, L"무기", L"");
        inventoryButtons.emplace_back(UIAction::Inventory, Vec2(508, 268), 64, L"갑옷", L"");
        inventoryButtons.emplace_back(UIAction::Potion, Vec2(960, 174), 44, L"회복 물약", L"Q");
        inventoryButtons.emplace_back(UIAction::Inventory, Vec2(1032, 136), 32, L"닫기", L"I / Esc");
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
            // Increasing maximum health never heals: repeated swapping cannot create free health.
            health = (std::min)(health, progress.MaxHealth());
        }
        else if (attempted)
        {
            Notify(L"장비 종류와 빈 가방 칸을 확인하세요.");
        }
    }

    void FirstLevel::DrawEquipmentIcon(TutorialRenderer& renderer, const EquipmentItem& item, float size)
    {
        DrawActionIcon(renderer, item.kind == ItemKind::Weapon ? UIAction::Attack : UIAction::Vitality, size);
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
        const wchar_t* marks[] = {L"수", L"민", L"힘"};
        renderer.Text(size - 10, 2, marks[item.variant], int(12 * s), Color(accent), true);
    }

    void FirstLevel::DrawInventory(TutorialRenderer& renderer)
    {
        renderer.Text(220, 136, L"캐릭터 장비", 27, Color(0xf1d39c));
        renderer.Text(624, 136, L"모험가의 가방", 27, Color(0xf1d39c));
        int count = 0;
        for (const auto& item : progress.bag)
        {
            if (!item.Empty())
            {
                ++count;
            }
        }
        renderer.Text(624,
                      180,
                      L"금화 " + std::to_wstring(progress.coins) + L"  ·  " + std::to_wstring(count) +
                          L" / 24칸",
                      17,
                      Color(0xc9b585));
        renderer.Line({600, 144}, {600, 580}, 1, Color(0x53616a));
        renderer.Rect(318, 220, 176, 232, Color(0x0b1924));
        renderer.SoftEllipse({406, 425}, 64, 16, Color(0x000000, .5f));
        renderer.PushActorTransform({406, 424}, {2.7f, 2.7f}, 0, {});
        renderer.Character({406, 424}, progress.BodyColor(), 2, 0);
        renderer.PopActorTransform();
        renderer.Text(406, 460, L"레벨 " + std::to_wstring(progress.level) + L" 모험가", 18, Color(), true);
        renderer.Text(220,
                      506,
                      L"공격력 " + std::to_wstring(progress.AttackPower()) + L"    방어력 " +
                          std::to_wstring(progress.Defense()),
                      18,
                      Color(0xa7d2b5));
        renderer.Text(220,
                      538,
                      L"최대 체력 " + std::to_wstring(progress.MaxHealth()) + L"    민첩 " +
                          std::to_wstring(progress.agility + progress.Bonus(&EquipmentItem::agility)),
                      17);
        renderer.Text(624, 520, L"클릭: 장착 · 장착 슬롯 클릭: 해제", 16, Color(0xc9b585));
        renderer.Text(624, 548, L"드래그: 장비 교체 또는 가방 정리", 16, Color(0xb9c9ce));
        renderer.Text(220, 578, L"회색 일반 · 초록 고급 · 파랑 희귀 · 보라 영웅", 15, Color(0xb9c9ce));
        if (noticeTimer > 0)
        {
            renderer.TextBlock(624, 578, 440, notice, 13, Color(0xf0cb8b));
        }

        int hovered = -1;
        auto itemAt = [&](int index) -> const EquipmentItem*
        {
            if (index < WeaponSlot)
            {
                return &progress.bag[index];
            }
            if (index <= ArmorSlot)
            {
                return &progress.equipped[index - WeaponSlot];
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
            if (inventoryDragging && pressedInventory >= 0 && pressedInventory < WeaponSlot &&
                i >= WeaponSlot && i <= ArmorSlot)
            {
                const auto& held = progress.bag[pressedInventory];
                compatible = !held.Empty() && held.Slot() == i - WeaponSlot;
            }
            button.Render(
                renderer,
                {},
                [&]()
                {
                    float size = button.size;
                    unsigned border = item && !item->Empty() ? item->BorderColor() : 0x485a65;
                    renderer.Rect(0, 0, size, size, Color(hover || compatible ? 0xf3d58b : border));
                    renderer.Rect(2, 2, size - 4, size - 4, Color(0x0a151e));
                    if (item && !item->Empty())
                    {
                        DrawEquipmentIcon(renderer, *item, size);
                    }
                    else if (i == WeaponSlot || i == ArmorSlot)
                    {
                        DrawActionIcon(renderer,
                                       i == WeaponSlot ? UIAction::Attack : UIAction::Vitality,
                                       size);
                        renderer.Rect(3, 3, size - 6, size - 6, Color(0x071016, .7f));
                    }
                    else if (i == PotionSlot)
                    {
                        DrawActionIcon(renderer, UIAction::Potion, size);
                        if (!ActionEnabled(UIAction::Potion))
                        {
                            renderer.Rect(2, 2, size - 4, size - 4, Color(0x071016, .6f));
                        }
                        renderer
                            .Text(size - 9, size - 21, std::to_wstring(progress.potions), 14, Color(), true);
                    }
                    else if (i == CloseSlot)
                    {
                        renderer.Text(size * .5f, 0, L"×", 28, Color(0xf1d39c), true);
                    }
                    renderer.Line({2, 2}, {size - 2, 2}, 1, Color(border));
                    if (hover)
                    {
                        renderer.Rect(3, 3, size - 6, size - 6, Color(0xffffff, .08f));
                    }
                    if (i == WeaponSlot || i == ArmorSlot)
                    {
                        renderer.Text(size * .5f, size + 6, button.GetName(), 15, Color(0xc9b585), true);
                    }
                });
        }

        if (pointerValid && inventoryDragging && pressedInventory >= 0 && pressedInventory <= ArmorSlot)
        {
            const auto* held = itemAt(pressedInventory);
            if (held && !held->Empty())
            {
                renderer.PushActorTransform({}, {1, 1}, 0, pointer - Vec2(29, 29));
                renderer.Rect(0, 0, 58, 58, Color(held->BorderColor(), .9f));
                DrawEquipmentIcon(renderer, *held, 58);
                renderer.PopActorTransform();
            }
            return;
        }
        if (hovered < 0)
        {
            return;
        }
        const auto* item = itemAt(hovered);
        float x = (std::min)(pointer.x + 18, 932.f);
        float y = (std::min)(pointer.y + 18, 316.f);
        if (!item || item->Empty())
        {
            Panel(renderer, x, y, 300, 80);
            renderer.Text(x + 12, y + 10, inventoryButtons[hovered].GetName(), 18, Color(0xf1d39c));
            renderer.Text(x + 12,
                          y + 40,
                          hovered == PotionSlot  ? L"클릭 / Q · 최대 체력 50% 회복"
                          : hovered == CloseSlot ? L"클릭 / I / Esc"
                                                 : L"장비를 놓을 수 있는 슬롯",
                          15);
            return;
        }
        Panel(renderer, x, y, 324, 284);
        renderer.Text(x + 12, y + 10, item->Name(), 18, Color(item->BorderColor()));
        renderer.Text(x + 12, y + 40, item->Slot() == 0 ? L"무기 · 검" : L"방어구 · 갑옷", 15);
        renderer.Text(x + 12,
                      y + 66,
                      L"공격력 +" + std::to_wstring(item->attack) + L"    방어력 +" +
                          std::to_wstring(item->defense),
                      16,
                      Color(0xa7d2b5));
        renderer.Text(x + 12,
                      y + 94,
                      L"힘 +" + std::to_wstring(item->strength) + L"  체력 +" +
                          std::to_wstring(item->vitality) + L"  민첩 +" + std::to_wstring(item->agility),
                      16);
        RpgProgress preview = progress;
        if (hovered < WeaponSlot)
        {
            preview.Equip(hovered);
        }
        else
        {
            preview.equipped[hovered - WeaponSlot] = EquipmentItem();
        }
        renderer.Text(x + 12,
                      y + 130,
                      hovered < WeaponSlot ? L"장착 시 변화" : L"해제 시 변화",
                      16,
                      Color(0xf1d39c));
        renderer.Text(x + 12,
                      y + 158,
                      L"공격력 " + Signed(preview.AttackPower() - progress.AttackPower()) + L"  방어력 " +
                          Signed(preview.Defense() - progress.Defense()),
                      15);
        renderer.Text(
            x + 12,
            y + 184,
            L"최대 체력 " + Signed(preview.MaxHealth() - progress.MaxHealth()) + L"  민첩 " +
                Signed(preview.Bonus(&EquipmentItem::agility) - progress.Bonus(&EquipmentItem::agility)),
            15);
        renderer.Text(
            x + 12,
            y + 214,
            L"공격 간격 " +
                Signed(int(preview.AttackInterval() * 1000) - int(progress.AttackInterval() * 1000)) + L"ms",
            15);
        renderer.Text(x + 12,
                      y + 250,
                      hovered < WeaponSlot ? L"클릭 또는 해당 장비 슬롯에 드래그"
                                           : L"클릭 또는 가방으로 드래그하여 해제",
                      15,
                      Color(0xc9b585));
    }
} // namespace tutorial
