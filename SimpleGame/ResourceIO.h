#pragma once
#include <windows.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace tutorial
{
    inline std::wstring ExecutableDirectory()
    {
        wchar_t path[32768]{};
        DWORD n = GetModuleFileNameW(nullptr, path, 32768);
        if (!n || n >= 32768)
        {
            return {};
        }
        std::wstring root(path, n);
        auto separator = root.find_last_of(L"\\/");
        return separator == std::wstring::npos ? std::wstring{} : root.substr(0, separator);
    }

    inline std::wstring ResourceFile(const std::string& relative)
    {
        if (relative.find("Resources/") != 0 || relative.find("..") != std::string::npos ||
            relative.find(':') != std::string::npos || relative.find('\\') != std::string::npos)
        {
            return {};
        }
        auto root = ExecutableDirectory();
        return root.empty() ? std::wstring{} : root + L"/" + std::wstring(relative.begin(), relative.end());
    }

    inline std::string ReadResource(const std::string& relative)
    {
        auto path = ResourceFile(relative);
        if (path.empty())
        {
            return {};
        }
        std::ifstream input(path.c_str(), std::ios::binary);
        if (!input)
        {
            return {};
        }
        input.seekg(0, std::ios::end);
        auto size = input.tellg();
        if (size <= 0 || size > std::streamoff(64 * 1024 * 1024))
        {
            return {};
        }
        input.seekg(0);
        return std::string(std::istreambuf_iterator<char>(input), {});
    }
} // namespace tutorial
