// Tests/EmbeddedWindowFrameTest.cpp
// The embedded window manager's title bar (UltraCanvasEmbeddedWindowFrame):
// its buttons click, and only the title moves the window.
//
// The title bar tells a press on a button from a press on the title by the
// element under the pointer. It looked that up at the pointer's place in the
// element the press was being handed to - a button's own top-left corner
// counted from the window's - so it never found a button there: every press
// on minimize, maximize and close was taken for a press on the title, the
// window began to move, and the button never saw the press. MobilePC's
// windows could not be closed, minimized or maximized from their title bars.
// Each press here goes through the application's own dispatch, as the
// Android desktop mode's do.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.2.0 - a modal window's title bar takes presses
// Version: 1.1.0 - a long title on a narrow window leaves the buttons their size, on the bar
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasEmbeddedWindowFrame.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;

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

struct Counts {
    int moves = 0, minimizes = 0, maximizes = 0, closes = 0;
    bool operator==(const Counts&) const = default;
};

struct Harness {
    UltraCanvasApplication& app;
    UltraCanvasWindowBase* window;

    void Send(UCEventType type, Point2Di inWindow, UCMouseButton button = UCMouseButton::Left) {
        UCEvent e;
        e.type = type;
        e.button = button;
        e.targetWindow = window->GetWindowWeakPtr();
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = inWindow;
        e.pointer = inWindow;
        app.DispatchEvent(e);
    }

    // A press and its release at one place, as a click or a tap arrives.
    void Click(Point2Di inWindow, UCEventType press = UCEventType::MouseDown,
               UCMouseButton button = UCMouseButton::Left) {
        Send(UCEventType::MouseMove, inWindow, UCMouseButton::NoneButton);
        Send(press, inWindow, button);
        Send(UCEventType::MouseUp, inWindow, button);
    }

    // The middle of the element with this identifier, in window coordinates;
    // (-1,-1) when the title bar has no such element.
    Point2Di MiddleOf(const std::string& id) {
        UltraCanvasUIElement* element = window->FindChildById(id);
        if (!element) return Point2Di(-1, -1);
        const Rect2Df b = element->GetBoundsInWindow();
        return Point2Di(static_cast<int>(b.x + b.width / 2), static_cast<int>(b.y + b.height / 2));
    }
};

