// UltraCanvas/core/UltraCanvasGoToLineDialog.cpp
// The Go to Line dialog (UltraCanvasGoToLineDialog.h)
// Version: 1.0.0 - moved from Apps/Texter/UltraCanvasTextEditorDialogs.cpp;
//                  reads "line:column"; an unreadable answer keeps it open
// Last Modified: 2026-12-07
// Author: UltraCanvas Framework

#include "UltraCanvasGoToLineDialog.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSpacer.h"
#include "UltraCanvasTextInput.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <cctype>

namespace UltraCanvas {

    namespace {
        // Reads a run of digits at pos into value (at most 9 of them, so it
        // cannot overflow); false when there is none.
        bool ReadNumber(const std::string& s, size_t& pos, int& value) {
            size_t start = pos;
            long long v = 0;
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
                if (pos - start >= 9) return false;
                v = v * 10 + (s[pos] - '0');
                ++pos;
            }
            if (pos == start) return false;
            value = static_cast<int>(v);
            return true;
        }

        void SkipSpaces(const std::string& s, size_t& pos) {
            while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
        }
    } // namespace

    bool UltraCanvasGoToLineDialog::ParseLineColumn(const std::string& text, int& line, int& col) {
        size_t pos = 0;
        int l = 0, c = 0;
        SkipSpaces(text, pos);
        if (!ReadNumber(text, pos, l) || l < 1) return false;
        SkipSpaces(text, pos);
        if (pos < text.size()) {
            if (text[pos] == ':' || text[pos] == ',') {
                ++pos;
                SkipSpaces(text, pos);
            } else if (!std::isdigit(static_cast<unsigned char>(text[pos]))) {
                return false;
            }
            if (!ReadNumber(text, pos, c) || c < 1) return false;
            SkipSpaces(text, pos);
            if (pos != text.size()) return false;
        }
        line = l;
        col = c;
        return true;
    }

    UltraCanvasGoToLineDialog::UltraCanvasGoToLineDialog() = default;

    void UltraCanvasGoToLineDialog::Initialize(int currentLine, int totalLines, int currentColumn) {
        maxLine = std::max(1, totalLines);
        lineNumber = std::clamp(currentLine, 1, maxLine);
        acceptsColumn = currentColumn > 0;
        column = acceptsColumn ? currentColumn : 0;

        DialogConfig config;
        config.title = Tr("Go to Line");
        config.width = 350;
        config.height = 140;
        config.resizable = false;
        config.dialogType = DialogType::Custom;

        CreateDialog(config);
        BuildLayout();
        WireCallbacks();
    }

    void UltraCanvasGoToLineDialog::BuildLayout() {
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        layout.SetFlexGap(12);
        SetPadding(16);

        contentSection = std::make_shared<UltraCanvasContainer>("GoToLineContent", 0, 0, 300, 50);
        contentSection->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        contentSection->layout.SetFlexGap(8);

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

        lineInput = std::make_shared<UltraCanvasTextInput>("LineInput", 0, 0, 180, 25);
        // A number field would mark "27:5" as wrong.
        lineInput->SetInputType(acceptsColumn ? TextInputType::Text : TextInputType::Number);
        lineInput->SetPlaceholder(acceptsColumn ? "1:1" : "1");
        lineInput->SetText(acceptsColumn ? std::to_string(lineNumber) + ":" + std::to_string(column)
                                         : std::to_string(lineNumber));

        lineRow->AddChild(lineLabel);
        lineLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
        lineRow->AddChild(lineInput);
        lineInput->layoutItem.SetFlexGrow(1);

        contentSection->AddChild(lineRow);
        AddChild(contentSection);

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

    bool UltraCanvasGoToLineDialog::Accept() {
        int l = 0, c = 0;
        if (!lineInput || !ParseLineColumn(lineInput->GetText(), l, c) || (c > 0 && !acceptsColumn)) {
            // Not a line: leave the dialog up with the text ready to retype.
            if (lineInput) {
                lineInput->SetFocus(true);
                lineInput->SelectAll();
            }
            return false;
        }
        lineNumber = std::min(l, maxLine);
        column = c;
        if (onGoToLine) onGoToLine(lineNumber);
        if (onGoToLineColumn) onGoToLineColumn(lineNumber, column);
        CloseDialog(DialogResult::OK);
        return true;
    }

    void UltraCanvasGoToLineDialog::WireCallbacks() {
        goButton->onClick = [this]() { Accept(); };
        cancelButton->onClick = [this]() {
            if (onCancel) onCancel();
            CloseDialog(DialogResult::Cancel);
        };
        lineInput->onEnterPressed = [this](const std::string&) {
            Accept();
            return true;
        };
    }

    void UltraCanvasGoToLineDialog::SetLineNumber(int line) {
        lineNumber = std::clamp(line, 1, maxLine);
        if (lineInput) lineInput->SetText(std::to_string(lineNumber));
    }

    void UltraCanvasGoToLineDialog::ShowModal(UltraCanvasWindowBase* parent) {
        UltraCanvasModalDialog::ShowModal(parent);
        if (lineInput) {
            lineInput->SetFocus(true);
            lineInput->SelectAll();
        }
    }

    std::shared_ptr<UltraCanvasGoToLineDialog> CreateGoToLineDialog() {
        return std::make_shared<UltraCanvasGoToLineDialog>();
    }

} // namespace UltraCanvas
