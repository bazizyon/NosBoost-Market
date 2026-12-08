#define NOMINMAX
#include <windows.h>

#include "InventoryOverlay.h"
#include "ItemCatalog.h"
#include "ValueRules.h"
#include "TLBSWidget.h"
#include "TEWLabel.h"
#include "TEWCustomPanelWidget.h"
#include "TNTIconWidget.h"
#include "TEWLabels.h"
#include "GameCall.h"
#include "Memory.h"
#include "ItemCatalog.h"
#include "WidgetKit.h"
#include "Mates.h"

#include <algorithm>
#include <array>
#include <map>
#include <vector>
#include <optional>
#include <cstring>
#include <string>
#include "TNTCharacterInventoryInfoWidget.h"
#include "TNTRaidInventoryInfoWidget.h"
#include "TNTRiderInventoryInfoWidget.h"
#include "TNTCardInventoryInfoWidget.h"
#include "TNTCostumeInventoryInfoWidget.h"
#include "TNTWareHouse.h"
#include "TNTNewCharacterStandardInfoWidget.h"
#include "NosShownPet.h"
#include "NosItemEntry.h"
#include "GameClass.h"
#include "TNTHintWidget.h"

namespace InventoryOverlay {
    namespace {
        using Memory::Read;
        using Memory::IsClass;

        struct PanelSpec {
            const char* Class;
            size_t Slots;
            int SlotCount;
            size_t Lists;
            bool Tabbed;
            size_t TabField;
            int16_t TotalLeft, TotalRight, TotalTextY;
            const wchar_t* TopTitle;
        };

        constexpr int16_t ButtonSize = 22, ButtonX = 92, ButtonY = 5;
        constexpr PanelSpec Specs[] = {
            {TNTCharacterInventoryInfoWidget::ClassName, offsetof(TNTCharacterInventoryInfoWidget, slots), 60, offsetof(TNTCharacterInventoryInfoWidget, lists), true, offsetof(TNTCharacterInventoryInfoWidget, tab), 32, 150, 490, L"Most valuable in this tab"},
            {TNTRaidInventoryInfoWidget::ClassName, offsetof(TNTRaidInventoryInfoWidget, slots), 28, offsetof(TNTRaidInventoryInfoWidget, list), false, 0, 150, 297 - 6, 11, L"Most valuable in the raid inventory"},
            {TNTRiderInventoryInfoWidget::ClassName, 0, 0, offsetof(TNTRiderInventoryInfoWidget, list), false, 0, 100, 203, 11, L"Most valuable in the mount inventory"},
            {TNTCardInventoryInfoWidget::ClassName, 0, 0, offsetof(TNTCardInventoryInfoWidget, list), false, 0, 100, 203, 11, L"Most valuable in the card inventory"},
            {TNTCostumeInventoryInfoWidget::ClassName, 0, 0, offsetof(TNTCostumeInventoryInfoWidget, list), false, 0, 100, 203, 11, L"Most valuable in the costume inventory"},
            {TNTWareHouse::ClassName, 0, 0, offsetof(TNTWareHouse, list), false, 0, 250, 367, 11, L"Most valuable in the storage"},
            {TNTNewCharacterStandardInfoWidget::ClassName, 0, 0, 0, false, 0, 380, 540, 11, L"Most valuable on the character, partners and pets"},
        };
        constexpr size_t ProfilePanel = 6;

        constexpr size_t PortraitButtons = offsetof(TNTNewCharacterStandardInfoWidget, portraitButtons);
        constexpr size_t PartnerCount = 12, PetCount = 10;
        constexpr size_t ShownPets = offsetof(TNTNewCharacterStandardInfoWidget, shownPets), ShownPetSize = sizeof(NosShownPet),
            ShownPetMonster = offsetof(NosShownPet, monster), ShownPetId = offsetof(NosShownPet, id);
        constexpr size_t MainPanel = 0;
        constexpr int EquipmentTab = 0;

        constexpr size_t ItemDefinition = offsetof(NosItemEntry, definition);
        constexpr size_t ItemAmount = offsetof(NosItemEntry, amount);
        constexpr size_t ItemKind = offsetof(NosItemEntry, inventoryType);
        constexpr size_t ItemFlags = offsetof(NosItemEntry, flags);
        constexpr uint8_t LimitedFlag = 0x01;
        constexpr uint8_t EquipmentKind = 0;
        constexpr uint32_t MaxAmount = 9999;
        constexpr size_t DefinitionVnum = offsetof(NosItemDefinition, vnum);

        constexpr ptrdiff_t VmtClassName = GameClass::VmtClassName;
        constexpr int GoldVnum = 1046;
        constexpr int16_t TextNudge = -1;

        constexpr int16_t IconInset = 2;
        constexpr wchar_t NoValue[] = L"---";

        const ModHost* Host = nullptr;

        struct Ranked {
            int Vnum = 0;
            int64_t Amount = 0;
            int64_t Value = 0;
        };

