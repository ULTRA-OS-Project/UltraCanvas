// Tests/AtspiBridgeTest/AtspiBridgeTestApp.cpp
// The application side of AtspiBridgeTest: a window holding a rich text
// editor, a password field and a row of common widgets (button, checkbox,
// slider, text field, label), published to AT-SPI by the Linux bridge. When
// an assistive technology moves the caret to offset 8 it types "XY" there, and
// shortly after deletes it again, so the client can watch both events arrive;
// then it makes cell B3 of the spreadsheet below the active cell, which the
// client hears as the grid's new active descendant.
// Quits after 20 s if nobody stops it.
// Version: 1.3.0 - a spreadsheet, whose cells the client walks as objects
// Version: 1.2.0
// Last Modified: 2026-10-08
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpreadsheet.h"

#include <iostream>

using namespace UltraCanvas;

int main() {
    UltraCanvasApplication app;
    if (!app.Initialize("AtspiBridgeTestApp")) return 1;
    WindowConfig config;
    config.title = "Accessibility Test";
    config.width = 600;
    config.height = 720;
    auto window = CreateWindow(config);
    window->Show();

    auto edit = std::make_shared<UltraCanvasRichTextEdit>("docEditor", 10, 10, 580, 380);
    window->AddChild(edit);
    edit->SetMarkdown("# Report\n\nHello **bold** world. Second sentence here.\n");
    edit->GetDocument()->metadata.title = "Quarterly Report";
    // Below the editor: the bridge must call it password text and keep its
    // content to itself.
    auto password = CreatePasswordInput("masterPassword", 10, 400, 300, 30);
    password->SetText("hunter2");
    window->AddChild(password);

    // The common widgets: the client presses the button (which sets the
    // label), ticks the checkbox, moves the slider and reads the field.
    auto status = std::make_shared<UltraCanvasLabel>("status", 10, 480, 200, 24, "Idle");
    auto apply = std::make_shared<UltraCanvasButton>("apply", 10, 440, 80, 30, "Apply");
    UltraCanvasLabel* statusLabel = status.get();
    apply->onClick = [statusLabel]() { statusLabel->SetText("Applied"); };
    auto wrap = std::make_shared<UltraCanvasCheckbox>("wrap", 100, 440, 140, 30, "Wrap lines");
    auto volume = std::make_shared<UltraCanvasSlider>("volume", 250, 440, 150, 30);
    volume->SetRange(0, 100);
    volume->SetValue(40);
    volume->SetAccessibleName("Volume");
    auto name = std::make_shared<UltraCanvasTextInput>("name", 410, 440, 180, 30);
    name->SetPlaceholder("Name");
    name->SetText("Ada");
    for (auto element : std::vector<std::shared_ptr<UltraCanvasUIElement>>{apply, wrap, volume, name, status}) {
        window->AddChild(element);
    }
    // A grid of cells: rows and cells the client walks as objects.
    auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 10, 520, 580, 190);
    grid->SetCellValue(0, 0, std::string("Item"));
    grid->SetCellValue(0, 1, std::string("Price"));
    grid->SetCellValue(2, 1, 42.0);
    grid->SetCellFormula(3, 1, "=B3*2");
    window->AddChild(grid);
    edit->SetFocus(true);

    bool typed = false;
    UltraCanvasRichTextEdit* editor = edit.get();
    UltraCanvasSpreadsheet* sheet = grid.get();
    edit->onSelectionChanged = [&app, &typed, editor, sheet]() {
        IAccessibleText* text = editor->GetAccessibleTextInterface();
        if (typed || !text || text->GetCaretOffset() != 8) return;
        typed = true;
        app.StartTimer(200, false, [&app, editor, sheet](TimerId) {
            editor->InsertText("XY");
            std::cerr << "APP: typed XY" << std::endl;
            app.StartTimer(300, false, [&app, editor, sheet](TimerId) {
                IAccessibleText* text = editor->GetAccessibleTextInterface();
                text->SetSelection(8, 10);
                editor->DeleteSelection();
                std::cerr << "APP: deleted XY" << std::endl;
                app.StartTimer(300, false, [sheet](TimerId) {
                    sheet->SelectCell(2, 1);
                    std::cerr << "APP: selected B3" << std::endl;
                });
            });
        });
    };
    app.StartTimer(20000, false, [&app](TimerId) { app.Exit(); });
    app.Run();
    return 0;
}
