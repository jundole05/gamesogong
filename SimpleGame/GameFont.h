#pragma once
#include <windows.h>
#include <string>

namespace tutorial
{
    class GameFont
    {
    public:
        GameFont() = default;

        ~GameFont()
        {
            Shutdown();
        }

        GameFont(const GameFont&) = delete;
        GameFont& operator=(const GameFont&) = delete;
        void Initialize();
        void Shutdown();
        HFONT Create(int size) const;
        static int Size(int requested);

    private:
        bool registered = false;
        std::wstring path;
    };
} // namespace tutorial