        struct Panel {
            TLBSWidget* Window = nullptr;
            std::vector<TNTIconWidget*> Icons;
            std::vector<TEWLabel*> SlotLabels;
            std::vector<std::wstring> SlotTexts;
            std::vector<bool> SlotShown;
            TEWLabel* TotalLabel = nullptr;
            std::wstring TotalText;
            bool TotalShown = false;
            std::vector<Ranked> Top;
            std::vector<TEWLabel*> Portraits;
            std::vector<std::wstring> PortraitTexts;
            std::vector<const TLBSWidget*> PortraitButtons;
        };
        Panel Panels[std::size(Specs)];
        Memory::RootLookup PanelLookups[] = {Memory::RootLookup(Specs[0].Class), Memory::RootLookup(Specs[1].Class),
                                             Memory::RootLookup(Specs[2].Class), Memory::RootLookup(Specs[3].Class),
                                             Memory::RootLookup(Specs[4].Class), Memory::RootLookup(Specs[5].Class),
                                             Memory::RootLookup(Specs[6].Class)};
        static_assert(std::size(PanelLookups) == std::size(Specs));
        Memory::RootLookup HintLookup("TNTHintWidget");
        bool ShownView = false;

        TEWCustomPanelWidget* ButtonFrame = nullptr;
        TNTIconWidget* ButtonIcon = nullptr;

        constexpr int TopCount = 10;
        constexpr int16_t TopLineHeight = 16;
        constexpr int16_t TopPadding = 8;
        constexpr char HintClass[] = "TNTHintWidget";
        // 0x74A39C
        constexpr uint8_t HintCreatePattern[] = {
            0x55, 0x8B, 0xEC, 0x83, 0xC4, 0xF4, 0x53, 0x56, 0x84, 0xD2, 0x74, 0x08, 0x83, 0xC4, 0xF0, 0xE8, 0, 0, 0, 0,
            0x88, 0x55, 0xFF, 0x8B, 0xD8, 0x33, 0xD2, 0x8B, 0xC3, 0xE8, 0, 0, 0, 0,
            0x33, 0xF6, 0x8B, 0xCB, 0xB2, 0x01, 0xA1, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0x89, 0x84, 0xB3, 0x9C, 0x00, 0x00, 0x00,
        };
        constexpr char HintCreateMask[] = "xxxxxxxxxxxxxxxx????xxxxxxxxxx????xxxxxxx????x????xxxxxxx";
        // 0x4A2090
        constexpr uint8_t SetLineCountPattern[] = {
            0x53, 0x56, 0x57, 0x55, 0x8B, 0xF2, 0x8B, 0xD8, 0x66, 0x3B, 0x73, 0x72, 0x74, 0,
            0x0F, 0xB7, 0xFE, 0x57, 0x8D, 0x83, 0x8C, 0x00, 0x00, 0x00, 0xB9, 0x01, 0x00, 0x00, 0x00, 0x8B, 0x15,
        };
        constexpr char SetLineCountMask[] = "xxxxxxxxxxxxx?xxxxxxxxxxxxxxxxx";
        // 0x4A206C
        constexpr uint8_t SetLineTextPattern[] = {
            0x53, 0x56, 0x57, 0x8B, 0xF9, 0x8B, 0xF2, 0x8B, 0xD8, 0x0F, 0xB7, 0xC6, 0x03, 0xC0,
            0x8B, 0x93, 0x8C, 0x00, 0x00, 0x00, 0x8D, 0x44, 0xC2, 0x08, 0x8B, 0xD7, 0xE8,
        };
        constexpr char SetLineTextMask[] = "xxxxxxxxxxxxxxxxxxxxxxxxxxx";
        static_assert(sizeof(HintCreatePattern) == sizeof(HintCreateMask) - 1);
        static_assert(sizeof(SetLineCountPattern) == sizeof(SetLineCountMask) - 1);
        static_assert(sizeof(SetLineTextPattern) == sizeof(SetLineTextMask) - 1);
        uintptr_t SetLineCountFn = 0, SetLineTextFn = 0;
        constexpr size_t HintFollowsSource = offsetof(TNTHintWidget, followsSource);

        TEWLabels* TopHint = nullptr;
        TLBSWidget* TopRoot = nullptr;
        std::wstring TopKey;

        bool PriceView = false;
        bool MouseWasDown = false;

        TNTIconWidget* SlotIcon(const PanelSpec& Spec, const Panel& State, const int Index) {
            uintptr_t Icon = 0;
            Read(reinterpret_cast<uintptr_t>(State.Window) + Spec.Slots + Index * 4, Icon);
            auto* Widget = reinterpret_cast<TLBSWidget*>(Icon);
            if (!Widget || !IsClass(Widget, TNTIconWidget::ClassName)) return nullptr;
            return reinterpret_cast<TNTIconWidget*>(Icon);
        }

        void CollectIcons(TLBSWidget* Widget, std::vector<TNTIconWidget*>& Out, const int Depth = 0) {
            const TLBSWidgetList* Children = Widget ? Widget->childrenList : nullptr;
            if (!Children || Depth > 4) return;
            for (uint32_t i = 0; i < Children->count; i++) {
                TLBSWidget* Child = Children->list[i];
                if (!Child) continue;
                if (IsClass(Child, TNTIconWidget::ClassName)) Out.push_back(reinterpret_cast<TNTIconWidget*>(Child));
                else CollectIcons(Child, Out, Depth + 1);
            }
        }

