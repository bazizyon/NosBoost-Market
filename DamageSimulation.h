#pragma once
#include <cstddef>
#include <cstdint>

// DamageCalc's in-process V1 contract. Keep Market's copy in sync.
// All buffers are caller-owned. Resolve exports again after a mod reload.
namespace DamageSimulation {
    constexpr int Capacity = 24;
    enum Flags : uint32_t { CatalogStats = 1, MissingRunes = 2, CustomItem = 4 };
    enum Status : int32_t { Unavailable, Complete, Incomplete };

    struct Shell { int32_t tier, id, value, upgrades; };
    struct Rune { int32_t type, sub, value, second, level; };
    struct Bonus { int32_t type, sub, first, second; };  // raw BCard values
    struct Item {
        int32_t slot = -1;   // -1 uses the item's equipment slot
        int32_t vnum = 0;    // 0 removes the item
        int32_t rarity = 0, upgrade = 0;
        uint32_t flags = 0;
        int32_t minAttack = 0, maxAttack = 0, critChance = 0, critDamage = 0;
        int32_t fairyElement = 0, fairyPercent = 0;  // fairy's own percentage
        int32_t attack = 0, defence = 0, element = 0, hp = 0, attackPerf = 0, elementPerf = 0;
        uint32_t shellCount = 0, runeCount = 0, bonusCount = 0;
        Shell shells[Capacity]{};
        Rune runes[Capacity]{};
        Bonus bonuses[Capacity]{};
        int32_t monster = 0, skill = 0, candidateSkill = 0; // zero uses the calculator context
        int32_t distance = -1;   // -1 uses full-range damage
        int32_t spLevel = 99;
        int32_t spAllocation = 0;  // 0 entered, 1 attack first, 2 element first, 3 best of those two
    };

    struct Outcome {
        int32_t min = 0, max = 0;
        double chance = 0;  // 0 through 1
    };
    struct MonsterLine {
        int32_t vnum = 0, hp = 0;
        double baseline = 0, candidate = 0;
        wchar_t name[40]{};
    };
    struct Result {
        Status status = Unavailable;
        int32_t monster = 0, baselineSkill = 0, candidateSkill = 0, distance = -1;
        double baseline = 0, candidate = 0, percent = 0;
        Outcome baselineOutcomes[8]{}, candidateOutcomes[8]{};
        int32_t spAttack = -1, spElement = -1;  // chosen effective allocation
        wchar_t message[192]{};
        wchar_t target[80]{}, skill[80]{}, comparedSkill[80]{};
        int32_t monsterCount = 0;
        MonsterLine monsters[8]{};
        int32_t baselineHits = -1, candidateHits = -1;
    };
    inline constexpr uint32_t ResultSizeV1 = offsetof(Result, monsterCount);

    using SimulateFn = bool(__cdecl*)(const Item*, uint32_t, Result*, uint32_t);
    using PreviewFn = bool(__cdecl*)(const Item*, uint32_t);
    inline constexpr char SimulateExport[] = "DamageCalcSimulateV1";
    inline constexpr char PreviewExport[] = "DamageCalcPreviewV1";
}
