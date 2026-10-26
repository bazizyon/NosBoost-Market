#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ItemCatalog {
    struct Item {
        int Vnum = 0;
        int16_t Icon = -1;
        std::wstring Name;
        uintptr_t Record = 0;
    };

    const std::vector<Item>& All();
    const Item* Find(int Vnum);
    const Item* FindRecord(uintptr_t Record);
    bool Load();
}
