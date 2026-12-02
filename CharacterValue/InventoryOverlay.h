#pragma once
#include "ModContract.h"

#include <string>
#include <vector>

namespace InventoryOverlay {
    void Startup(const ModHost* Host);
    void Shutdown();
    void EarlyTick(TLBSWidget* Root, const TickContext& Context);
    TLBSWidget* Window();

    struct Entry {
        int Vnum = 0;
        int64_t Amount = 0;
        int64_t Value = 0;
    };
    struct Source {
        std::wstring Name;
        int64_t Value = 0;
        bool Known = false;
        std::vector<Entry> Top;
    };
    std::vector<Source> Totals();
    void OnRawPacket(const char* Packet, bool IsSend);

    void ShowBreakdown(const Source& Of);
}
