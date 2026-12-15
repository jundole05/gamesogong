#include "FirstLevel.h"
#include "GameAudio.h"
#include "WindowInput.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {

        struct ControlRect
        {
            float x, y, w, h;

            bool Contains(Vec2 p) const
            {
                return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
            }
        };

        enum SettingsRow
        {
            Shake,
            DamageNumbers,
            MasterVolume,
            MusicVolume,
            EffectVolume,
            Mute,
            Cutscenes,
            Back,
            SettingsRowCount
        };

        constexpr const char* PanelArt = "Resources/UI/Inventory_v001/Frames/panel_frame.png";
        const std::string HudArt = "Resources/UI/Hud_v001/";

        bool IsVolumeRow(int row)
        {
            return row >= MasterVolume && row <= EffectVolume;
        }

        ControlRect SettingsRowRect(int row)
        {
            return {360, 192.f + row * 43.f, 560, 38};
        }

        ControlRect VolumeButton(int row, int direction)
        {
            auto box = SettingsRowRect(row);
            return {box.x + (direction < 0 ? 343.f : 486.f), box.y + 3, 58, 34};
        }
    } // namespace

    int FirstLevel::SettingsControlAt(Vec2 position) const
    {
        if (screen != Screen::Settings)
        {
            return -1;
        }
        for (int row = 0; row < SettingsRowCount; ++row)
        {
            if (IsVolumeRow(row))
            {
                if (VolumeButton(row, -1).Contains(position))
                {
                    return row * 3 + 1;
                }
                if (VolumeButton(row, 1).Contains(position))
                {
                    return row * 3 + 2;
                }
            }
            else if (SettingsRowRect(row).Contains(position))
            {
                return row * 3;
            }
        }
        return -1;
    }

    void FirstLevel::ToggleAudioMute()
    {
        auto settings = GameAudio().Settings();
        settings.muted = !settings.muted;
        GameAudio().SetSettings(settings);
        Notify(settings.muted ? L"소리를 껐습니다." : L"소리를 켰습니다.");
    }

    void FirstLevel::OpenSettings()
    {
        settingsReturn = screen == Screen::Intro ? Screen::Intro : Screen::Pause;
        settingsRow = 0;
        ChangeScreen(Screen::Settings);
    }

    void FirstLevel::ApplySettingsControl(int row, int direction)
    {
        if (row == Back)
        {
            if (direction == 0)
            {
                ChangeScreen(settingsReturn);
                menuRow = 3;
            }
            return;
        }
        GameAudio().Play("ui_click");
        auto settings = GameAudio().Settings();
        if (IsVolumeRow(row))
        {
            int* values[] = {&settings.master, &settings.music, &settings.effects};
            *values[row - MasterVolume] += direction < 0 ? -10 : 10;
        }
        else
        {
            bool& setting = row == Shake           ? settings.screenShake
                            : row == DamageNumbers ? settings.damageNumbers
                            : row == Cutscenes     ? settings.cutscenes
                                                   : settings.muted;
            setting = direction == 0 ? !setting : direction > 0;
        }
        if (!settings.screenShake)
        {
            shakeTime = 0;
        }
        if (!settings.damageNumbers)
        {
            damageNumbers.clear();
        }
        GameAudio().SetSettings(settings);
    }

    void FirstLevel::SettingsKey(unsigned char key)
    {
        switch (key)
        {
        case 27:
            ChangeScreen(settingsReturn);
            menuRow = 3;
            break;
        case platform::KeyUp:
        case platform::KeyDown:
        {
            int step = key == platform::KeyUp ? -1 : 1;
            settingsRow = (settingsRow + step + SettingsRowCount) % SettingsRowCount;
            GameAudio().Play("ui_hover");
            break;
        }
        case platform::KeyLeft:
            ApplySettingsControl(settingsRow, -1);
            break;
        case platform::KeyRight:
            ApplySettingsControl(settingsRow, 1);
            break;
        case 13:
            ApplySettingsControl(settingsRow, 0);
            break;
        }
    }

    void FirstLevel::DrawSettings(TutorialRenderer& renderer)
    {
        if (!renderer.NineSlice(PanelArt, 308, 92, 664, 560, 40))
        {
            Panel(renderer, 308, 92, 664, 560);
        }
        renderer.Text(360, 128, L"환경설정", 33, Color(0xf1d39c));

        const auto& settings = GameAudio().Settings();
        const wchar_t* labels[] = {L"화면 흔들림",
                                   L"데미지 숫자",
                                   L"전체 볼륨",
                                   L"음악 볼륨",
                                   L"효과음 볼륨",
                                   L"음소거 · N",
                                   L"컷신 보기",
                                   L"뒤로 돌아가기"};
        int volumes[] = {settings.master, settings.music, settings.effects};
        for (int row = 0; row < SettingsRowCount; ++row)
        {
            auto box = SettingsRowRect(row);
            bool selected = settingsRow == row;
            bool pressed = settingsPressed == row * 3;
            renderer.Rect(box.x, box.y, box.w, box.h, Color(selected ? 0xd6b475 : 0x74634c));
            renderer.Rect(box.x + 1,
                          box.y + 1,
                          box.w - 2,
                          box.h - 2,
                          Color(pressed    ? 0x18232b
                                : selected ? 0x34434a
                                           : 0x202e39));
            renderer.Text(box.x + 15, box.y + 9, labels[row], 22, Color(0xf0e3c4));
            if (IsVolumeRow(row))
            {
                auto drawButton = [&](int direction, const wchar_t* label)
                {
                    auto button = VolumeButton(row, direction);
                    bool hover = pointerValid && button.Contains(pointer);
                    int control = row * 3 + (direction < 0 ? 1 : 2);
                    renderer.Rect(button.x, button.y, button.w, button.h, Color(hover ? 0xd6b475 : 0x837154));
                    renderer.Rect(button.x + 1,
                                  button.y + 1,
                                  button.w - 2,
                                  button.h - 2,
                                  Color(settingsPressed == control ? 0x15252c : 0x273942));
                    renderer.Text(button.x + button.w / 2, button.y + 6, label, 22, Color(0xf4dfb6), true);
                };
                drawButton(-1, L"-");
                drawButton(1, L"+");
                renderer.Text(box.x + 444,
                              box.y + 9,
                              std::to_wstring(volumes[row - MasterVolume]) + L"%",
                              22,
                              Color(0xf4dfb6),
                              true);
            }
            else if (row != Back)
            {
                bool enabled = row == Shake           ? settings.screenShake
                               : row == DamageNumbers ? settings.damageNumbers
                               : row == Cutscenes     ? settings.cutscenes
                                                      : settings.muted;
                renderer.Text(box.x + 493,
                              box.y + 9,
                              enabled ? L"켜짐" : L"꺼짐",
                              22,
                              Color(enabled ? 0xb1e1ad : 0xc9b7a8),
                              true);
            }
        }
        renderer.Text(360, 594, L"↑↓ 선택   ←→ / Enter 변경   Esc 뒤로", 20, Color(0xd8c5a3));
    }

    void FirstLevel::InitializeActions()
    {
        statusFrame.ResetState({0, -537});
        statusFrame.SetScale({.75f, .75f});
        actionBar.ResetState({});
        actionButtons.clear();
        actionButtons.emplace_back(UIAction::Attack, Vec2(388, 640), 58, L"일반공격", L"좌클릭");
        actionButtons.emplace_back(UIAction::Dodge, Vec2(454, 640), 58, L"회피", L"Space");
        actionButtons.emplace_back(UIAction::Pickup, Vec2(520, 640), 58, L"줍기 · 대화", L"E");
        actionButtons.emplace_back(UIAction::Potion, Vec2(586, 640), 58, L"물약", L"Q");
        actionButtons.emplace_back(UIAction::Stats, Vec2(758, 660), 38, L"능력치", L"C");
        actionButtons.emplace_back(UIAction::Inventory, Vec2(804, 660), 38, L"가방", L"I");
        actionButtons.emplace_back(UIAction::Rest, Vec2(850, 660), 38, L"휴식", L"Esc");
        statButtons.clear();
        statButtons.emplace_back(UIAction::Strength, Vec2(962, 255), 44, L"힘 투자", L"");
        statButtons.emplace_back(UIAction::Vitality, Vec2(962, 343), 44, L"체력 투자", L"");
        statButtons.emplace_back(UIAction::Agility, Vec2(962, 431), 44, L"민첩 투자", L"");
        statButtons.emplace_back(UIAction::CloseStats, Vec2(1004, 140), 32, L"닫기", L"C / Esc");
        InitializeInventory();
        PointerLeave();
    }

    void FirstLevel::Dodge()
    {
        if (health <= 0)
        {
            return;
        }
        if (!player.IsActive() || screen != Screen::Play || dashCooldown > 0 || playerAttack.active ||
            playerReaction.IsStopped())
        {
            return;
        }
        playerReaction.knockbackTime = 0;
        dashDirection = facing;
        dash = .20f;
        AddHitFx("dodge_dust", player.GetPosition());
        GameAudio().Play("dodge");
        dodgeProtection = .28f;
        invulnerable = (std::max)(invulnerable, dodgeProtection);
        dashCooldown = progress.DodgeInterval();
    }

    bool FirstLevel::ActionEnabled(UIAction action) const
    {
        if (action >= UIAction::Strength)
        {
            return screen == Screen::Stats && (action == UIAction::CloseStats || progress.points > 0);
        }
        if (!sessionActive || screen == Screen::Settings || screen == Screen::SaveSlots ||
            screen == Screen::Confirm)
        {
            return false;
        }
        if (action == UIAction::Stats || action == UIAction::Inventory || action == UIAction::Rest)
        {
            return true;
        }
        if (!player.IsActive() || health <= 0)
        {
            return false;
        }
        if (action == UIAction::Potion)
        {
            return (screen == Screen::Play || screen == Screen::Inventory) && progress.potions > 0 &&
                   health < progress.MaxHealth();
        }
        if (screen != Screen::Play)
        {
            return false;
        }
        if (action == UIAction::Attack)
        {
            return attackCooldown <= 0 && !playerAttack.active && dash <= 0;
        }
        if (action == UIAction::Dodge)
        {
            return dashCooldown <= 0 && !playerAttack.active;
        }
        return true;
    }

    void FirstLevel::ActivateAction(UIAction action)
    {
        if (health <= 0)
        {
            return;
        }
        if (!ActionEnabled(action))
        {
            if (action == UIAction::Potion || action == UIAction::Strength || action == UIAction::Vitality ||
                action == UIAction::Agility)
            {
                GameAudio().Play("ui_error");
            }
            return;
        }
        switch (action)
        {
        case UIAction::Attack:
            Attack();
            break;
        case UIAction::Dodge:
            Dodge();
            break;
        case UIAction::Pickup:
            Interact();
            break;
        case UIAction::Potion:
            UsePotion();
            break;
        case UIAction::Stats:
            ChangeScreen(screen == Screen::Stats ? Screen::Play : Screen::Stats);
            break;
        case UIAction::Inventory:
            ChangeScreen(screen == Screen::Inventory ? Screen::Play : Screen::Inventory);
            break;
        case UIAction::Rest:
            ChangeScreen(screen == Screen::Play ? Screen::Pause : Screen::Play);
            break;
        case UIAction::Strength:
        case UIAction::Vitality:
        case UIAction::Agility:
        {
            int previousHealth = progress.MaxHealth();
            if (progress.Allocate(int(action) - int(UIAction::Strength)))
            {
                health += progress.MaxHealth() - previousHealth;
                allocatedPoint = true;
            }
            break;
        }
        case UIAction::CloseStats:
            ChangeScreen(Screen::Play);
            break;
        }
    }

    void FirstLevel::PointerMove(Vec2 position)
    {
        pointer = position;
        pointerValid = true;
        auto hovered = [&](const std::vector<ActionButton>& buttons, int base)
        {
            for (int i = 0; i < int(buttons.size()); ++i)
            {
                if (buttons[i].Contains(position))
                {
                    return base + i;
                }
            }
            return -1;
        };
        int control = SettingsControlAt(position);
        int target = control < 0 ? -1 : 300 + control;
        if (screen == Screen::Settings)
        {
            for (int row = 0; row < SettingsRowCount; ++row)
            {
                if (SettingsRowRect(row).Contains(position))
                {
                    settingsRow = row;
                    break;
                }
            }
        }
        if (HasSaveMenu())
        {
            int row = MenuRowAt(position);
            if (row >= 0)
            {
                target = 400 + row;
                if (row < MenuRowCount())
                {
                    menuRow = row;
                }
            }
        }
        if (screen == Screen::Inventory)
        {
            target = hovered(inventoryButtons, 200);
        }
        if (screen == Screen::Stats)
        {
            target = hovered(statButtons, 100);
        }
        if (travelOpen && screen == Screen::Play && health > 0 && TravelRowAt(position) >= 0)
        {
            target = 600 + TravelRowAt(position);
        }
        if (!shopMerchant.empty() && screen == Screen::Play)
        {
            int side = -1, row = ShopRowAt(position, side);
            target = row >= 0 ? (side == 0 ? 700 : 800) + row : -1;
        }
        int choice = DialogueChoiceAt(position);
        if (target < 0 && choice >= 0)
        {
            target = 500 + choice;
        }
        if (target < 0 && sessionActive && (screen == Screen::Play || screen == Screen::Pause))
        {
            target = hovered(actionButtons, 0);
        }
        if (target >= 0 && target != uiHover)
        {
            GameAudio().Play("ui_hover");
        }
        uiHover = target;
        if (screen == Screen::Inventory && pressedInventory >= 0 && pressedInventory < 26 &&
            (std::abs(position.x - inventoryPress.x) > 6 || std::abs(position.y - inventoryPress.y) > 6))
        {
            inventoryDragging = true;
        }
    }

    void FirstLevel::PointerLeave()
    {
        pointerValid = false;
        uiHover = settingsPressed = menuPressed = pressedChoice = -1;
        pressedAction = -1;
        pressedStat = -1;
        pressedInventory = -1;
        inventoryDragging = false;
    }

    void FirstLevel::PointerDown(Vec2 position)
    {
        if (opening.Playing())
        {
            return;
        }
        if (HasSaveMenu())
        {
            PointerMove(position);
            menuPressed = MenuRowAt(position);
            // In the pause menu, clicks outside the menu still reach the action bar.
            if (menuPressed >= 0 || screen != Screen::Pause)
            {
                return;
            }
        }
        if ((cutscene.kind != 0 || mapOpen) && screen == Screen::Play)
        {
            return; // The cutscene or the full map owns the screen.
        }
        if (!shopMerchant.empty() && screen == Screen::Play && health > 0)
        {
            ShopClick(position); // the shop panel owns the screen; a click outside closes it
            return;
        }
        if (treasuryOpen >= 0 && screen == Screen::Play && health > 0)
        {
            TreasuryClick(position); // information only; a click outside closes it
            return;
        }
        if (travelOpen && screen == Screen::Play && health > 0)
        {
            // The fast-travel panel owns the screen: a row travels, a click outside closes it.
            int row = TravelRowAt(position);
            auto destinations = TravelDestinations();
            if (row >= 0 && size_t(row) < destinations.size())
            {
                TravelTo(destinations[row]);
            }
            else if (row == -2)
            {
                TravelKey(27);
            }
            return;
        }
        if (health <= 0)
        {
            return;
        }
        PointerMove(position);
        pressedAction = -1;
        pressedStat = -1;
        pressedInventory = -1;
        inventoryDragging = false;
        pressedChoice = DialogueChoiceAt(position);
        if (pressedChoice >= 0)
        {
            return;
        }
        settingsPressed = SettingsControlAt(position);
        if (settingsPressed >= 0 || screen == Screen::Settings)
        {
            return;
        }
        if (screen == Screen::Inventory)
        {
            for (int i = 0; i < int(inventoryButtons.size()); ++i)
            {
                if (inventoryButtons[i].Contains(position))
                {
                    pressedInventory = i;
                    inventoryPress = position;
                    return;
                }
            }
        }
        if (screen == Screen::Stats)
        {
            for (int i = 0; i < int(statButtons.size()); ++i)
            {
                if (statButtons[i].Contains(position))
                {
                    pressedStat = i;
                    return;
                }
            }
        }
        // The action bar is only drawn (and clickable) over the world and the pause menu.
        for (int i = 0; (screen == Screen::Play || screen == Screen::Pause) && i < int(actionButtons.size());
             ++i)
        {
            if (actionButtons[i].Contains(position))
            {
                pressedAction = i;
                return;
            }
        }
        // The entire bar and other visible UI consume clicks, including gaps and disabled controls.
        auto inside = [&](float x, float y, float width, float height)
        {
            return position.x >= x && position.x < x + width && position.y >= y && position.y < y + height;
        };
        if (screen != Screen::Play || inside(360, 624, 560, 92) || inside(16, 552, 420, 104) ||
            inside(376, 22, 548, 88) || inside(938, 22, 318, 178) || inside(1040, 436, 224, 206) ||
            (noticeTimer > 0 && inside(340, 546, 600, 70)) ||
            (!talkingTo.empty() && inside(150, 312, 980, 238)) ||
            (world.journalOpen && inside(140, 74, 1000, 496)))
        {
            return;
        }
        Attack();
    }

    void FirstLevel::PointerUp()
    {
        int menu = menuPressed;
        menuPressed = -1;
        if (menu >= 0)
        {
            if (pointerValid && HasSaveMenu() && MenuRowAt(pointer) == menu)
            {
                ActivateMenuRow(menu);
            }
            return;
        }
        if (health <= 0)
        {
            return;
        }
        int choice = pressedChoice;
        pressedChoice = -1;
        if (choice >= 0)
        {
            if (pointerValid && DialogueChoiceAt(pointer) == choice)
            {
                WorldChoice(choice + 1);
            }
            return;
        }
        int control = settingsPressed;
        settingsPressed = -1;
        if (control >= 0 || screen == Screen::Settings)
        {
            if (control >= 0 && pointerValid && SettingsControlAt(pointer) == control)
            {
                int side = control % 3;
                ApplySettingsControl(control / 3, side == 1 ? -1 : side == 2 ? 1 : 0);
            }
            return;
        }
        int inventory = pressedInventory;
        pressedInventory = -1;
        if (pointerValid && screen == Screen::Inventory && inventory >= 0)
        {
            FinishInventoryClick(inventory);
            inventoryDragging = false;
            return;
        }
        inventoryDragging = false;
        int stat = pressedStat;
        pressedStat = -1;
        if (pointerValid && stat >= 0 && stat < int(statButtons.size()) &&
            statButtons[stat].Contains(pointer))
        {
            GameAudio().Play("ui_click");
            ActivateAction(statButtons[stat].action);
            return;
        }
        int index = pressedAction;
        pressedAction = -1;
        if (pointerValid && index >= 0 && index < int(actionButtons.size()) &&
            actionButtons[index].Contains(pointer))
        {
            GameAudio().Play("ui_click");
            ActivateAction(actionButtons[index].action);
        }
    }

    void FirstLevel::DrawSaveIndicator(TutorialRenderer& renderer)
    {
        if (saveIndicator > 0)
        {
            if (!renderer
                     .NineSlice("Resources/UI/Dialogue_v001/tracker_frame_v001.png", 1090, 662, 166, 40, 20))
            {
                Panel(renderer, 1090, 664, 166, 38);
            }
            renderer.Text(1111, 674, L"저장 중…", 16, Color(0xf1d39c));
        }
    }

    void FirstLevel::DrawStats(TutorialRenderer& renderer)
    {
        const std::string frames = "Resources/UI/Inventory_v001/Frames/";
        const std::string icons = "Resources/UI/Inventory_v001/Icons/";
        if (!renderer.NineSlice(frames + "panel_frame.png", 180, 104, 920, 512, 40))
        {
            Panel(renderer, 180, 112, 920, 500);
        }
        if (!renderer.Image(frames + "header_ribbon.png", 460, 82, 360, 56))
        {
            renderer.Rect(482, 86, 316, 40, Color(0x70462a));
        }
        renderer.Text(640, 94, L"모험가의 능력치", 24, Color(0xf1d39c), true);

        // Level, experience and unspent points.
        renderer.Image(HudArt + "level_badge_v001.png", 222, 150, 44, 44);
        renderer.Text(244, 161, std::to_wstring(progress.level), 16, Color(0xf5db70), true);
        renderer.Text(278, 152, L"레벨 " + std::to_wstring(progress.level), 20, Color(0xece5d2));
        int nextExperience = (std::max)(1, progress.NextLevelExperience());
        float ratio = std::clamp(float(progress.experience) / nextExperience, 0.f, 1.f);
        if (!renderer.NineSlice(HudArt + "bar_trough_v001.png", 278, 180, 380, 18, 8))
        {
            renderer.Rect(278, 180, 380, 18, Color(0x080d12));
        }
        if (ratio > 0 && !renderer.Image(HudArt + "bar_exp_v001.png", 281, 183, 374 * ratio, 12))
        {
            renderer.Rect(281, 183, 374 * ratio, 12, Color(0x435d8b));
        }
        renderer.Text(668,
                      181,
                      std::to_wstring(progress.experience) + L" / " + std::to_wstring(nextExperience),
                      12,
                      Color(0xb9c9ce));
        bool points = progress.points > 0;
        std::string pointArt = points ? "choice_hover_v001.png" : "choice_normal_v001.png";
        if (!renderer.NineSlice("Resources/UI/Dialogue_v001/" + pointArt, 760, 150, 276, 46, 16))
        {
            renderer.Rect(760, 150, 276, 46, Color(0x302b21));
        }
        renderer.Image("Resources/UI/Dialogue_v001/Icons/quest_active_v001.png",
                       772,
                       162,
                       22,
                       22,
                       Color(0xffffff, points ? 1.f : .4f));
        renderer.Text(918,
                      162,
                      L"사용 가능  " + std::to_wstring(progress.points) + L" 포인트",
                      18,
                      Color(points ? 0xffe39a : 0xb9b2a0),
                      true);

        const wchar_t* names[] = {L"힘", L"체력", L"민첩"};
        const wchar_t* descriptions[] = {L"공격력 +3",
                                         L"최대 체력 +15 · 2포인트마다 방어력 +1",
                                         L"이동 속도 · 공격 속도 · 회피 회복 향상"};
        int values[] = {progress.strength + progress.Bonus(&EquipmentItem::strength),
                        progress.vitality + progress.Bonus(&EquipmentItem::vitality),
                        progress.agility + progress.Bonus(&EquipmentItem::agility)};
        int bonuses[] = {progress.Bonus(&EquipmentItem::strength),
                         progress.Bonus(&EquipmentItem::vitality),
                         progress.Bonus(&EquipmentItem::agility)};
        unsigned accents[] = {0xc78561, 0x76b99e, 0x7eaed4};
        for (int i = 0; i < 3; ++i)
        {
            float y = 240.f + i * 88;
            if (!renderer.NineSlice(frames + "tooltip_frame.png", 224, y, 812, 76, 20))
            {
                renderer.Rect(224, y, 812, 76, Color(0x101e29));
            }
            renderer.Rect(230, y + 12, 3, 52, Color(accents[i]));
            if (!renderer.NineSlice(HudArt + "slot_normal_v001.png", 242, y + 8, 60, 60, 12))
            {
                renderer.Rect(242, y + 8, 60, 60, Color(0x263846));
            }
            renderer.PushActorTransform({}, {1, 1}, 0, {245, y + 11});
            DrawActionIcon(renderer, static_cast<UIAction>(int(UIAction::Strength) + i), 54);
            renderer.PopActorTransform();
            renderer.Text(320, y + 12, names[i], 23, Color(0xf1d39c));
            renderer.Text(320, y + 45, descriptions[i], 15, Color(0xb9c9ce));
            renderer.Text(890, y + 14, std::to_wstring(values[i]), 28, Color(0xfff1d0), true);
            if (bonuses[i] != 0)
            {
                renderer
                    .Text(890, y + 50, L"장비 +" + std::to_wstring(bonuses[i]), 12, Color(0x9db7ae), true);
            }
        }
        for (int i = 0; i < int(statButtons.size()); ++i)
        {
            const auto& button = statButtons[i];
            bool enabled = ActionEnabled(button.action);
            bool hover = pointerValid && button.Contains(pointer);
            button.Render(
                renderer,
                {},
                [&]()
                {
                    float size = button.size;
                    const char* state = pressedStat == i ? "pressed"
                                        : !enabled       ? "normal"
                                        : hover          ? "hover"
                                                         : "active";
                    if (!renderer.NineSlice(HudArt + "slot_" + state + "_v001.png", 0, 0, size, size, 12))
                    {
                        renderer.Rect(0,
                                      0,
                                      size,
                                      size,
                                      Color(enabled ? (hover ? 0xf0d58d : 0x9d8354) : 0x435059));
                    }
                    if (!enabled)
                    {
                        renderer.Rect(3, 3, size - 6, size - 6, Color(0x071016, .55f));
                    }
                    renderer.Text(size * .5f,
                                  size * .5f - 16,
                                  i == 3 ? L"×" : L"+",
                                  28,
                                  Color(enabled ? 0xf4e3b1 : 0x75818a),
                                  true);
                });
        }
        // Totals with the inventory's stat icons.
        renderer.Image("Resources/UI/Dialogue_v001/divider_v001.png", 224, 506, 812, 12);
        float x = 230;
        auto total = [&](const char* icon, const wchar_t* label, const std::wstring& value)
        {
            if (!renderer.Image(icons + "stat_" + icon + ".png", x, 526, 26, 26))
            {
                renderer.Ellipse({x + 13, 539}, 8, 8, Color(0xa7d2b5));
            }
            renderer.Text(x + 32, 530, label, 16, Color(0xb9c9ce));
            float labelWidth = renderer.MeasureText(label, 16).x;
            renderer.Text(x + 40 + labelWidth, 529, value, 17, Color(0xfff1d0));
            x += 40 + labelWidth + renderer.MeasureText(value, 17).x + 36;
        };
        total("attack", L"공격력", std::to_wstring(progress.AttackPower()));
        total("defense", L"방어력", std::to_wstring(progress.Defense()));
        total("health", L"최대 체력", std::to_wstring(progress.MaxHealth()));
        renderer.Text(224,
                      566,
                      points ? L"표시 수치는 장비 포함 · + 를 눌러 기본 능력치에 1포인트 투자 · C / Esc 닫기"
                             : L"표시 수치는 장비 포함 · 레벨업하면 3포인트를 얻습니다 · C / Esc 닫기",
                      14,
                      Color(0x9a9c96));
    }

    void FirstLevel::DrawActionIcon(TutorialRenderer& renderer, UIAction action, float size)
    {
        if (action == UIAction::Attack)
        {
            auto item = progress.equipped[0].Empty() ? EquipmentItem::Create(ItemKind::Weapon, 1, 0)
                                                     : progress.equipped[0];
            DrawEquipmentIcon(renderer, item, size);
            return;
        }
        if (action == UIAction::Potion && renderer.ItemIcon("potion", 0, 0, size, size))
        {
            return;
        }
        float scale = size / 58;
        auto p = [&](float x, float y)
        {
            return Vec2(x * scale, y * scale);
        };
        auto line = [&](float x1, float y1, float x2, float y2, float width, unsigned color)
        {
            renderer.Line(p(x1, y1), p(x2, y2), width * scale, Color(color));
        };
        auto ellipse = [&](float x, float y, float rx, float ry, unsigned color)
        {
            renderer.Ellipse(p(x, y), rx * scale, ry * scale, Color(color), 24);
        };
        auto quad = [&](Vec2 a, Vec2 b, Vec2 c, Vec2 d, unsigned color)
        {
            renderer.Quad(p(a.x, a.y), p(b.x, b.y), p(c.x, c.y), p(d.x, d.y), Color(color));
        };
        unsigned glow = action == UIAction::Potion || action == UIAction::Strength   ? 0x623039
                        : action == UIAction::Vitality || action == UIAction::Pickup ? 0x294d3e
                                                                                     : 0x253c58;
        renderer.Rect(3 * scale, 3 * scale, 52 * scale, 52 * scale, Color(0x0b111c));
        for (int ring = 0; ring < 6; ++ring)
        {
            renderer.Ellipse(p(28, 30),
                             (25 - ring * 3.f) * scale,
                             (25 - ring * 3.f) * scale,
                             Color(glow, .24f),
                             24);
        }
        switch (action)
        {
        case UIAction::Attack:
        case UIAction::Strength:
            line(15, 45, 42, 13, 7, 0x354952);
            line(20, 39, 43, 13, 4, 0xcadbd6);
            line(22, 37, 42, 13, 1.5f, 0xf1ead0);
            line(14, 34, 28, 46, 4, 0xd1a960);
            line(12, 48, 22, 38, 4, 0x97613d);
            renderer.Ellipse(p(12, 48), 3 * scale, 3 * scale, Color(0xe0bd76), 12);
            quad({23, 35}, {40, 12}, {47, 9}, {42, 21}, 0x819cb3);
            renderer.Triangle(p(23, 35), p(47, 9), p(27, 39), Color(0xe5edf0));
            line(25, 35, 44, 13, 1, 0xffffff);
            for (int i = 0; i < 4; ++i)
            {
                line(12 + i * 2, 45 - i * 2, 16 + i * 2, 48 - i * 2, 1, 0xd4a373);
            }
            ellipse(21, 40, 2, 2, 0x58bbd2);
            break;
        case UIAction::Dodge:
        case UIAction::Agility:
            renderer.Ellipse(p(35, 15), 5 * scale, 5 * scale, Color(0xb9e4e9), 16);
            line(33, 24, 25, 35, 6, 0x87b9c7);
            line(28, 31, 41, 32, 4, 0xc4e1e0);
            line(41, 32, 46, 40, 4, 0xc4e1e0);
            line(25, 35, 19, 44, 4, 0xd7e7d4);
            line(19, 44, 10, 46, 4, 0xd7e7d4);
            line(32, 24, 42, 26, 3, 0xa9d2dc);
            line(8, 23, 22, 23, 2, 0x537f9b);
            line(6, 30, 17, 30, 2, 0x537f9b);
            quad({26, 26}, {33, 22}, {32, 34}, {20, 39}, 0x42738d);
            line(28, 26, 24, 34, 2, 0xe2eff0);
            line(7, 38, 16, 36, 1, 0x7bb1cd);
            line(13, 17, 26, 19, 1, 0xb3d9e8);
            ellipse(35, 13, 4, 2, 0xf2e1bc);
            break;
        case UIAction::Pickup:
            for (int i = 0; i < 3; ++i)
            {
                ellipse(20 + i * 6.f, 45 - i * 4.f, 11, 4, 0x875525);
                ellipse(20 + i * 6.f, 43 - i * 4.f, 11, 4, 0xe3b85d);
            }
            renderer.Ellipse(p(24, 38), 13 * scale, 10 * scale, Color(0xb98e42), 20);
            renderer.Ellipse(p(24, 36), 10 * scale, 7 * scale, Color(0xf1d17b), 20);
            line(20, 36, 29, 36, 2, 0x8e602e);
            line(40, 13, 40, 30, 4, 0xc4dfb4);
            renderer.Triangle(p(33, 26), p(47, 26), p(40, 35), Color(0xc4dfb4));
            line(12, 16, 12, 26, 1, 0xffe5a4);
            line(7, 21, 17, 21, 1, 0xffe5a4);
            break;
        case UIAction::Potion:
            renderer.Ellipse(p(29, 38), 13 * scale, 14 * scale, Color(0xa9cad1), 24);
            renderer.Ellipse(p(29, 40), 10 * scale, 10 * scale, Color(0xaa3b45), 24);
            renderer.Ellipse(p(25, 38), 3 * scale, 7 * scale, Color(0xf2a0a5, .55f), 16);
            renderer.Rect(24 * scale, 17 * scale, 10 * scale, 10 * scale, Color(0xc2d4c9));
            renderer.Rect(23 * scale, 13 * scale, 12 * scale, 5 * scale, Color(0xaa7949));
            ellipse(29, 40, 8, 6, 0xc82e53);
            ellipse(28, 34, 8, 2, 0xf37083);
            line(19, 32, 19, 42, 2, 0xe6ffff);
            ellipse(34, 45, 3, 2, 0xf8989d);
            line(23, 21, 35, 21, 2, 0xe7bd6a);
            line(25, 14, 33, 14, 1, 0xe4c192);
            break;
        case UIAction::Stats:
        case UIAction::Vitality:
            quad({12, 14}, {29, 10}, {46, 14}, {43, 36}, 0xc7ae73);
            renderer.Triangle(p(12, 14), p(43, 36), p(29, 51), Color(0xc7ae73));
            quad({16, 18}, {29, 14}, {42, 18}, {39, 34}, 0x3d756d);
            renderer.Triangle(p(16, 18), p(39, 34), p(29, 46), Color(0x3d756d));
            renderer.Triangle(p(29, 14), p(39, 34), p(29, 46), Color(0x234f53));
            line(29, 20, 29, 38, 4, 0xefdb9f);
            line(22, 27, 36, 27, 4, 0xefdb9f);
            ellipse(29, 27, 2, 2, 0xffffff);
            break;
        case UIAction::Inventory:
            renderer.Ellipse(p(29, 19), 9 * scale, 8 * scale, Color(0xa98250), 20);
            renderer.Ellipse(p(29, 19), 5 * scale, 4 * scale, Color(0x302927), 20);
            renderer.Rect(11 * scale, 22 * scale, 36 * scale, 27 * scale, Color(0x936844));
            renderer.Rect(14 * scale, 24 * scale, 30 * scale, 9 * scale, Color(0xbe915f));
            renderer.Rect(26 * scale, 31 * scale, 6 * scale, 8 * scale, Color(0xe0c78d));
            line(14, 46, 44, 46, 2, 0x533626);
            line(17, 35, 17, 44, 3, 0xc09562);
            line(41, 35, 41, 44, 3, 0xc09562);
            for (int i = 0; i < 6; ++i)
            {
                line(16 + i * 5.f, 27, 18 + i * 5.f, 27, 1, 0xe0b984);
            }
            renderer.Rect(28 * scale, 33 * scale, 2 * scale, 4 * scale, Color(0x533626));
            break;
        case UIAction::Rest:
            renderer.Triangle(p(10, 46), p(28, 13), p(47, 46), Color(0xc2ab7b));
            renderer.Triangle(p(22, 46), p(29, 29), p(36, 46), Color(0x423a31));
            line(9, 46, 48, 46, 2, 0xe6c983);
            renderer.Triangle(p(28, 13), p(47, 46), p(36, 46), Color(0x8e6847));
            line(28, 15, 12, 44, 1, 0xffe2a4);
            line(30, 18, 41, 42, 1, 0xe9c186);
            ellipse(44, 15, 6, 6, 0xf7e4ac);
            ellipse(47, 13, 5, 5, 0x152435);
            break;
        case UIAction::CloseStats:
            break;
        }
    }

    void FirstLevel::DrawActionBar(TutorialRenderer& renderer)
    {
        if (!sessionActive)
        {
            return;
        }
        actionBar.Render(
            renderer,
            {},
            [&]()
            {
                if (!renderer.NineSlice(HudArt + "actionbar_frame_v001.png", 360, 624, 560, 92, 26))
                {
                    renderer.Rect(368, 630, 544, 82, Color(0x111b23, .94f));
                    renderer.Rect(370, 631, 540, 2, Color(0xa38c5b));
                }
                renderer.Line({701, 646}, {701, 702}, 2, Color(0x5c4a32));
                renderer.Line({702, 646}, {702, 702}, 1, Color(0xb08a52, .6f));
            });
        int hovered = -1;
        for (int i = 0; i < int(actionButtons.size()); ++i)
        {
            const auto& button = actionButtons[i];
            bool hover = pointerValid && button.Contains(pointer);
            bool enabled = ActionEnabled(button.action);
            if (hover)
            {
                hovered = i;
            }
            button.Render(
                renderer,
                {},
                [&]()
                {
                    float size = button.size;
                    bool selected = (button.action == UIAction::Stats && screen == Screen::Stats) ||
                                    (button.action == UIAction::Inventory && screen == Screen::Inventory) ||
                                    (button.action == UIAction::Rest && screen == Screen::Pause);
                    const char* state = pressedAction == i ? "pressed"
                                        : selected         ? "active"
                                        : hover            ? "hover"
                                                           : "normal";
                    if (!renderer.NineSlice(HudArt + "slot_" + state + "_v001.png", 0, 0, size, size, 12))
                    {
                        renderer.Rect(0, 0, size, size, Color(hover ? 0xe5c77d : 0x9c8556));
                        renderer.Rect(2,
                                      2,
                                      size - 4,
                                      size - 4,
                                      Color(pressedAction == i ? 0x1a242b : 0x263846));
                    }
                    renderer.PushActorTransform({}, {1, 1}, 0, {3, 3});
                    DrawActionIcon(renderer, button.action, size - 6);
                    renderer.PopActorTransform();
                    if (!enabled)
                    {
                        renderer.Rect(3, 3, size - 6, size - 6, Color(0x071016, .55f));
                    }
                    float cooldown = button.action == UIAction::Attack  ? attackCooldown
                                     : button.action == UIAction::Dodge ? dashCooldown
                                                                        : 0;
                    float duration = button.action == UIAction::Attack ? progress.AttackInterval()
                                                                       : progress.DodgeInterval();
                    if (cooldown > 0)
                    {
                        float ratio = (std::min)(1.f, cooldown / duration);
                        renderer.Rect(3, 3, size - 6, (size - 6) * ratio, Color(0x071016, .58f));
                        renderer.Text(size * .5f,
                                      size * .35f,
                                      std::to_wstring(int(std::ceil(cooldown))),
                                      16,
                                      Color(),
                                      true);
                    }
                    if (size > 40)
                    {
                        float keyWidth =
                            (std::min)(size - 4,
                                       (std::max)(18.f, renderer.MeasureText(button.key, 11).x + 6));
                        if (!renderer.NineSlice(HudArt + "key_tag_v001.png",
                                                size - keyWidth - 2,
                                                2,
                                                keyWidth,
                                                17,
                                                6))
                        {
                            renderer.Rect(size - keyWidth - 2, 2, keyWidth, 17, Color(0x101820, .92f));
                        }
                        renderer.Text(size - keyWidth * .5f - 2,
                                      1,
                                      button.key,
                                      button.action == UIAction::Dodge ? 10 : 12,
                                      Color(0xf4e4b9),
                                      true);
                    }
                    if (button.action == UIAction::Potion)
                    {
                        renderer.Text(size - 7,
                                      size - 22,
                                      std::to_wstring(progress.potions),
                                      14,
                                      Color(0xf4e4b9),
                                      true);
                    }
                    if (button.action == UIAction::Stats && progress.points > 0)
                    {
                        renderer.Ellipse({size - 7, 7}, 4, 4, Color(0xf2cc67), 12);
                    }
                    if (selected)
                    {
                        renderer.Rect(5, size - 6, size - 10, 2, Color(0x9cefff));
                    }
                });
        }
        if (hovered >= 0)
        {
            const auto& button = actionButtons[hovered];
            float x = button.GetPosition().x - 20;
            actionBar.Render(renderer,
                             {},
                             [&]()
                             {
                                 if (!renderer.NineSlice("Resources/UI/Dialogue_v001/tracker_frame_v001.png",
                                                         x,
                                                         566,
                                                         216,
                                                         58,
                                                         20))
                                 {
                                     Panel(renderer, x, 568, 216, 57);
                                 }
                                 renderer.Text(x + 12, 576, button.GetName(), 16, Color(0xf1d393));
                                 renderer.Text(x + 12, 601, L"단축키: " + button.key, 13, Color(0xb9c9ce));
                             });
        }
    }
} // namespace tutorial
