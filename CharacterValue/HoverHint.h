#pragma once
#include "ModContract.h"

namespace HoverHint {
    void Startup(const ModHost* Host);
    void Shutdown();
    void EarlyTick(TLBSWidget* Root);
    uintptr_t HoveredItem();
    bool* EnabledFlag();
    void SaveEnabled();
}
