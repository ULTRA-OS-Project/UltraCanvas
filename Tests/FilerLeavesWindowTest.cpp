// Tests/FilerLeavesWindowTest.cpp
// A file display taken out of a window that stays open - a tab or one half of
// UltraFiler's split view being closed - leaves nothing of itself there.
//
// Two things it puts on the window call back into it: the key filter of its
// Compress / Extract dialog, and the badge drawn for the files being dragged.
// Its destructor was to take both off, but an element out of its window knows
// none by then, so the window called the freed display on the next key press,
// and on the next frame. The file icon of the save dialog (drag it onto a
// folder) drew its badge the same way.
//
// What is checked here is what the window still has; that nothing freed is
// read afterwards is for valgrind and AddressSanitizer to say. So a weak
// pointer that saw an element destroyed is let go before the event that used
// to call it: it keeps the memory of what make_shared made from being freed.
//
// Every event goes through the application's own dispatch, as the backend
// delivers it. Opens real windows, so it runs under Xvfb (xvfb-run -a) and
// skips itself without a DISPLAY.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasFileDragIcon.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

using WindowPtr = std::shared_ptr<UltraCanvasWindow>;
using FilerPtr = std::shared_ptr<UltraCanvasFilerWidget>;

void SendMouse(UltraCanvasApplication& app, const WindowPtr& window, UCEventType type, const Point2Di& p) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    e.pointerWindow = p;
    e.pointer = p;
    app.DispatchEvent(e);
}

// Escape, typed into `field`: the keyboard is somewhere else than in the
// display, which is when only its key filter brings it the key.
void EscapeIn(UltraCanvasApplication& app, const WindowPtr& window,
              const std::shared_ptr<UltraCanvasUIElement>& field) {
    DisplayTest::FocusElement(app, window, field);
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = UCKeys::Escape;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(e);
}

FilerPtr MakeFiler(const fs::path& folder) {
    auto filer = std::make_shared<UltraCanvasFilerWidget>("display", 10, 50, 380, 240);
    filer->SetHoverIconMenuEnabled(false);
    filer->SetFolderWatchEnabled(false);
    filer->SetPath(PathToUtf8(folder));
    return filer;
}

bool DialogOpen(const FilerPtr& filer) {
    return filer->FindChildById("filer-compress-name") != nullptr;
}

bool OpenDialog(const FilerPtr& filer, const fs::path& archive) {
    filer->SelectPath(PathToUtf8(archive));
    filer->OpenExtractDialog();
    return DialogOpen(filer);
}

