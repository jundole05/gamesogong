#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace tutorial
{
    class ModelCache
    {
    public:
        using Generator = std::function<std::vector<unsigned char>()>;

        std::vector<unsigned char> LoadOrCreate(const std::wstring& name,
                                                int width,
                                                int height,
                                                const Generator& generate);
        int Loaded() const;
        int Generated() const;
        int WriteFailures() const;
        const std::wstring& Directory();

    private:
        int loaded = 0;
        int generated = 0;
        int writeFailures = 0;
        std::wstring directory;
        static std::uint32_t Checksum(const std::vector<unsigned char>& bytes);
    };
} // namespace tutorial
