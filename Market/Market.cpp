#define NOMINMAX
#include "TNTHintWidget.h"
#include "TNTCharacterInventoryInfoWidget.h"
#include "TNTRaidInventoryInfoWidget.h"
#include "TNTRiderInventoryInfoWidget.h"
#include "TNTCardInventoryInfoWidget.h"
#include "TNTCostumeInventoryInfoWidget.h"
#include "TNTWareHouse.h"
#include "TNTNewCharacterStandardInfoWidget.h"
#include "TNTCItemDataList.h"
#include "TNTItemList.h"
#include <windows.h>

#include "ModContract.h"
#include "ModPinsClient.h"
#include "Features.h"
#include "ItemEditor.h"
#include "ValueRules.h"
#include "TLBSWidget.h"
#include "TEWLabel.h"
#include "TEWEditWidget.h"
#include "TEWButtonWidget.h"
#include "TEWCustomPanelWidget.h"
#include "TEWGraphicButtonWidget.h"
#include "TNTConsignmentWidget.h"
#include "TNTIconWidget.h"

#include "WidgetKit.h"
#include <filesystem>
#include <iterator>

namespace {
    constexpr ModClassRequirement Requirements[] = {
        {TLBSWidget::ClassName, TLBSWidget::Version, TLBSWidget::ExpectedSize},
        {TEWCustomPanelWidget::ClassName, TEWCustomPanelWidget::Version, TEWCustomPanelWidget::ExpectedSize},
        {TEWGraphicButtonWidget::ClassName, TEWGraphicButtonWidget::Version, TEWGraphicButtonWidget::ExpectedSize},
        {TEWButtonWidget::ClassName, TEWButtonWidget::Version, TEWButtonWidget::ExpectedSize},
        {TEWEditWidget::ClassName, TEWEditWidget::Version, TEWEditWidget::ExpectedSize},
        {TEWLabel::ClassName, TEWLabel::Version, TEWLabel::ExpectedSize},
        {TNTConsignmentWidget::ClassName, TNTConsignmentWidget::Version, TNTConsignmentWidget::ExpectedSize},
        {TNTIconWidget::ClassName, TNTIconWidget::Version, TNTIconWidget::ExpectedSize},
        {TNTHintWidget::ClassName, TNTHintWidget::Version, TNTHintWidget::ExpectedSize},
        {TNTCharacterInventoryInfoWidget::ClassName, TNTCharacterInventoryInfoWidget::Version, TNTCharacterInventoryInfoWidget::ExpectedSize},
        {TNTRaidInventoryInfoWidget::ClassName, TNTRaidInventoryInfoWidget::Version, TNTRaidInventoryInfoWidget::ExpectedSize},
        {TNTRiderInventoryInfoWidget::ClassName, TNTRiderInventoryInfoWidget::Version, TNTRiderInventoryInfoWidget::ExpectedSize},
        {TNTCardInventoryInfoWidget::ClassName, TNTCardInventoryInfoWidget::Version, TNTCardInventoryInfoWidget::ExpectedSize},
        {TNTCostumeInventoryInfoWidget::ClassName, TNTCostumeInventoryInfoWidget::Version, TNTCostumeInventoryInfoWidget::ExpectedSize},
        {TNTWareHouse::ClassName, TNTWareHouse::Version, TNTWareHouse::ExpectedSize},
        {TNTNewCharacterStandardInfoWidget::ClassName, TNTNewCharacterStandardInfoWidget::Version, TNTNewCharacterStandardInfoWidget::ExpectedSize},
        {TNTCItemDataList::ClassName, TNTCItemDataList::Version, TNTCItemDataList::ExpectedSize},
        {TNTItemList::ClassName, TNTItemList::Version, TNTItemList::ExpectedSize},
    };

    const ModHost* Host = nullptr;

    std::filesystem::path ModsDir() {
        wchar_t Exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, Exe, MAX_PATH);
        return std::filesystem::path(Exe).parent_path() / L"mods";
    }

    void MoveIfMissing(const std::filesystem::path& From, const std::filesystem::path& To) {
        std::error_code Error;
        if (std::filesystem::exists(From, Error) && !std::filesystem::exists(To, Error)) {
            std::filesystem::rename(From, To, Error);
        }
    }

    void MoveOldFiles() {
        const auto Mods = ModsDir();
        std::error_code Error;
        std::filesystem::create_directories(Mods / L"Market", Error);
        MoveIfMissing(Mods / L"BazaarFilter.ini", Mods / L"Market" / L"BazaarFilter.ini");
        MoveIfMissing(Mods / L"ItemValue", Mods / L"Market" / L"CharacterValue");
    }
}

extern "C" {
    __declspec(dllexport) const ModClassRequirement* ModGetRequirements(size_t* OutCount) {
        *OutCount = std::size(Requirements);
        return Requirements;
    }

    __declspec(dllexport) void ModStart(ImGuiContext* Context, const ImGuiMemAllocFunc AllocFunc,
                                        const ImGuiMemFreeFunc FreeFunc, void* AllocUserData, const ModHost* HostPtr,
                                        const uint32_t HostSize) {
        ImGui::SetCurrentContext(Context);
        ImGui::SetAllocatorFunctions(AllocFunc, FreeFunc, AllocUserData);
        Host = HostPtr;
        Pins::SetIcon(Host, "Market", 1046);
        MoveOldFiles();
        BazaarFilter::Startup(Host);
        CharacterValue::Startup(Host);
    }

    __declspec(dllexport) void ModShutdown() {
        WidgetKit::Dropdown::CloseAll();
        CharacterValue::Shutdown();
        BazaarFilter::Shutdown();
        Host = nullptr;
    }

    __declspec(dllexport) void ModEarlyTick(const TLBSWidget* RootWidget, const TickContext tickContext) {
        TLBSWidget* Root = const_cast<TLBSWidget*>(RootWidget);
        BazaarFilter::EarlyTick(Root, tickContext);
        CharacterValue::EarlyTick(Root, tickContext);
    }

    __declspec(dllexport) void ModTick(const TLBSWidget*, TickContext) {
        Pins::Tick();
        CharacterValue::Tick();
    }

    __declspec(dllexport) void ModToggleMainWindow() {
        ItemEditor::Toggle();
    }

    __declspec(dllexport) bool MarketUnitValue(const int Vnum, int64_t* Value) {
        const std::optional<int64_t> Found = ValueRules::UnitValue(Vnum);
        if (Found && Value) *Value = *Found;
        return Found.has_value();
    }

    __declspec(dllexport) uint32_t MarketValueRevision() {
        return ValueRules::Revision();
    }
}
