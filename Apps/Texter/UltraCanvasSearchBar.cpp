// Apps/Texter/UltraCanvasSearchBar.cpp
// Inline search and replace bar implementation
// Version: 1.5.0 - the bar's texts go through Tr
// Version: 1.4.1 - the settings and history menus open anchored to their buttons:
//                  above them when the bar is at the foot of the window
// Version: 1.4.0
// Last Modified: 2026-10-10
// Author: UltraCanvas Framework

#include "UltraCanvasSearchBar.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <string>
#include <algorithm>

namespace UltraCanvas {

// ── LAYOUT GEOMETRY ──────────────────────────────────────────────────────────
//
//  FIND mode  (height = RowHeight):
//  ┌────────────────────────────────────────────────────────────────────────┐
//  │ 🔍  [  search text ≤400  ]  3 / 12  ↓  ↑  ⤒  ⚙            ✕       │
//  └────────────────────────────────────────────────────────────────────────┘
//
//  REPLACE mode  (height = RowHeight*2 + 2):
//  ┌────────────────────────────────────────────────────────────────────────┐
//  │ 🔍  [  search text ≤400  ]  3 / 12  ↓  ↑  ⤒  ⚙            ✕       │
//  ├╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌┤
//  │ ↺  [  replace text ≤400 ]  [Replace]  [Replace all]                 │
//  └────────────────────────────────────────────────────────────────────────┘
//
//  Left group: icon + input (≤400) + countLabel + buttons — left-aligned
//  Right group: ✕ close button only — right-aligned
//  ⚙ opens popup menu with: ☑ Case sensitive / ☑ Whole words

    UltraCanvasSearchBar::UltraCanvasSearchBar(const std::string& id)
            : UltraCanvasContainer(id)
    {
    }

    bool UltraCanvasSearchBar::IsLiveSearchText(const std::string& text) {
        return utf8_length(text) >= MinLiveSearchChars;
    }

    int UltraCanvasSearchBar::GetBarHeight() const {
        return (mode == SearchBarMode::Replace)
               ? (RowHeight * 2 + 2)
               : RowHeight;
    }

    void UltraCanvasSearchBar::Initialize() {
        SetBackgroundColor(Color(245, 245, 245, 255));

        // Disable container scrollbars — this is a fixed-height bar.
        ContainerStyle cs;
        cs.autoShowScrollbars = false;
        cs.forceShowVerticalScrollbar   = false;
        cs.forceShowHorizontalScrollbar = false;
        SetContainerStyle(cs);

        // The bar is a flex column of rows (find row, and an optional replace row).
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        // Find row: a flex row of controls (built at origin 0,0 so they stay in-flow).
        findRow = std::make_shared<UltraCanvasContainer>("FindRow");
        findRow->SetContainerStyle(cs);
        findRow->SetBackgroundColor(Color(0, 0, 0, 0));
        findRow->layout.SetFlexRow().SetFlexGap(HSpacing)
                .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        findRow->size.height = CSSLayout::Dimension::Px(RowHeight);
        findRow->boxConstraints->minWidth = CSSLayout::Dimension::Px(400);
        findRow->layoutItem.SetFlexOrder(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        SetMargin(0,5,0,5);

        BuildFindRow(0, GetWidth());
        AddChild(findRow);

        BuildSettingsMenu();
        WireCallbacks();

        SetVisible(false); // hidden until Ctrl+F / Ctrl+H
    }

    // ── SetBounds override — flex engine repositions children ─────────────

    void UltraCanvasSearchBar::SetBounds(const Rect2Df& bounds) {
        UltraCanvasContainer::SetBounds(bounds);
    }

    // ── Compute shared input width for both rows (legacy, unused) ─────────

    int UltraCanvasSearchBar::ComputeInputWidth() const {
        return std::max(80, static_cast<int>(GetWidth() * 0.4f));
    }

    // ── UpdateSearchbarLayout — now a no-op: layout is driven by the CSS flex engine ─────

    void UltraCanvasSearchBar::UpdateSearchbarLayout() {
        // Intentionally empty. The find/replace rows are flex containers; the engine
        // positions their children. Kept as a stub to avoid touching all call sites.
    }

    // ── FIND ROW ─────────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::BuildFindRow(int /*y*/, int /*w*/) {
        const int inputH = RowHeight - RowPadding * 2;
        auto fixed = [](const std::shared_ptr<UltraCanvasUIElement>& e) {
            e->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
        };

        // Search icon button
        searchIconButton = std::make_shared<UltraCanvasButton>("SearchIconBtn", 0, 0, SearchIconW, inputH);
        searchIconButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/search.svg"));
        searchIconButton->SetText("");
        searchIconButton->SetIconSize(14, 14);
        searchIconButton->SetPadding(4,4,4,4);
        searchIconButton->SetAcceptsFocus(false);
        searchIconButton->SetTooltip(Tr("Search History"));
        searchIconButton->onClick = [this]() { ShowHistoryMenu(false); };
        fixed(searchIconButton);
        findRow->AddChild(searchIconButton);

        // Search input — takes ~40% of the bar width.
        searchInput = std::make_shared<UltraCanvasTextInput>("SearchInput", 0, 0, 0, inputH);
        searchInput->SetPlaceholder(Tr("Find..."));
        searchInput->SetShowValidationState(false);
        searchInput->SetFontSize(11);
        searchInput->SetShowClearButton(true);
        searchInput->layoutItem.SetFlexBasis(CSSLayout::Dimension::Pct(40))
                .SetFlexGrow(0).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Center);
        findRow->AddChild(searchInput);

