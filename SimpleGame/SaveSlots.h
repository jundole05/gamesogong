#pragma once

#include "SaveGame.h"

namespace tutorial
{
    enum class SaveSlot
    {
        Auto,
        Slot1,
        Slot2,
        Slot3
    };

    inline constexpr std::array<SaveSlot, 4> SaveSlots{SaveSlot::Auto,
                                                       SaveSlot::Slot1,
                                                       SaveSlot::Slot2,
                                                       SaveSlot::Slot3};

    enum class SaveSlotState
    {
        Empty,
        Ready,
        Unreadable
    };

    struct SaveSlotInfo
    {
        SaveSlotState state = SaveSlotState::Empty;
        std::optional<SaveSummary> summary;
    };

    struct LoadedSave
    {
        SaveGame game;
        bool fromBackup = false;
    };

    SaveSlotInfo InspectSaveSlot(SaveSlot slot);
    std::optional<LoadedSave> ReadSaveSlot(SaveSlot slot);
    bool WriteSaveSlot(SaveSlot slot, const SaveGame& game);
    bool DeleteSaveSlot(SaveSlot slot);
} // namespace tutorial
