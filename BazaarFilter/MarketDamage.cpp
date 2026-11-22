#include "MarketDamage.h"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace MarketDamage {
    namespace {
        using DamageSimulation::Item;
        std::unordered_map<int, Item> Listings;

        std::vector<std::string_view> Split(std::string_view Text, char Separator) {
            std::vector<std::string_view> Out;
            size_t Begin = 0;
            for (size_t End = Text.find(Separator); End != Text.npos; End = Text.find(Separator, Begin)) {
                Out.push_back(Text.substr(Begin, End - Begin));
                Begin = End + 1;
            }
            Out.push_back(Text.substr(Begin));
            return Out;
        }

        bool Read(std::string_view Text, int& Value) {
            const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
            return Error == std::errc{} && End == Text.data() + Text.size();
        }

        int Number(std::string_view Text) {
            int Value = 0;
            Read(Text, Value);
            return Value;
        }

        bool ReadShells(Item& Out, const std::vector<std::string_view>& Fields, size_t& At, int Count) {
            if (Count < 0 || Count > DamageSimulation::Capacity || At + Count > Fields.size()) return false;
            for (int i = 0; i < Count; ++i) {
                const auto S = Split(Fields[At++], '.');
                if (S.size() < 3) return false;
                Out.shells[Out.shellCount++] = {Number(S[0]), Number(S[1]), Number(S[2]), S.size() > 3 ? Number(S[3]) : 0};
            }
            return true;
        }

        void ReadRunes(Item& Out, const std::vector<std::string_view>& Fields, size_t At) {
            int Upgrade = 0;
            if (At >= Fields.size() || !Read(Fields[At++], Upgrade)) {
                Out.flags |= DamageSimulation::MissingRunes;
                return;
            }
            if (Upgrade == 0) return;
            if (Fields.size() < At + 2) {
                Out.flags |= DamageSimulation::MissingRunes;
                return;
            }
            const bool Broken = Number(Fields[At++]) != 0;
            const int Count = Number(Fields[At++]);
            if (Count < 0 || Count > DamageSimulation::Capacity || At + Count > Fields.size()) {
                Out.flags |= DamageSimulation::MissingRunes;
                return;
            }
            if (Broken) return;
            for (int i = 0; i < Count; ++i) {
                const auto R = Split(Fields[At++], '.');
                if (R.size() != 5) {
                    Out.runeCount = 0;
                    Out.flags |= DamageSimulation::MissingRunes;
                    return;
                }
                Out.runes[Out.runeCount++] = {Number(R[0]), Number(R[1]), Number(R[2]), Number(R[3]), Number(R[4])};
            }
        }

        std::optional<Item> Decode(int ListingVnum, const std::vector<std::string_view>& F) {
            Item Out;
            Out.vnum = ListingVnum;
            if (F.size() < 2 || F[0].empty()) return Out;
            int Type = -1;
            if (!Read(F[0], Type)) return std::nullopt;
            if (Type == 0 || Type == 1 || Type == 5) {
                if (F.size() < 19) return std::nullopt;
                Out.vnum = Number(F[1]);
                Out.rarity = Number(F[2]); Out.upgrade = Number(F[3]);
                Out.minAttack = Number(F[6]); Out.maxAttack = Number(F[7]);
                Out.critChance = Number(F[9]); Out.critDamage = Number(F[10]);
                size_t At = 19;
                if (!ReadShells(Out, F, At, Number(F[17]))) return std::nullopt;
                ReadRunes(Out, F, At);
            } else if (Type == 2) {
                if (F.size() < 16) return std::nullopt;
                Out.vnum = Number(F[1]);
                Out.rarity = Number(F[2]); Out.upgrade = Number(F[3]);
                size_t At = 16;
                if (!ReadShells(Out, F, At, Number(F[14]))) return std::nullopt;
                ReadRunes(Out, F, At);
            } else if (Type == 7) {
                if (F.size() < 25 || Number(F[3]) <= 0) return std::nullopt;
                Out.vnum = Number(F[3]);
                Out.spLevel = std::clamp(Number(F[4]), 1, 99);
                Out.upgrade = Number(F[7]);
                Out.attack = Number(F[8]); Out.defence = Number(F[9]);
                Out.element = Number(F[10]); Out.hp = Number(F[11]);
                Out.attackPerf = Number(F[18]); Out.elementPerf = Number(F[20]);
            } else if (Type == 12) {
                if (F.size() < 8 || Number(F[3]) <= 0) return std::nullopt;
                Out.vnum = Number(F[3]); Out.fairyPercent = Number(F[4]);
                size_t At = 8;
                if (!ReadShells(Out, F, At, Number(F[7]))) return std::nullopt;
            } else {
                return std::nullopt;
            }
            return Out.vnum > 0 ? std::optional{Out} : std::nullopt;
        }
    }

    void OnPacket(const char* Packet, const bool IsSend) {
        if (!Packet || IsSend) return;
        std::string_view Text(Packet);
        if (!Text.starts_with("rc_blist ")) return;
        Listings.clear();
        const auto Fields = Split(Text, ' ');
        for (size_t i = 2; i < Fields.size(); ++i) {
            auto Listing = Split(Fields[i], '|');
            if (Listing.size() < 5) continue;
            int Id = 0, Vnum = 0;
            if (!Read(Listing[0], Id) || !Read(Listing[3], Vnum) || Id <= 0 || Vnum <= 0) continue;
            auto Tail = Listing.back();
            while (!Tail.empty() && (Tail.back() == '\r' || Tail.back() == '\n')) Tail.remove_suffix(1);
            const auto Details = Split(Tail, '^');
            if (auto Item = Decode(Vnum, Details)) Listings.emplace(Id, *Item);
        }
    }

    std::optional<DamageSimulation::Item> Find(int ListingId) {
        if (const auto It = Listings.find(ListingId); It != Listings.end()) return It->second;
        return std::nullopt;
    }
}