        int Tab(const PanelSpec& Spec, const Panel& State) {
            int32_t Value = -1;
            if (Spec.Tabbed) Read(reinterpret_cast<uintptr_t>(State.Window) + Spec.TabField, Value);
            return Value;
        }

        struct ItemStack {
            int Vnum = 0;
            int Amount = 0;
            bool Limited = false;
        };

        bool ReadItem(const uintptr_t Item, const int OnTab, ItemStack& Out) {
            uintptr_t Definition = 0;
            uint32_t Vnum = 0, Amount = 1;
            uint8_t Kind = EquipmentKind;
            if (!Item || !Read(Item + ItemDefinition, Definition) || !ItemCatalog::FindRecord(Definition)) return false;
            if (!Read(Definition + DefinitionVnum, Vnum) || !Read(Item + ItemKind, Kind)) return false;
            if (OnTab != EquipmentTab && Kind != EquipmentKind && !Read(Item + ItemAmount, Amount)) return false;
            if (Amount > MaxAmount) Amount = 1;
            uint8_t Flags = 0;
            Read(Item + ItemFlags, Flags);
            Out = {static_cast<int>(Vnum), static_cast<int>(Amount), (Flags & LimitedFlag) != 0};
            return Vnum != 0 && Amount != 0;
        }

        std::optional<int64_t> StackValue(const ItemStack& Stack) {
            if (!ValueRules::Counted(Stack.Vnum, Stack.Limited)) return std::nullopt;
            const auto Unit = ValueRules::UnitValue(Stack.Vnum);
            if (!Unit) return std::nullopt;
            return *Unit * Stack.Amount;
        }

        std::wstring Compact(const int64_t Value) {
            if (Value < 1000) return std::to_wstring(Value);
            constexpr struct { double Scale; wchar_t Suffix; } Units[] = {{1e3, L'k'}, {1e6, L'm'}, {1e9, L'b'}, {1e12, L't'}};
            for (size_t i = 0; i < std::size(Units); i++) {
                const double Scaled = static_cast<double>(Value) / Units[i].Scale;
                if (Scaled >= 999.5 && i + 1 < std::size(Units)) continue;
                const int Decimals = Units[i].Scale >= 1e9 ? 3 : Scaled >= 99.95 ? 0 : Scaled >= 9.995 ? 1 : 2;
                wchar_t Text[32];
                swprintf(Text, 32, L"%.*f%c", Decimals, Scaled, Units[i].Suffix);
                return Text;
            }
            return std::to_wstring(Value);
        }

        void Attach(TLBSWidget* Parent, TLBSWidget* Child) {
            if (!Parent || !Child || !Parent->childrenList) return;
            Child->parent = Parent;
            Parent->childrenList->push_back(Child);
        }

        void Detach(TLBSWidget* Widget) {
            if (!Widget) return;
            Widget->isVisible = false;
            if (TLBSWidget* Parent = Widget->parent; Parent && Parent->childrenList &&
                Parent->childrenList->index_of(Widget) >= 0) {
                Parent->childrenList->remove(Widget);
            }
        }

        void Show(TLBSWidget* Widget, const bool Visible) {
            if (Widget && Widget->isVisible != Visible) Widget->isVisible = Visible;
        }

        void Place(TLBSWidget* Widget, const int16_t X, const int16_t Y, const int16_t Width, const int16_t Height) {
            if (Widget) Widget->rect = {X, Y, static_cast<int16_t>(X + Width), static_cast<int16_t>(Y + Height)};
        }

        TEWLabel* CreateLabel(TLBSWidget* Parent, const int16_t X, const int16_t TextY, const int16_t Width, const uint8_t Alignment) {
            TEWLabel* Label = Widget::Create<TEWLabel>(Host);
            if (!Label) return nullptr;
            Place(Label, X, static_cast<int16_t>(TextY + TextNudge), Width, 16);
            Label->textAlignment = Alignment;
            Label->pxPerLine = Width;
            Label->isInteractable = false;
            Label->textColor = Color(255, 255, 214, 92);
            Label->SetText(L"");
            Attach(Parent, Label);
            return Label;
        }

        TEWCustomPanelWidget* CreateFrame(const int16_t X, const int16_t Y, const int16_t Size) {
            constexpr int16_t Left = 499, Top = 21, Corner = 3, Middle = 6;
            constexpr int16_t MiddleX = Left + Corner, RightX = MiddleX + Middle;
            constexpr int16_t MiddleY = Top + Corner, BottomY = MiddleY + Middle;
            TEWCustomPanelWidget* Frame = Widget::Create<TEWCustomPanelWidget>(Host);
            if (!Frame) return nullptr;
            Place(Frame, X, Y, Size, Size);
            delete[] Frame->imageData.atlasFrames;
            Frame->imageData.frameCount = 9;
            Frame->imageData.imageName = 1593835585;
            Frame->imageData.imageWidth = 512;
            Frame->imageData.imageHeight = 512;
            Frame->imageData.atlasFrames = new AtlasFrame[9]{
                {MiddleX, MiddleY, Middle, Middle}, {Left, Top, Corner, Corner}, {MiddleX, Top, Middle, Corner},
                {RightX, Top, Corner, Corner}, {RightX, MiddleY, Corner, Middle}, {RightX, BottomY, Corner, Corner},
                {MiddleX, BottomY, Middle, Corner}, {Left, BottomY, Corner, Corner}, {Left, MiddleY, Corner, Middle},
            };
            const auto Inner = static_cast<uint16_t>(Size - 2 * Corner);
            Frame->nineSliceInfo = {Inner, Inner, static_cast<uint16_t>(Corner + Inner), static_cast<uint16_t>(Corner + Inner),
                                    Corner, Corner, Corner, Corner};
            Frame->sliceCount = 1;
            Frame->drawMode = 5;
            Frame->isInteractable = true;
            return Frame;
        }

