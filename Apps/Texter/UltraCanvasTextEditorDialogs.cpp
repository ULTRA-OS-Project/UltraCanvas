// Apps/Texter/UltraCanvasTextEditorDialogs.cpp
// Implementation of custom dialogs for Find and Replace
// Version: 1.3.1 - Go to Line: the caption is as wide as its text
// Version: 1.3.0 - the dialogs' texts go through Tr / TrF
// Version: 1.2.0
// Last Modified: 2026-06-01
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"
#include "UltraCanvasSpacer.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraCanvasTextEditorDialogs.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>

namespace UltraCanvas {

// ===== FIND DIALOG IMPLEMENTATION =====

    UltraCanvasFindDialog::UltraCanvasFindDialog()
            : caseSensitive(false)
            , wholeWord(false)
    {
    }

    void UltraCanvasFindDialog::Initialize() {
        // Configure dialog window
        DialogConfig config;
        config.title = Tr("Find");
        config.width = 480;
        config.height = 210;
        config.resizable = false;
        config.buttons = DialogButtons::NoButtons; // We'll add custom buttons

        CreateDialog(config);
        BuildLayout();
        WireCallbacks();
    }

    void UltraCanvasFindDialog::BuildLayout() {
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        layout.SetFlexGap(12);
        SetPadding(16);

        // ===== CONTENT SECTION =====
        contentSection = std::make_shared<UltraCanvasContainer>("FindContent", 0, 0, 420, 100);
        contentSection->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        contentSection->layout.SetFlexGap(8);

        // Search input row — with history dropdown button
        auto searchRow = std::make_shared<UltraCanvasContainer>("SearchRow", 0, 0, 420, 30);
        searchRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        searchRow->layout.SetFlexGap(4);

        searchLabel = std::make_shared<UltraCanvasLabel>("SearchLabel", 0, 0, 80, 25);
        searchLabel->SetText(Tr("Find what:"));
        searchLabel->SetFontSize(11);

        searchInput = std::make_shared<UltraCanvasTextInput>("SearchInput", 0, 0, 290, 25);
        searchInput->SetPlaceholder(Tr("Enter search text..."));

        // *** FIX: Disable the validation checkmark icon ***
        searchInput->SetShowValidationState(false);

        // History dropdown button (small arrow button)
        auto historyButton = std::make_shared<UltraCanvasButton>("SearchHistoryBtn", 0, 0, 22, 25);
        historyButton->SetText("▼");
        historyButton->SetFontSize(8);
        historyButton->onClick = [this]() { ShowSearchHistory(); };

        searchRow->AddChild(searchLabel);
        searchRow->AddChild(searchInput);
        searchRow->AddChild(historyButton);

        contentSection->AddChild(searchRow);

        // Options row
        auto optionsRow = std::make_shared<UltraCanvasContainer>("OptionsRow", 0, 0, 420, 25);
        optionsRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        optionsRow->layout.SetFlexGap(20);

        caseSensitiveCheck = std::make_shared<UltraCanvasCheckbox>("CaseSensitive", 0, 0, 130, 20);
        caseSensitiveCheck->SetText(Tr("Case sensitive"));
        caseSensitiveCheck->SetFontSize(11);

        wholeWordCheck = std::make_shared<UltraCanvasCheckbox>("WholeWord", 0, 0, 130, 20);
        wholeWordCheck->SetText(Tr("Whole word"));
        wholeWordCheck->SetFontSize(11);

        optionsRow->AddChild(caseSensitiveCheck);
        optionsRow->AddChild(wholeWordCheck);

        contentSection->AddChild(optionsRow);

        // Status label (from previous change set)
        statusLabel = std::make_shared<UltraCanvasLabel>("FindStatus", 0, 0, 420, 20);
        statusLabel->SetText("");
        statusLabel->SetFontSize(11);
        statusLabel->SetTextColor(Color(100, 100, 100));
        statusLabel->SetAlignment(TextAlignment::Left);
        contentSection->AddChild(statusLabel);

        AddChild(contentSection);

        // ===== BUTTON SECTION =====
        // *** FIX: Use wider minimum button width for i18n ***
        const int buttonMinWidth = 120;  // Was 80-100, now 120 for German/Russian
        const int buttonHeight = 28;

        buttonSection = std::make_shared<UltraCanvasContainer>("ButtonSection", 0, 0, 420, 35);
        buttonSection->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        buttonSection->layout.SetFlexGap(8);

        buttonSection->AddStretchSpacer(1);

        findNextButton = std::make_shared<UltraCanvasButton>("FindNext", 0, 0, buttonMinWidth, buttonHeight);
        findNextButton->SetText(Tr("Find Next"));
        //findNextButton->SetMinWidth(buttonMinWidth);

        findPreviousButton = std::make_shared<UltraCanvasButton>("FindPrev", 0, 0, buttonMinWidth, buttonHeight);
        findPreviousButton->SetText(Tr("Find Previous"));
        //findPreviousButton->SetMinWidth(buttonMinWidth);

        closeButton = std::make_shared<UltraCanvasButton>("CloseBtn", 0, 0, 80, buttonHeight);
        closeButton->SetText(Tr("Close"));

        buttonSection->AddChild(findPreviousButton);
        buttonSection->AddChild(findNextButton);
        buttonSection->AddChild(closeButton);

        AddChild(buttonSection);

        // Create the history dropdown (hidden initially, positioned on demand)
        historyDropdown = std::make_shared<UltraCanvasDropdown>("SearchHistoryDropdown", 0, 0, 290, 24);
        historyDropdown->SetVisible(false);
        AddChild(historyDropdown);
    }

