// Tests/TableSizePickerTest.cpp
// UltraCanvasTableSizePicker: the grid a new table's size is picked on.
//
// Without a window (always run): the start and the largest size, the size
// lit by SetHighlight, the pointer and the arrow keys, the grid growing at
// its last row and column up to its largest, the label and the accessible
// value, Enter picking, Escape cancelling, the theme's roles.
//
// In a window (the window's real pointer and key dispatch): the grid opens
// as a popup under its button, at the button's left edge; the pointer
// lights a size and the label says it; the grid grows at its last column;
// a click picks the size and closes it; Escape, a click outside and the
// button clicked again close it as a cancel; the arrow keys and Enter pick
// while it is open, and the keyboard goes back to what had it.
//
// The window half skips without a display, and fails instead when
// ULTRACANVAS_TEST_DISPLAY_REQUIRED is set (build.yml's framework window
// tests).
//
// Usage: TableSizePickerTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasTableSizePicker.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

// The middle of the square at `row`, `column` (1-based), in the picker.
Point2Di Square(const UltraCanvasTableSizePicker& picker, int row, int column) {
    const TableSizePickerStyle& s = picker.GetStyle();
    const float origin = s.borderWidth + s.padding, step = s.cellSize + s.cellGap;
    return Point2Di(static_cast<int>(origin + (column - 1) * step + s.cellSize / 2),
                    static_cast<int>(origin + (row - 1) * step + s.cellSize / 2));
}

UCEvent Pointer(UCEventType type, Point2Di local, UCMouseButton button = UCMouseButton::NoneButton) {
    UCEvent e;
    e.type = type;
    e.button = button;
    e.pointer = local;
    e.pointerWindow = local;
    return e;
}

UCEvent KeyEvent(UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    return e;
}

std::string SizeText(int rows, int columns) { return TrF("{0} × {1} table", rows, columns); }

