#include "FirstLevel.h"
#include "GameAudio.h"
#include "ResourceIO.h"
#include "WindowInput.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace tutorial
{
    namespace
    {
        struct MenuRect
        {
            float x, y, w, h;

            bool Contains(Vec2 p) const
            {
                return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
            }
        };

        const std::string TitleArt = "Resources/UI/Title_v001/";
        constexpr const char* SegmentNames[] = {"dawn", "morning", "noon", "evening", "night"};
        constexpr const wchar_t* SegmentLabels[] = {L"새벽", L"아침", L"낮", L"저녁", L"밤"};
        constexpr const char* VillageThumbs[] = {"riverford",
                                                 "pinewatch",
                                                 "amberfield",
                                                 "mistharbor",
                                                 "emberhollow"};

        // Coordinates follow Resources/UI/Title_v001/title_layout_v001.json.
        MenuRect TitleButton(int row)
        {
            return {110, 410.f + row * 54.f, 300, 46};
        }

        MenuRect PauseButton(int row)
        {
            return {490, 236.f + row * 58.f, 300, 46};
        }

        MenuRect SaveCard(int index)
        {
            return {260, 120.f + index * 118.f, 760, 108};
        }

        MenuRect SaveDelete(int index)
        {
            return {976, 190.f + index * 118.f, 28, 28};
        }

        constexpr MenuRect SaveBack{530, 588, 220, 44};
        constexpr MenuRect SaveClose{1008, 74, 30, 30};
        constexpr MenuRect ConfirmYes{452, 398, 176, 44};
        constexpr MenuRect ConfirmNo{652, 398, 176, 44};
        constexpr MenuRect GuideButton{490, 548, 300, 46};

        std::string Art(const std::string& path)
        {
            return TitleArt + path;
        }

        std::wstring PlayTime(float seconds)
        {
            int minutes = int(seconds / 60);
            wchar_t text[32];
            swprintf(text, 32, L"%d시간 %02d분", minutes / 60, minutes % 60);
            return text;
        }

        std::wstring SavedDate(std::uint64_t milliseconds)
        {
            std::time_t seconds = static_cast<std::time_t>(milliseconds / 1000);
            std::tm local{};
            if (localtime_s(&local, &seconds) != 0)
            {
                return L"";
            }
            wchar_t text[32];
            swprintf(text,
                     32,
                     L"%04d.%02d.%02d  %02d:%02d",
                     local.tm_year + 1900,
                     local.tm_mon + 1,
                     local.tm_mday,
                     local.tm_hour,
                     local.tm_min);
            return text;
        }

        std::wstring RegionName(const std::string& region)
        {
            for (const auto& village : VillageDefinitions())
            {
                if (region == village.id)
                {
                    return village.name;
                }
            }
            for (const auto& outer : RegionDefinitions())
            {
                if (region == outer.id)
                {
                    return outer.name;
                }
            }
            return L"마을 사이 숲길";
        }

        std::wstring SlotName(SaveSlot slot)
        {
            return slot == SaveSlot::Auto ? L"자동 저장" : L"칸 " + std::to_wstring(static_cast<int>(slot));
        }
    } // namespace

    bool FirstLevel::HasSaveMenu() const
    {
        return screen == Screen::Intro || screen == Screen::Pause || screen == Screen::SaveSlots ||
               screen == Screen::Confirm || screen == Screen::Guide;
    }

    FirstLevel::Screen FirstLevel::SessionMenu() const
    {
        return sessionActive ? Screen::Pause : Screen::Intro;
    }

    int FirstLevel::MenuRowCount() const
    {
        switch (screen)
        {
        case Screen::Intro:
        case Screen::Pause:
        case Screen::SaveSlots:
            return 5;
        case Screen::Confirm:
            return 2;
        case Screen::Guide:
            return 1;
        default:
            return 0;
        }
    }

    FirstLevel::MenuEntry FirstLevel::MenuEntryAt(int row) const
    {
        if (screen == Screen::Intro)
        {
            const MenuEntry entries[] = {{MenuCommand::Continue, L"이어하기", NewestSaveSlot().has_value()},
                                         {MenuCommand::NewGame, L"새로 시작"},
                                         {MenuCommand::LoadList, L"불러오기"},
                                         {MenuCommand::Settings, L"환경설정"},
                                         {MenuCommand::Quit, L"끝내기"}};
            return entries[std::clamp(row, 0, 4)];
        }
        if (screen == Screen::Pause)
        {
            const MenuEntry entries[] = {
                {MenuCommand::Resume, L"사냥 계속하기"},
                {MenuCommand::SaveList, L"저장하기", SaveBlocked() == SaveBlock::None},
                {MenuCommand::LoadList, L"불러오기"},
                {MenuCommand::Settings, L"환경설정"},
                {MenuCommand::Title, L"시작 화면으로"}};
            return entries[std::clamp(row, 0, 4)];
        }
        if (screen == Screen::SaveSlots)
        {
            if (row >= MenuDeleteRow && row < MenuDeleteRow + 4)
            {
                return {MenuCommand::DeleteSlot, L""};
            }
            if (row == MenuCloseRow || row == 4)
            {
                return {MenuCommand::Back, L"뒤로"};
            }
            return {MenuCommand::Slot, L""};
        }
        if (screen == Screen::Confirm)
        {
            return row == 0 ? MenuEntry{MenuCommand::Confirm, L"확인"}
                            : MenuEntry{MenuCommand::Cancel, L"취소"};
        }
        return {MenuCommand::Enter, L"여울목으로 들어가기"};
    }

    int FirstLevel::MenuRowAt(Vec2 position) const
    {
        switch (screen)
        {
        case Screen::Intro:
        case Screen::Pause:
            for (int row = 0; row < 5; ++row)
            {
                if ((screen == Screen::Intro ? TitleButton(row) : PauseButton(row)).Contains(position))
                {
                    return row;
                }
            }
            break;
        case Screen::SaveSlots:
            for (int index = 0; index < 4; ++index)
            {
                // The delete box sits on the card, so test it first.
                if (index > 0 && index == menuRow && slotInfo[index].state != SaveSlotState::Empty &&
                    SaveDelete(index).Contains(position))
                {
                    return MenuDeleteRow + index;
                }
                if (SaveCard(index).Contains(position))
                {
                    return index;
                }
            }
            if (SaveBack.Contains(position))
            {
                return 4;
            }
            if (SaveClose.Contains(position))
            {
                return MenuCloseRow;
            }
            break;
        case Screen::Confirm:
            return ConfirmYes.Contains(position) ? 0 : ConfirmNo.Contains(position) ? 1 : -1;
        case Screen::Guide:
            return GuideButton.Contains(position) ? 0 : -1;
        default:
            break;
        }
        return -1;
    }

    int FirstLevel::SlotIndexAt(int row) const
    {
        if (screen != Screen::SaveSlots)
        {
            return -1;
        }
        if (row >= 0 && row < 4)
        {
            return row;
        }
        return row >= MenuDeleteRow && row < MenuDeleteRow + 4 ? row - MenuDeleteRow : -1;
    }

    void FirstLevel::MoveMenuRow(int step)
    {
        int count = MenuRowCount();
        if (count <= 1)
        {
            return;
        }
        int row = menuRow;
        for (int tries = 0; tries < count; ++tries)
        {
            row = (row + step + count) % count;
            // Only the title menu skips disabled buttons; elsewhere a disabled choice explains itself.
            if (screen != Screen::Intro || MenuEntryAt(row).enabled)
            {
                break;
            }
        }
        if (row != menuRow)
        {
            menuRow = row;
            GameAudio().Play("ui_hover");
        }
    }

    void FirstLevel::MenuKey(unsigned char key)
    {
        Screen before = screen;
        switch (key)
        {
        case 27:
            if (screen == Screen::Pause)
            {
                ChangeScreen(Screen::Play);
            }
            else if (screen == Screen::SaveSlots)
            {
                ActivateMenuRow(4);
            }
            else if (screen == Screen::Confirm)
            {
                FinishConfirmation(false);
            }
            break;
        case platform::KeyUp:
        case 'w':
            MoveMenuRow(-1);
            break;
        case platform::KeyDown:
        case 's':
            MoveMenuRow(1);
            break;
        case platform::KeyLeft:
        case platform::KeyRight:
        case 'a':
        case 'd':
            if (screen == Screen::Confirm)
            {
                menuRow = 1 - menuRow;
                GameAudio().Play("ui_hover");
            }
            break;
        case 13:
        case ' ':
            ActivateMenuRow(menuRow);
            break;
        case 127:
            if (screen == Screen::SaveSlots && menuRow > 0 && menuRow < 4)
            {
                ActivateMenuRow(MenuDeleteRow + menuRow);
            }
            break;
        case 'c':
        case 'i':
            if (screen == Screen::Pause && health > 0)
            {
                ActivateAction(key == 'c' ? UIAction::Stats : UIAction::Inventory);
            }
            break;
        }
        if (screen != before)
        {
            keys[key] = true; // Consume keyboard repeat until the key that changed the screen is released.
        }
    }

    void FirstLevel::MenuError(const wchar_t* message)
    {
        menuFeedback = message;
        GameAudio().Play("ui_error");
    }

    void FirstLevel::ActivateMenuRow(int row)
    {
        if (row < 0 || (row >= MenuRowCount() && row < MenuDeleteRow))
        {
            return;
        }
        auto entry = MenuEntryAt(row);
        if (!entry.enabled)
        {
            if (entry.command == MenuCommand::Continue)
            {
                MenuError(L"저장된 기록이 없습니다.");
            }
            else
            {
                AllowMenuSave();
            }
            return;
        }
        if (entry.command != MenuCommand::Slot && entry.command != MenuCommand::Cancel)
        {
            GameAudio().Play("ui_click");
        }
        switch (entry.command)
        {
        case MenuCommand::Continue:
            if (auto slot = NewestSaveSlot())
            {
                LoadMenuSlot(*slot);
            }
            break;
        case MenuCommand::NewGame:
            if (slotInfo[0].state == SaveSlotState::Ready)
            {
                ConfirmMenu(
                    MenuCommand::NewGame,
                    L"새로 시작할까요?\n다음 자동 저장이 지금의 자동 저장을 덮어씁니다. 칸 1~3은 그대로 남습니다.");
            }
            else
            {
                StartNewGame();
            }
            break;
        case MenuCommand::LoadList:
            OpenSaveSlots(false);
            break;
        case MenuCommand::SaveList:
            if (AllowMenuSave())
            {
                OpenSaveSlots(true);
            }
            break;
        case MenuCommand::Settings:
            OpenSettings();
            break;
        case MenuCommand::Quit:
            exitRequested = true;
            break;
        case MenuCommand::Resume:
            ChangeScreen(Screen::Play);
            break;
        case MenuCommand::Title:
            ConfirmMenu(
                MenuCommand::Title,
                L"시작 화면으로 갈까요?\n가능하면 자동 저장하고 나갑니다. 전투 중이면 저장하지 않은 진행은 사라집니다.");
            break;
        case MenuCommand::Slot:
            ChooseSaveSlot(SaveSlots[row]);
            break;
        case MenuCommand::DeleteSlot:
        {
            int index = row - MenuDeleteRow;
            menuRow = index;
            ConfirmMenu(MenuCommand::DeleteSlot,
                        SlotName(SaveSlots[index]) + L"을 지울까요?\n지운 기록은 되돌릴 수 없습니다.",
                        SaveSlots[index]);
            break;
        }
        case MenuCommand::Back:
        {
            bool writing = writingSlot;
            Screen parent = SessionMenu();
            ChangeScreen(parent);
            menuRow = parent == Screen::Pause ? (writing ? 1 : 2) : 2;
            break;
        }
        case MenuCommand::Confirm:
            FinishConfirmation(true);
            break;
        case MenuCommand::Cancel:
            GameAudio().Play("ui_close");
            FinishConfirmation(false);
            break;
        case MenuCommand::Enter:
            ChangeScreen(Screen::Play);
            UpdateAudioMusic(0, true);
            StartCutscene(true);
            break;
        }
    }

    void FirstLevel::RefreshSaveSlots()
    {
        for (std::size_t i = 0; i < SaveSlots.size(); ++i)
        {
            slotInfo[i] = InspectSaveSlot(SaveSlots[i]);
        }
    }

    std::optional<SaveSlot> FirstLevel::NewestSaveSlot() const
    {
        std::optional<SaveSlot> newest;
        std::uint64_t newestTime = 0;
        for (std::size_t i = 0; i < SaveSlots.size(); ++i)
        {
            const auto& info = slotInfo[i];
            if (info.state == SaveSlotState::Ready && info.summary &&
                (!newest || info.summary->savedAt > newestTime))
            {
                newest = SaveSlots[i];
                newestTime = info.summary->savedAt;
            }
        }
        return newest;
    }

    bool FirstLevel::AllowMenuSave()
    {
        switch (SaveBlocked())
        {
        case SaveBlock::None:
            return true;
        case SaveBlock::Combat:
            MenuError(L"전투 중에는 저장할 수 없습니다.");
            return false;
        default:
            MenuError(L"지금은 저장할 수 없습니다.");
            return false;
        }
    }

    void FirstLevel::StartNewGame()
    {
        ResetSession();
        ChangeScreen(Screen::Guide);
    }

    void FirstLevel::OpenSaveSlots(bool writing)
    {
        writingSlot = writing;
        RefreshSaveSlots();
        ChangeScreen(Screen::SaveSlots);
        menuRow = 1;
        if (!writing)
        {
            if (auto newest = NewestSaveSlot())
            {
                menuRow = static_cast<int>(*newest);
            }
        }
    }

    void FirstLevel::ChooseSaveSlot(SaveSlot slot)
    {
        const auto& info = slotInfo[static_cast<int>(slot)];
        if (writingSlot)
        {
            if (slot == SaveSlot::Auto)
            {
                MenuError(L"자동 저장 칸에는 직접 저장할 수 없습니다.");
                return;
            }
            if (!AllowMenuSave())
            {
                return;
            }
            GameAudio().Play("ui_click");
            if (info.state == SaveSlotState::Empty)
            {
                WriteMenuSlot(slot);
            }
            else
            {
                ConfirmMenu(MenuCommand::WriteSlot,
                            SlotName(slot) + L"에 덮어쓸까요?\n이전 기록은 되돌릴 수 없습니다.",
                            slot);
            }
            return;
        }
        if (info.state == SaveSlotState::Empty)
        {
            MenuError(L"비어 있는 칸입니다.");
            return;
        }
        GameAudio().Play("ui_click");
        if (sessionActive)
        {
            ConfirmMenu(MenuCommand::LoadSlot,
                        L"이 기록을 불러올까요?\n저장하지 않은 진행은 사라집니다.",
                        slot);
        }
        else
        {
            LoadMenuSlot(slot);
        }
    }

    void FirstLevel::LoadMenuSlot(SaveSlot slot)
    {
        if (!LoadGame(slot))
        {
            RefreshSaveSlots();
            MenuError(L"읽을 수 없는 저장입니다.");
        }
    }

    void FirstLevel::WriteMenuSlot(SaveSlot slot)
    {
        bool saved = SaveCurrentGame(slot);
        RefreshSaveSlots();
        if (saved)
        {
            menuFeedback = SlotName(slot) + L"에 저장했습니다.";
        }
        else
        {
            MenuError(L"저장하지 못했습니다.");
        }
    }

    void FirstLevel::ConfirmMenu(MenuCommand command, std::wstring message, SaveSlot slot)
    {
        confirmationParent = screen;
        confirmationParentRow = menuRow;
        confirmationCommand = command;
        confirmationSlot = slot;
        confirmationMessage = std::move(message);
        ChangeScreen(Screen::Confirm);
        menuRow = 1; // "취소" is the default choice.
    }

    void FirstLevel::FinishConfirmation(bool accepted)
    {
        ChangeScreen(confirmationParent);
        menuRow = confirmationParentRow;
        if (!accepted)
        {
            return;
        }
        switch (confirmationCommand)
        {
        case MenuCommand::NewGame:
            StartNewGame();
            break;
        case MenuCommand::Title:
            TryAutoSave(true);
            ChangeScreen(Screen::Intro);
            break;
        case MenuCommand::LoadSlot:
            LoadMenuSlot(confirmationSlot);
            break;
        case MenuCommand::WriteSlot:
            WriteMenuSlot(confirmationSlot);
            break;
        case MenuCommand::DeleteSlot:
        {
            bool deleted = DeleteSaveSlot(confirmationSlot);
            RefreshSaveSlots();
            if (deleted)
            {
                menuFeedback = SlotName(confirmationSlot) + L"을 지웠습니다.";
            }
            else
            {
                MenuError(L"지우지 못했습니다.");
            }
            break;
        }
        default:
            break;
        }
    }

    void FirstLevel::PlayOpening()
    {
        // The opening film plays once at launch, before the title menu; a missing file just skips it.
        if (opening.Open(ResourceFile("Resources/Video/opening_v001.mp4")))
        {
            titleSince = 1e9f;
        }
    }

    void FirstLevel::UpdateTitle(float dt)
    {
        menuClock += dt;
        if (opening.Playing())
        {
            opening.Update(dt);
            if (!opening.Playing())
            {
                titleSince = menuClock; // the logo fades in as the film ends
            }
        }
        float target = pointerValid ? std::clamp((pointer.x - 640) / 640, -1.f, 1.f) * 32 : 0;
        titleShift += (target - titleShift) * (1 - std::exp(-6 * dt));

        std::uniform_real_distribution<float> unit(0, 1);
        auto spawn = [&](TitleMote& mote, bool anywhere)
        {
            mote.position = {600 + unit(titleRandom) * 660, anywhere ? 330 + unit(titleRandom) * 360 : 690};
            mote.size = 8 + unit(titleRandom) * 14;
            mote.speed = 10 + unit(titleRandom) * 15;
            mote.sway = unit(titleRandom) * 6.28f;
            mote.life = 3 + unit(titleRandom) * 3;
            mote.age = anywhere ? unit(titleRandom) * mote.life : 0;
        };
        if (titleMotes.empty())
        {
            titleMotes.resize(26);
            for (auto& mote : titleMotes)
            {
                spawn(mote, true);
            }
        }
        for (auto& mote : titleMotes)
        {
            mote.age += dt;
            mote.position.y -= mote.speed * dt;
            mote.position.x += std::sin(menuClock * 1.3f + mote.sway) * 6 * dt;
            if (mote.age >= mote.life || mote.position.y < 330)
            {
                spawn(mote, false);
            }
        }
    }

    void FirstLevel::DrawTitle(TutorialRenderer& renderer)
    {
        auto layer = [&](const char* name, float factor, Color tint = Color(), bool additive = false)
        {
            float x = -32 - titleShift * factor;
            return renderer.ImageQuad(Art(std::string("Background/") + name),
                                      {0, 0},
                                      {1344, 720},
                                      {Vec2(x, 0), Vec2(x + 1344, 0), Vec2(x + 1344, 720), Vec2(x, 720)},
                                      tint,
                                      additive);
        };
        auto mist = [&](float y, float speed, float alpha, bool mirrored)
        {
            float offset = std::fmod(menuClock * speed, 1280.f);
            if (offset < 0)
            {
                offset += 1280;
            }
            for (float x : {offset - 1280, offset})
            {
                Vec2 a(x, y), b(x + 1280, y), c(x + 1280, y + 160), d(x, y + 160);
                if (mirrored)
                {
                    std::swap(a, b);
                    std::swap(c, d);
                }
                renderer.ImageQuad(Art("Background/mist_band_v001.png"),
                                   {0, 0},
                                   {1024, 160},
                                   {a, b, c, d},
                                   Color(0xffffff, alpha));
            }
        };

        bool layered = layer("layer_sky_v001.png", .1f) && layer("layer_far_v001.png", .3f);
        if (layered)
        {
            float pulse = .875f + .125f * std::sin(menuClock * 6.2832f / 4);
            layer("glow_seraph_v001.png", .3f, Color(0xffffff, pulse), true);
            mist(324, 6, 1, false);
            layered = layer("layer_valley_v001.png", .6f);
            mist(520, -10, .45f, true);
            layered = layer("layer_near_v001.png", 1) && layered;
            for (const auto& mote : titleMotes)
            {
                float t = mote.age / mote.life;
                float alpha = std::sin(t * 3.1416f);
                float s = mote.size / 2;
                Vec2 p = mote.position;
                renderer.ImageQuad(Art("Background/mote_v001.png"),
                                   {0, 0},
                                   {32, 32},
                                   {Vec2(p.x - s, p.y - s),
                                    Vec2(p.x + s, p.y - s),
                                    Vec2(p.x + s, p.y + s),
                                    Vec2(p.x - s, p.y + s)},
                                   Color(0xffffff, alpha),
                                   true);
            }
        }
        if (!layered && !renderer.Image(Art("Background/title_bg_v001.png"), 0, 0, 1280, 720))
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x08141f, .86f));
        }
        renderer.Image(Art("Background/shade_v001.png"), 0, 0, 1280, 720);

        float shown = std::clamp(menuClock - titleSince, 0.f, 1.f);
        if (!renderer.Image(Art("Logo/title_logo_v001.png"),
                            70,
                            54 + 8 * (1 - shown),
                            640,
                            300,
                            Color(0xffffff, shown)))
        {
            renderer.Text(390, 160, L"에르마린의 잔광", 48, Color(0xf1d39c, shown), true);
        }
        renderer.Text(390, 352, L"휴전 27년, 두 진영 사이의 여울목", 18, Color(0xe8d8b4, shown), true);

        if (screen == Screen::Intro)
        {
            for (int row = 0; row < 5; ++row)
            {
                auto box = TitleButton(row);
                auto entry = MenuEntryAt(row);
                DrawMenuButton(renderer,
                               box.x,
                               box.y,
                               box.w,
                               box.h,
                               entry.label,
                               entry.enabled,
                               menuRow == row,
                               menuPressed == row);
            }
            std::wstring version = L"v0.1";
            if (auto newest = NewestSaveSlot())
            {
                const auto& summary = *slotInfo[static_cast<int>(*newest)].summary;
                version += L"    " + SlotName(*newest) + L": " + std::to_wstring(summary.day) + L"일째 " +
                           SegmentLabels[std::clamp(summary.segment, 0, 4)] + L", " +
                           RegionName(summary.region);
            }
            renderer.TextFit(24, 690, 600, 18, version, 13, Color(0x9a9c96));
            renderer
                .TextFit(956, 690, 300, 18, L"↑↓ 이동   Enter 선택   Esc 뒤로", 13, Color(0x9a9c96), true);
            if (!menuFeedback.empty())
            {
                renderer.TextFit(110, 384, 420, 20, menuFeedback, 14, Color(0xdc9682));
            }
        }
    }

    void FirstLevel::DrawMenuButton(TutorialRenderer& renderer,
                                    float x,
                                    float y,
                                    float w,
                                    float h,
                                    const wchar_t* label,
                                    bool enabled,
                                    bool selected,
                                    bool pressed)
    {
        const char* state = !enabled ? "disabled" : pressed ? "pressed" : selected ? "hover" : "normal";
        if (!renderer.NineSlice(Art(std::string("Buttons/button_") + state + "_v001.png"), x, y, w, h, 16))
        {
            renderer.Rect(x, y, w, h, Color(selected ? 0xd6b475 : 0x74634c));
            renderer.Rect(x + 1,
                          y + 1,
                          w - 2,
                          h - 2,
                          Color(pressed    ? 0x18232b
                                : selected ? 0x34434a
                                           : 0x202e39));
        }
        unsigned colour = !enabled ? 0x6e706e : pressed ? 0xf1d39c : selected ? 0xffecbe : 0xece5d2;
        renderer.Text(x + w / 2, y + (h - 22) / 2, label, 22, Color(colour), true);
        if (selected && enabled)
        {
            float bob = std::sin(menuClock * 2.4f) * 2;
            if (!renderer.Image(Art("Buttons/menu_marker_v001.png"), x - 46, y + 3 + bob, 40, 40))
            {
                renderer.Text(x - 24, y + 10 + bob, L"▶", 20, Color(0xf1d39c), true);
            }
        }
    }

    void FirstLevel::DrawSaveMenu(TutorialRenderer& renderer)
    {
        DrawMenuScreen(renderer, screen == Screen::Confirm ? confirmationParent : screen);
        if (screen == Screen::Confirm)
        {
            DrawConfirmation(renderer);
        }
    }

    void FirstLevel::DrawMenuScreen(TutorialRenderer& renderer, Screen which)
    {
        if (which == Screen::Intro)
        {
            return; // DrawTitle has already drawn the title menu.
        }
        if (which == Screen::Guide)
        {
            DrawNewGameGuide(renderer);
            return;
        }
        if (which == Screen::Pause)
        {
            if (!renderer.NineSlice(Art("Panels/panel_frame_v001.png"), 430, 120, 420, 470, 40))
            {
                Panel(renderer, 430, 120, 420, 470);
            }
            renderer.Text(640, 152, L"야영 수첩 · 잠시 쉬어 가기", 24, Color(0xf1d39c), true);
            renderer.Text(640, 190, L"맵 시드 " + std::to_wstring(map.Seed()), 13, Color(0x9db7ae), true);
            for (int row = 0; row < 5; ++row)
            {
                auto box = PauseButton(row);
                auto entry = MenuEntryAt(row);
                DrawMenuButton(renderer,
                               box.x,
                               box.y,
                               box.w,
                               box.h,
                               entry.label,
                               entry.enabled,
                               menuRow == row,
                               menuPressed == row);
            }
            bool error = !menuFeedback.empty();
            renderer.TextFit(450,
                             540,
                             380,
                             20,
                             error ? menuFeedback : L"Esc 계속하기   C 능력치   I 가방",
                             14,
                             Color(error ? 0xdc9682 : 0xd8c5a3),
                             false);
            return;
        }
        if (which != Screen::SaveSlots)
        {
            return;
        }
        if (!sessionActive)
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .67f));
        }
        if (!renderer.NineSlice(Art("Panels/panel_frame_v001.png"), 220, 52, 840, 616, 40))
        {
            Panel(renderer, 220, 52, 840, 616);
        }
        renderer.Text(640, 72, writingSlot ? L"저장하기" : L"불러오기", 26, Color(0xf1d39c), true);
        bool closeHover = pointerValid && SaveClose.Contains(pointer);
        renderer
            .Text(SaveClose.x + 15, SaveClose.y + 2, L"×", 24, Color(closeHover ? 0xffecbe : 0xc9b48a), true);
        DrawSaveCards(renderer);
        DrawMenuButton(renderer,
                       SaveBack.x,
                       SaveBack.y,
                       SaveBack.w,
                       SaveBack.h,
                       L"뒤로",
                       true,
                       menuRow == 4,
                       menuPressed == 4);
        std::wstring hint = menuFeedback;
        Color colour(0xdc9682);
        if (hint.empty())
        {
            hint = writingSlot ? L"칸을 눌러 저장합니다" : L"칸을 눌러 불러옵니다";
            hint += L" · 휴지통(Delete): 저장 지우기 · Esc 뒤로";
            colour = Color(0xb8b09c);
        }
        else if (hint.find(L"했습니다") != std::wstring::npos ||
                 hint.find(L"지웠습니다") != std::wstring::npos)
        {
            colour = Color(0xb1e1ad);
        }
        renderer.Text(640, 638, hint, 13, colour, true);
    }

    void FirstLevel::DrawSaveCards(TutorialRenderer& renderer)
    {
        for (int index = 0; index < 4; ++index)
        {
            auto box = SaveCard(index);
            const auto& info = slotInfo[index];
            SaveSlot slot = SaveSlots[index];
            bool target = screen == Screen::Confirm && confirmationSlot == slot &&
                          confirmationCommand != MenuCommand::NewGame &&
                          confirmationCommand != MenuCommand::Title;
            bool selected = menuRow == index && screen == Screen::SaveSlots;
            bool empty = info.state == SaveSlotState::Empty || !info.summary;
            const char* card = target ? "selected" : selected ? "hover" : empty ? "empty" : "normal";
            if (!renderer.NineSlice(Art(std::string("Saves/save_card_") + card + "_v001.png"),
                                    box.x,
                                    box.y,
                                    box.w,
                                    box.h,
                                    16))
            {
                renderer.Rect(box.x, box.y, box.w, box.h, Color(selected ? 0xd6b475 : 0x74634c));
                renderer.Rect(box.x + 1, box.y + 1, box.w - 2, box.h - 2, Color(0x202e39));
            }
            float y = box.y;
            std::string thumb = empty ? "empty" : VillageThumbs[std::clamp(info.summary->village, 0, 4)];
            if (!renderer.Image(Art("Saves/Thumbs/thumb_" + thumb + "_v001.png"), 280, y + 13, 144, 81))
            {
                renderer.Rect(280, y + 13, 144, 81, Color(0x18232b));
            }
            renderer.Image(Art("Saves/save_thumb_frame_v001.png"), 272, y + 6, 160, 96);
            if (slot == SaveSlot::Auto)
            {
                renderer.Image(Art("Saves/save_badge_auto_v001.png"), 280, y + 17, 46, 20);
            }

            unsigned titleColour = selected || target ? 0xffecbe : 0xece5d2;
            renderer.Text(452, y + 14, SlotName(slot), 20, Color(titleColour));
            if (empty)
            {
                if (info.state == SaveSlotState::Unreadable)
                {
                    renderer.Text(452, y + 46, L"읽을 수 없는 저장", 16, Color(0xdc9682));
                    renderer
                        .TextFit(452, y + 76, 500, 20, L"덮어쓰거나 지울 수 있습니다", 14, Color(0xa9a395));
                }
                else
                {
                    renderer.TextFit(452,
                                     y + 46,
                                     520,
                                     20,
                                     slot == SaveSlot::Auto ? L"자동 저장 기록이 없습니다"
                                                            : L"비어 있음 — 여기에 새로 저장할 수 있습니다",
                                     16,
                                     Color(0xa9a395));
                }
                continue;
            }
            const auto& summary = *info.summary;
            int segment = std::clamp(summary.segment, 0, 4);
            float dayX = 452 + renderer.MeasureText(SlotName(slot), 20).x + 18;
            renderer.Image(Art(std::string("Saves/Icons/icon_") + SegmentNames[segment] + "_v001.png"),
                           dayX,
                           y + 12,
                           24,
                           24);
            renderer.Text(dayX + 28,
                          y + 16,
                          std::to_wstring(summary.day) + L"일째  " + SegmentLabels[segment],
                          16,
                          Color(0xf1d39c));
            renderer.TextFit(452, y + 44, 300, 20, RegionName(summary.region), 16, Color(0xc4d6cc));
            if (info.state == SaveSlotState::Unreadable)
            {
                renderer.Text(700, y + 46, L"읽을 수 없음 · 이전 저장으로 불러옵니다", 13, Color(0xdc9682));
            }
            float x = 452;
            auto stat = [&](const char* icon, const std::wstring& text)
            {
                renderer.Image(Art(std::string("Saves/Icons/icon_") + icon + "_v001.png"), x, y + 72, 24, 24);
                renderer.Text(x + 28, y + 76, text, 14, Color(0xe2d8c0));
                x += 28 + renderer.MeasureText(text, 14).x + 26;
            };
            stat("level", L"레벨 " + std::to_wstring(summary.level));
            stat("playtime", PlayTime(summary.playSeconds));
            stat("coin", std::to_wstring(summary.coins));
            renderer.TextFit(700, y + 16, 300, 18, SavedDate(summary.savedAt), 14, Color(0x9a9c96), true);
            if (selected && slot != SaveSlot::Auto)
            {
                auto del = SaveDelete(index);
                bool hover = pointerValid && del.Contains(pointer);
                if (!renderer.Image(Art("Saves/Icons/icon_delete_v001.png"),
                                    del.x + 2,
                                    del.y + 2,
                                    24,
                                    24,
                                    Color(0xffffff, hover ? 1.f : .75f)))
                {
                    renderer.Text(del.x + 14, del.y + 4, L"×", 18, Color(0xdc9682), true);
                }
            }
        }
    }

    void FirstLevel::DrawConfirmation(TutorialRenderer& renderer)
    {
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .45f));
        if (!renderer.NineSlice(Art("Panels/dialog_frame_v001.png"), 420, 250, 440, 220, 24))
        {
            Panel(renderer, 420, 250, 440, 220);
        }
        renderer.TextBlock(452, 282, 376, confirmationMessage, 18, Color(0xece5d2), 104);
        const wchar_t* yes = L"확인";
        switch (confirmationCommand)
        {
        case MenuCommand::NewGame:
            yes = L"새로 시작";
            break;
        case MenuCommand::Title:
            yes = L"시작 화면으로";
            break;
        case MenuCommand::LoadSlot:
            yes = L"불러오기";
            break;
        case MenuCommand::WriteSlot:
            yes = L"덮어쓰기";
            break;
        case MenuCommand::DeleteSlot:
            yes = L"지우기";
            break;
        default:
            break;
        }
        DrawMenuButton(renderer,
                       ConfirmYes.x,
                       ConfirmYes.y,
                       ConfirmYes.w,
                       ConfirmYes.h,
                       yes,
                       true,
                       menuRow == 0,
                       menuPressed == 0);
        DrawMenuButton(renderer,
                       ConfirmNo.x,
                       ConfirmNo.y,
                       ConfirmNo.w,
                       ConfirmNo.h,
                       L"취소",
                       true,
                       menuRow == 1,
                       menuPressed == 1);
    }

    void FirstLevel::DrawNewGameGuide(TutorialRenderer& renderer)
    {
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .55f));
        if (!renderer.NineSlice(Art("Panels/panel_frame_v001.png"), 180, 112, 920, 506, 40))
        {
            Panel(renderer, 180, 112, 920, 506);
        }
        renderer.Text(224, 145, L"에르마린 · 여울목에서 시작하는 삶", 32, Color(0xf1d39c));
        renderer.Text(224, 208, L"휴전 27년. 두 진영이 공존하는 중립 마을에 도착했습니다.", 21);
        renderer.Text(224, 258, L"주민과 대화 · 숲 사냥 · 약초 채집 · 거래 · 선택형 사건", 20);
        renderer.TextBlock(
            224,
            308,
            810,
            L"WASD로 이동합니다. 하단 아이콘을 클릭하거나 표시된 단축키로 공격·회피·줍기·물약을 사용하세요. 작은 메뉴 아이콘에 마우스를 올리면 제목과 단축키가 나타납니다.",
            19,
            Color(0xece5d2),
            78);
        renderer.TextBlock(
            224,
            398,
            810,
            L"E 대화·채집·줍기, 1~4 대화 선택, B 세계 수첩, P 주민 공격 전환. 하루는 3분입니다. Esc로 일시정지하고 그곳에서 저장할 수 있습니다. 마을에 들어설 때와 시간대가 바뀔 때 자동 저장됩니다.",
            18,
            Color(0xece5d2),
            66);
        DrawMenuButton(renderer,
                       GuideButton.x,
                       GuideButton.y,
                       GuideButton.w,
                       GuideButton.h,
                       L"여울목으로 들어가기",
                       true,
                       true,
                       menuPressed == 0);
    }
} // namespace tutorial
