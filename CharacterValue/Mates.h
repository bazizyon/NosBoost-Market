#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace Mates {
    struct Mate {
        bool Partner = false;
        int Slot = 0;
        int Monster = 0;
        int Level = 0;
        std::wstring Name;
        std::vector<int> Items;
    };

    void Startup();
    void LoadItems();
    void OnRawPacket(const char* Packet, bool IsSend);

    std::vector<int> MyItems();
    std::vector<Mate> All();
    uint32_t Revision();

    std::wstring Label(const Mate& Entry);
    int BoundItem(int Monster);
    std::vector<int> MonstersBoundTo(int Item);
    void Bind(int Monster, int Item);

    int64_t Value(const Mate& Entry);
    int64_t MyValue();
}