// ===== WITHOUT A WINDOW =====
void HeadlessChecks() {
    std::printf("=== The grid, without a window ===\n");
    auto picker = CreateTableSizePicker("grid");
    Check(picker->GetGridRows() == 6 && picker->GetGridColumns() == 8, "it starts 6 rows by 8 columns");
    Check(picker->GetMaximumRows() == 15 && picker->GetMaximumColumns() == 20, "...and grows to at most 15 by 20");
    Check(!picker->HasHighlight() && picker->GetSizeText() == Tr("Insert table"), "nothing lit: the label says Insert table");
    const TableSizePickerStyle& s = picker->GetStyle();
    const Size2Df size = picker->GetPreferredSize();
    const float wantWidth = 2 * (s.borderWidth + s.padding) + 8 * s.cellSize + 7 * s.cellGap;
    Check(std::abs(size.width - wantWidth) < 0.5f && std::abs(picker->GetWidth() - size.width) < 0.5f,
          "its width is the eight squares and the padding (" + std::to_string(size.width) + ")");
    Check(picker->GetAccessibleRole() == AccessibleRole::Group && picker->GetAccessibleName() == Tr("Insert table") &&
              picker->GetAccessibleValueText().empty(),
          "to assistive technology: a group named Insert table, no value yet");

    int changes = 0, picks = 0, cancels = 0, pickedRows = 0, pickedColumns = 0;
    picker->onHighlightChanged = [&](int, int) { ++changes; };
    picker->onPick = [&](int rows, int columns) { ++picks; pickedRows = rows; pickedColumns = columns; };
    picker->onCancel = [&]() { ++cancels; };

    // The pointer.
    const Point2Di threeByFour = Square(*picker, 3, 4);
    picker->OnEvent(Pointer(UCEventType::MouseMove, threeByFour));
    Check(picker->GetHighlightRows() == 3 && picker->GetHighlightColumns() == 4 && changes == 1,
          "the pointer on the fourth square of the third row lights 3 x 4");
    Check(picker->GetSizeText() == SizeText(3, 4), "...and the label says " + picker->GetSizeText());
    Check(picker->GetAccessibleValueText() == TrF("{0} rows, {1} columns", 3, 4),
          "...and its value to assistive technology: " + picker->GetAccessibleValueText());
    // In the gap between two squares: the one before it.
    const Point2Di gap(threeByFour.x + static_cast<int>(s.cellSize / 2) + 1, threeByFour.y);
    picker->OnEvent(Pointer(UCEventType::MouseMove, gap));
    Check(picker->GetHighlightColumns() == 4, "the gap after a square counts as that square");
    // On the label: nothing changes.
    const Point2Di onLabel(threeByFour.x, static_cast<int>(picker->GetHeight()) - 4);
    Check(!picker->OnEvent(Pointer(UCEventType::MouseMove, onLabel)) && picker->GetHighlightRows() == 3,
          "the pointer on the label lights nothing new");

    // Growing at the last column and row.
    picker->OnEvent(Pointer(UCEventType::MouseMove, Square(*picker, 6, 8)));
    Check(picker->GetGridRows() == 7 && picker->GetGridColumns() == 9,
          "on the last row and column the grid grows by one of each (" + std::to_string(picker->GetGridRows()) + " x " +
              std::to_string(picker->GetGridColumns()) + ")");
    Check(std::abs(picker->GetWidth() - picker->GetPreferredSize().width) < 0.5f && picker->GetWidth() > wantWidth,
          "...and the element with it");
    for (int i = 0; i < 30; ++i)
        picker->OnEvent(Pointer(UCEventType::MouseMove, Square(*picker, picker->GetGridRows(), picker->GetGridColumns())));
    Check(picker->GetGridRows() == 15 && picker->GetGridColumns() == 20 && picker->GetHighlightRows() == 15 &&
              picker->GetHighlightColumns() == 20,
          "it grows no further than 15 x 20");

    // A press and release on a square picks it.
    const Point2Di twoByTwo = Square(*picker, 2, 2);
    picker->OnEvent(Pointer(UCEventType::MouseDown, twoByTwo, UCMouseButton::Left));
    picker->OnEvent(Pointer(UCEventType::MouseUp, twoByTwo, UCMouseButton::Left));
    Check(picks == 1 && pickedRows == 2 && pickedColumns == 2, "a click on the second square of the second row picks 2 x 2");
    // A release without a press of its own picks nothing.
    picker->OnEvent(Pointer(UCEventType::MouseUp, twoByTwo, UCMouseButton::Left));
    Check(picks == 1, "a release with no press on the grid picks nothing");

    // The keyboard.
    picker->Reset();
    Check(!picker->HasHighlight() && picker->GetGridRows() == 6 && picker->GetGridColumns() == 8,
          "Reset: back to 6 x 8, nothing lit");
    picker->OnEvent(KeyEvent(UCKeys::Down));
    Check(picker->GetHighlightRows() == 1 && picker->GetHighlightColumns() == 1, "the first arrow key lights 1 x 1");
    for (int i = 0; i < 7; ++i) picker->OnEvent(KeyEvent(UCKeys::Right));
    picker->OnEvent(KeyEvent(UCKeys::Down));
    Check(picker->GetHighlightRows() == 2 && picker->GetHighlightColumns() == 8 && picker->GetGridColumns() == 9,
          "Right to the last column lights 2 x 8 and grows the grid");
    picker->OnEvent(KeyEvent(UCKeys::Left));
    picker->OnEvent(KeyEvent(UCKeys::Up));
    picker->OnEvent(KeyEvent(UCKeys::Up));
    Check(picker->GetHighlightRows() == 1 && picker->GetHighlightColumns() == 7, "Left and Up step back, never below 1");
    picker->OnEvent(KeyEvent(UCKeys::Return));
    Check(picks == 2 && pickedRows == 1 && pickedColumns == 7, "Enter picks the size lit");
    picker->OnEvent(KeyEvent(UCKeys::Escape));
    Check(cancels == 1 && !picker->HasHighlight(), "Escape cancels and lights nothing");
    picker->OnEvent(KeyEvent(UCKeys::Return));
    Check(picks == 2 && !picker->Pick(), "Enter with nothing lit picks nothing");

    // SetHighlight, the sizes and their limits.
    picker->SetHighlight(10, 12);
    Check(picker->GetHighlightRows() == 10 && picker->GetHighlightColumns() == 12 && picker->GetGridRows() == 11 &&
              picker->GetGridColumns() == 13,
          "SetHighlight(10, 12) grows the grid to hold it");
    picker->SetHighlight(99, 99);
    Check(picker->GetHighlightRows() == 15 && picker->GetHighlightColumns() == 20, "...and is held to the largest size");
    picker->SetMaximumSize(4, 5);
    Check(picker->GetGridRows() == 4 && picker->GetGridColumns() == 5 && picker->GetStartRows() == 4 &&
              picker->GetStartColumns() == 5 && !picker->HasHighlight(),
          "a largest size under the start size brings the start down to it");
    picker->SetMaximumSize(15, 20);
    picker->SetStartSize(3, 3);
    Check(picker->GetGridRows() == 3 && picker->GetGridColumns() == 3 && picker->GetWidth() >= 140.0f,
          "SetStartSize(3, 3): a 3 x 3 grid, never narrower than its label's room");

    // The theme.
    const UltraCanvasTheme dark = UltraCanvasTheme::Dark();
    const TableSizePickerStyle themed = TableSizePickerStyle::FromTheme(dark);
    Check(themed.litBorder == dark.roles.accent && themed.cellFill == dark.roles.well && themed.text == dark.roles.ink &&
              themed.cellSize == TableSizePickerStyle().cellSize,
          "FromTheme: the theme's roles, the base's metrics");
}