        int16_t GoldIconId() {
            if (const ItemCatalog::Item* Gold = ItemCatalog::Find(GoldVnum)) return Gold->Icon;
            return 0;
        }

        TNTIconWidget* CreateIcon(TLBSWidget* Parent, const int16_t X, const int16_t Y, const int16_t Size, const int16_t ImageId) {
            TNTIconWidget* Icon = Widget::Create<TNTIconWidget>(Host);
            if (!Icon) return nullptr;
            Icon->keepTransparency = false;
            Icon->resized = true;
            Icon->scale = 1.0f;
            Icon->animate = true;
            Icon->ownIcon = 1;
            Icon->frameDelay = 10;
            Icon->unknownD2 = 1;
            Icon->drawsAlone = 1;
            Icon->isInteractable = false;
            Icon->image->imageID = ImageId;
            Icon->image->type = 3;
            Place(Icon, X, Y, Size, Size);
            Attach(Parent, Icon);
            return Icon;
        }

        std::wstring ItemName(const int Vnum) {
            const ItemCatalog::Item* Item = ItemCatalog::Find(Vnum);
            return Item && !Item->Name.empty() ? Item->Name : L"#" + std::to_wstring(Vnum);
        }

        void SetEntry(const int Index, const int Row, const int16_t X, const int16_t Width, const std::wstring& Text,
                      const uint32_t TextColor) {
            const BSTR Copy = SysAllocString(Text.c_str());
            GameCall::Call(SetLineTextFn, reinterpret_cast<uint32_t>(TopHint), static_cast<uint32_t>(Index), reinterpret_cast<uint32_t>(Copy));
            SysFreeString(Copy);
            TextData& Line = TopHint->textDatas[Index];
            Line.xOffset = static_cast<uint16_t>(X);
            Line.yOffset = static_cast<uint16_t>(TopPadding / 2 + Row * TopLineHeight);
            Line.pxPerLine = static_cast<uint16_t>(Width);
            Line.isVisible = true;
            TextStyle& Style = TopHint->textStyles[Index];
            Style.textColor = TextColor;
            Style.textAlignment = 1;
        }

        uintptr_t HintClassRef(const TLBSWidget* Root) {
            const TLBSWidget* Hint = HintLookup.First(Root);
            uintptr_t ClassRef = 0;
            return Hint && Read(reinterpret_cast<uintptr_t>(Hint), ClassRef) ? ClassRef : 0;
        }

        bool CreateTopHint(TLBSWidget* Root) {
            static const uintptr_t Create = GameCall::Find(HintCreatePattern, HintCreateMask);
            if (!SetLineCountFn) SetLineCountFn = GameCall::Find(SetLineCountPattern, SetLineCountMask);
            if (!SetLineTextFn) SetLineTextFn = GameCall::Find(SetLineTextPattern, SetLineTextMask);
            if (!Create || !SetLineCountFn || !SetLineTextFn || !Root || !Root->childrenList) return false;
            const uintptr_t ClassRef = HintClassRef(Root);
            if (!ClassRef) return false;
            const uint32_t ChildrenBefore = Root->childrenList->count;
            TopHint = reinterpret_cast<TEWLabels*>(GameCall::Call(Create, static_cast<uint32_t>(ClassRef), 1, reinterpret_cast<uint32_t>(Root)));
            if (!TopHint) return false;
            TopHint->isVisible = false;
            TopHint->isInteractable = false;
            // +0x98
            *(reinterpret_cast<uint8_t*>(TopHint) + HintFollowsSource) = 0;
            if (Root->childrenList->count == ChildrenBefore || Root->childrenList->index_of(TopHint) < 0) {
                TopHint->parent = Root;
                Root->childrenList->push_back(TopHint);
            }
            TopRoot = Root;
            return true;
        }

        std::optional<InventoryOverlay::Source> Requested;
        bool RequestedNow = false;

