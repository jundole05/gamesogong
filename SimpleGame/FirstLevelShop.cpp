#include "stdafx.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include "VillageEconomy.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace tutorial
{
    namespace
    {
        // Equipment slots offered each day after the potion row.
        constexpr int ShopEquipmentSlots = 4;
        constexpr int ShopVisibleSellRows = 6;
        constexpr float ShopReach = 3.f;

        // Panel layout shared by DrawShop and ShopRowAt.
        constexpr float PanelX = 190, PanelY = 40, PanelW = 900, PanelH = 580;
        constexpr float ColumnY = 188, RowH = 56;
        constexpr float BuyX = PanelX + 34, SellX = PanelX + PanelW / 2 + 10, ColumnW = PanelW / 2 - 44;

        std::uint32_t Mix(std::uint32_t value)
        {
            value = (value ^ (value >> 16)) * 0x7feb352du;
            value = (value ^ (value >> 15)) * 0x846ca68bu;
            return value ^ (value >> 16);
        }

        std::wstring Stats(const EquipmentItem& item)
        {
            std::wstring text;
            auto add = [&](const wchar_t* name, int value)
            {
                if (value > 0)
                {
                    text +=
                        (text.empty() ? L"" : L" · ") + std::wstring(name) + L" +" + std::to_wstring(value);
                }
            };
            add(L"공격", item.attack);
            add(L"방어", item.defense);
            add(L"힘", item.strength);
            add(L"체력", item.vitality);
            add(L"민첩", item.agility);
            return text;
        }

        float Squared(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        }
    } // namespace

    const Resident* FirstLevel::ShopKeeper() const
    {
        for (const auto& npc : residents)
        {
            if (npc.storyId == shopMerchant)
            {
                return &npc;
            }
        }
        return nullptr;
    }

    void FirstLevel::OpenShop(const Resident& merchant)
    {
        shopMerchant = merchant.storyId;
        shopSide = 0;
        shopRow = 0;
        talkingTo.clear();
        uiHover = -1;
        GameAudio().Play("ui_open");
    }

    void FirstLevel::CloseShop()
    {
        if (shopMerchant.empty())
        {
            return;
        }
        shopMerchant.clear();
        GameAudio().Play("ui_close");
    }

    int FirstLevel::EquipmentValue(const EquipmentItem& item)
    {
        const int base[] = {0, 24, 60, 140, 300, 900};
        int value = base[(std::min)(EquipmentItem::LegendTier, (std::max)(0, item.tier))];
        return item.kind == ItemKind::Armor ? value * 9 / 10 : value;
    }

    int FirstLevel::ShopPrice(const Resident& merchant, int base) const
    {
        // A merchant who distrusts the player charges more, a trading village less; the village tax is
        // added on top and goes to the treasury.
        const auto& village = world.villages[merchant.homeVillage];
        int percent = 100 + (merchant.trust < 0 ? 15 : 0) - TechLevel(village, VillageTech::Trade) * 4;
        return (std::max)(1, (base * percent * (100 + village.taxRate) + 5000) / 10000);
    }

    int FirstLevel::ShopSellPrice(const EquipmentItem& item)
    {
        return (std::max)(1, EquipmentValue(item) * 2 / 5);
    }

    int FirstLevel::PotionPrice(const Resident& merchant) const
    {
        int food = merchant.homeVillage == 0 ? world.food : world.villages[merchant.homeVillage].food;
        const auto& village = world.villages[merchant.homeVillage];
        int price = 8 + (100 - food) / 10 + (merchant.trust < 0 ? 5 : 0);
        price = (std::max)(4, price - TechLevel(village, VillageTech::Medicine));
        return (price * (100 + village.taxRate) + 50) / 100;
    }

    std::vector<FirstLevel::ShopOffer> FirstLevel::ShopOffers(const Resident& merchant) const
    {
        std::vector<ShopOffer> offers;
        ShopOffer potion;
        potion.potion = true;
        potion.price = PotionPrice(merchant);
        int medicine =
            merchant.homeVillage == 0 ? world.medicine : world.villages[merchant.homeVillage].medicine;
        potion.soldOut = medicine < 2;
        offers.push_back(potion);
        // The stock changes every day; the starting village sells plainer goods than the outer ones.
        int village = merchant.homeVillage;
        int low = village == 0 ? 1 : 2;
        for (int slot = 0; slot < ShopEquipmentSlots; ++slot)
        {
            std::uint32_t hash =
                Mix(map.Seed() ^ std::uint32_t(village * 7919 + world.day * 104729 + slot * 31));
            ShopOffer offer;
            offer.slot = slot;
            ItemKind kind = slot % 2 == 0 ? ItemKind::Weapon : ItemKind::Armor;
            int tier =
                low + int(hash % 2) + (slot == ShopEquipmentSlots - 1 ? 1 : 0); // last slot: a rarer piece
            // Skilled smiths sometimes put a better piece on the shelf.
            tier += int((hash >> 16) % 5) < TechLevel(world.villages[village], VillageTech::Smithing) ? 1 : 0;
            offer.item =
                EquipmentItem::Create(kind, (std::min)(4, tier), (hash >> 8) % EquipmentItem::Variants);
            offer.price = ShopPrice(merchant, EquipmentValue(offer.item));
            offer.soldOut = world.memories.count(ShopSoldKey(village, slot)) > 0;
            offers.push_back(offer);
        }
        return offers;
    }

    std::string FirstLevel::ShopSoldKey(int village, int slot) const
    {
        return "shop_sold_v" + std::to_string(village) + "_d" + std::to_string(world.day) + "_s" +
               std::to_string(slot);
    }

    std::vector<int> FirstLevel::ShopSellable() const
    {
        std::vector<int> result;
        for (int i = 0; i < RpgProgress::BagSize; ++i)
        {
            if (!progress.bag[i].Empty())
            {
                result.push_back(i);
            }
        }
        return result;
    }

    void FirstLevel::ShopBuy(size_t row)
    {
        auto* merchant = ResidentById(shopMerchant);
        if (!merchant)
        {
            return;
        }
        auto offers = ShopOffers(*merchant);
        if (row >= offers.size())
        {
            return;
        }
        const auto& offer = offers[row];
        if (offer.soldOut)
        {
            GameAudio().Play("ui_error");
            Notify(offer.potion ? L"마을 치료 물자가 부족해 물약을 만들 수 없습니다."
                                : L"이미 팔린 물건입니다.");
            return;
        }
        if (progress.coins < offer.price)
        {
            GameAudio().Play("ui_error");
            Notify(L"금화가 부족합니다.");
            return;
        }
        if (offer.potion)
        {
            int& medicine =
                merchant->homeVillage == 0 ? world.medicine : world.villages[merchant->homeVillage].medicine;
            medicine -= 2;
            ++progress.potions;
            Notify(L"물약을 구입했습니다.");
        }
        else
        {
            if (!progress.Store(offer.item))
            {
                GameAudio().Play("ui_error");
                Notify(L"가방이 가득 찼습니다. 장비를 팔거나 버린 뒤 사세요.");
                return;
            }
            world.memories.insert(ShopSoldKey(merchant->homeVillage, offer.slot));
            Notify(offer.item.Name() + L"을(를) 샀습니다. I로 가방을 열어 장착하세요.");
        }
        progress.coins -= offer.price;
        progress.shopSpent += offer.price;
        ++progress.shopTrades;
        auto& village = world.villages[merchant->homeVillage];
        int tax = SalesTax(offer.price, village.taxRate);
        village.treasury += tax;
        village.salesTax += tax;
        merchant->wealth += offer.price - tax;
        GameAudio().Play("pickup_coin");
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"shop_buy\",\"village\":" + std::to_string(merchant->homeVillage) +
            ",\"price\":" + std::to_string(offer.price) + ",\"item\":\"" +
            (offer.potion ? std::string("potion") : offer.item.IconKey()) + "\"}");
    }

    void FirstLevel::ShopSell(size_t row)
    {
        auto* merchant = ResidentById(shopMerchant);
        auto sellable = ShopSellable();
        if (!merchant || row >= sellable.size())
        {
            return;
        }
        auto& item = progress.bag[sellable[row]];
        int price = ShopSellPrice(item);
        if (merchant->wealth < price)
        {
            GameAudio().Play("ui_error");
            Notify(merchant->GetName() + L"에게 그만한 금화가 없습니다.");
            return;
        }
        std::wstring name = item.Name();
        item = EquipmentItem();
        merchant->wealth -= price;
        progress.coins += price;
        progress.shopEarned += price;
        ++progress.shopTrades;
        GameAudio().Play("pickup_coin");
        Notify(name + L"을(를) 금화 " + std::to_wstring(price) + L"개에 팔았습니다.");
        shopRow = (std::min)(shopRow, (std::max)(0, int(sellable.size()) - 2));
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"shop_sell\",\"village\":" + std::to_string(merchant->homeVillage) +
            ",\"price\":" + std::to_string(price) + "}");
    }

    void FirstLevel::ShopKey(unsigned char key)
    {
        if (key == 27 || key == 'e')
        {
            CloseShop();
            return;
        }
        auto* merchant = ResidentById(shopMerchant);
        if (!merchant)
        {
            CloseShop();
            return;
        }
        int rows = shopSide == 0 ? int(ShopOffers(*merchant).size()) : int(ShopSellable().size());
        if (key == 'w' || key == 's')
        {
            shopRow = rows ? (shopRow + (key == 's' ? 1 : rows - 1)) % rows : 0;
            GameAudio().Play("ui_hover");
        }
        else if (key == 'a' || key == 'd')
        {
            shopSide = key == 'd' ? 1 : 0;
            shopRow = 0;
            GameAudio().Play("ui_hover");
        }
        else if (key == 13 || key == ' ')
        {
            shopSide == 0 ? ShopBuy(size_t(shopRow)) : ShopSell(size_t(shopRow));
        }
        else if (key >= '1' && key <= '5' && shopSide == 0)
        {
            shopRow = key - '1';
            ShopBuy(size_t(shopRow));
        }
    }

    void FirstLevel::UpdateShop()
    {
        if (shopMerchant.empty())
        {
            return;
        }
        const Resident* merchant = ShopKeeper();
        if (!merchant || merchant->health <= 0 || health <= 0 ||
            Squared(merchant->GetPosition(), player.GetPosition()) > ShopReach * ShopReach)
        {
            CloseShop();
        }
    }

    int FirstLevel::ShopSellOffset() const
    {
        int count = int(ShopSellable().size());
        if (shopSide != 1 || count <= ShopVisibleSellRows)
        {
            return 0;
        }
        return (std::min)((std::max)(0, shopRow - ShopVisibleSellRows + 1), count - ShopVisibleSellRows);
    }

    int FirstLevel::ShopRowAt(Vec2 position, int& side) const
    {
        side = -1;
        if (position.x < PanelX || position.x >= PanelX + PanelW || position.y < PanelY ||
            position.y >= PanelY + PanelH)
        {
            return -2;
        }
        const Resident* merchant = ShopKeeper();
        if (!merchant || position.y < ColumnY)
        {
            return -1;
        }
        int index = int((position.y - ColumnY) / RowH);
        if (position.x >= BuyX && position.x < BuyX + ColumnW)
        {
            if (index < int(ShopOffers(*merchant).size()))
            {
                side = 0;
                return index;
            }
        }
        else if (position.x >= SellX && position.x < SellX + ColumnW && index < ShopVisibleSellRows)
        {
            int row = index + ShopSellOffset();
            if (row < int(ShopSellable().size()))
            {
                side = 1;
                return row;
            }
        }
        return -1;
    }

    void FirstLevel::ShopClick(Vec2 position)
    {
        int side = -1;
        int row = ShopRowAt(position, side);
        if (row == -2)
        {
            CloseShop();
            return;
        }
        if (row < 0)
        {
            return;
        }
        shopSide = side;
        shopRow = row;
        side == 0 ? ShopBuy(size_t(row)) : ShopSell(size_t(row));
    }

    void FirstLevel::DrawShop(TutorialRenderer& renderer)
    {
        const Resident* merchant = ShopKeeper();
        if (!merchant)
        {
            return;
        }
        const std::string root = "Resources/UI/Inventory_v001/";
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .5f));
        if (!renderer.NineSlice(root + "Frames/panel_frame.png", PanelX, PanelY, PanelW, PanelH, 40))
        {
            Panel(renderer, PanelX, PanelY, PanelW, PanelH);
        }
        if (!renderer.Image(root + "Frames/header_ribbon.png", 460, PanelY - 22, 360, 56))
        {
            renderer.Rect(482, PanelY - 18, 316, 40, Color(0x70462a));
        }
        renderer.Text(640, PanelY - 14, L"상점", 26, Color(0xf1d39c), true);
        renderer.Text(PanelX + 34,
                      PanelY + 46,
                      merchant->GetName() + L" · " + VillageDefinitions()[merchant->homeVillage].name +
                          L" · 세금 " + std::to_wstring(world.villages[merchant->homeVillage].taxRate) +
                          L"% 포함",
                      18,
                      Color(0xece5d2));
        if (!renderer.ItemIcon("coin", PanelX + PanelW - 210, PanelY + 42, 26, 26))
        {
            renderer.Ellipse({PanelX + PanelW - 197, PanelY + 55}, 11, 11, Color(0xe2b84c));
        }
        renderer.Text(PanelX + PanelW - 176,
                      PanelY + 44,
                      L"금화 " + std::to_wstring(progress.coins),
                      18,
                      Color(0xf1d39c));
        renderer.Text(PanelX + PanelW - 176,
                      PanelY + 68,
                      L"상인 금화 " + std::to_wstring(merchant->wealth),
                      13,
                      Color(0x9a9c96));

        auto heading = [&](float x, const wchar_t* text, bool active)
        {
            renderer.Text(x, ColumnY - 44, text, 20, Color(active ? 0xf1d39c : 0x9a9c96));
            renderer.Line({x, ColumnY - 12}, {x + ColumnW, ColumnY - 12}, 1, Color(0x9c8556));
        };
        heading(BuyX, L"사기", shopSide == 0);
        heading(SellX, L"팔기 (가방의 장비)", shopSide == 1);

        auto row = [&](float x,
                       float y,
                       bool selected,
                       bool hovered,
                       bool enabled,
                       const std::function<void(float, float)>& icon,
                       const std::wstring& name,
                       const std::wstring& detail,
                       const std::wstring& price,
                       unsigned nameColor)
        {
            // Every item is its own card: a framed plate, with a coloured edge showing the grade.
            const float left = x - 8, width = ColumnW + 16, height = RowH - 6;
            renderer.Rect(left, y, width, height, Color(0x14212c, .92f));
            if (selected || hovered)
            {
                renderer.Rect(left, y, width, height, Color(0xf1d39c, selected ? .16f : .08f));
            }
            Color edge = selected ? Color(0xf1d39c) : Color(hovered ? 0xc9b27c : 0x6d6246);
            float line = selected ? 2.f : 1.f;
            renderer.Rect(left, y, width, line, edge);
            renderer.Rect(left, y + height - line, width, line, edge);
            renderer.Rect(left, y, line, height, edge);
            renderer.Rect(left + width - line, y, line, height, edge);
            renderer.Rect(left + line,
                          y + line,
                          3,
                          height - line * 2,
                          Color(nameColor, enabled ? .9f : .35f));
            renderer.Rect(x + 1, y + 4, 42, 42, Color(0x0a121a, .9f));
            icon(x + 2, y + 5);
            renderer
                .TextFit(x + 52, y + 4, ColumnW - 150, 22, name, 16, Color(enabled ? nameColor : 0x7c807a));
            renderer.TextFit(x + 52, y + 26, ColumnW - 150, 18, detail, 12, Color(0x9a9c96));
            renderer.TextFit(x, y + 12, ColumnW, 22, price, 16, Color(enabled ? 0xf1d39c : 0x7c807a), true);
        };
        auto equipmentIcon = [&](const EquipmentItem& item)
        {
            return [&, item](float x, float y)
            {
                if (!renderer.ItemIcon(item.IconKey(), x, y, 40, 40))
                {
                    renderer.PushActorTransform({0, 0}, {1, 1}, 0, {x, y});
                    DrawEquipmentIcon(renderer, item, 40);
                    renderer.PopActorTransform();
                }
            };
        };

        auto offers = ShopOffers(*merchant);
        for (size_t n = 0; n < offers.size(); ++n)
        {
            const auto& offer = offers[n];
            float y = ColumnY + n * RowH;
            bool enabled = !offer.soldOut && progress.coins >= offer.price;
            std::wstring price = offer.soldOut ? std::wstring(offer.potion ? L"물자 부족" : L"품절")
                                               : std::to_wstring(offer.price) + L" 금화";
            if (offer.potion)
            {
                row(
                    BuyX,
                    y,
                    shopSide == 0 && shopRow == int(n),
                    uiHover == 700 + int(n),
                    enabled,
                    [&](float x, float iy)
                    {
                        if (!renderer.ItemIcon("potion", x, iy, 40, 40))
                        {
                            renderer.Ellipse({x + 20, iy + 22}, 12, 14, Color(0xc8464a));
                        }
                    },
                    std::to_wstring(n + 1) + L". 회복 물약",
                    L"보유 " + std::to_wstring(progress.potions) + L" · 마을 의약 물자 2 사용",
                    price,
                    0xece5d2);
            }
            else
            {
                row(BuyX,
                    y,
                    shopSide == 0 && shopRow == int(n),
                    uiHover == 700 + int(n),
                    enabled,
                    equipmentIcon(offer.item),
                    std::to_wstring(n + 1) + L". " + offer.item.Name(),
                    Stats(offer.item),
                    price,
                    offer.item.BorderColor());
            }
        }

        auto sellable = ShopSellable();
        int offset = ShopSellOffset();
        if (sellable.empty())
        {
            renderer.Text(SellX, ColumnY + 10, L"팔 장비가 없습니다.", 15, Color(0x9a9c96));
        }
        for (int n = 0; n < ShopVisibleSellRows && offset + n < int(sellable.size()); ++n)
        {
            int index = offset + n;
            const auto& item = progress.bag[sellable[index]];
            int price = ShopSellPrice(item);
            row(SellX,
                ColumnY + n * RowH,
                shopSide == 1 && shopRow == index,
                uiHover == 800 + index,
                merchant->wealth >= price,
                equipmentIcon(item),
                item.Name(),
                Stats(item),
                L"+" + std::to_wstring(price) + L" 금화",
                item.BorderColor());
        }
        if (offset > 0)
        {
            renderer.TextFit(SellX, ColumnY - 40, ColumnW, 18, L"위에 더 있음", 12, Color(0x9a9c96), true);
        }
        if (offset + ShopVisibleSellRows < int(sellable.size()))
        {
            renderer.TextFit(SellX,
                             ColumnY + ShopVisibleSellRows * RowH,
                             ColumnW,
                             18,
                             L"아래에 더 있음",
                             12,
                             Color(0x9a9c96),
                             true);
        }
        if (noticeTimer > 0 && !notice.empty())
        {
            // The usual notice sits behind this panel: repeat the last trade message here.
            renderer.TextFit(PanelX + 40, PanelY + PanelH - 66, PanelW - 80, 22, notice, 15, Color(0xf6dca4));
        }
        renderer.Text(640,
                      PanelY + PanelH - 36,
                      L"클릭하거나 Enter로 거래 · W/S 고르기 · A/D 사기/팔기 · 1~5 바로 사기 · E/Esc 닫기",
                      13,
                      Color(0x9a9c96),
                      true);
    }
} // namespace tutorial
