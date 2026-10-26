#define NOMINMAX
#include <windows.h>

#include "Mates.h"
#include "Paths.h"
#include "ValueRules.h"
#include "ItemCatalog.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>

namespace Mates {
    namespace {
        constexpr size_t PartnerGear[] = {7, 8, 9, 10, 40};
        constexpr size_t PartnerName = 37;
        constexpr size_t PetName = 32;
        constexpr wchar_t DefaultName[] = L"@";

        std::mutex Lock;
        std::vector<int> Mine;
        std::map<std::pair<bool, int>, Mate> Owned;
        std::map<int, int> Bindings;
        std::map<int, std::vector<int>> GivenBy;
        constexpr size_t RecordEffect = 0x08;
        constexpr uint16_t GivesMate = 1;
        std::atomic<uint32_t> Changes{1};

        std::vector<std::string> Split(const std::string& Text) {
            std::vector<std::string> Out;
            std::istringstream In(Text);
            for (std::string Word; In >> Word;) Out.push_back(Word);
            return Out;
        }

        int Number(const std::string& Text) {
            return std::atoi(Text.c_str());
        }

        int VnumOf(const std::string& Text) {
            const int Vnum = Number(Text.substr(0, Text.find('.')));
            return Vnum > 0 ? Vnum : 0;
        }

        std::wstring Widen(const std::string& Text) {
            if (Text.empty()) return {};
            const int Size = MultiByteToWideChar(CP_ACP, 0, Text.c_str(), static_cast<int>(Text.size()), nullptr, 0);
            std::wstring Out(Size, L'\0');
            MultiByteToWideChar(CP_ACP, 0, Text.c_str(), static_cast<int>(Text.size()), Out.data(), Size);
            return Out;
        }

        std::wstring BindingsPath() {
            return (Paths::DataDir() / L"Bindings.ini").wstring();
        }

        std::filesystem::path SnapshotPath() {
            wchar_t Temp[MAX_PATH]{};
            GetTempPathW(MAX_PATH, Temp);
            const auto Dir = std::filesystem::path(Temp) / L"NosBoost" / L"Market";
            std::error_code Error;
            std::filesystem::create_directories(Dir, Error);
            return Dir / (L"mates-" + std::to_wstring(GetCurrentProcessId()) + L".txt");
        }

        void SaveSnapshot() {
            std::ofstream Out(SnapshotPath(), std::ios::trunc);
            Out << "me";
            for (const int Vnum : Mine) Out << ' ' << Vnum;
            Out << '\n';
            for (const auto& [Key, Entry] : Owned) {
                Out << (Entry.Partner ? "partner " : "pet ") << Entry.Slot << ' ' << Entry.Monster << ' ' << Entry.Level << ' '
                    << Entry.Items.size();
                for (const int Vnum : Entry.Items) Out << ' ' << Vnum;
                const int Size = WideCharToMultiByte(CP_UTF8, 0, Entry.Name.c_str(), -1, nullptr, 0, nullptr, nullptr);
                std::string Name(Size > 0 ? Size - 1 : 0, '\0');
                WideCharToMultiByte(CP_UTF8, 0, Entry.Name.c_str(), -1, Name.data(), Size, nullptr, nullptr);
                Out << ' ' << Name << '\n';
            }
        }

        void LoadSnapshot() {
            std::ifstream In(SnapshotPath());
            for (std::string Line; std::getline(In, Line);) {
                const auto Words = Split(Line);
                if (Words.empty()) continue;
                if (Words[0] == "me") {
                    for (size_t i = 1; i < Words.size(); i++) Mine.push_back(Number(Words[i]));
                    continue;
                }
                if (Words.size() < 5) continue;
                Mate Entry;
                Entry.Partner = Words[0] == "partner";
                Entry.Slot = Number(Words[1]);
                Entry.Monster = Number(Words[2]);
                Entry.Level = Number(Words[3]);
                const size_t Count = static_cast<size_t>(Number(Words[4]));
                for (size_t i = 0; i < Count && 5 + i < Words.size(); i++) Entry.Items.push_back(Number(Words[5 + i]));
                if (5 + Count < Words.size()) {
                    const std::string& Name = Words[5 + Count];
                    const int Size = MultiByteToWideChar(CP_UTF8, 0, Name.c_str(), static_cast<int>(Name.size()), nullptr, 0);
                    Entry.Name.assign(Size, L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, Name.c_str(), static_cast<int>(Name.size()), Entry.Name.data(), Size);
                }
                Owned[{Entry.Partner, Entry.Slot}] = Entry;
            }
        }

        void LoadBindings() {
            wchar_t Buffer[8192]{};
            GetPrivateProfileSectionW(L"Mates", Buffer, static_cast<DWORD>(std::size(Buffer)), BindingsPath().c_str());
            for (const wchar_t* Line = Buffer; *Line; Line += wcslen(Line) + 1) {
                const int Monster = _wtoi(Line);
                const wchar_t* Equals = wcschr(Line, L'=');
                if (Monster > 0 && Equals && _wtoi(Equals + 1) > 0) Bindings[Monster] = _wtoi(Equals + 1);
            }
        }