    void UltraCanvasFindDialog::AddToSearchHistory(const std::string& text) {
        if (text.empty()) return;

        // Remove duplicate if exists (move to top)
        auto it = std::find(searchHistory.begin(), searchHistory.end(), text);
        if (it != searchHistory.end()) {
            searchHistory.erase(it);
        }

        // Insert at front (most recent first)
        searchHistory.insert(searchHistory.begin(), text);

        // Trim to max size
        if (static_cast<int>(searchHistory.size()) > maxHistoryItems) {
            searchHistory.resize(maxHistoryItems);
        }
    }

    void UltraCanvasFindDialog::SetSearchHistory(const std::vector<std::string>& history) {
        searchHistory = history;
    }

    void UltraCanvasFindDialog::ShowSearchHistory() {
        if (searchHistory.empty() || !historyDropdown) return;

        // Populate dropdown with history items
        historyDropdown->ClearItems();
        for (const auto& item : searchHistory) {
            historyDropdown->AddItem(item);
        }

        // Position below the search input
        if (searchInput) {
            auto inputBounds = searchInput->GetBounds();
            historyDropdown->SetBounds(inputBounds);
        }

        // Wire selection callback
        historyDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            if (searchInput) {
                searchInput->SetText(item.text);
                searchText = item.text;
            }
            historyDropdown->SetVisible(false);
        };

        historyDropdown->onDropdownClosed = [this]() {
            historyDropdown->SetVisible(false);
        };