// ===== IN A WINDOW =====
struct Harness {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Send(UCEventType type, Point2Di inWindow, UCMouseButton button = UCMouseButton::NoneButton) {
        UCEvent e;
        e.type = type;
        e.button = button;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = inWindow;
        e.pointer = inWindow;
        app.DispatchEvent(e);
        Frame();
    }
    void MoveTo(Point2Di p) { Send(UCEventType::MouseMove, p); }
    void Click(Point2Di p) {
        MoveTo(p);
        Send(UCEventType::MouseDown, p, UCMouseButton::Left);
        Send(UCEventType::MouseUp, p, UCMouseButton::Left);
    }
    void Key(UCKeys key) {
        for (UCEventType type : {UCEventType::KeyDown, UCEventType::KeyUp}) {
            UCEvent e;
            e.type = type;
            e.virtualKey = key;
            e.targetWindow = window;
            e.nativeWindowHandle = window->GetNativeHandle();
            app.DispatchEvent(e);
        }
        Frame();
    }
    // Two frames: the first lays a newly opened popup out, the second paints it.
    void Frame() {
        for (int i = 0; i < 2; ++i) {
            window->RequestRedraw();
            window->UpdateAndRender();
        }
    }
};

Point2Di Middle(const Rect2Df& r) {
    return Point2Di(static_cast<int>(r.x + r.width / 2), static_cast<int>(r.y + r.height / 2));
}

Point2Di InWindow(const UltraCanvasTableSizePicker& picker, int row, int column) {
    const Point2Df at = picker.GetPositionInWindow();
    const Point2Di local = Square(picker, row, column);
    return Point2Di(static_cast<int>(at.x) + local.x, static_cast<int>(at.y) + local.y);
}

