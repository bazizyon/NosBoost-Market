#define NOMINMAX
#include <windows.h>

#include "HoverHint.h"
#include "TLBSWidget.h"
#include "TEWLabel.h"
#include "TNTIconWidget.h"
#include "WidgetKit.h"
#include "ItemCatalog.h"
#include "Memory.h"
#include "Paths.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include <string>
#include "TNTHintWidget.h"

namespace HoverHint {
    namespace {
        using Memory::Read;

        constexpr char HintClass[] = "TNTHintWidget";
        constexpr size_t HintSourceIcon = offsetof(TNTHintWidget, sourceIcon);
        constexpr size_t IconImage = offsetof(TNTIconWidget, image);
        constexpr size_t ImageRecord = offsetof(IconProperties, itemProperties);
        constexpr size_t HintLineCount = offsetof(TNTHintWidget, lineCount);
        constexpr size_t HintLines = offsetof(TNTHintWidget, textDatas);
        constexpr size_t LineStride = sizeof(TextData);
        constexpr uint16_t MaxLines = 64;
        constexpr int16_t LineHeight = 16;
        constexpr wchar_t LineText[] = L"Ctrl+Shift+F: search in NosBazaar";
        constexpr uint8_t LineFont = 1;
        constexpr int16_t SidePadding = 8;

        const ModHost* Host = nullptr;
        TLBSWidget* Hint = nullptr;
        TEWLabel* Line = nullptr;
        int16_t GameHeight = -1;
        int16_t Written = -1;
        const TLBSWidget* Owner = nullptr;
        std::pair<const wchar_t*, int> Measured_[8]{};
        int MeasuredNext = 0;
        uintptr_t Hovered = 0;
        bool Enabled = true;

        std::wstring SettingsPath() {
            return Paths::SettingsFile().wstring();
        }

        uintptr_t ItemOf(const TLBSWidget* Widget) {
            uintptr_t Icon = 0, Image = 0, Record = 0;
            if (!Read(reinterpret_cast<uintptr_t>(Widget) + HintSourceIcon, Icon) || !Icon) return 0;
            if (!Memory::IsKindOf(reinterpret_cast<const void*>(Icon), TNTIconWidget::ClassName)) return 0;
            if (!Read(Icon + IconImage, Image) || !Read(Image + ImageRecord, Record)) return 0;
            return ItemCatalog::FindRecord(Record) ? Image : 0;
        }

        Memory::RootLookup Hints(HintClass);

        TLBSWidget* FindHint(const TLBSWidget* Root, uintptr_t& Item) {
            for (TLBSWidget* Hint : Hints.All(Root)) {
                if (Hint->isVisible && (Item = ItemOf(Hint))) return Hint;
            }
            return nullptr;
        }

        void Show(TLBSWidget* Widget, const bool Visible) {
            if (Widget && Widget->isVisible != Visible) Widget->isVisible = Visible;
        }

        void Detach(TLBSWidget* Widget) {
            if (!Widget) return;
            Widget->isVisible = false;
            if (TLBSWidget* Parent = Widget->parent; Parent && Parent->childrenList &&
                Parent->childrenList->index_of(Widget) >= 0) {
                Parent->childrenList->remove(Widget);
            }
        }