        // Match count label — right after input
        countLabel = std::make_shared<UltraCanvasLabel>("CountLabel");
        countLabel->size.width = CSSLayout::Dimension::Px(CountLabelW);
        countLabel->SetText("");
        countLabel->SetFontSize(11);
        countLabel->SetTextColor(Color(120, 120, 120, 255));
        countLabel->SetAlignment(TextAlignment::Left);
        fixed(countLabel);
        findRow->AddChild(countLabel);

        // Nav + settings buttons
        firstMatchButton = std::make_shared<UltraCanvasButton>("FirstMatchBtn", 0, 0, IconBtnSize, IconBtnSize);
        firstMatchButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/arrow-up-to-bar.svg")); // ⤒
        firstMatchButton->SetIconSize(18,18);
        firstMatchButton->SetPadding(4,4,4,4);
        firstMatchButton->SetTooltip(Tr("Go to First Match"));
        firstMatchButton->SetAcceptsFocus(false);
        fixed(firstMatchButton);
        findRow->AddChild(firstMatchButton);

        nextButton = std::make_shared<UltraCanvasButton>("NextBtn", 0, 0, IconBtnSize, IconBtnSize);
        nextButton->SetText(""); // ↓
        nextButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/arrow-down.svg"));
        nextButton->SetIconSize(18,18);
        nextButton->SetPadding(4,4,4,4);
        nextButton->SetTooltip(Tr("Find Next (Enter)"));
        nextButton->SetAcceptsFocus(false);
        fixed(nextButton);
        findRow->AddChild(nextButton);

        prevButton = std::make_shared<UltraCanvasButton>("PrevBtn", 0, 0, IconBtnSize, IconBtnSize);
        prevButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/arrow-up.svg"));
        prevButton->SetIconSize(18,18);
        prevButton->SetPadding(4,4,4,4);
        prevButton->SetTooltip(Tr("Find Previous (Shift+Enter)"));
        prevButton->SetAcceptsFocus(false);
        fixed(prevButton);
        findRow->AddChild(prevButton);