        int64_t ItemsValue(const std::vector<int>& Items) {
            int64_t Total = 0;
            for (const int Vnum : Items) {
                if (const auto Unit = ValueRules::UnitValue(Vnum)) Total += *Unit;
            }
            return Total;
        }
    }

    void LoadItems() {
        std::map<int, std::vector<int>> Found;
        for (const ItemCatalog::Item& Entry : ItemCatalog::All()) {
            uint16_t Effect[2] = {};
            if (!Entry.Record || !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(Entry.Record + RecordEffect),
                                                    Effect, sizeof(Effect), nullptr)) continue;
            if (Effect[0] == GivesMate && Effect[1] > 0) Found[Effect[1]].push_back(Entry.Vnum);
        }
        {
            std::lock_guard Guard(Lock);
            GivenBy = std::move(Found);
        }
        Changes++;
    }

    void Startup() {
        std::lock_guard Guard(Lock);
        Mine.clear();
        Owned.clear();
        Bindings.clear();
        LoadBindings();
        LoadSnapshot();
        Changes++;
    }

    void OnRawPacket(const char* Packet, const bool IsSend) {
        if (IsSend || !Packet) return;
        const bool Equip = std::strncmp(Packet, "equip ", 6) == 0;
        const bool Partner = std::strncmp(Packet, "sc_n ", 5) == 0;
        const bool Pet = std::strncmp(Packet, "sc_p ", 5) == 0;
        const bool NewCharacter = std::strncmp(Packet, "c_info ", 7) == 0;
        if (!Equip && !Partner && !Pet && !NewCharacter) return;

        const auto Words = Split(Packet);
        std::lock_guard Guard(Lock);
        if (NewCharacter) {
            Owned.clear();
        } else if (Equip) {
            Mine.clear();
            for (size_t i = 3; i < Words.size(); i++) {
                const std::string& Word = Words[i];
                const size_t Dot = Word.find('.');
                if (Dot == std::string::npos) continue;
                if (const int Vnum = VnumOf(Word.substr(Dot + 1))) Mine.push_back(Vnum);
            }
        } else {
            const size_t NameAt = Partner ? PartnerName : PetName;
            if (Words.size() <= NameAt) return;
            Mate Entry;
            Entry.Partner = Partner;
            Entry.Slot = Number(Words[1]);
            Entry.Monster = Number(Words[2]);
            Entry.Level = Number(Words[4]);
            Entry.Name = Widen(Words[NameAt]);
            if (Partner) {
                for (const size_t At : PartnerGear) {
                    if (At < Words.size()) {
                        if (const int Vnum = VnumOf(Words[At])) Entry.Items.push_back(Vnum);
                    }
                }
            }
            Owned[{Partner, Entry.Slot}] = Entry;
        }
        SaveSnapshot();
        Changes++;
    }

    std::vector<int> MyItems() {
        std::lock_guard Guard(Lock);
        return Mine;
    }

    std::vector<Mate> All() {
        std::lock_guard Guard(Lock);
        std::vector<Mate> Out;
        for (const auto& [Key, Entry] : Owned) Out.push_back(Entry);
        return Out;
    }

    uint32_t Revision() {
        return Changes.load();
    }

    std::wstring Label(const Mate& Entry) {
        const std::wstring Kind = Entry.Partner ? L"Partner" : L"Pet";
        const std::wstring Name = Entry.Name.empty() || Entry.Name == DefaultName ? Kind + L" #" + std::to_wstring(Entry.Monster)
                                                                                   : Entry.Name;
        return Name + L" (lv " + std::to_wstring(Entry.Level) + L")";
    }

    int BoundItem(const int Monster) {
        std::vector<int> Candidates;
        {
            std::lock_guard Guard(Lock);
            if (const auto Found = Bindings.find(Monster); Found != Bindings.end()) return Found->second;
            if (const auto Found = GivenBy.find(Monster); Found != GivenBy.end()) Candidates = Found->second;
        }
        int Best = 0;
        std::optional<int64_t> BestValue;
        for (const int Vnum : Candidates) {
            const auto Unit = ValueRules::UnitValue(Vnum);
            if (!Best || (Unit && (!BestValue || *Unit < *BestValue))) {
                Best = Vnum;
                BestValue = Unit;
            }
        }
        return Best;
    }

    std::vector<int> MonstersBoundTo(const int Item) {
        std::lock_guard Guard(Lock);
        std::vector<int> Out;
        for (const auto& [Monster, Bound] : Bindings) {
            if (Bound == Item) Out.push_back(Monster);
        }
        return Out;
    }

    void Bind(const int Monster, const int Item) {
        {
            std::lock_guard Guard(Lock);
            if (Item) Bindings[Monster] = Item;
            else Bindings.erase(Monster);
        }
        WritePrivateProfileStringW(L"Mates", std::to_wstring(Monster).c_str(), Item ? std::to_wstring(Item).c_str() : nullptr,
                                   BindingsPath().c_str());
        Changes++;
    }

    int64_t Value(const Mate& Entry) {
        int64_t Total = ItemsValue(Entry.Items);
        if (const int Item = BoundItem(Entry.Monster)) {
            if (const auto Unit = ValueRules::UnitValue(Item)) Total += *Unit;
        }
        return Total;
    }

    int64_t MyValue() {
        return ItemsValue(MyItems());
    }
}
