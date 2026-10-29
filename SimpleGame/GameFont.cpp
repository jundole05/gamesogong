#include "GameFont.h"
#include "ResourceIO.h"
#include "PerformanceProfiler.h"
#include <algorithm>

namespace tutorial
{
    namespace
    {
        constexpr const char* FontPath = "Resources/Fonts/Galmuri11/Galmuri11.ttf";
        constexpr const wchar_t* FontFace = L"Galmuri11 Regular";
        constexpr const wchar_t* FallbackFace = L"Malgun Gothic";
    } // namespace

    int GameFont::Size(int requested)
    {
        if (requested <= 16)
        {
            return 11;
        }
        if (requested <= 27)
        {
            return 22;
        }
        return (std::max)(33, ((requested + 5) / 11) * 11);
    }

    void GameFont::Initialize()
    {
        Shutdown();
        path = ResourceFile(FontPath);
        registered = !path.empty() && AddFontResourceExW(path.c_str(), FR_PRIVATE, nullptr) > 0;
        if (registered)
        {
            HDC dc = CreateCompatibleDC(nullptr);
            HFONT font = Create(22);
            bool correct = false;
            if (dc && font)
            {
                auto old = SelectObject(dc, font);
                wchar_t face[128]{};
                correct = GetTextFaceW(dc, 128, face) > 0 && _wcsicmp(face, FontFace) == 0;
                SelectObject(dc, old);
            }
            if (font)
            {
                DeleteObject(font);
            }
            if (dc)
            {
                DeleteDC(dc);
            }
            if (!correct)
            {
                Shutdown();
            }
        }
        std::wstring usedFace = registered ? FontFace : FallbackFace;
        PerformanceProfiler::Get().WorldEvent(std::string("{\"event\":\"game_font\",\"face\":\"") +
                                              std::string(usedFace.begin(), usedFace.end()) +
                                              "\",\"private_font\":" + (registered ? "true" : "false") + "}");
    }

    void GameFont::Shutdown()
    {
        if (registered)
        {
            RemoveFontResourceExW(path.c_str(), FR_PRIVATE, nullptr);
        }
        registered = false;
        path.clear();
    }

    HFONT GameFont::Create(int size) const
    {
        return CreateFontW(-Size(size),
                           0,
                           0,
                           0,
                           FW_NORMAL,
                           FALSE,
                           FALSE,
                           FALSE,
                           DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS,
                           NONANTIALIASED_QUALITY,
                           DEFAULT_PITCH,
                           registered ? FontFace : FallbackFace);
    }
} // namespace tutorial
