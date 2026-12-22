// Tests/TableFormatBoxTest.cpp
// UltraCanvasTableFormatBox: the box of table designs, cell borders and
// backgrounds for the table an UltraCanvasRichTextEdit's caret is in.
//
// In a window: it is off outside a table and in a read-only editor; its
// buttons show the lines the cells of its scope have, draw them and take
// them away, each one undo step; style, width and colour change the lines
// that are there and are what the next one is drawn with; a value the cells
// do not agree on is blank; the backgrounds, the header row and the designs;
// and as a popup under a button: a click on a design in it, a click outside.
//
// The test skips without a display, and fails instead when
// ULTRACANVAS_TEST_DISPLAY_REQUIRED is set (build.yml's framework window
// tests).
//
// Usage: TableFormatBoxTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTableFormatBox.h"
#include "UltraCanvasWindow.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

// The element of that id inside `in`, however deep.
template <typename T>
T* Find(UltraCanvasContainer& in, const std::string& id) {
    for (const auto& child : in.GetChildren()) {
        if (child->GetIdentifier() == id)
            if (T* found = dynamic_cast<T*>(child.get())) return found;
        if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get()))
            if (T* found = Find<T>(*inner, id)) return found;
    }
    return nullptr;
}

// Which sides of a cell are drawn: "tblr", '-' for one that is not.
std::string Sides(const RichTableCell& cell) {
    return std::string(cell.borderTop.IsVisible() ? "t" : "-") + (cell.borderBottom.IsVisible() ? "b" : "-")
         + (cell.borderLeft.IsVisible() ? "l" : "-") + (cell.borderRight.IsVisible() ? "r" : "-");
}

void Frame(UltraCanvasWindow& window) {
    for (int i = 0; i < 2; ++i) {
        window.RequestRedraw();
        window.UpdateAndRender();
    }
}

void Click(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window, Point2Di at) {
    for (UCEventType type : {UCEventType::MouseMove, UCEventType::MouseDown, UCEventType::MouseUp}) {
        UCEvent e;
        e.type = type;
        e.button = type == UCEventType::MouseMove ? UCMouseButton::NoneButton : UCMouseButton::Left;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointer = e.pointerWindow = at;
        app.DispatchEvent(e);
        Frame(*window);
    }
}

Point2Di Middle(const Rect2Df& r) {
    return Point2Di(static_cast<int>(r.x + r.width / 2), static_cast<int>(r.y + r.height / 2));
}

// 1 where a display is required, else the test is left out.
int NoDisplay(const char* why) {
    const bool required = DisplayTest::DisplayRequired();
    std::printf("%s: %s\n", required ? "FAIL" : "SKIP", why);
    return required ? 1 : 0;
}