// Presses on the one file shown and carries it a little way, without letting
// go. Where the file is drawn is found by clicking across the display.
bool DragFile(UltraCanvasApplication& app, const WindowPtr& window, const FilerPtr& filer) {
    const Rect2Df b = filer->GetBoundsInWindow();
    for (int y = static_cast<int>(b.y) + 6; y < static_cast<int>(b.y + b.height) - 6; y += 8) {
        for (int x = static_cast<int>(b.x) + 30; x < static_cast<int>(b.x + b.width) - 30; x += 8) {
            filer->ClearSelection();
            SendMouse(app, window, UCEventType::MouseDown, Point2Di(x, y));
            SendMouse(app, window, UCEventType::MouseUp, Point2Di(x, y));
            if (filer->GetSelectedEntries().size() != 1) continue;
            SendMouse(app, window, UCEventType::MouseDown, Point2Di(x, y));
            for (int step = 1; step <= 3; ++step)
                SendMouse(app, window, UCEventType::MouseMove, Point2Di(x + step * 9, y));
            if (window->HasDragOverlay()) return true;
            SendMouse(app, window, UCEventType::MouseUp, Point2Di(x + 27, y));
        }
    }
    return false;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Filer Leaves Window Suite"             << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("FilerLeavesWindowTest")) SKIP_ALL("application would not initialise");

    auto makeWindow = [](const std::string& title) {
        WindowConfig cfg;
        cfg.title = title;
        cfg.width = 400;
        cfg.height = 300;
        auto window = CreateWindow(cfg);
        if (window) window->Show();   // UpdateAndRender() is a no-op on an unmapped window
        return window;
    };
    auto first = makeWindow("FilerLeavesWindowTest 1");
    auto second = makeWindow("FilerLeavesWindowTest 2");
    if (!first || !second) SKIP_ALL("windows could not be created");
    auto firstField = CreateTextInput("first-field", 10, 10, 200, 28);
    auto secondField = CreateTextInput("second-field", 10, 10, 200, 28);
    first->AddChild(firstField);
    second->AddChild(secondField);

    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "FilerLeavesWindowTest";
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    const fs::path archive = folder / "pack.zip";
    std::ofstream(archive) << "not read here";

    FilerPtr filer = MakeFiler(folder);
    first->AddChild(filer);
    DisplayTest::Frame(first, {firstField, filer});
    if (!DisplayTest::FocusElement(app, first, firstField)) SKIP_ALL("the window could not be activated");

    // ----- The dialog's keys -----
    TEST("the Extract dialog opens", OpenDialog(filer, archive));
    EscapeIn(app, first, firstField);
    TEST("it has the window's keys, whatever holds the keyboard", !DialogOpen(filer));

    TEST("it opens again", OpenDialog(filer, archive));
    first->RemoveChild(filer);
    second->AddChild(filer);
    DisplayTest::Frame(second, {secondField, filer});
    TEST("the dialog goes with the display into another window", DialogOpen(filer));
    EscapeIn(app, first, firstField);
    TEST("a key in the window it left is none of its business", DialogOpen(filer));
    EscapeIn(app, second, secondField);
    TEST("one in the window it is in now is", !DialogOpen(filer));

    TEST("open once more, for a display that goes for good", OpenDialog(filer, archive));
    std::weak_ptr<UltraCanvasFilerWidget> gone = filer;
    second->RemoveChild(filer);
    filer.reset();
    TEST("the display is destroyed, its dialog open", gone.expired());
    gone.reset();
    EscapeIn(app, second, secondField);   // called the freed display

    // ----- The badge of a file being dragged -----
    filer = MakeFiler(folder);
    first->AddChild(filer);
    DisplayTest::Frame(first, {firstField, filer});
    DisplayTest::ActivateWindow(app, first);
    TEST("a file is dragged, with its badge", DragFile(app, first, filer));
    TEST("the display has the mouse for it", app.GetCapturedElement() == filer.get());
    first->RemoveChild(filer);
    TEST("taken out of the window it ends the drag: the badge is gone", !first->HasDragOverlay());
    TEST("and the mouse is free", app.GetCapturedElement() == nullptr);
    gone = filer;
    filer.reset();
    TEST("the display is destroyed", gone.expired());
    gone.reset();
    DisplayTest::Frame(first, {firstField});   // drew the freed display's badge

    // ----- The file icon's -----
    auto icon = CreateFileDragIcon("icon", "picture.png", 10, 60, 64, 64);
    first->AddChild(icon);
    DisplayTest::Frame(first, {firstField, icon});
    SendMouse(app, first, UCEventType::MouseDown, Point2Di(40, 90));
    for (int step = 1; step <= 3; ++step)
        SendMouse(app, first, UCEventType::MouseMove, Point2Di(40 + step * 20, 90));
    TEST("the file icon is dragged, with its badge", icon->IsDragging() && first->HasDragOverlay());
    first->RemoveChild(icon);
    TEST("taken out of the window it has no badge there", !first->HasDragOverlay());
    std::weak_ptr<UltraCanvasFileDragIcon> iconGone = icon;
    icon.reset();
    TEST("the icon is destroyed", iconGone.expired());
    iconGone.reset();
    TEST("and has not kept the mouse", app.GetCapturedElement() == nullptr);
    DisplayTest::Frame(first, {firstField});

    fs::remove_all(folder, ec);
    std::cerr << "----------------------------------------" << std::endl;
    std::cerr << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}
