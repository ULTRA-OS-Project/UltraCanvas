// UltraCanvas/include/UltraCanvasGoToLineDialog.h
// The Go to Line dialog: a line number (or line:column) for a text editor
// Version: 1.0.0 - moved from Apps/Texter (UltraCanvasTextEditorDialogs) into
//                  the library; reads "line:column" when asked to
// Last Modified: 2026-12-07
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasModalDialog.h"
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasTextInput;
    class UltraCanvasButton;

/**
 * @brief A small modal window asking which line to go to.
 *
 * "Line number:", a field holding the current line, Go and Cancel. Enter is
 * Go. Given a current column, the field holds "line:column" and takes a
 * column as well (27, 27:5, "27 5" and "27,5" all read). The dialog only
 * reports the answer - moving the caret is the caller's.
 */
    class UltraCanvasGoToLineDialog : public UltraCanvasModalDialog {
    private:
        std::shared_ptr<UltraCanvasContainer> contentSection;
        std::shared_ptr<UltraCanvasLabel> lineLabel;
        std::shared_ptr<UltraCanvasTextInput> lineInput;

        std::shared_ptr<UltraCanvasContainer> buttonSection;
        std::shared_ptr<UltraCanvasButton> goButton;
        std::shared_ptr<UltraCanvasButton> cancelButton;

        int lineNumber = 1;
        int column = 0;          // 0: none given
        int maxLine = 1;
        bool acceptsColumn = false;

        void BuildLayout();
        void WireCallbacks();
        bool Accept();            // reads the field; false leaves the dialog open

    public:
        UltraCanvasGoToLineDialog();

        // currentLine and totalLines count from 1. A currentColumn above 0
        // puts "line:column" in the field and lets a column be typed.
        void Initialize(int currentLine, int totalLines, int currentColumn = 0);

        // Focuses the field with its text selected, ready to be typed over.
        void ShowModal(UltraCanvasWindowBase* parent = nullptr) override;

        int GetLineNumber() const { return lineNumber; }
        int GetColumn() const { return column; }   // 0: none given
        void SetLineNumber(int line);
        void SetMaxLine(int max) { maxLine = max < 1 ? 1 : max; }

        // "27", "27:5", "27 5", "27,5" (spaces around allowed) -> true with
        // line 27 and column 5 (0 when none was given). Anything else, and a
        // line or column of 0, is false. No clamping: the dialog clamps the
        // line to the document, the caller the column to its line.
        static bool ParseLineColumn(const std::string& text, int& line, int& column);

        // Called on Go / Enter with a line in 1..totalLines; the column form
        // with the column as well (0 when none was given). Either or both.
        std::function<void(int line)> onGoToLine;
        std::function<void(int line, int column)> onGoToLineColumn;
        std::function<void()> onCancel;
    };

    std::shared_ptr<UltraCanvasGoToLineDialog> CreateGoToLineDialog();

} // namespace UltraCanvas