        void FillHint(std::wstring Key, const std::wstring& Title, const std::vector<Ranked>& Top) {
            for (const Ranked& Entry : Top) Key += L"|" + std::to_wstring(Entry.Vnum) + L":" + std::to_wstring(Entry.Value);
            if (Key == TopKey) return;
            TopKey = Key;

            constexpr uint32_t HeaderColor = 0xFFFFF0B4, PriceColor = 0xFFFFD65C, NameColor = 0xFFFFFFFF;
            constexpr int16_t ColumnGap = 10;
            const std::wstring Header = Top.empty() ? L"Nothing valued here yet" : Title;
            std::vector<std::wstring> Prices, Names;
            int PriceWidth = 0, NameWidth = 0;
            for (const Ranked& Entry : Top) {
                Prices.push_back(Compact(Entry.Value));
                Names.push_back(ItemName(Entry.Vnum) + (Entry.Amount > 1 ? L" x" + std::to_wstring(Entry.Amount) : L""));
                PriceWidth = std::max(PriceWidth, WidgetKit::MeasureText(1, Prices.back().c_str()));
                NameWidth = std::max(NameWidth, WidgetKit::MeasureText(1, Names.back().c_str()));
            }
            const int RowsWidth = Prices.empty() ? 0 : PriceWidth + ColumnGap + NameWidth;
            const int Inner = std::max({120, WidgetKit::MeasureText(1, Header.c_str()), RowsWidth});
            const auto HintWidth = static_cast<int16_t>(Inner + 2 * TopPadding);

            const auto Count = static_cast<uint32_t>(1 + 2 * Prices.size());
            GameCall::Call(SetLineCountFn, reinterpret_cast<uint32_t>(TopHint), Count, 0);
            if (TopHint->lineCount != Count) return;
            SetEntry(0, 0, TopPadding, static_cast<int16_t>(Inner), Header, HeaderColor);
            const auto NameX = static_cast<int16_t>(TopPadding + PriceWidth + ColumnGap);
            for (size_t i = 0; i < Prices.size(); i++) {
                const int Row = static_cast<int>(i) + 1;
                const int Measured = std::max(0, WidgetKit::MeasureText(1, Prices[i].c_str()));
                const auto PriceX = static_cast<int16_t>(TopPadding + PriceWidth - Measured);
                SetEntry(Row * 2 - 1, Row, PriceX, static_cast<int16_t>(Measured + 2), Prices[i], PriceColor);
                SetEntry(Row * 2, Row, NameX, static_cast<int16_t>(NameWidth + 2), Names[i], NameColor);
            }
            TopHint->maxTextWidthPx = static_cast<uint16_t>(Inner);
            const auto Height = static_cast<int16_t>((1 + Prices.size()) * TopLineHeight + TopPadding);
            TopHint->rect.right = static_cast<int16_t>(TopHint->rect.left + HintWidth);
            TopHint->rect.bottom = static_cast<int16_t>(TopHint->rect.top + Height);
        }

        void FillTopHint(const size_t Index) {
            const PanelSpec& Spec = Specs[Index];
            const Panel& State = Panels[Index];
            FillHint(std::to_wstring(Index) + L":" + std::to_wstring(Tab(Spec, State)), Spec.TopTitle, State.Top);
        }

        bool OverTotal(const Panel& State, const TickContext& Context) {
            if (!State.Window || !State.Window->isVisible || !State.TotalLabel) return false;
            const int32_t X = Context.mouseX - State.Window->rect.left;
            const int32_t Y = Context.mouseY - State.Window->rect.top;
            const Rect& Area = State.TotalLabel->rect;
            return X >= Area.left && X < Area.right && Y >= Area.top && Y < Area.top + 18;
        }

        void UpdateTopHint(const TickContext& Context) {
            if (!TopHint) return;
            size_t Hovered = std::size(Specs);
            if (PriceView) {
                for (size_t i = 0; i < std::size(Specs); i++) {
                    if (OverTotal(Panels[i], Context)) Hovered = i;
                }
            }
            if (Hovered == std::size(Specs) && !Requested) {
                Show(TopHint, false);
                return;
            }
            if (Hovered != std::size(Specs)) {
                FillTopHint(Hovered);
            } else {
                std::vector<Ranked> Top;
                for (const InventoryOverlay::Entry& Entry : Requested->Top) Top.push_back({Entry.Vnum, Entry.Amount, Entry.Value});
                FillHint(L"total:" + Requested->Name, L"Most valuable: " + Requested->Name, Top);
            }
            const int16_t Width = static_cast<int16_t>(TopHint->rect.right - TopHint->rect.left);
            const int16_t Height = static_cast<int16_t>(TopHint->rect.bottom - TopHint->rect.top);
            auto Left = static_cast<int16_t>(Context.mouseX + 12);
            auto Top = static_cast<int16_t>(Context.mouseY + 20);
            if (TopRoot && Left + Width > TopRoot->rect.right) Left = static_cast<int16_t>(TopRoot->rect.right - Width);
            if (TopRoot && Top + Height > TopRoot->rect.bottom) Top = static_cast<int16_t>(Context.mouseY - Height - 4);
            if (TopHint->rect.left != Left || TopHint->rect.top != Top) TopHint->rect = {Left, Top, static_cast<int16_t>(Left + Width), static_cast<int16_t>(Top + Height)};
            const TLBSWidgetList* Siblings = TopHint->parent ? TopHint->parent->childrenList : nullptr;
            const bool Covered = Siblings && Siblings->count && Siblings->list[Siblings->count - 1] != TopHint;
            if (!TopHint->isVisible || Covered) {
                Show(TopHint, true);
                TopHint->BubbleUp();
            }
        }

        void DestroyPanel(Panel& State) {
            for (TEWLabel* Label : State.SlotLabels) Detach(Label);
            for (TEWLabel* Label : State.Portraits) Detach(Label);
            Detach(State.TotalLabel);
            State = {};
        }