// The application, told whose title bar a window is - as the Android
// backend's is by its desktop mode.
class TestApplication : public UltraCanvasApplication {
public:
    UltraCanvasWindowBase* titleBar = nullptr;
    UltraCanvasWindowBase* itsWindow = nullptr;
    UltraCanvasWindowBase* WindowDecoratedBy(UltraCanvasWindowBase* window) override {
        return window && window == titleBar ? itsWindow : nullptr;
    }
};

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Embedded Window Frame Suite"          << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("EmbeddedWindowFrameTest")) SKIP_ALL("application would not initialise");

    Counts counts;
    UltraCanvasEmbeddedWindowFrame::Actions actions;
    actions.beginMove = [&counts]() { ++counts.moves; };
    actions.minimize = [&counts]() { ++counts.minimizes; };
    actions.toggleMaximize = [&counts]() { ++counts.maximizes; };
    actions.close = [&counts]() { ++counts.closes; };

    // The size the Android desktop mode gives a title bar: the window's
    // width, the window manager's titleBarHeight.
    auto frame = UltraCanvasEmbeddedWindowFrame::Create("A window", 480, 32, true, true, true, actions);
    if (!frame || !frame->GetWindow()) SKIP_ALL("the title bar's window could not be created");
    UltraCanvasWindowBase* window = frame->GetWindow();
    window->Show();   // UpdateAndRender() is a no-op on an unmapped window
    for (int i = 0; i < 2; ++i) {
        window->RequestRedraw();
        window->UpdateAndRender();   // lays the bar out
    }

    Harness h{app, window};
    const Point2Di minimize = h.MiddleOf("FrameMinimize");
    const Point2Di maximize = h.MiddleOf("FrameMaximize");
    const Point2Di close = h.MiddleOf("FrameClose");
    const Point2Di title(60, 16);

    // The buttons stand at the right end, away from the corner where a
    // button-local pointer would land: the case that failed.
    TEST("the title bar has its three buttons", minimize.x > 0 && maximize.x > 0 && close.x > 0);
    TEST("the buttons stand right of the title", minimize.x > 200 && minimize.x < maximize.x &&
                                                 maximize.x < close.x);

    h.Click(close);
    TEST("a click on close asks the window to close, and does not move it",
         (counts == Counts{0, 0, 0, 1}));

    counts = Counts{};
    h.Click(minimize);
    TEST("a click on minimize minimizes, and does not move the window",
         (counts == Counts{0, 1, 0, 0}));

    counts = Counts{};
    h.Click(maximize);
    TEST("a click on maximize maximizes, and does not move the window",
         (counts == Counts{0, 0, 1, 0}));

    // A second tap soon after the first arrives as a double click: on a
    // button it is the button's press, not the title's "maximize".
    counts = Counts{};
    h.Click(close, UCEventType::MouseDoubleClick);
    TEST("a double click on close closes, and does not maximize",
         (counts == Counts{0, 0, 0, 1}));

    counts = Counts{};
    h.Send(UCEventType::MouseMove, title, UCMouseButton::NoneButton);
    h.Send(UCEventType::MouseDown, title);
    TEST("a press on the title takes the window", (counts == Counts{1, 0, 0, 0}));
    h.Send(UCEventType::MouseUp, title);
    TEST("its release does nothing more", (counts == Counts{1, 0, 0, 0}));

    counts = Counts{};
    h.Click(title, UCEventType::MouseDoubleClick);
    TEST("a double click on the title maximizes", (counts == Counts{0, 0, 1, 0}));

    counts = Counts{};
    h.Click(title, UCEventType::MouseDown, UCMouseButton::Right);
    TEST("the right button on the title does nothing", (counts == Counts{}));

    // Without a maximize button a double click on the title does nothing.
    counts = Counts{};
    auto fixedFrame = UltraCanvasEmbeddedWindowFrame::Create("A dialog", 480, 32, false, false, true, actions);
    if (fixedFrame && fixedFrame->GetWindow()) {
        UltraCanvasWindowBase* fixed = fixedFrame->GetWindow();
        fixed->Show();
        for (int i = 0; i < 2; ++i) {
            fixed->RequestRedraw();
            fixed->UpdateAndRender();
        }
        Harness d{app, fixed};
        TEST("a dialog's title bar has only the close button",
             d.MiddleOf("FrameMinimize").x < 0 && d.MiddleOf("FrameMaximize").x < 0 &&
             d.MiddleOf("FrameClose").x > 0);
        d.Click(title, UCEventType::MouseDoubleClick);
        TEST("a double click on its title does not maximize", counts.maximizes == 0);
        counts = Counts{};
        d.Click(d.MiddleOf("FrameClose"));
        TEST("its close button closes", (counts == Counts{0, 0, 0, 1}));
        fixedFrame->Close();
    } else {
        TEST("a second title bar could be created", false);
    }

    // A long title on a narrow window - a document's whole path on a phone's
    // 320 points: the title gives way, the buttons keep their size and stay
    // on the bar. They were squeezed to a few points each and pushed past its
    // right edge, where no finger reaches them.
    counts = Counts{};
    auto narrowFrame = UltraCanvasEmbeddedWindowFrame::Create(
            "UltraTexter 1.107 - /data/user/0/org.ultraos.mobilepc/files/share/media/locale/en/MobilePC.json",
            320, 32, true, true, true, actions);
    if (narrowFrame && narrowFrame->GetWindow()) {
        UltraCanvasWindowBase* narrow = narrowFrame->GetWindow();
        narrow->Show();
        for (int i = 0; i < 2; ++i) {
            narrow->RequestRedraw();
            narrow->UpdateAndRender();
        }
        Harness n{app, narrow};
        bool whole = true, onTheBar = true;
        float previousRight = 0.0f;
        for (const char* id : {"FrameMinimize", "FrameMaximize", "FrameClose"}) {
            UltraCanvasUIElement* button = narrow->FindChildById(id);
            if (!button) { whole = false; continue; }
            const Rect2Df b = button->GetBoundsInWindow();
            std::cerr << "  " << id << ": " << b.x << "," << b.y << " " << b.width << "x" << b.height << std::endl;
            if (b.width < 30.0f || b.height < 20.0f) whole = false;
            if (b.x < previousRight || b.x + b.width > 320.5f) onTheBar = false;
            previousRight = b.x + b.width;
        }
        TEST("under a long title the buttons keep their size", whole);
        TEST("and stay on the bar, side by side", onTheBar);
        if (UltraCanvasUIElement* label = narrow->FindChildById("FrameTitle")) {
            const Rect2Df b = label->GetBoundsInWindow();
            const Point2Di minimizeAt = n.MiddleOf("FrameMinimize");
            TEST("the title ends where the buttons begin",
                 b.width > 40.0f && b.x + b.width <= static_cast<float>(minimizeAt.x));
        } else {
            TEST("the narrow title bar has a title", false);
        }
        n.Click(n.MiddleOf("FrameClose"));
        TEST("its close button closes", (counts == Counts{0, 0, 0, 1}));
        narrowFrame->Close();
    } else {
        TEST("a narrow title bar could be created", false);
    }

    // A modal window's title bar. While a modal window is open the
    // application swallows every press that is not aimed at it - and its
    // title bar is a window of its own: the dialog could not be closed by its
    // close button, nor moved (MobilePC's question about the phone's files).
    counts = Counts{};
    WindowConfig question;
    question.title = "A question";
    question.width = 320;
    question.height = 160;
    question.modal = true;
    auto dialog = CreateWindow(question);
    auto questionFrame = UltraCanvasEmbeddedWindowFrame::Create("A question", 320, 32, false, false, true, actions);
    if (dialog && questionFrame && questionFrame->GetWindow()) {
        dialog->Show();
        UltraCanvasWindowBase* bar = questionFrame->GetWindow();
        bar->Show();
        for (int i = 0; i < 2; ++i) {
            bar->RequestRedraw();
            bar->UpdateAndRender();
        }
        Harness q{app, bar};
        const Point2Di barClose = q.MiddleOf("FrameClose");

        q.Click(barClose);
        TEST("a window the application knows nothing of is blocked by a modal window",
             (counts == Counts{}));

        app.titleBar = bar;
        app.itsWindow = dialog.get();
        q.Click(barClose);
        TEST("a modal window's own title bar is part of it: its close button closes",
             (counts == Counts{0, 0, 0, 1}));

        counts = Counts{};
        q.Send(UCEventType::MouseMove, title, UCMouseButton::NoneButton);
        q.Send(UCEventType::MouseDown, title);
        q.Send(UCEventType::MouseUp, title);
        TEST("and a press on its title takes the window", (counts == Counts{1, 0, 0, 0}));

        counts = Counts{};
        h.Click(close);
        TEST("another window's title bar stays blocked while it is open", (counts == Counts{}));

        app.titleBar = nullptr;
        app.itsWindow = nullptr;
        questionFrame->Close();
        dialog->Close();
    } else {
        TEST("a modal window and its title bar could be created", false);
    }

    frame->Close();

    std::cerr << "========================================" << std::endl;
    std::cerr << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