        settingsButton = std::make_shared<UltraCanvasButton>("SettingsBtn", 0, 0, IconBtnSize, IconBtnSize);
        settingsButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/settings-sliders.svg"));
        settingsButton->SetIconSize(18,18);
        settingsButton->SetPadding(4,4,4,4);
        settingsButton->SetTooltip(Tr("Search Options"));
        settingsButton->SetAcceptsFocus(false);
        fixed(settingsButton);
        findRow->AddChild(settingsButton);

        // Flexible gap pushes the close button to the right edge.
        findSpacer = std::make_shared<UltraCanvasContainer>("FindSpacer", 0, 0, 0, 0);
        { ContainerStyle scs; scs.autoShowScrollbars = false; findSpacer->SetContainerStyle(scs); }
        findSpacer->SetBackgroundColor(Color(0, 0, 0, 0));
        findSpacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        findRow->AddChild(findSpacer);

        // Close button — right-aligned (after the spacer)
        closeButton = std::make_shared<UltraCanvasButton>("CloseBtn", 0, 0, IconBtnSize, IconBtnSize);
        closeButton->SetText("\xe2\x9c\x95"); // ✕
        closeButton->SetFontSize(11);
        closeButton->SetTooltip(Tr("Close (Escape)"));
        closeButton->SetAcceptsFocus(false);
        fixed(closeButton);
        findRow->AddChild(closeButton);
    }

    // ── SETTINGS MENU ────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::BuildSettingsMenu() {
        settingsMenu = std::make_shared<UltraCanvasMenu>("SearchSettingsMenu", 0, 0, 200, 100);
        settingsMenu->SetMenuType(MenuType::PopupMenu);

        settingsMenu->AddItem(MenuItemData::Header(Tr("Options")));
        settingsMenu->AddItem(MenuItemData::Separator());
        settingsMenu->AddItem(MenuItemData::Checkbox(Tr("Case sensitive"), caseSensitive, [this](bool checked) {
            caseSensitive = checked;
            if (IsLiveSearchText(searchText)) {
                if (onIncrementalFind) onIncrementalFind(searchText, caseSensitive, wholeWord);
                else if (onFindNext)   onFindNext(searchText, caseSensitive, wholeWord);
            }
        }));

        settingsMenu->AddItem(MenuItemData::Checkbox(Tr("Whole words"), wholeWord, [this](bool checked) {
            wholeWord = checked;
            if (IsLiveSearchText(searchText)) {
                if (onIncrementalFind) onIncrementalFind(searchText, caseSensitive, wholeWord);
                else if (onFindNext)   onFindNext(searchText, caseSensitive, wholeWord);
            }
        }));
    }

    // ── REPLACE ROW ──────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::BuildReplaceRow(int /*y*/, int /*w*/) {
        const int inputH = RowHeight - RowPadding * 2;

        replaceRow = std::make_shared<UltraCanvasContainer>("ReplaceRow", 0, 0, GetWidth(), RowHeight);
        ContainerStyle cs;
        cs.autoShowScrollbars = false;
        replaceRow->SetContainerStyle(cs);
        replaceRow->SetBackgroundColor(Color(0, 0, 0, 0)); // transparent
        replaceRow->layout.SetFlexRow().SetFlexGap(HSpacing)
                .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        replaceRow->size.height = CSSLayout::Dimension::Px(RowHeight);
        replaceRow->layoutItem.SetFlexOrder(1).SetFlexShrink(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        auto fixed = [](const std::shared_ptr<UltraCanvasUIElement>& e) {
            e->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
        };

        // Replace icon button
        replaceIconButton = std::make_shared<UltraCanvasButton>("ReplaceIconBtn", 0, 0, SearchIconW, inputH);
        replaceIconButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/texter/replace.svg"));
        replaceIconButton->SetText("");
        replaceIconButton->SetIconSize(14, 14);
        replaceIconButton->SetPadding(4,4,4,4);
        replaceIconButton->SetAcceptsFocus(false);
        replaceIconButton->SetTooltip(Tr("Replace History"));
        replaceIconButton->onClick = [this]() { ShowHistoryMenu(true); };
        fixed(replaceIconButton);
        replaceRow->AddChild(replaceIconButton);

        // Replace input — same 40% width as the search input (aligns the two inputs).
        replaceInput = std::make_shared<UltraCanvasTextInput>("ReplaceInput", 0, 0, 0, inputH);
        replaceInput->SetPlaceholder(Tr("Replace..."));
        replaceInput->SetShowValidationState(false);
        replaceInput->SetFontSize(11);
        replaceInput->SetShowClearButton(true);
        replaceInput->layoutItem.SetFlexBasis(CSSLayout::Dimension::Pct(40))
                .SetFlexGrow(0).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Center);
        replaceRow->AddChild(replaceInput);

        // Left-aligned replace buttons (after input)
        replaceButton = std::make_shared<UltraCanvasButton>("ReplaceBtn", 0, 0, ReplaceBtnW, IconBtnSize);
        replaceButton->SetText(Tr("Replace"));
        replaceButton->SetFontSize(11);
        replaceButton->SetAcceptsFocus(false);
        fixed(replaceButton);
        replaceRow->AddChild(replaceButton);

        replaceAllButton = std::make_shared<UltraCanvasButton>("ReplaceAllBtn", 0, 0, ReplaceBtnW, IconBtnSize);
        replaceAllButton->SetText(Tr("Replace all"));
        replaceAllButton->SetFontSize(11);
        replaceAllButton->SetAcceptsFocus(false);
        fixed(replaceAllButton);
        replaceRow->AddChild(replaceAllButton);

        // Flexible trailing gap so the buttons stay left-aligned after the input.
        replaceSpacer = std::make_shared<UltraCanvasContainer>("ReplaceSpacer", 0, 0, 0, 0);
        { ContainerStyle scs; scs.autoShowScrollbars = false; replaceSpacer->SetContainerStyle(scs); }
        replaceSpacer->SetBackgroundColor(Color(0, 0, 0, 0));
        replaceSpacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        replaceRow->AddChild(replaceSpacer);

        replaceRow->SetVisible(false);
        AddChild(replaceRow);
    }


    // ── WIRE CALLBACKS ────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::WireCallbacks() {
        // Search input text changed
        searchInput->onTextChanged = [this](const std::string& text) {
            searchText = text;
            bool hasText = !text.empty();
            if (nextButton)       nextButton->SetDisabled(!hasText);
            if (prevButton)       prevButton->SetDisabled(!hasText);
            if (firstMatchButton) firstMatchButton->SetDisabled(!hasText);
            if (!IsLiveSearchText(text)) ClearMatchCount();
            if (onSearchTextChanged) onSearchTextChanged(text);
            // Live search as user types — anchor to the caret, do NOT advance.
            // Not before MinLiveSearchChars: the host clears the highlights instead.
            if (IsLiveSearchText(text)) {
                if (onIncrementalFind) onIncrementalFind(searchText, caseSensitive, wholeWord);
                else if (onFindNext)   onFindNext(searchText, caseSensitive, wholeWord);
            }
        };

        // Enter key in search input → find next
        searchInput->onEnterPressed = [this](const std::string& text) {
            if (!text.empty() && onFindNext) {
                AddToHistory(searchHistory, text);
                onFindNext(text, caseSensitive, wholeWord);
                return true;
            }
            return false;
        };

        // Search input regained focus → let the host re-anchor incremental search
        // at the caret's current position (e.g. after the user clicked into the text).
        searchInput->onFocusGained = [this]() {
            if (onSearchInputFocused) onSearchInputFocused();
        };

        // Replace input text changed
        if (replaceInput) {
            replaceInput->onTextChanged = [this](const std::string& text) {
                replaceText = text;
            };
        }

        // ↓ Next
        nextButton->onClick = [this]() {
            if (!searchText.empty() && onFindNext) {
                AddToHistory(searchHistory, searchText);
                onFindNext(searchText, caseSensitive, wholeWord);
            }
        };

        // ↑ Previous
        prevButton->onClick = [this]() {
            if (!searchText.empty() && onFindPrevious) {
                AddToHistory(searchHistory, searchText);
                onFindPrevious(searchText, caseSensitive, wholeWord);
            }
        };

        // ⤒ Go to First Match
        firstMatchButton->onClick = [this]() {
            if (!searchText.empty() && onFindFirst) {
                AddToHistory(searchHistory, searchText);
                onFindFirst(searchText, caseSensitive, wholeWord);
            }
        };

        // ⚙ Settings — show popup menu
        settingsButton->onClick = [this]() {
            auto* win = GetWindow();
            if (!win || !settingsMenu) return;
            settingsMenu->OpenMenuAnchored(settingsButton->GetBoundsInWindow(), *win,
                                           PopupElementSettings(), 1);
        };

        // ✕ Close
        closeButton->onClick = [this]() {
            SetVisible(false);
            if (onClose) onClose();
        };

        // [Replace]
        if (replaceButton) {
            replaceButton->onClick = [this]() {
                if (!searchText.empty() && onReplace) {
                    AddToHistory(searchHistory, searchText);
                    if (!replaceText.empty()) AddToHistory(replaceHistory, replaceText);
                    onReplace(searchText, replaceText, caseSensitive, wholeWord);
                }
            };
        }

        // [Replace all]
        if (replaceAllButton) {
            replaceAllButton->onClick = [this]() {
                if (!searchText.empty() && onReplaceAll) {
                    AddToHistory(searchHistory, searchText);
                    if (!replaceText.empty()) AddToHistory(replaceHistory, replaceText);
                    onReplaceAll(searchText, replaceText, caseSensitive, wholeWord);
                }
            };
        }

        // Disable nav buttons initially
        if (nextButton)       nextButton->SetDisabled(true);
        if (prevButton)       prevButton->SetDisabled(true);
        if (firstMatchButton) firstMatchButton->SetDisabled(true);
    }

    // ── MODE ─────────────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::SetMode(SearchBarMode newMode) {
        if (mode == newMode) return;
        mode = newMode;

        if (mode == SearchBarMode::Replace) {
            // Build replace row if not yet created
            if (!replaceRow) {
                BuildReplaceRow(RowHeight + 2, GetWidth());

                // Wire replace callbacks now
                if (replaceInput) {
                    replaceInput->onTextChanged = [this](const std::string& text) {
                        replaceText = text;
                    };
                }
                if (replaceButton) {
                    replaceButton->onClick = [this]() {
                        if (!searchText.empty() && onReplace) {
                            AddToHistory(searchHistory, searchText);
                            if (!replaceText.empty()) AddToHistory(replaceHistory, replaceText);
                            onReplace(searchText, replaceText, caseSensitive, wholeWord);
                        }
                    };
                }
                if (replaceAllButton) {
                    replaceAllButton->onClick = [this]() {
                        if (!searchText.empty() && onReplaceAll) {
                            AddToHistory(searchHistory, searchText);
                            if (!replaceText.empty()) AddToHistory(replaceHistory, replaceText);
                            onReplaceAll(searchText, replaceText, caseSensitive, wholeWord);
                        }
                    };
                }
            }
            replaceRow->SetVisible(true);
            replaceRow->layout.display = CSSLayout::DisplayType::Flex;
            SetElementSize(Size2Df(GetWidth(), GetBarHeight()));
        } else {
            if (replaceRow) {
                replaceRow->SetVisible(false);
                replaceRow->layout.display = CSSLayout::DisplayType::NoDisplay;
            }
            SetElementSize(Size2Df(GetWidth(), GetBarHeight()));
        }

        InvalidateLayout();
        RequestRedraw();
    }

    // ── STATUS ───────────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::UpdateMatchCount(int currentIndex, int totalMatches) {
        if (!countLabel) return;

        if (totalMatches < 0) {
            countLabel->SetText("...");
            countLabel->SetTextColor(Color(120, 120, 120, 255));
            return;
        }

        if (totalMatches == 0) {
            countLabel->SetText("\u26A0 ...");
            countLabel->SetTextColor(Color(200, 60, 60, 255));
            countLabel->SetTooltip(Tr("No matches found"));
        } else if (currentIndex > 0) {
            countLabel->SetText(std::to_string(currentIndex) + " / " + std::to_string(totalMatches));
            countLabel->SetTextColor(Color(60, 150, 60, 255));
        } else {
            countLabel->SetText(TrN("{n} match", "{n} matches", totalMatches));
            countLabel->SetTextColor(Color(60, 150, 60, 255));
        }
    }

    void UltraCanvasSearchBar::ClearMatchCount() {
        if (!countLabel) return;
        countLabel->SetText("");
        countLabel->SetTooltip("");
    }

    // ── CONTENT SETTERS ───────────────────────────────────────────────────────

    void UltraCanvasSearchBar::SetSearchText(const std::string& text) {
        searchText = text;
        if (searchInput) searchInput->SetText(text);
    }

    void UltraCanvasSearchBar::SetReplaceText(const std::string& text) {
        replaceText = text;
        if (replaceInput) replaceInput->SetText(text);
    }

    void UltraCanvasSearchBar::SetCaseSensitive(bool v) {
        caseSensitive = v;
    }

    void UltraCanvasSearchBar::SetWholeWord(bool v) {
        wholeWord = v;
    }

    void UltraCanvasSearchBar::FocusSearchInput() {
        if (searchInput) {
            searchInput->SetFocus(true);
            searchInput->SelectAll();
        }
    }

    // ── THEME ─────────────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::ApplyDarkTheme() {
        SetBackgroundColor(Color(40, 40, 40, 255));

        auto applyInputDark = [](std::shared_ptr<UltraCanvasTextInput> inp) {
            if (!inp) return;
            TextInputStyle s = inp->GetStyle();
            s.backgroundColor = Color(55, 55, 55, 255);
            s.textColor       = Color(210, 210, 210, 255);
            s.borderColor     = Color(70, 70, 70, 255);
            inp->SetStyle(s);
        };
        applyInputDark(searchInput);
        applyInputDark(replaceInput);

        if (countLabel) countLabel->SetTextColor(Color(160, 160, 160, 255));

        auto applyBtnDark = [](std::shared_ptr<UltraCanvasButton> btn) {
            if (!btn) return;
            ButtonStyle s = btn->GetStyle();
            s.normalColor = Color(40, 40, 40, 255);
            s.hoverColor  = Color(60, 60, 60, 255);
            s.normalTextColor   = Color(200, 200, 200, 255);
            btn->SetStyle(s);
        };
        applyBtnDark(searchIconButton);
        applyBtnDark(nextButton);
        applyBtnDark(prevButton);
        applyBtnDark(firstMatchButton);
        applyBtnDark(settingsButton);
        applyBtnDark(closeButton);
        applyBtnDark(replaceIconButton);
        applyBtnDark(replaceButton);
        applyBtnDark(replaceAllButton);

        if (replaceRow) replaceRow->SetBackgroundColor(Color(36, 36, 36, 255));
        RequestRedraw();
    }

    void UltraCanvasSearchBar::ApplyLightTheme() {
        SetBackgroundColor(Color(245, 245, 245, 255));

        auto applyInputLight = [](std::shared_ptr<UltraCanvasTextInput> inp) {
            if (!inp) return;
            TextInputStyle s = inp->GetStyle();
            s.backgroundColor = Color(255, 255, 255, 255);
            s.textColor       = Color(30, 30, 30, 255);
            s.borderColor     = Color(200, 200, 200, 255);
            inp->SetStyle(s);
        };
        applyInputLight(searchInput);
        applyInputLight(replaceInput);

        if (countLabel) countLabel->SetTextColor(Color(120, 120, 120, 255));

        auto applyBtnLight = [](std::shared_ptr<UltraCanvasButton> btn) {
            if (!btn) return;
            ButtonStyle s = btn->GetStyle();
            s.normalColor = Color(245, 245, 245, 255);
            s.hoverColor  = Color(225, 225, 225, 255);
            s.normalTextColor   = Color(60, 60, 60, 255);
            btn->SetStyle(s);
        };
        applyBtnLight(searchIconButton);
        applyBtnLight(nextButton);
        applyBtnLight(prevButton);
        applyBtnLight(firstMatchButton);
        applyBtnLight(settingsButton);
        applyBtnLight(closeButton);
        applyBtnLight(replaceIconButton);
        applyBtnLight(replaceButton);
        applyBtnLight(replaceAllButton);

        if (replaceRow) replaceRow->SetBackgroundColor(Color(238, 238, 238, 255));
        RequestRedraw();
    }

    // ── HISTORY ──────────────────────────────────────────────────────────────

    void UltraCanvasSearchBar::ShowHistoryMenu(bool isReplace) {
        auto& history = isReplace ? replaceHistory : searchHistory;
        if (history.empty()) return;

        auto* win = GetWindow();
        if (!win) return;

        auto& menu = isReplace ? replaceHistoryMenu : searchHistoryMenu;
        if (!menu) {
            menu = std::make_shared<UltraCanvasMenu>(
                isReplace ? "ReplaceHistoryMenu" : "SearchHistoryMenu",
                0, 0, 300, 100);
            menu->SetMenuType(MenuType::PopupMenu);
        }
        menu->Clear();

        for (const auto& item : history) {
            menu->AddItem(MenuItemData::Action(item, [this, item, isReplace]() {
                if (isReplace) {
                    SetReplaceText(item);
                } else {
                    SetSearchText(item);
                    if (onSearchTextChanged) onSearchTextChanged(item);
                    if (onIncrementalFind) onIncrementalFind(item, caseSensitive, wholeWord);
                    else if (onFindNext)   onFindNext(item, caseSensitive, wholeWord);
                }
            }));
        }

        auto icon = isReplace ? replaceIconButton : searchIconButton;
        if (!icon) return;

        //win->AddChild(menu);
        menu->OpenMenuAnchored(icon->GetBoundsInWindow(), *win, PopupElementSettings(), 1);
    }

    void UltraCanvasSearchBar::AddToHistory(std::vector<std::string>& history, const std::string& text) {
        if (text.empty()) return;
        history.erase(std::remove(history.begin(), history.end(), text), history.end());
        history.insert(history.begin(), text);
        if (static_cast<int>(history.size()) > maxHistoryItems) {
            history.resize(maxHistoryItems);
        }
        if (onHistoryChanged) onHistoryChanged();
    }
    
    bool UltraCanvasSearchBar::OnEvent(const UCEvent& event) {
        if (event.type == UCEventType::KeyDown && !event.ctrl && !event.alt && !event.meta) {
            if (event.virtualKey == UCKeys::Tab) {
                // Local Tab focus cycling: search ↔ replace (only in Replace mode)
                if (mode == SearchBarMode::Replace && searchInput && replaceInput) {
                    if (searchInput->IsFocused()) {
                        replaceInput->SetFocus(true);
                    } else if (replaceInput->IsFocused()) {
                        searchInput->SetFocus(true);
                    }
                }
                return true;  // Always consume Tab to prevent window-level focus cycling
            }

            if (event.virtualKey == UCKeys::Escape) {
                SetVisible(false);
                if (onClose) onClose();
                return true;
            }
        }

        return UltraCanvasContainer::OnEvent(event);
    }
} // namespace UltraCanvas
