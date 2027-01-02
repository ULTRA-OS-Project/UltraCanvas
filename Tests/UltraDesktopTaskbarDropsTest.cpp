// Tests/UltraDesktopTaskbarDropsTest.cpp
// Files dropped on the buttons of UltraDesktop's taskbar
// (UltraDesktopTaskbarDrops): the events the platform windows make of a file
// drag - DragOver while it moves, DragLeave when it goes, Drop with the paths
// - sent to a window with a bar of buttons, as the desktop has one.
//
//   - the button under the drag is lit when its application opens files, and
//     only that one; none once the drag has gone on, left or been let go;
//   - the files reach the button they were let go on, all of them, once;
//   - a button whose application opens no files stays unlit and is told;
//   - a drop beside the buttons is nobody's, and passes on;
//   - a Save dialog's file icon is not for an application;
//   - a target may take the bar down and build it anew.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where a
// skip would pass for a run.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasFileDragIcon.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasWindow.h"
#include "UltraDesktopTaskbarDrops.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraDesktop;

static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        const bool passed = (condition);                                      \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (DisplayTest::DisplayRequired()) {                                 \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

using Paths = std::vector<std::string>;

// Lays the window out (once more after it: a flow settles in a second pass).
void Frames(const std::shared_ptr<UltraCanvasWindow>& window) {
    for (int i = 0; i < 3; ++i) window->UpdateAndRender();
}

struct Bar {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasToolbar> bar;
    std::shared_ptr<UltraCanvasButton> texter, viewer, calculator;
    int passedOn = 0;   // drops that reached the window itself

    void Build() {
        bar = std::make_shared<UltraCanvasToolbar>("bar", 10, 10, 500, 48);
        texter = bar->AddButton("texter", "Texter", "", []() {});
        viewer = bar->AddButton("viewer", "Viewer", "", []() {});
        calculator = bar->AddButton("calculator", "Calculator", "", []() {});
        window->AddChild(bar);
        Frames(window);
    }

    Point2Di Middle(const std::shared_ptr<UltraCanvasButton>& button) const {
        const Point2Df origin = button->MapFromLocal(Point2Df(0, 0), nullptr);
        return Point2Di(static_cast<int>(origin.x + button->GetWidth() / 2),
                        static_cast<int>(origin.y + button->GetHeight() / 2));
    }

    void Send(UCEventType type, const Point2Di& at, const Paths& files = {}, const std::string& mime = "") {
        UCEvent event;
        event.type = type;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        event.pointerWindow = at;
        event.pointer = at;
        event.droppedFiles = files;
        event.dragMimeType = mime;
        app.DispatchEvent(event);
    }

    std::string Lit() const {
        std::string lit;
        if (texter->IsHovered()) lit += "texter ";
        if (viewer->IsHovered()) lit += "viewer ";
        if (calculator->IsHovered()) lit += "calculator ";
        return lit;
    }
};

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("UltraDesktopTaskbarDropsTest")) SKIP_ALL("application would not initialise");

    WindowConfig config;
    config.title = "UltraDesktopTaskbarDropsTest";
    config.width = 640;
    config.height = 240;
    Bar t{app, CreateWindow(config)};
    if (!t.window) SKIP_ALL("window could not be created");
    t.window->Show();
    t.Build();

    UltraDesktopTaskbarDrops drops;
    std::string opened;   // "<button>: <file> <file> ", one after the other
    const auto target = [&opened](const std::string& name, bool takesFiles) {
        return UltraDesktopTaskbarDrops::Target{[takesFiles]() { return takesFiles; },
                                                [&opened, name](const Paths& files) {
                                                    opened += name + ": ";
                                                    for (const auto& file : files) opened += file + " ";
                                                }};
    };
    drops.Add(t.texter, target("texter", true));
    drops.Add(t.viewer, target("viewer", true));
    drops.Add(t.calculator, target("calculator", false));
    drops.Watch(t.window.get());
    drops.Watch(t.window.get());   // the bars are built anew: nothing twice
    // Behind the drops' own filter: what it takes does not come here.
    t.window->InstallEventFilter("passed-on", [&t](const UCEvent& event) {
        if (event.targetElement == t.window.get()) ++t.passedOn;
        return false;
    }, {UCEventType::Drop});

    const Point2Di texter = t.Middle(t.texter), viewer = t.Middle(t.viewer), calculator = t.Middle(t.calculator);
    const Point2Di beside(600, 200);
    TEST("the buttons are in different places", texter.x < viewer.x && viewer.x < calculator.x);

    t.Send(UCEventType::DragEnter, texter);
    t.Send(UCEventType::DragOver, texter);
    TEST("the button under the drag is lit", t.Lit() == "texter ");
    t.Send(UCEventType::DragOver, viewer);
    TEST("the next one takes over", t.Lit() == "viewer ");
    t.Send(UCEventType::DragOver, calculator);
    TEST("a button whose application opens no files is not lit", t.Lit().empty());
    t.Send(UCEventType::DragOver, texter);
    t.Send(UCEventType::DragOver, beside);
    TEST("none beside the buttons", t.Lit().empty());
    t.Send(UCEventType::DragOver, viewer);
    t.Send(UCEventType::DragLeave, viewer);
    TEST("none once the drag has left the window", t.Lit().empty());
    TEST("and nothing was opened by all that", opened.empty());

    const Paths files{"/home/me/Übersicht 1.txt", "/home/me/b.txt"};
    t.Send(UCEventType::DragOver, viewer);
    t.Send(UCEventType::Drop, viewer, files, "text/uri-list");
    TEST("the files open with the button they were let go on, once",
         opened == "viewer: /home/me/Übersicht 1.txt /home/me/b.txt ");
    TEST("and it is no longer lit", t.Lit().empty());
    opened.clear();
    t.Send(UCEventType::DragOver, viewer);
    TEST("a second drag lights it again", t.Lit() == "viewer ");
    t.Send(UCEventType::DragLeave, viewer);

    t.Send(UCEventType::DragOver, calculator);
    t.Send(UCEventType::Drop, calculator, {"/a.txt"}, "text/uri-list");
    TEST("an application that opens no files is told of the drop", opened == "calculator: /a.txt ");
    opened.clear();

    TEST("no drop has passed the buttons", t.passedOn == 0);
    t.Send(UCEventType::Drop, beside, {"/a.txt"}, "text/uri-list");
    TEST("a drop beside them opens nothing and passes on", opened.empty() && t.passedOn == 1);

    t.Send(UCEventType::DragOver, texter, {}, UltraCanvasFileDragIcon::kDragMimeType);
    TEST("a Save dialog's file icon lights no button", t.Lit().empty());
    t.Send(UCEventType::Drop, texter, {}, UltraCanvasFileDragIcon::kDragMimeType);
    TEST("and is taken by none", opened.empty());

    // Starting a program can change the bars: the button goes while its
    // files are being opened.
    drops.Add(t.texter, {[]() { return true; }, [&](const Paths&) {
                             t.window->RemoveChild(t.bar);
                             t.Build();
                             drops.Add(t.texter, target("new texter", true));
                         }});
    t.Send(UCEventType::DragOver, texter);
    t.Send(UCEventType::Drop, texter, {"/a.txt"}, "text/uri-list");
    t.Send(UCEventType::DragOver, t.Middle(t.texter));
    TEST("a bar built anew by a drop is lit as the old one", t.Lit() == "texter ");
    t.Send(UCEventType::Drop, t.Middle(t.texter), {"/b.txt"}, "text/uri-list");
    TEST("and opens files", opened == "new texter: /b.txt ");

    if (failCount == 0) std::cerr << "all checks passed" << std::endl;
    else std::cerr << failCount << " check(s) failed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