        void Lay(TLBSWidget* Found, TLBSWidget* Root) {
            const auto* Kids = Found->childrenList;
            TEWLabel* Labels[16]{};
            int Count = 0;
            for (uint32_t i = 0; Kids && i < Kids->count && Count < 16; i++)
                if (TLBSWidget* W = Kids->list[i]; W && W->isVisible && Memory::IsClass(W, TEWLabel::ClassName))
                    Labels[Count++] = static_cast<TEWLabel*>(W);
            int Longest = 0;
            for (int i = 0; i < Count; i++) {
                const wchar_t* Text = Labels[i]->labelText;
                if (!Text) continue;
                int Measured = -1;
                for (const auto& [Seen, Width] : Measured_) if (Seen == Text) Measured = Width;
                if (Measured < 0) {
                    Measured = WidgetKit::MeasureText(Labels[i]->fontStyle, Text); // 0x47FBC0
                    Measured_[MeasuredNext++ % 8] = {Text, Measured};
                }
                Longest = std::max(Longest, Measured);
            }
            const int16_t Needed = static_cast<int16_t>(Longest + 2 * SidePadding);
            if (Longest > 0 && Found->rect.right - Found->rect.left < Needed) {
                const int16_t Added = static_cast<int16_t>(Needed - (Found->rect.right - Found->rect.left));
                uint16_t LineCount = 0;
                uintptr_t Lines = 0;
                const auto Base = reinterpret_cast<uintptr_t>(Found);
                uint8_t Probe = 0;
                if (Read(Base + HintLineCount, LineCount) && Read(Base + HintLines, Lines) && Lines && LineCount <= MaxLines && LineCount &&
                    Read(Lines + LineCount * LineStride - 1, Probe))
                    for (uint16_t i = 0; i < LineCount; i++) *reinterpret_cast<uint16_t*>(Lines + i * LineStride) += Added / 2;
                Found->rect.right = static_cast<int16_t>(Found->rect.left + Needed);
                if (Root && Found->rect.right > Root->rect.right) {
                    const int16_t Shift = static_cast<int16_t>(Found->rect.right - Root->rect.right);
                    Found->rect.left = static_cast<int16_t>(Found->rect.left - Shift);
                    Found->rect.right = static_cast<int16_t>(Found->rect.right - Shift);
                }
            }
            if (Count == 0 || Labels[0] != Line) {
                Owner = nullptr;
                return;
            }
            const int16_t Height = static_cast<int16_t>(Found->rect.bottom - Found->rect.top);
            if (Owner != Found) {
                int Laid = 0;
                for (int i = 0; i < Count; i++) Laid += Labels[i]->rect.bottom > Labels[i]->rect.top;
                GameHeight = static_cast<int16_t>(Height - LineHeight * Laid);
                Owner = Found;
            } else if (Found->rect.bottom != Written) GameHeight = Height;
            const int16_t Width = static_cast<int16_t>(Found->rect.right - Found->rect.left);
            for (int i = 0; i < Count; i++) {
                const int16_t Top = static_cast<int16_t>(GameHeight - 1 + LineHeight * i);
                if (Labels[i]->rect.top != Top || Labels[i]->rect.right != Width) {
                    Labels[i]->rect = {0, Top, Width, static_cast<int16_t>(Top + LineHeight + 1)};
                    Labels[i]->pxPerLine = Width;
                }
            }
            Written = static_cast<int16_t>(Found->rect.top + GameHeight + LineHeight * Count);
            if (Found->rect.bottom != Written) Found->rect.bottom = Written;
        }
        bool AttachLine(TLBSWidget* To) {
            Detach(Line);
            if (!Line) Line = Widget::Create<TEWLabel>(Host);
            if (!Line || !To->childrenList) return false;
            Line->fontStyle = LineFont;
            Line->textColor = Color(255, 200, 200, 200);
            Line->shadowColor = Color(0xAF, 0, 0, 0);
            Line->textAlignment = 3;
            Line->isInteractable = false;
            Line->SetText(LineText);
            Line->rect = {};
            Line->parent = To;
            To->childrenList->push_back(Line);
            Hint = To;
            return true;
        }
    }

    void Startup(const ModHost* ModHost) {
        Host = ModHost;
        Enabled = GetPrivateProfileIntW(L"Search", L"Shortcut", 1, SettingsPath().c_str()) != 0;
    }

    void Shutdown() {
        if (Hint && Line && Line->isVisible && Owner == Hint) Hint->rect.bottom = static_cast<int16_t>(Hint->rect.bottom - LineHeight);
        Detach(Line);
        Line = nullptr;
        Hint = nullptr;
        Hovered = 0;
        Host = nullptr;
    }

    void EarlyTick(TLBSWidget* Root) {
        Hovered = 0;
        if (!Host) return;
        uintptr_t Item = 0;
        TLBSWidget* Found = Enabled ? FindHint(Root, Item) : nullptr;
        if (!Found) {
            Show(Line, false);
            return;
        }
        if (Found != Hint && !AttachLine(Found)) return;

        Hovered = Item;

        Show(Line, true);
        Lay(Found, Root);
    }

    uintptr_t HoveredItem() {
        return Hovered;
    }

    bool* EnabledFlag() {
        return &Enabled;
    }

    void SaveEnabled() {
        WritePrivateProfileStringW(L"Search", L"Shortcut", Enabled ? L"1" : L"0", SettingsPath().c_str());
    }
}
