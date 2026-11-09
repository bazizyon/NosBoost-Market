#define NOMINMAX
#include <windows.h>

#include "Paths.h"
#include <string>

namespace Paths {
    namespace {
        std::string Account;
    }

    void SetAccount(const char* Name) {
        Account = Name ? Name : "";
    }

    std::filesystem::path SettingsFile() {
        const auto Shared = DataDir() / L"Settings.ini";
        if (Account.empty()) return Shared;
        const auto Folder = DataDir() / L"accounts" / Account;
        std::error_code Error;
        std::filesystem::create_directories(Folder, Error);
        const auto Own = Folder / L"Settings.ini";
        if (!std::filesystem::exists(Own, Error)) std::filesystem::copy_file(Shared, Own, Error);
        return Own;
    }

    std::filesystem::path DataDir() {
        static std::filesystem::path Dir;
        if (Dir.empty()) {
            wchar_t Exe[MAX_PATH]{};
            GetModuleFileNameW(nullptr, Exe, MAX_PATH);
            Dir = std::filesystem::path(Exe).parent_path() / L"mods" / L"Market" / L"CharacterValue";
            std::error_code Error;
            std::filesystem::create_directories(Dir, Error);
        }
        return Dir;
    }
}
