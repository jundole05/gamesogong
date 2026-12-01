#include "SaveSlots.h"
#include "ResourceIO.h"

namespace tutorial
{
    namespace
    {
        constexpr std::streamsize MaxSaveBytes = 8 * 1024 * 1024;

        std::wstring SlotPath(SaveSlot slot)
        {
            const wchar_t* fileNames[] = {L"autosave.json", L"slot1.json", L"slot2.json", L"slot3.json"};
            auto root = ExecutableDirectory();
            return root.empty() ? std::wstring{} : root + L"\\saves\\" + fileNames[static_cast<int>(slot)];
        }

        bool Exists(const std::wstring& path)
        {
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                return true;
            }
            DWORD error = GetLastError();
            return error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
        }

        std::optional<SaveGame> ReadFile(const std::wstring& path)
        {
            try
            {
                std::ifstream input(path.c_str(), std::ios::binary | std::ios::ate);
                auto size = input.tellg();
                if (size <= 0 || size > MaxSaveBytes)
                {
                    return std::nullopt;
                }
                std::string bytes(static_cast<std::size_t>(size), '\0');
                input.seekg(0);
                if (!input.read(bytes.data(), static_cast<std::streamsize>(size)) ||
                    input.peek() != std::char_traits<char>::eof() || input.bad())
                {
                    return std::nullopt;
                }
                return DecodeSaveGame(bytes);
            }
            catch (const std::exception&)
            {
                return std::nullopt;
            }
        }

        class SlotLock
        {
        public:
            explicit SlotLock(const std::wstring& slot)
                : handle(CreateFileW((slot + L".lock").c_str(),
                                     GENERIC_WRITE,
                                     0,
                                     nullptr,
                                     OPEN_ALWAYS,
                                     FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
                                     nullptr))
            {
            }

            ~SlotLock()
            {
                if (Acquired())
                {
                    CloseHandle(handle);
                }
            }

            bool Acquired() const
            {
                return handle != INVALID_HANDLE_VALUE;
            }

            SlotLock(const SlotLock&) = delete;
            SlotLock& operator=(const SlotLock&) = delete;

        private:
            HANDLE handle;
        };

        class TemporaryFile
        {
        public:
            explicit TemporaryFile(const std::wstring& target) : path(target + L".tmp")
            {
            }

            ~TemporaryFile()
            {
                DeleteFileW(path.c_str());
            }

            bool Replace(const std::wstring& target) const
            {
                return MoveFileExW(path.c_str(),
                                   target.c_str(),
                                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
            }

            const std::wstring path;
        };

        bool ReplaceWithCopy(const std::wstring& source, const std::wstring& target)
        {
            TemporaryFile temporary(target);
            return CopyFileW(source.c_str(), temporary.path.c_str(), FALSE) && temporary.Replace(target);
        }
    } // namespace

    SaveSlotInfo InspectSaveSlot(SaveSlot slot)
    {
        auto path = SlotPath(slot);
        if (path.empty())
        {
            return {SaveSlotState::Unreadable, std::nullopt};
        }
        if (auto game = ReadFile(path))
        {
            return {SaveSlotState::Ready, std::move(game->summary)};
        }
        auto backup = path + L".bak";
        if (auto game = ReadFile(backup))
        {
            return {SaveSlotState::Unreadable, std::move(game->summary)};
        }
        return {Exists(path) || Exists(backup) ? SaveSlotState::Unreadable : SaveSlotState::Empty,
                std::nullopt};
    }

    bool DeleteSaveSlot(SaveSlot slot)
    {
        auto path = SlotPath(slot);
        if (path.empty())
        {
            return false;
        }
        SlotLock lock(path);
        if (!lock.Acquired())
        {
            return false;
        }
        // Remove the backup too, so a deleted slot does not come back as "unreadable".
        for (const auto& file : {path, path + L".bak"})
        {
            if (!DeleteFileW(file.c_str()) && Exists(file))
            {
                return false;
            }
        }
        return true;
    }

    std::optional<LoadedSave> ReadSaveSlot(SaveSlot slot)
    {
        auto path = SlotPath(slot);
        if (path.empty())
        {
            return std::nullopt;
        }
        SlotLock lock(path);
        if (auto game = ReadFile(path))
        {
            return LoadedSave{std::move(*game)};
        }
        auto backup = path + L".bak";
        if (auto game = ReadFile(backup))
        {
            if (lock.Acquired())
            {
                ReplaceWithCopy(backup, path);
            }
            return LoadedSave{std::move(*game), true};
        }
        return std::nullopt;
    }

    bool WriteSaveSlot(SaveSlot slot, const SaveGame& game)
    {
        try
        {
            auto path = SlotPath(slot);
            if (path.empty())
            {
                return false;
            }
            auto directory = path.substr(0, path.find_last_of(L'\\'));
            if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            {
                return false;
            }
            auto bytes = EncodeSaveGame(game);
            if (bytes.size() > MaxSaveBytes)
            {
                return false;
            }
            SlotLock lock(path);
            if (!lock.Acquired())
            {
                return false;
            }
            TemporaryFile temporary(path);
            std::ofstream output(temporary.path.c_str(), std::ios::binary | std::ios::trunc);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            output.close();
            if (!output)
            {
                return false;
            }
            auto backup = path + L".bak";
            // Keep a usable backup when the main file was damaged between saves.
            if (Exists(path) && (ReadFile(path) || !ReadFile(backup)) && !ReplaceWithCopy(path, backup))
            {
                return false;
            }
            return temporary.Replace(path);
        }
        catch (const std::exception&)
        {
            return false;
        }
    }
} // namespace tutorial