        void DestroyButton() {
            Detach(ButtonIcon);
            Detach(ButtonFrame);
            ButtonIcon = nullptr;
            ButtonFrame = nullptr;
        }

        void DestroyAll() {
            DestroyButton();
            for (Panel& State : Panels) DestroyPanel(State);
            Detach(TopHint);
            TopHint = nullptr;
            TopRoot = nullptr;
            TopKey.clear();
            ShownView = false;
        }

        void CreatePanel(const size_t Index, TLBSWidget* Window) {
            const PanelSpec& Spec = Specs[Index];
            Panel& State = Panels[Index];
            State.Window = Window;
            if (Spec.Slots) {
                for (int i = 0; i < Spec.SlotCount; i++) State.Icons.push_back(SlotIcon(Spec, State, i));
            } else {
                CollectIcons(Window, State.Icons);
            }
            const size_t Count = State.Icons.size();
            State.SlotLabels.assign(Count, nullptr);
            State.SlotTexts.assign(Count, L"");
            State.SlotShown.assign(Count, false);
            for (size_t i = 0; i < Count; i++) {
                const TNTIconWidget* Icon = State.Icons[i];
                if (!Icon) continue;
                TLBSWidget* Parent = Spec.Slots ? Window : Icon->parent;
                State.SlotLabels[i] = CreateLabel(Parent, static_cast<int16_t>(Icon->rect.left + 2), static_cast<int16_t>(Icon->rect.top + 1),
                                                  static_cast<int16_t>(Icon->rect.right - Icon->rect.left - 2), 1);
                Show(State.SlotLabels[i], false);
            }
            State.TotalLabel = CreateLabel(Window, Spec.TotalLeft, Spec.TotalTextY, static_cast<int16_t>(Spec.TotalRight - Spec.TotalLeft),
                                           Index == MainPanel ? 0 : 2);
            if (Index == MainPanel && State.TotalLabel) {
                State.TotalLabel->yPosition = 0;
                State.TotalLabel->lineSpacing = 15;
            }
            Show(State.TotalLabel, false);

            if (Index != ProfilePanel) return;
            for (size_t i = 0; i < 1 + PartnerCount + PetCount; i++) {
                const TLBSWidget* Button = nullptr;
                TEWLabel* Label = nullptr;
                if (Read(reinterpret_cast<uintptr_t>(Window) + PortraitButtons + i * 4, Button) && Button) {
                    const Rect& Area = Button->rect;
                    Label = CreateLabel(Window, static_cast<int16_t>(Area.left + 2), static_cast<int16_t>(Area.top + 1),
                                        static_cast<int16_t>(Area.right - Area.left - 2), 1);
                    Show(Label, false);
                }
                State.Portraits.push_back(Label);
                State.PortraitButtons.push_back(Button);
            }
            State.PortraitTexts.assign(State.Portraits.size(), L"");
        }

        void SetText(TEWLabel* Label, std::wstring& Cached, const std::wstring& Text);

        void RefreshProfile(Panel& State, std::vector<ItemStack>& Stacks) {
            std::vector<std::optional<int64_t>> Shown(State.Portraits.size());
            for (const int Vnum : Mates::MyItems()) Stacks.push_back({Vnum, 1});
            if (!Shown.empty()) Shown[0] = Mates::MyValue();
            int Partner = 0;
            constexpr size_t FirstPet = 1 + PartnerCount;
            for (const Mates::Mate& Entry : Mates::All()) {
                for (const int Vnum : Entry.Items) Stacks.push_back({Vnum, 1});
                if (const int Bound = Mates::BoundItem(Entry.Monster)) Stacks.push_back({Bound, 1});
                if (!Entry.Partner) continue;
                const size_t At = 1 + Partner++;
                if (At < FirstPet && At < Shown.size()) Shown[At] = Mates::Value(Entry);
            }
            for (size_t i = 0; i < PetCount && FirstPet + i < Shown.size(); i++) {
                const uintptr_t Pet = reinterpret_cast<uintptr_t>(State.Window) + ShownPets + i * ShownPetSize;
                int32_t Monster = 0, Id = -1;
                if (!Read(Pet + ShownPetMonster, Monster) || !Read(Pet + ShownPetId, Id) || Id == -1 || Monster <= 0) continue;
                Mates::Mate Entry;
                Entry.Monster = Monster;
                Shown[FirstPet + i] = Mates::Value(Entry);
            }
            for (size_t i = 0; i < State.Portraits.size(); i++) {
                const TLBSWidget* Button = State.PortraitButtons[i];
                const bool Visible = PriceView && Shown[i].has_value() && Button && Button->isVisible;
                if (Visible) SetText(State.Portraits[i], State.PortraitTexts[i], *Shown[i] > 0 ? Compact(*Shown[i]) : std::wstring(NoValue));
                Show(State.Portraits[i], Visible);
            }
        }

        void CreateButton(TLBSWidget* Inventory) {
            ButtonFrame = CreateFrame(ButtonX, ButtonY, ButtonSize);
            Attach(Inventory, ButtonFrame);
            ButtonIcon = CreateIcon(ButtonFrame, IconInset, IconInset, ButtonSize - 2 * IconInset, GoldIconId());
        }