int WindowChecks() {
    std::printf("\n=== The grid as a popup, in a window ===\n");
    if (!std::getenv("DISPLAY") || !*std::getenv("DISPLAY")) {
        if (DisplayTest::DisplayRequired()) {
            std::printf("FAIL: no DISPLAY, and ULTRACANVAS_TEST_DISPLAY_REQUIRED is set\n");
            return 1;
        }
        std::printf("SKIP: no DISPLAY\n");
        return 0;
    }
    UltraCanvasApplication app;
    if (!app.Initialize("TableSizePickerTest")) {
        std::printf("%s: the application could not be initialised\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    // The popup drawn on the window's own surface, where its pixels are read.
    UltraCanvasWindowBase::SetPopupsInOwnWindows(false);
    WindowConfig config;
    config.title = "TableSizePickerTest";
    config.width = 640;
    config.height = 480;
    auto window = CreateWindow(config);
    if (!window) {
        std::printf("%s: the window could not be created\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    // A field that has the keyboard, and the button that opens the grid.
    auto field = std::make_shared<UltraCanvasTextInput>("field", 300, 20, 200, 28);
    window->AddChild(field);
    auto button = std::make_shared<UltraCanvasButton>("insert-table", 40, 20, 120, 30, "Table");
    button->SetAcceptsFocus(false);
    window->AddChild(button);
    auto picker = CreateTableSizePicker("insert-table-grid");
    int picks = 0, cancels = 0, pickedRows = 0, pickedColumns = 0;
    picker->onPick = [&](int rows, int columns) { ++picks; pickedRows = rows; pickedColumns = columns; };
    picker->onCancel = [&]() { ++cancels; };
    picker->AttachTo(*button);
    h.Frame();
    DisplayTest::FocusElement(app, window, field);
    const bool fieldHadFocus = field->IsFocused();

    // Opened under the button.
    const Rect2Df buttonAt = button->GetBoundsInWindow();
    h.Click(Middle(buttonAt));
    Check(picker->IsOpen() && picker->GetWindow() == window.get(), "a click on the button opens the grid as a popup");
    const Rect2Df at = picker->GetBoundsInWindow();
    Check(std::abs(at.y - (buttonAt.y + buttonAt.height)) < 1.0f && std::abs(at.x - buttonAt.x) < 1.0f,
          "...under the button, at its left edge (" + std::to_string(at.x) + ", " + std::to_string(at.y) + ")");
    Check(picker->IsFocused(), "...and it has the keyboard");

    // The pointer lights a size; the label says it.
    h.MoveTo(InWindow(*picker, 3, 4));
    Check(picker->GetHighlightRows() == 3 && picker->GetHighlightColumns() == 4 && picker->GetSizeText() == SizeText(3, 4),
          "the pointer lights 3 x 4 and the label says " + picker->GetSizeText());
    Color lit, plain;
    const Point2Di litSquare = InWindow(*picker, 2, 2), plainSquare = InWindow(*picker, 5, 7);
    const bool read = window->GetPixelColor(litSquare.x, litSquare.y, lit) && window->GetPixelColor(plainSquare.x, plainSquare.y, plain);
    Check(read && !(lit == plain), "a lit square is drawn apart from one not lit");
    // At the last column the grid grows, and the popup with it.
    const float widthBefore = picker->GetWidth();
    h.MoveTo(InWindow(*picker, 3, 8));
    Check(picker->GetGridColumns() == 9 && picker->GetWidth() > widthBefore, "at the last column the grid grows by one");
    // A click picks and closes.
    h.Click(InWindow(*picker, 2, 5));
    Check(picks == 1 && pickedRows == 2 && pickedColumns == 5 && !picker->IsOpen() && cancels == 0,
          "a click picks 2 x 5 and closes the grid");
    Check(!fieldHadFocus || field->IsFocused(), "...and the keyboard is back with the field");

    // Reopened: reset. Escape cancels.
    h.Click(Middle(buttonAt));
    Check(picker->IsOpen() && !picker->HasHighlight() && picker->GetGridColumns() == 8, "opened again: reset to 6 x 8");
    h.Key(UCKeys::Escape);
    Check(!picker->IsOpen() && cancels == 1 && picks == 1, "Escape closes it as a cancel");

    // A click outside cancels.
    h.Click(Middle(buttonAt));
    h.Click(Point2Di(600, 440));
    Check(!picker->IsOpen() && cancels == 2, "a click outside closes it as a cancel");

    // The button again toggles it shut.
    h.Click(Middle(buttonAt));
    Check(picker->IsOpen(), "the button opens it");
    h.Click(Middle(buttonAt));
    Check(!picker->IsOpen() && cancels == 3, "the button clicked again closes it");

    // The keyboard while it is open.
    h.Click(Middle(buttonAt));
    h.Key(UCKeys::Right);
    h.Key(UCKeys::Right);
    h.Key(UCKeys::Down);
    h.Key(UCKeys::Down);
    Check(picker->GetHighlightRows() == 3 && picker->GetHighlightColumns() == 2, "the arrow keys light 3 x 2");
    h.Key(UCKeys::Return);
    Check(picks == 2 && pickedRows == 3 && pickedColumns == 2 && !picker->IsOpen(), "Enter picks 3 x 2 and closes it");

    // No room below: above the button.
    auto low = std::make_shared<UltraCanvasButton>("low", 40, 440, 120, 30, "Low");
    window->AddChild(low);
    h.Frame();
    picker->OpenBelow(*low);
    h.Frame();
    const Rect2Df above = picker->GetBoundsInWindow();
    const Rect2Df lowAt = low->GetBoundsInWindow();
    Check(picker->IsOpen() && std::abs(above.y + above.height - lowAt.y) < 1.0f,
          "with no room under its button it opens above it");
    picker->Close();
    Check(!picker->IsOpen() && cancels == 4, "Close closes it as a cancel");

    window->Close();
    return 0;
}

} // namespace

int main() {
    HeadlessChecks();
    const int windowResult = WindowChecks();
    if (windowResult) ++failures;
    std::printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