        historyDropdown->SetVisible(true);
        historyDropdown->OpenDropdown();
    }

    void UltraCanvasFindDialog::UpdateStatus(int currentIndex, int totalMatches) {
        if (!statusLabel) return;

        if (totalMatches == 0) {
            statusLabel->SetText(Tr("None found"));
            statusLabel->SetTextColor(Color(200, 50, 50));  // Red for error
        } else if (currentIndex > 0) {
            // Show "X / Y" format
            std::string status = std::to_string(currentIndex) + " / " + std::to_string(totalMatches);
            statusLabel->SetText(status);
            statusLabel->SetTextColor(Color(80, 80, 80));   // Normal gray
        } else {
            // Matches exist but no current match selected
            std::string status = TrN("{n} match", "{n} matches", totalMatches);
            statusLabel->SetText(status);
            statusLabel->SetTextColor(Color(80, 80, 80));
        }
    }

    void UltraCanvasFindDialog::WireCallbacks() {
        // Search input text change
        searchInput->onTextChanged = [this](const std::string& text) {
            searchText = text;
            bool hasText = !text.empty();
            findNextButton->SetDisabled(!hasText);
            findPreviousButton->SetDisabled(!hasText);

            // Clear status when search text changes
            if (!hasText && statusLabel) {
                statusLabel->SetText("");
            }
        };

        // Case sensitive checkbox
        caseSensitiveCheck->onStateChanged = [this](CheckedState oldState, CheckedState newState) {
            caseSensitive = (newState == CheckedState::Checked);
        };

        // Whole word checkbox
        wholeWordCheck->onStateChanged = [this](CheckedState oldState, CheckedState newState) {
            wholeWord = (newState == CheckedState::Checked);
        };

        // Find Next — adds to history
        findNextButton->onClick = [this]() {
            if (onFindNext && !searchText.empty()) {
                AddToSearchHistory(searchText);
                onFindNext(searchText, caseSensitive, wholeWord);
            }
        };

        // Find Previous — adds to history
        findPreviousButton->onClick = [this]() {
            if (onFindPrevious && !searchText.empty()) {
                AddToSearchHistory(searchText);
                onFindPrevious(searchText, caseSensitive, wholeWord);
            }
        };

        // Close button
        closeButton->onClick = [this]() {
            CloseDialog(DialogResult::Cancel);
        };

        // Initially disable buttons
        findNextButton->SetDisabled(true);
        findPreviousButton->SetDisabled(true);
    }

    void UltraCanvasFindDialog::SetSearchText(const std::string& text) {
        searchText = text;
        if (searchInput) {
            searchInput->SetText(text);
        }
    }

    void UltraCanvasFindDialog::SetCaseSensitive(bool sensitive) {
        caseSensitive = sensitive;
        if (caseSensitiveCheck) {
            caseSensitiveCheck->SetCheckState(sensitive ? CheckedState::Checked : CheckedState::Unchecked);
        }
    }

    void UltraCanvasFindDialog::SetWholeWord(bool whole) {
        wholeWord = whole;
        if (wholeWordCheck) {
            wholeWordCheck->SetCheckState(whole ? CheckedState::Checked : CheckedState::Unchecked);
        }
    }

    void UltraCanvasFindDialog::ShowModal(UltraCanvasWindowBase* parent) {
        // Call base class implementation
        UltraCanvasModalDialog::ShowModal(parent);
        
        // Set focus on search input after dialog is shown
        if (searchInput) {
            searchInput->SetFocus(true);
        }
    }

