#pragma once
#include <filesystem>

namespace Paths {
    std::filesystem::path DataDir();
    void SetAccount(const char* Account);
    std::filesystem::path SettingsFile();
}
