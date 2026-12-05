// Apps/Texter/UltraCanvasTextEditorDialogs.h
// The text editor's Go to Line dialog
// Version: 1.2.0 - the Find and Replace dialogs are removed: the search bar
//                  (UltraCanvasSearchBar) took their place and nothing opened them
// Version: 1.1.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasContainer.h"
#include <string>
#include <functional>

namespace UltraCanvas {

// ===== GO TO LINE DIALOG =====

/**
 * @brief Go to line dialog
 *
 * Features:
 * - Line number input
 * - Go button
 * - Cancel button
 */
    class UltraCanvasGoToLineDialog : public UltraCanvasModalDialog {
    private:
        // UI Components
        std::shared_ptr<UltraCanvasContainer> contentSection;
        std::shared_ptr<UltraCanvasLabel> lineLabel;
        std::shared_ptr<UltraCanvasTextInput> lineInput;

        std::shared_ptr<UltraCanvasContainer> buttonSection;
        std::shared_ptr<UltraCanvasButton> goButton;
        std::shared_ptr<UltraCanvasButton> cancelButton;

        // State
        int lineNumber;
        int maxLine;

        // Layout
        void BuildLayout();
        void WireCallbacks();

    public:
        // Constructor
        UltraCanvasGoToLineDialog();

        // Setup
        void Initialize(int currentLine, int totalLines);
        
        // Override ShowModal to set focus on line input
        void ShowModal(UltraCanvasWindowBase* parent = nullptr) override;

        // Getters
        int GetLineNumber() const { return lineNumber; }

        // Setters
        void SetLineNumber(int line);
        void SetMaxLine(int max) { maxLine = max; }

        // Callbacks
        std::function<void(int)> onGoToLine;
        std::function<void()> onCancel;
    };

// ===== FACTORY FUNCTIONS =====

    std::shared_ptr<UltraCanvasGoToLineDialog> CreateGoToLineDialog();

} // namespace UltraCanvas