// ===== REPLACE DIALOG IMPLEMENTATION =====

    UltraCanvasReplaceDialog::UltraCanvasReplaceDialog()
            : caseSensitive(false)
            , wholeWord(false)
    {
    }

    void UltraCanvasReplaceDialog::Initialize() {
        // Configure dialog window
        DialogConfig config;
        config.title = Tr("Replace");
        config.width = 530;
        config.height = 260;
        config.resizable = false;
        config.buttons = DialogButtons::NoButtons;

        CreateDialog(config);
        BuildLayout();
        WireCallbacks();
    }

    void UltraCanvasReplaceDialog::BuildLayout() {
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        layout.SetFlexGap(12);
        SetPadding(16);

        // ===== CONTENT SECTION =====
        contentSection = std::make_shared<UltraCanvasContainer>("ReplaceContent", 0, 0, 470, 150);
        contentSection->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        contentSection->layout.SetFlexGap(8);

        // ----- Find input row with history button -----
        auto findRow = std::make_shared<UltraCanvasContainer>("FindRow", 0, 0, 470, 30);
        findRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        findRow->layout.SetFlexGap(4);

        findLabel = std::make_shared<UltraCanvasLabel>("FindLabel", 0, 0, 80, 25);
        findLabel->SetText(Tr("Find what:"));
        findLabel->SetFontSize(11);

        findInput = std::make_shared<UltraCanvasTextInput>("FindInput", 0, 0, 330, 25);
        findInput->SetPlaceholder(Tr("Enter search text..."));

        // *** FIX: Disable the validation checkmark icon ***
        findInput->SetShowValidationState(false);

        // History dropdown button
        auto findHistoryBtn = std::make_shared<UltraCanvasButton>("FindHistoryBtn", 0, 0, 22, 25);
        findHistoryBtn->SetText("▼");
        findHistoryBtn->SetFontSize(8);
        findHistoryBtn->onClick = [this]() { ShowFindHistory(); };

        findRow->AddChild(findLabel);
        findRow->AddChild(findInput);
        findRow->AddChild(findHistoryBtn);

        contentSection->AddChild(findRow);

        // ----- Replace input row with history button -----
        auto replaceRow = std::make_shared<UltraCanvasContainer>("ReplaceRow", 0, 0, 470, 30);
        replaceRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        replaceRow->layout.SetFlexGap(4);

        replaceLabel = std::make_shared<UltraCanvasLabel>("ReplaceLabel", 0, 0, 80, 25);
        replaceLabel->SetText(Tr("Replace:"));
        replaceLabel->SetFontSize(11);

        replaceInput = std::make_shared<UltraCanvasTextInput>("ReplaceInput", 0, 0, 330, 25);
        replaceInput->SetPlaceholder(Tr("Enter replacement text..."));

        // *** FIX: Disable the validation checkmark icon ***
        replaceInput->SetShowValidationState(false);

        // History dropdown button
        auto replaceHistoryBtn = std::make_shared<UltraCanvasButton>("ReplaceHistoryBtn", 0, 0, 22, 25);
        replaceHistoryBtn->SetText("▼");
        replaceHistoryBtn->SetFontSize(8);
        replaceHistoryBtn->onClick = [this]() { ShowReplaceHistory(); };

        replaceRow->AddChild(replaceLabel);
        replaceRow->AddChild(replaceInput);
        replaceRow->AddChild(replaceHistoryBtn);

        contentSection->AddChild(replaceRow);

        // ----- Options row -----
        auto optionsRow = std::make_shared<UltraCanvasContainer>("OptionsRow", 0, 0, 470, 25);
        optionsRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        optionsRow->layout.SetFlexGap(20);

        caseSensitiveCheck = std::make_shared<UltraCanvasCheckbox>("CaseSensitive", 0, 0, 130, 20);
        caseSensitiveCheck->SetText(Tr("Case sensitive"));
        caseSensitiveCheck->SetFontSize(11);

        wholeWordCheck = std::make_shared<UltraCanvasCheckbox>("WholeWord", 0, 0, 130, 20);
        wholeWordCheck->SetText(Tr("Whole word"));
        wholeWordCheck->SetFontSize(11);

        optionsRow->AddChild(caseSensitiveCheck);
        optionsRow->AddChild(wholeWordCheck);

        contentSection->AddChild(optionsRow);

        // ----- Status label -----
        statusLabel = std::make_shared<UltraCanvasLabel>("ReplaceStatus", 0, 0, 470, 20);
        statusLabel->SetText("");
        statusLabel->SetFontSize(11);
        statusLabel->SetTextColor(Color(100, 100, 100));
        statusLabel->SetAlignment(TextAlignment::Left);
        contentSection->AddChild(statusLabel);

        AddChild(contentSection);

        // ===== BUTTON SECTION =====
        // *** FIX: Use wider buttons for German/Russian translations ***
        const int buttonMinWidth = 120;  // Fits "Nächstes suchen", "Alle ersetzen", "Заменить все"
        const int buttonHeight = 28;

        buttonSection = std::make_shared<UltraCanvasContainer>("ButtonSection", 0, 0, 490, 35);
        buttonSection->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        buttonSection->layout.SetFlexGap(8);

        buttonSection->AddStretchSpacer(1);

        findNextButton = std::make_shared<UltraCanvasButton>("FindNext", 0, 0, buttonMinWidth, buttonHeight);
        findNextButton->SetText(Tr("Find Next"));
        //findNextButton->SetMinWidth(buttonMinWidth);

        replaceButton = std::make_shared<UltraCanvasButton>("Replace", 0, 0, buttonMinWidth, buttonHeight);
        replaceButton->SetText(Tr("Replace"));
        //replaceButton->SetMinWidth(buttonMinWidth);

        replaceAllButton = std::make_shared<UltraCanvasButton>("ReplaceAll", 0, 0, buttonMinWidth, buttonHeight);
        replaceAllButton->SetText(Tr("Replace All"));
        //replaceAllButton->SetMinWidth(buttonMinWidth);

        closeButton = std::make_shared<UltraCanvasButton>("CloseBtn", 0, 0, 80, buttonHeight);
        closeButton->SetText(Tr("Close"));

        buttonSection->AddChild(findNextButton);
        buttonSection->AddChild(replaceButton);
        buttonSection->AddChild(replaceAllButton);
        buttonSection->AddChild(closeButton);

        AddChild(buttonSection);

        // Create history dropdowns (hidden, positioned on demand)
        findHistoryDropdown = std::make_shared<UltraCanvasDropdown>("FindHistoryDrop", 0, 0, 330, 24);
        findHistoryDropdown->SetVisible(false);
        AddChild(findHistoryDropdown);

        replaceHistoryDropdown = std::make_shared<UltraCanvasDropdown>("ReplaceHistoryDrop", 0, 0, 330, 24);
        replaceHistoryDropdown->SetVisible(false);
        AddChild(replaceHistoryDropdown);
    }

    void UltraCanvasReplaceDialog::WireCallbacks() {
        // Find input text change
        findInput->onTextChanged = [this](const std::string& text) {
            findText = text;
            bool hasText = !text.empty();
            findNextButton->SetDisabled(!hasText);
            replaceButton->SetDisabled(!hasText);
            replaceAllButton->SetDisabled(!hasText);

            if (!hasText && statusLabel) {
                statusLabel->SetText("");
            }
        };

        // Replace input text change
        replaceInput->onTextChanged = [this](const std::string& text) {
            replaceText = text;
        };

        // Case sensitive checkbox
        caseSensitiveCheck->onStateChanged = [this](CheckedState oldState, CheckedState newState) {
            caseSensitive = (newState == CheckedState::Checked);
        };

        // Whole word checkbox
        wholeWordCheck->onStateChanged = [this](CheckedState oldState, CheckedState newState) {
            wholeWord = (newState == CheckedState::Checked);
        };

        // Find Next — adds to history
        findNextButton->onClick = [this]() {
            if (onFindNext && !findText.empty()) {
                AddToFindHistory(findText);
                onFindNext(findText, caseSensitive, wholeWord);
            }
        };

        // Replace — adds both to history
        replaceButton->onClick = [this]() {
            if (onReplace && !findText.empty()) {
                AddToFindHistory(findText);
                if (!replaceText.empty()) {
                    AddToReplaceHistory(replaceText);
                }
                onReplace(findText, replaceText, caseSensitive, wholeWord);
            }
        };

        // Replace All — adds both to history
        replaceAllButton->onClick = [this]() {
            if (onReplaceAll && !findText.empty()) {
                AddToFindHistory(findText);
                if (!replaceText.empty()) {
                    AddToReplaceHistory(replaceText);
                }
                onReplaceAll(findText, replaceText, caseSensitive, wholeWord);
            }
        };

        // Close
        closeButton->onClick = [this]() {
            CloseDialog(DialogResult::Cancel);
        };

        // Initially disable buttons
        findNextButton->SetDisabled(true);
        replaceButton->SetDisabled(true);
        replaceAllButton->SetDisabled(true);
    }

    void UltraCanvasReplaceDialog::AddToFindHistory(const std::string& text) {
        if (text.empty()) return;
        auto it = std::find(findHistory.begin(), findHistory.end(), text);
        if (it != findHistory.end()) {
            findHistory.erase(it);
        }
        findHistory.insert(findHistory.begin(), text);
        if (static_cast<int>(findHistory.size()) > maxHistoryItems) {
            findHistory.resize(maxHistoryItems);
        }
    }

    void UltraCanvasReplaceDialog::AddToReplaceHistory(const std::string& text) {
        if (text.empty()) return;
        auto it = std::find(replaceHistory.begin(), replaceHistory.end(), text);
        if (it != replaceHistory.end()) {
            replaceHistory.erase(it);
        }
        replaceHistory.insert(replaceHistory.begin(), text);
        if (static_cast<int>(replaceHistory.size()) > maxHistoryItems) {
            replaceHistory.resize(maxHistoryItems);
        }
    }

    void UltraCanvasReplaceDialog::SetFindHistory(const std::vector<std::string>& history) {
        findHistory = history;
    }

    void UltraCanvasReplaceDialog::SetReplaceHistory(const std::vector<std::string>& history) {
        replaceHistory = history;
    }

    void UltraCanvasReplaceDialog::ShowFindHistory() {
        if (findHistory.empty() || !findHistoryDropdown) return;

        findHistoryDropdown->ClearItems();
        for (const auto& item : findHistory) {
            findHistoryDropdown->AddItem(item);
        }

        if (findInput) {
            auto inputBounds = findInput->GetBounds();
            findHistoryDropdown->SetBounds(inputBounds);
        }

        findHistoryDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            if (findInput) {
                findInput->SetText(item.text);
                findText = item.text;
            }
            findHistoryDropdown->SetVisible(false);
        };

        findHistoryDropdown->onDropdownClosed = [this]() {
            findHistoryDropdown->SetVisible(false);
        };

        findHistoryDropdown->SetVisible(true);
        findHistoryDropdown->OpenDropdown();
    }

    void UltraCanvasReplaceDialog::ShowReplaceHistory() {
        if (replaceHistory.empty() || !replaceHistoryDropdown) return;

        replaceHistoryDropdown->ClearItems();
        for (const auto& item : replaceHistory) {
            replaceHistoryDropdown->AddItem(item);
        }

        if (replaceInput) {
            auto inputBounds = replaceInput->GetBounds();
            replaceHistoryDropdown->SetBounds(inputBounds);
        }

        replaceHistoryDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            if (replaceInput) {
                replaceInput->SetText(item.text);
                replaceText = item.text;
            }
            replaceHistoryDropdown->SetVisible(false);
        };

        replaceHistoryDropdown->onDropdownClosed = [this]() {
            replaceHistoryDropdown->SetVisible(false);
        };

        replaceHistoryDropdown->SetVisible(true);
        replaceHistoryDropdown->OpenDropdown();
    }

    void UltraCanvasReplaceDialog::UpdateStatus(int currentIndex, int totalMatches) {
        if (!statusLabel) return;

        if (totalMatches == 0) {
            statusLabel->SetText(Tr("None found"));
            statusLabel->SetTextColor(Color(200, 50, 50));
        } else if (currentIndex > 0) {
            std::string status = std::to_string(currentIndex) + " / " + std::to_string(totalMatches);
            statusLabel->SetText(status);
            statusLabel->SetTextColor(Color(80, 80, 80));
        } else {
            std::string status = TrN("{n} match", "{n} matches", totalMatches);
            statusLabel->SetText(status);
            statusLabel->SetTextColor(Color(80, 80, 80));
        }
    }

    void UltraCanvasReplaceDialog::SetFindText(const std::string& text) {
        findText = text;
        if (findInput) {
            findInput->SetText(text);
        }
    }

    void UltraCanvasReplaceDialog::SetReplaceText(const std::string& text) {
        replaceText = text;
        if (replaceInput) {
            replaceInput->SetText(text);
        }
    }

    void UltraCanvasReplaceDialog::SetCaseSensitive(bool sensitive) {
        caseSensitive = sensitive;
        if (caseSensitiveCheck) {
            caseSensitiveCheck->SetCheckState(sensitive ? CheckedState::Checked : CheckedState::Unchecked);
        }
    }

    void UltraCanvasReplaceDialog::SetWholeWord(bool whole) {
        wholeWord = whole;
        if (wholeWordCheck) {
            wholeWordCheck->SetCheckState(whole ? CheckedState::Checked : CheckedState::Unchecked);
        }
    }

    void UltraCanvasReplaceDialog::ShowModal(UltraCanvasWindowBase* parent) {
        // Call base class implementation
        UltraCanvasModalDialog::ShowModal(parent);
        
        // Set focus on find input after dialog is shown
        if (findInput) {
            findInput->SetFocus(true);
        }
    }

