#pragma once
#include "DamageSimulation.h"
#include <optional>

namespace MarketDamage {
    void OnPacket(const char* Packet, bool IsSend);
    std::optional<DamageSimulation::Item> Find(int ListingId);
}
