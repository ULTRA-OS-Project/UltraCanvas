// Apps/Texter/UltraCanvasTextEditorDialogs.cpp
// Implementation of the text editor's Go to Line dialog
// Version: 1.4.0 - the Find and Replace dialogs are removed: the search bar
//                  (UltraCanvasSearchBar) took their place and nothing opened them
// Version: 1.3.1 - Go to Line: the caption is as wide as its text
// Version: 1.3.0 - the dialogs' texts go through Tr / TrF
// Version: 1.2.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"
#include "UltraCanvasSpacer.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraCanvasTextEditorDialogs.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>

namespace UltraCanvas {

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

    std::shared_ptr<UltraCanvasGoToLineDialog> CreateGoToLineDialog() {
        auto dialog = std::make_shared<UltraCanvasGoToLineDialog>();
        // Initialize() will be called with parameters
        return dialog;
    }

} // namespace UltraCanvas