// ===== GO TO LINE DIALOG IMPLEMENTATION =====

    UltraCanvasGoToLineDialog::UltraCanvasGoToLineDialog()
            : lineNumber(1)
            , maxLine(1)
    {
    }

    void UltraCanvasGoToLineDialog::Initialize(int currentLine, int totalLines) {
        lineNumber = currentLine;
        maxLine = totalLines;

        // Configure dialog window
        DialogConfig config;
        config.title = Tr("Go to Line");
        config.width = 350;
        config.height = 140;
        config.resizable = false;
        config.dialogType = DialogType::Custom;
        //config.buttons = DialogButtons::NoButtons;

        CreateDialog(config);
        BuildLayout();
        WireCallbacks();
    }

    void UltraCanvasGoToLineDialog::BuildLayout() {
        // Create main vertical layout
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        layout.SetFlexGap(12);
        SetPadding(16);

        // ===== CONTENT SECTION =====
        contentSection = std::make_shared<UltraCanvasContainer>("GoToLineContent", 0, 0, 300, 50);
        contentSection->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        contentSection->layout.SetFlexGap(8);

        // Line input row
        auto lineRow = std::make_shared<UltraCanvasContainer>("LineRow", 0, 0, 300, 30);
        lineRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        lineRow->layout.SetFlexGap(8);

        lineLabel = std::make_shared<UltraCanvasLabel>("LineLabel", 0, 0, 100, 25);
        lineLabel->SetText(Tr("Line number:"));
        lineLabel->SetFontSize(11);
        // As wide as its text (100 px cut "Αριθμός γραμμής:" and nine other
        // translations); the field beside it takes what is left.
        lineLabel->size.width = CSSLayout::Dimension::Auto();
        lineLabel->layoutItem.SetFlexShrink(0.0f);
        // lineLabel->SetTextVerticalAlignment(TextVerticalAlignment::Middle);

        lineInput = std::make_shared<UltraCanvasTextInput>("LineInput", 0, 0, 180, 25);
        lineInput->SetInputType(TextInputType::Number);
        lineInput->SetPlaceholder("1");
        lineInput->SetText(std::to_string(lineNumber));

        lineRow->AddChild(lineLabel); lineLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
        lineRow->AddChild(lineInput); lineInput->layoutItem.SetFlexGrow(1);

        contentSection->AddChild(lineRow);

        AddChild(contentSection);

        // ===== BUTTON SECTION =====
        buttonSection = std::make_shared<UltraCanvasContainer>("ButtonSection", 0, 0, 300, 35);
        buttonSection->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        buttonSection->layout.SetFlexGap(10);

        buttonSection->AddStretchSpacer(1);

        goButton = std::make_shared<UltraCanvasButton>("GoBtn", 0, 0, 80, 28);
        goButton->SetText(Tr("Go"));

        cancelButton = std::make_shared<UltraCanvasButton>("CancelBtn", 0, 0, 80, 28);
        cancelButton->SetText(Tr("Cancel"));

        buttonSection->AddChild(goButton);
        buttonSection->AddChild(cancelButton);

        AddChild(buttonSection);
    }

    void UltraCanvasGoToLineDialog::WireCallbacks() {
        // Line input - update on change
        lineInput->onTextChanged = [this](const std::string& text) {
            try {
                int line = std::stoi(text);
                lineNumber = std::max(1, std::min(line, maxLine));
            } catch (...) {
                lineNumber = 1;
            }
        };

        // Go button
        goButton->onClick = [this]() {
            if (onGoToLine) {
                onGoToLine(lineNumber);
            }
            CloseDialog(DialogResult::OK);
        };

        // Cancel button
        cancelButton->onClick = [this]() {
            if (onCancel) {
                onCancel();
            }
            CloseDialog(DialogResult::Cancel);
        };

        // Enter key in line input triggers Go
        lineInput->onEnterPressed = [this](const std::string& text) {
            if (onGoToLine) {
                onGoToLine(lineNumber);
            }
            CloseDialog(DialogResult::OK);
            return true;
        };
    }

    void UltraCanvasGoToLineDialog::SetLineNumber(int line) {
        lineNumber = std::max(1, std::min(line, maxLine));
        if (lineInput) {
            lineInput->SetText(std::to_string(lineNumber));
        }
    }

    void UltraCanvasGoToLineDialog::ShowModal(UltraCanvasWindowBase* parent) {
        // Call base class implementation
        UltraCanvasModalDialog::ShowModal(parent);
        
        // Set focus on line input and select all text for easy replacement
        if (lineInput) {
            lineInput->SetFocus(true);
            lineInput->SelectAll();
        }
    }

// ===== FACTORY FUNCTIONS =====

    std::shared_ptr<UltraCanvasFindDialog> CreateFindDialog() {
        auto dialog = std::make_shared<UltraCanvasFindDialog>();
        dialog->Initialize();
        return dialog;
    }

    std::shared_ptr<UltraCanvasReplaceDialog> CreateReplaceDialog() {
        auto dialog = std::make_shared<UltraCanvasReplaceDialog>();
        dialog->Initialize();
        return dialog;
    }

    std::shared_ptr<UltraCanvasGoToLineDialog> CreateGoToLineDialog() {
        auto dialog = std::make_shared<UltraCanvasGoToLineDialog>();
        // Initialize() will be called with parameters
        return dialog;
    }

} // namespace UltraCanvas