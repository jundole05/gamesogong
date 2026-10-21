#include "stdafx.h"
#include "ModelCache.h"
#include "PerformanceProfiler.h"
#include <windows.h>
#include <fstream>

namespace tutorial
{
    const std::wstring& ModelCache::Directory()
    {
        if (!directory.empty())
        {
            return directory;
        }

        std::vector<wchar_t> buffer(32768);
        DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0 || length >= buffer.size())
        {
            return directory;
        }

        std::wstring executable(buffer.data(), length);
        directory = executable.substr(0, executable.find_last_of(L"\\/")) + L"\\model-cache";
        CreateDirectoryW(directory.c_str(), nullptr);
        directory += L"\\v1";
        CreateDirectoryW(directory.c_str(), nullptr);
        return directory;
    }

    std::uint32_t ModelCache::Checksum(const std::vector<unsigned char>& bytes)
    {
        std::uint32_t hash = 2166136261u;
        for (unsigned char byte : bytes)
        {
            hash = (hash ^ byte) * 16777619u;
        }
        return hash;
    }

    std::vector<unsigned char> ModelCache::LoadOrCreate(const std::wstring& name,
                                                        int width,
                                                        int height,
                                                        const Generator& generate)
    {
        ProfileScope cacheScope(PerfStage::CacheIO);
        // Width, height and cache names are supplied only by our asset catalogue.
        const std::uint32_t count = static_cast<std::uint32_t>(width * height * 4);
        const std::uint32_t magic = 0x45524d31;
        const std::uint32_t version = 1;
        std::wstring base = Directory();
        std::wstring path = base + L"\\" + name + L".rgba";

        if (!base.empty())
        {
            std::ifstream input(path.c_str(), std::ios::binary);
            std::uint32_t header[6] = {};
            input.read(reinterpret_cast<char*>(header), sizeof(header));

            if (input && header[0] == magic && header[1] == version &&
                header[2] == static_cast<std::uint32_t>(width) &&
                header[3] == static_cast<std::uint32_t>(height) && header[4] == count)
            {
                std::vector<unsigned char> bytes(count);
                input.read(reinterpret_cast<char*>(bytes.data()), count);
                if (input && input.peek() == std::char_traits<char>::eof() && Checksum(bytes) == header[5])
                {
                    ++loaded;
                    PerformanceProfiler::Get().Count(PerfCounter::DiskCacheHits);
                    return bytes;
                }
            }
        }

        PerformanceProfiler::Get().Count(PerfCounter::DiskCacheMisses);
        std::vector<unsigned char> bytes;
        {
            ProfileScope generateScope(PerfStage::ModelGeneration);
            bytes = generate();
        }
        ++generated;
        if (bytes.size() != count || base.empty())
        {
            ++writeFailures;
            PerformanceProfiler::Get().Count(PerfCounter::DiskCacheWriteFailures);
            return bytes;
        }

        std::uint32_t header[] = {magic,
                                  version,
                                  static_cast<std::uint32_t>(width),
                                  static_cast<std::uint32_t>(height),
                                  count,
                                  Checksum(bytes)};
        std::wstring temporary = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        bool written = false;
        {
            std::ofstream output(temporary.c_str(), std::ios::binary | std::ios::trunc);
            output.write(reinterpret_cast<const char*>(header), sizeof(header));
            output.write(reinterpret_cast<const char*>(bytes.data()), count);
            output.flush();
            written = bool(output);
            output.close();
            written = written && !output.fail();
        }

        // A partially written file never replaces a valid model cache.
        if (!written ||
            !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            ++writeFailures;
            PerformanceProfiler::Get().Count(PerfCounter::DiskCacheWriteFailures);
            DeleteFileW(temporary.c_str());
        }

        return bytes;
    }

    int ModelCache::Loaded() const
    {
        return loaded;
    }

    int ModelCache::Generated() const
    {
        return generated;
    }

    int ModelCache::WriteFailures() const
    {
        return writeFailures;
    }
} // namespace tutorial