int Run() {
    if (!std::getenv("DISPLAY") || !*std::getenv("DISPLAY")) return NoDisplay("no DISPLAY");
    UltraCanvasApplication app;
    if (!app.Initialize("TableFormatBoxTest")) return NoDisplay("the application would not initialise");
    UltraCanvasWindowBase::SetPopupsInOwnWindows(false);
    WindowConfig config;
    config.title = "TableFormatBoxTest";
    config.width = 900;
    config.height = 700;
    auto window = CreateWindow(config);
    if (!window) return NoDisplay("no window");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    auto edit = std::make_shared<UltraCanvasRichTextEdit>("edit", 300, 40, 580, 600);
    window->AddChild(edit);
    auto doc = std::make_shared<UCRichDocument>();
    doc->blocks.resize(1);
    edit->SetDocument(doc);
    auto box = CreateTableFormatBox("box", edit);
    box->SetPosition(10, 40);
    box->SetElementSize(Size2Df(260, 420));
    window->AddChild(box);
    int told = 0;
    box->onChanged = [&told]() { ++told; };
    Frame(*window);

    std::printf("=== Outside a table ===\n");
    Check(box->IsDisabled(), "the box is off with the caret in no table");
    Check(!box->SetLines(RichTableLines::All(), true) && !box->SetBackground("#FFFF00") && told == 0, "...and changes nothing");

    edit->InsertTable(3, 3, *FindRichTableDesign("grid"));
    edit->GetEditor().ClearUndoHistory();
    box->Sync();
    Frame(*window);
    Check(!box->IsDisabled(), "in a table it is on");
    const auto cell = [&edit](int r, int c) -> const RichTableCell& {
        return edit->GetEditor().GetBlock(0).tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)];
    };
    auto button = [&box](const std::string& name) { return Find<UltraCanvasButton>(*box, "box.line-" + name); };
    auto pressed = [&button](const std::string& name) { auto* b = button(name); return b && b->IsPressed(); };
    auto press = [&](const std::string& name) {
        auto* b = button(name);
        if (b) Click(app, window, Middle(b->GetBoundsInWindow()));
        return b != nullptr;
    };

    std::printf("\n=== The lines ===\n");
    bool all = true;
    for (const char* name : {"all", "outside", "inside", "none", "horizontal", "vertical", "top", "bottom", "left", "right"})
        all = all && button(name) && !button(name)->GetAccessibleName().empty();
    Check(all, "ten buttons, each with its name");
    Check(pressed("all") && pressed("outside") && pressed("top") && !pressed("none"), "a cell of the grid has all its lines");
    Check(button("inside")->IsDisabled() && button("vertical")->IsDisabled(), "one cell has none inside it: those are off");

    edit->GetEditor().SetCaret(RichDocPosition(0, 1, 1, 0));
    box->Sync();
    Frame(*window);
    press("top");
    Check(Sides(cell(1, 1)) == "-blr" && Sides(cell(0, 1)) == "t-lr", "Top pressed: the line over the cell goes, on both sides of it");
    Check(!pressed("top") && !pressed("all") && !pressed("outside") && pressed("bottom") && told == 1, "...and the buttons say so");
    press("top");
    Check(Sides(cell(1, 1)) == "tblr" && pressed("all"), "pressed again: it is back");
    press("none");
    Check(Sides(cell(1, 1)) == "----" && pressed("none") && Sides(cell(1, 0)) == "tbl-" && Sides(cell(2, 1)) == "-blr",
          "No borders: the cell's lines are invisible");
    Check(edit->Undo() && Sides(cell(1, 1)) == "tblr", "...in one undo step");
    box->Sync();

    auto* scope = Find<UltraCanvasSegmentedControl>(*box, "box.scope");
    Check(scope && scope->GetSegmentCount() == 4 && box->GetScope() == RichTableScope::Cells, "it is for the cells at first");
    if (scope) scope->SetSelectedIndex(3);
    if (scope && scope->onSegmentSelected && box->GetScope() != RichTableScope::Table) scope->onSegmentSelected(3);
    Check(box->GetScope() == RichTableScope::Table && !button("inside")->IsDisabled() && pressed("inside"), "for the table: the inside too");
    press("inside");
    Check(Sides(cell(0, 0)) == "t-l-" && Sides(cell(1, 1)) == "----" && Sides(cell(2, 2)) == "-b-r", "Inside taken away: a frame is left");
    press("horizontal");
    Check(Sides(cell(1, 1)) == "tb--" && Sides(cell(0, 0)) == "tbl-", "the lines between the rows drawn");

    std::printf("\n=== How a line is drawn ===\n");
    Check(box->SetLineColor("#C00000") && cell(0, 0).borderTop.color == "#C00000" && !cell(1, 1).borderLeft.IsVisible(),
          "a colour: every line there takes it, none is added");
    auto* width = Find<UltraCanvasSpinner>(*box, "box.width");
    if (width) width->SetValue(1.5);
    if (width && width->onValueChanged && cell(0, 0).borderTop.widthPt != 1.5f) width->onValueChanged(1.5);
    Check(width && cell(0, 0).borderTop.widthPt == 1.5f && cell(2, 2).borderRight.widthPt == 1.5f, "a width, in points");
    Check(box->SetLineStyle(RichBorderStyle::Dashed) && cell(1, 1).borderTop.style == RichBorderStyle::Dashed, "a style");
    press("vertical");
    Check(cell(1, 1).borderLeft == RichBorder{1.5f, "#C00000", RichBorderStyle::Dashed}, "and the next line is drawn like that");
    box->SetScope(RichTableScope::Cells);
    box->SetLineWidth(3.0f);
    box->SetScope(RichTableScope::Table);
    Frame(*window);
    Check(width && width->GetDisplayText().find("3") == std::string::npos && width->GetDisplayText().find("1") == std::string::npos,
          "lines of two widths: the width is blank (" + (width ? width->GetDisplayText() : std::string()) + ")");

    std::printf("\n=== The background, the header row, the designs ===\n");
    box->SetScope(RichTableScope::Row);
    Check(box->SetBackground("#FFF2CC") && cell(1, 0).backgroundColor == "#FFF2CC" && cell(1, 2).backgroundColor == "#FFF2CC"
              && cell(0, 0).backgroundColor.empty(), "a background for the row");
    auto* backgrounds = Find<UltraCanvasColorSwatchBar>(*box, "box.background");
    Check(backgrounds && backgrounds->GetSelectedColor().ToHexString() == "#FFF2CC", "...and its swatch is the chosen one");
    Check(box->SetBackground(std::string()) && cell(1, 0).backgroundColor.empty() && backgrounds && backgrounds->IsCheckeredSelected(),
          "none again");
    auto* header = Find<UltraCanvasCheckbox>(*box, "box.header");
    Check(header && !header->IsChecked(), "no header row yet");
    if (header) Click(app, window, Point2Di(static_cast<int>(header->GetBoundsInWindow().x) + 10, Middle(header->GetBoundsInWindow()).y));
    Check(header && header->IsChecked() && edit->GetEditor().GetBlock(0).tableRows[0].header && !cell(0, 1).backgroundColor.empty(),
          "Header row checked: the first row is one, on grey");
    auto* invisible = Find<UltraCanvasButton>(*box, "box.design-none");
    Check(invisible && !invisible->GetTooltip().empty(), "a design is a button with its name");
    if (invisible) Click(app, window, Middle(invisible->GetBoundsInWindow()));
    Check(Sides(cell(0, 0)) == "----" && Sides(cell(1, 1)) == "----" && header && !header->IsChecked() && cell(0, 1).backgroundColor.empty(),
          "Invisible lines: every line gone, and the header's look");
    const int steps = told;
    edit->SetReadOnly(true);
    box->Sync();
    Check(box->IsDisabled() && !box->ApplyDesign(*FindRichTableDesign("grid")) && told == steps, "read-only: off");
    edit->SetReadOnly(false);
    window->RemoveChild(box);

    std::printf("\n=== As a popup under a button ===\n");
    auto anchor = std::make_shared<UltraCanvasButton>("borders", 40, 8, 90, 26, "Borders");
    window->AddChild(anchor);
    auto popup = CreateTableFormatBox("popup", edit);
    anchor->onClick = [popup, at = anchor.get()]() { popup->Toggle(*at); };
    int closed = 0;
    popup->onClosed = [&closed]() { ++closed; };
    Frame(*window);
    Click(app, window, Middle(anchor->GetBoundsInWindow()));
    Check(popup->IsOpen(), "a click on the button opens it");
    const Rect2Df under = popup->GetBoundsInWindow();
    const Rect2Df at = anchor->GetBoundsInWindow();
    Check(std::fabs(under.x - at.x) < 1.5f && std::fabs(under.y - (at.y + at.height)) < 1.5f && under.height > 200.0f
              && under.y + under.height <= 700.0f, "...right under it, inside the window (" + std::to_string(under.height) + " high)");
    auto* heading = Find<UltraCanvasUIElement>(*popup, "popup.scope-caption");
    Check(heading && heading->GetWidth() > 60 && heading->GetHeight() > 8, "...with its captions");
    auto* styleField = Find<UltraCanvasUIElement>(*popup, "popup.style");
    Check(styleField && styleField->GetWidth() < 190, "...the fields beside theirs");
    auto* grid = Find<UltraCanvasButton>(*popup, "popup.design-grid");
    if (grid) Click(app, window, Middle(grid->GetBoundsInWindow()));
    Check(grid && Sides(cell(1, 1)) == "tblr", "a design clicked in it");
    Check(popup->IsOpen() && closed == 0, "...and it stays open for more");
    Click(app, window, Point2Di(700, 660));
    Check(!popup->IsOpen() && closed == 1, "a click outside closes it");
    Click(app, window, Middle(anchor->GetBoundsInWindow()));
    Click(app, window, Middle(anchor->GetBoundsInWindow()));
    Check(!popup->IsOpen(), "the button clicked again closes it");
    popup->Close();
    return failures;
}

} // namespace

int main() {
    const int result = Run();
    std::printf("\n%s\n", result == 0 ? "ALL PASSED" : (std::to_string(result) + " FAILED").c_str());
    return result;
}