        bool ButtonClicked(const TickContext& Context) {
            const bool Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            const bool Pressed = Down && !MouseWasDown;
            MouseWasDown = Down;
            const TLBSWidget* Inventory = Panels[MainPanel].Window;
            if (!Pressed || !ButtonFrame || !Inventory || !Inventory->isVisible) return false;

            DWORD Pid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &Pid);
            if (Pid != GetCurrentProcessId()) return false;

            const int32_t X = Context.mouseX - Inventory->rect.left;
            const int32_t Y = Context.mouseY - Inventory->rect.top;
            const Rect& Area = ButtonFrame->rect;
            return X >= Area.left && X < Area.right && Y >= Area.top && Y < Area.bottom;
        }

        void SetText(TEWLabel* Label, std::wstring& Cached, const std::wstring& Text) {
            if (!Label || Cached == Text) return;
            Cached = Text;
            Label->SetText(Text.c_str());
        }

        bool OnShownPage(const TLBSWidget* Widget, const TLBSWidget* Window) {
            for (int Depth = 0; Widget && Widget != Window && Depth < 8; Depth++) {
                if (!Widget->isVisible) return false;
                Widget = Widget->parent;
            }
            return true;
        }

        void Refresh(const PanelSpec& Spec, Panel& State) {
            const int OnTab = Tab(Spec, State);
            for (size_t i = 0; i < State.Icons.size(); i++) {
                TEWLabel* Label = State.SlotLabels[i];
                if (!Label) continue;
                const TNTIconWidget* Icon = State.Icons[i];
                ItemStack Stack;
                const bool HasItem = PriceView && Icon && OnShownPage(Icon, State.Window) && ReadItem(reinterpret_cast<uintptr_t>(Icon->image), OnTab, Stack) &&
                                     ValueRules::Counted(Stack.Vnum, Stack.Limited);
                if (HasItem) {
                    const auto Value = StackValue(Stack);
                    SetText(Label, State.SlotTexts[i], Value ? Compact(*Value) : std::wstring(NoValue));
                }
                if (State.SlotShown[i] != HasItem) {
                    State.SlotShown[i] = HasItem;
                    Show(Label, HasItem);
                }
            }

            if (PriceView) {
                int64_t Total = 0;
                bool Any = false;
                std::map<int, Ranked> ByVnum;
                std::vector<ItemStack> Stacks;
                uintptr_t List = 0, Entries = 0;
                uint32_t Count = 0;
                const size_t ListField = Spec.Lists + (Spec.Tabbed ? static_cast<size_t>(std::max(OnTab, 0)) * 4 : 0);
                const bool KnownTab = !Spec.Tabbed || (OnTab >= 0 && OnTab <= 2);
                if (!Spec.Lists) {
                    RefreshProfile(State, Stacks);
                } else if (KnownTab && Read(reinterpret_cast<uintptr_t>(State.Window) + ListField, List) &&
                           List && Read(List + 4, Entries) && Read(List + 8, Count) && Count <= 512) {
                    for (uint32_t i = 0; i < Count; i++) {
                        uintptr_t Record = 0, Item = 0;
                        ItemStack Stack;
                        if (Read(Entries + i * 4, Record) && Read(Record, Item) && ReadItem(Item, OnTab, Stack)) Stacks.push_back(Stack);
                    }
                }
                for (const ItemStack& Stack : Stacks) {
                    if (const auto Value = StackValue(Stack)) {
                        Total += *Value;
                        Any = true;
                        Ranked& Entry = ByVnum[Stack.Vnum];
                        Entry.Vnum = Stack.Vnum;
                        Entry.Amount += Stack.Amount;
                        Entry.Value += *Value;
                    }
                }
                SetText(State.TotalLabel, State.TotalText, L"Total " + (Any ? Compact(Total) : std::wstring(NoValue)));
                State.Top.clear();
                for (const auto& [Vnum, Entry] : ByVnum) State.Top.push_back(Entry);
                std::sort(State.Top.begin(), State.Top.end(), [](const Ranked& A, const Ranked& B) { return A.Value > B.Value; });
                if (State.Top.size() > TopCount) State.Top.resize(TopCount);
            }
            const bool OffCharacterPage = !State.PortraitButtons.empty() && !(State.PortraitButtons[0] && State.PortraitButtons[0]->isVisible);
            const bool TotalVisible = PriceView && !OffCharacterPage;
            if (State.TotalShown != TotalVisible) {
                State.TotalShown = TotalVisible;
                Show(State.TotalLabel, TotalVisible);
                if (!PriceView) {
                    for (TEWLabel* Label : State.Portraits) Show(Label, false);
                }
            }
        }
    }

    void Startup(const ModHost* ModHost) {
        Host = ModHost;
    }

    void Shutdown() {
        DestroyAll();
        Host = nullptr;
    }

    void EarlyTick(TLBSWidget* Root, const TickContext& Context) {
        if (!Host || !Context.isPlayerLoaded || !GoldIconId()) return;
        if (!TopHint && Root) CreateTopHint(Root);

        for (size_t i = 0; i < std::size(Specs); i++) {
            TLBSWidget* Found = PanelLookups[i].First(Root);
            if (!Found || Found == Panels[i].Window) continue;
            if (i == MainPanel) DestroyButton();
            DestroyPanel(Panels[i]);
            CreatePanel(i, Found);
            if (i == MainPanel) CreateButton(Found);
        }

        if (ButtonClicked(Context)) PriceView = !PriceView;
        if (PriceView || ShownView) {
            for (size_t i = 0; i < std::size(Specs); i++) {
                if (Panels[i].Window && (Panels[i].Window->isVisible || !PriceView)) Refresh(Specs[i], Panels[i]);
            }
            ShownView = PriceView;
        }
        if (!RequestedNow) Requested.reset();
        RequestedNow = false;
        if (PriceView || Requested || (TopHint && TopHint->isVisible)) UpdateTopHint(Context);
    }

    TLBSWidget* Window() {
        return Panels[MainPanel].Window;
    }

    namespace {
        std::optional<int64_t> CarriedGold;
    }

    void OnRawPacket(const char* Packet, const bool IsSend) {
        if (IsSend || std::strncmp(Packet, "gold ", 5) != 0) return;
        CarriedGold = std::strtoll(Packet + 5, nullptr, 10);
    }

    std::vector<Source> Totals() {
        constexpr const wchar_t* Names[] = {L"Inventory", L"Raid inventory", L"Mount inventory", L"Card inventory",
                                            L"Costume inventory", L"Storage"};
        constexpr int InventoryTabs = 3;
        static std::optional<int64_t> LastStorage;
        static std::vector<Entry> LastStorageTop;
        std::vector<Source> Out;
        for (size_t i = 0; i < std::size(Names) && i < std::size(Specs); i++) {
            const PanelSpec& Spec = Specs[i];
            Source Place{Names[i]};
            const TLBSWidget* Window = Panels[i].Window;
            int64_t Total = 0;
            uint32_t Seen = 0;
            std::map<int, Entry> ByVnum;
            for (int OnTab = 0; Window && OnTab < (Spec.Tabbed ? InventoryTabs : 1); OnTab++) {
                uintptr_t List = 0, Entries = 0;
                uint32_t Count = 0;
                const size_t ListField = Spec.Lists + (Spec.Tabbed ? static_cast<size_t>(OnTab) * 4 : 0);
                if (!Read(reinterpret_cast<uintptr_t>(Window) + ListField, List) || !List || !Read(List + 4, Entries) ||
                    !Read(List + 8, Count) || Count > 512) continue;
                for (uint32_t j = 0; j < Count; j++) {
                    uintptr_t Record = 0, Item = 0;
                    ItemStack Stack;
                    if (!Read(Entries + j * 4, Record) || !Read(Record, Item) || !ReadItem(Item, Spec.Tabbed ? OnTab : -1, Stack)) continue;
                    Seen++;
                    if (const auto Value = StackValue(Stack)) {
                        Total += *Value;
                        Entry& Item = ByVnum[Stack.Vnum];
                        Item.Vnum = Stack.Vnum;
                        Item.Amount += Stack.Amount;
                        Item.Value += *Value;
                    }
                }
            }
            for (const auto& [Vnum, Item] : ByVnum) Place.Top.push_back(Item);
            if (i == std::size(Names) - 1) {
                if (Seen) {
                    LastStorage = Total;
                    LastStorageTop = Place.Top;
                }
                Place.Known = LastStorage.has_value();
                Place.Value = LastStorage.value_or(0);
                Place.Top = LastStorageTop;
            } else {
                Place.Known = Window != nullptr;
                Place.Value = Total;
            }
            Out.push_back(std::move(Place));
        }

        Source Me{L"Character (worn)", 0, true}, Partners{L"Partners", 0, true}, Pets{L"Pets", 0, true};
        std::map<int, Entry> Worn, OfPartners, OfPets;
        auto Add = [](std::map<int, Entry>& To, const int Vnum) {
            const auto Unit = ValueRules::UnitValue(Vnum);
            if (!Unit) return;
            Entry& Item = To[Vnum];
            Item.Vnum = Vnum;
            Item.Amount++;
            Item.Value += *Unit;
        };
        for (const int Vnum : Mates::MyItems()) Add(Worn, Vnum);
        for (const Mates::Mate& Mate : Mates::All()) {
            auto& To = Mate.Partner ? OfPartners : OfPets;
            for (const int Vnum : Mate.Items) Add(To, Vnum);
            if (const int Bound = Mates::BoundItem(Mate.Monster)) Add(To, Bound);
        }
        for (auto [Place, From] : {std::pair{&Me, &Worn}, std::pair{&Partners, &OfPartners}, std::pair{&Pets, &OfPets}}) {
            for (const auto& [Vnum, Item] : *From) {
                Place->Value += Item.Value;
                Place->Top.push_back(Item);
            }
            Out.push_back(std::move(*Place));
        }
        Out.push_back(Source{L"Gold", CarriedGold.value_or(0), CarriedGold.has_value()});
        for (Source& Place : Out) {
            std::sort(Place.Top.begin(), Place.Top.end(), [](const Entry& A, const Entry& B) { return A.Value > B.Value; });
        }
        return Out;
    }

    void ShowBreakdown(const Source& Of) {
        Requested = Of;
        if (Requested->Top.size() > TopCount) Requested->Top.resize(TopCount);
        RequestedNow = true;
    }
}
