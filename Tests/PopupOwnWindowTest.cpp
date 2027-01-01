// Tests/PopupOwnWindowTest.cpp
// Popups in windows of their own (WindowType::Popup).
//
// A popup - a menu, a dropdown's list, anything opened with OpenPopup - was
// composited onto the window it belongs to, so a window above that one covered
// it: every menu of UltraDesktop's bars, which live in a window kept below all
// others, went under the applications' windows. These tests open a window,
// cover it with a second one, open a menu in the first and read the screen
// back: the menu must be on top, cut to its rounded outline, take clicks in
// its own window as clicks in the window it belongs to, close on a click
// outside it and when focus leaves the application, close on Escape pressed
// with the keyboard's focus on its own window (focus follows the pointer
// there with no window manager), and go with its window, so it never keeps
// the application running.
//
// A menu too long for its window, whose rows have submenus, is scrolled by its
// scrollbar through the application: hover, press, drag (the pointer captured
// from the menu's own window) and release.
//
// A row with a submenu and an action of its own, clicked with the submenu that
// hovering it opened: the submenu's window is the topmost, the action runs.
//
// X11 only (it reads the X server's stacking order, shapes and the screen's
// pixels); runs headless under Xvfb. Skips - rather than fails - without a
// display.
// Version: 1.7.0 - a standing popup (a dock): above the other windows and under the menus, closed by
//                  nothing but its owner, the pointer taken only where its input region says
// Version: 1.6.0 - a click on a row with a submenu open beside it runs the row's own action
// Version: 1.5.0 - a long menu's scrollbar dragged, and the menu turned by the wheel, with a
//                  submenu open beside it
// Version: 1.4.0 - a menu of a window at a negative place on the screen has its own window under it
// Version: 1.3.0 - its window's parent is the window it belongs to; none for an always-on-top window
// Version: 1.2.0 - closes when another window of the application takes the focus (not a dialog of its
//                  own), when its window is hidden, and when its window is moved
// Version: 1.1.0 - Escape sent to the menu's own window closes it (the keyboard goes to the window it belongs to)
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#if defined(__linux__) && !defined(__ANDROID__) && !defined(ULTRACANVAS_DISPLAY_WAYLAND)
#define POPUP_TEST_X11 1
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#endif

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

#ifdef POPUP_TEST_X11
namespace {

// The application, with the step of its loop that runs what was posted to
// the UI thread in reach of the test: a popup's window closes there.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
    using UltraCanvasApplication::ProcessTimers;
};

// Colours nothing else on the screen has: the window the menu belongs to, the
// window over it, and the menu's panel.
const Color kTargetColor(200, 40, 40);
const Color kCoverColor(40, 40, 200);
const Color kMenuColor(30, 160, 60);

bool NearlyEqual(const Color& a, const Color& b, int tolerance = 24) {
    auto close = [tolerance](uint8_t l, uint8_t r) {
        return std::abs(static_cast<int>(l) - static_cast<int>(r)) <= tolerance;
    };
    return close(a.r, b.r) && close(a.g, b.g) && close(a.b, b.b);
}

// A pixel of the screen as the X server shows it - whichever window is on
// top there.
Color ScreenPixel(Display* display, int x, int y) {
    Color out(0, 0, 0);
    XImage* image = XGetImage(display, DefaultRootWindow(display), x, y, 1, 1, AllPlanes, ZPixmap);
    if (!image) return out;
    const unsigned long pixel = XGetPixel(image, 0, 0);
    out = Color(static_cast<uint8_t>((pixel & image->red_mask) >> 16),
                static_cast<uint8_t>((pixel & image->green_mask) >> 8),
                static_cast<uint8_t>(pixel & image->blue_mask));
    XDestroyImage(image);
    return out;
}

// Position of a window in the root window's stacking order (higher is
// nearer the top); -1 when it is not a mapped child of the root.
int StackIndex(Display* display, Window window) {
    Window root = 0, parent = 0;
    Window* children = nullptr;
    unsigned int count = 0;
    int index = -1;
    if (XQueryTree(display, DefaultRootWindow(display), &root, &parent, &children, &count)) {
        for (unsigned int i = 0; i < count; ++i) {
            if (children[i] == window) index = static_cast<int>(i);
        }
        if (children) XFree(children);
    }
    return index;
}

int MapState(Display* display, Window window) {
    XWindowAttributes attributes;
    if (!XGetWindowAttributes(display, window, &attributes)) return -1;
    return attributes.map_state;
}

// What the loop does between events, without the events: the tasks posted
// to the UI thread, then a frame of every window - the windows of the popups
// among them - with the X server caught up before and after.
void Frames(TestApplication& app, int count = 3) {
    for (int round = 0; round < count; ++round) {
        XSync(app.GetDisplay(), False);
        app.ProcessPostedTasks();
        const auto windows = app.GetWindows();
        for (const auto& window : windows) {
            if (!window || !window->IsCreated()) continue;
            window->RequestWindowComposition();
            window->UpdateAndRender();
        }
        XSync(app.GetDisplay(), False);
    }
}

std::shared_ptr<UltraCanvasWindow> OpenWindow(const std::string& title, int x, int y, int width, int height,
                                              const Color& color) {
    WindowConfig config;
    config.title = title;
    config.type = WindowType::Borderless;
    config.x = x;
    config.y = y;
    config.width = width;
    config.height = height;
    config.backgroundColor = color;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) return nullptr;
    window->SetBackgroundColor(color);
    window->Show();
    return window;
}

// A pointer event as the X11 backend makes it, for `window`, at `local`
// (that window's coordinates)
void Pointer(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindowBase>& window,
             UCEventType type, const Point2Di& local) {
    UCEvent event;
    event.type = type;
    event.button = (type == UCEventType::MouseMove) ? UCMouseButton::NoneButton : UCMouseButton::Left;
    event.pointerWindow = local;
    event.pointer = local;
    event.targetWindow = window;
    event.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(event);
}

void Click(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindowBase>& window, const Point2Di& local) {
    Pointer(app, window, UCEventType::MouseMove, local);
    Pointer(app, window, UCEventType::MouseDown, local);
    Pointer(app, window, UCEventType::MouseUp, local);
}

std::shared_ptr<UltraCanvasWindowBase> Shared(UltraCanvasApplication& app, UltraCanvasWindowBase* window) {
    for (const auto& w : app.GetWindows()) {
        if (w.get() == window) return w;
    }
    return nullptr;
}

} // namespace
#endif

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Popup Own Window Suite"               << std::endl;
    std::cerr << "========================================" << std::endl;

#ifndef POPUP_TEST_X11
    SKIP_ALL("the checks read the X server's stacking order, shapes and pixels");
#else
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("PopupOwnWindowTest")) SKIP_ALL("application would not initialise");
    Display* display = app.GetDisplay();

    TEST("popups have windows of their own by default", UltraCanvasWindowBase::GetPopupsInOwnWindows());

    // The window the menu belongs to, and one over it that covers the place
    // the menu opens at - as an application's window covers the desktop's
    // bars and what opens from them.
    auto target = OpenWindow("Target", 100, 100, 400, 300, kTargetColor);
    if (!target) SKIP_ALL("window could not be created");
    auto cover = OpenWindow("Cover", 120, 120, 300, 260, kCoverColor);
    if (!cover) SKIP_ALL("second window could not be created");
    XRaiseWindow(display, static_cast<Window>(cover->GetNativeHandle()));
    Frames(app);

    bool firstRan = false, secondRan = false;
    auto menu = std::make_shared<UltraCanvasMenu>("TestMenu", 0, 0, 180, 0);
    menu->SetMenuType(MenuType::PopupMenu);
    MenuStyle style = menu->GetStyle();
    style.backgroundColor = kMenuColor;
    style.borderRadius = 8;
    style.enableAnimations = false;
    menu->SetStyle(style);
    menu->AddItem(MenuItemData::Action("First", [&firstRan]() { firstRan = true; }));
    menu->AddItem(MenuItemData::Action("Second", [&secondRan]() { secondRan = true; }));

    PopupElementSettings settings;
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);

    UltraCanvasWindowBase* menuWindow = target->GetPopupWindow(*menu);
    TEST("the menu is shown in a window of its own", menuWindow != nullptr);
    if (!menuWindow) {
        std::cerr << "Results: " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
        return 1;
    }
    auto menuWindowPtr = Shared(app, menuWindow);
    TEST("that window is a popup's window", menuWindow->GetConfig().type == WindowType::Popup);
    TEST("it knows the window and the popup it shows",
         menuWindow->IsPopupHost() && menuWindow->GetPopupHostOwner() == target.get() &&
         menuWindow->GetHostedPopup() == menu.get());

    const Window menuX = static_cast<Window>(menuWindow->GetNativeHandle());
    XWindowAttributes attributes;
    TEST("it is override-redirect, out of the window manager's hands",
         XGetWindowAttributes(display, menuX, &attributes) && attributes.override_redirect == True);
    TEST("it is mapped", attributes.map_state == IsViewable);
    TEST("it is above the window that covers the window the menu belongs to",
         StackIndex(display, menuX) > StackIndex(display, static_cast<Window>(cover->GetNativeHandle())));

    int originX = 0, originY = 0;
    target->GetContentScreenOrigin(originX, originY);
    const Point2Df menuPos = menu->GetPositionInWindow();
    const Size2Di menuSize = menu->GetSize();
    int menuWindowX = 0, menuWindowY = 0;
    menuWindow->GetWindowPosition(menuWindowX, menuWindowY);
    std::cerr << "  menu at " << menuPos.x << "," << menuPos.y << " " << menuSize.width << "x" << menuSize.height
              << " in its window; its own window at " << menuWindowX << "," << menuWindowY << std::endl;
    TEST("its window is where the menu is in the window it belongs to",
         menuWindowX == originX + static_cast<int>(menuPos.x) && menuWindowY == originY + static_cast<int>(menuPos.y));
    int width = 0, height = 0;
    menuWindow->GetWindowSize(width, height);
    TEST("its window is the menu's size", width == menuSize.width && height == menuSize.height);
    TEST("its window's parent is the window it belongs to (above that one only)",
         menuWindow->GetConfig().parentWindow == target.get());

    // Inside the panel, right of the labels: the menu, not the window over it
    const Color inside = ScreenPixel(display, menuWindowX + menuSize.width - 6, menuWindowY + menuSize.height / 2);
    std::cerr << "  screen inside the menu: " << int(inside.r) << "," << int(inside.g) << "," << int(inside.b) << std::endl;
    TEST("the screen shows the menu, not the window over its own", NearlyEqual(inside, kMenuColor));

    // The rounded corner: the window is cut to the panel's outline
    int shapeEvent = 0, shapeError = 0;
    if (XShapeQueryExtension(display, &shapeEvent, &shapeError)) {
        int count = 0, ordering = 0;
        XRectangle* rects = XShapeGetRectangles(display, menuX, ShapeBounding, &count, &ordering);
        TEST("its outline follows the rounded panel (a shape of several rectangles)", count > 1);
        if (rects) XFree(rects);
        const Color corner = ScreenPixel(display, menuWindowX, menuWindowY);
        std::cerr << "  screen at the menu's corner: " << int(corner.r) << "," << int(corner.g) << ","
                  << int(corner.b) << std::endl;
        TEST("its corner shows the window beneath, not black", NearlyEqual(corner, kCoverColor));
    }

    TEST("the window it belongs to does not composite it", !NearlyEqual([&]() {
        Color c;
        target->GetPixelColor(static_cast<int>(menuPos.x) + menuSize.width - 6,
                              static_cast<int>(menuPos.y) + menuSize.height / 2, c);
        return c;
    }(), kMenuColor));

    // Hidden without being closed, its window goes too, and comes back
    menu->SetVisible(false);
    Frames(app);
    TEST("a popup hidden while open hides its window", MapState(display, menuX) != IsViewable);
    menu->SetVisible(true);
    menu->RequestRedraw();
    Frames(app);
    TEST("shown again, so is its window", MapState(display, menuX) == IsViewable);

    // A click in its own window is a click on the menu: the second item
    const int secondRowY = style.paddingTop + style.itemHeight + style.itemHeight / 2;
    Click(app, menuWindowPtr, Point2Di(menuSize.width / 2, secondRowY));
    Frames(app);
    TEST("a click in the menu's window runs the item under it", secondRan && !firstRan);
    TEST("the item closed the menu", !menu->IsVisible());
    TEST("closed, its window is hidden at once",
         MapState(display, menuX) != IsViewable);
    TEST("and closed on the next turn of the loop",
         menuWindowPtr && menuWindowPtr->GetState() == WindowState::Closed);

    // A click outside it, in the window it belongs to, closes it
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    TEST("opened again: in a new window of its own", target->GetPopupWindow(*menu) != nullptr);
    Click(app, target, Point2Di(380, 280));
    Frames(app);
    TEST("a click outside it closes it", !menu->IsVisible() && target->GetPopupWindow(*menu) == nullptr);

    // A key pressed while the keyboard's focus is on the menu's own window -
    // the window under the pointer, where focus follows it (no window
    // manager) - reaches the window the menu belongs to: Escape closes it.
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    {
        auto ownWindow = Shared(app, target->GetPopupWindow(*menu));
        TEST("opened for Escape: in a window of its own", ownWindow != nullptr);
        if (ownWindow) {
            UCEvent escape;
            escape.type = UCEventType::KeyDown;
            escape.virtualKey = UCKeys::Escape;
            escape.targetWindow = ownWindow;
            escape.nativeWindowHandle = ownWindow->GetNativeHandle();
            app.DispatchEvent(escape);
            Frames(app);
        }
        TEST("Escape in the menu's own window closes it",
             !menu->IsVisible() && target->GetPopupWindow(*menu) == nullptr);
    }

    // Focus leaving the application closes it: it floats above every window
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    {
        UCEvent focus;
        focus.type = UCEventType::WindowFocus;
        focus.targetWindow = target;
        focus.nativeWindowHandle = target->GetNativeHandle();
        app.DispatchEvent(focus);
        UCEvent blur = focus;
        blur.type = UCEventType::WindowBlur;
        app.DispatchEvent(blur);
    }
    Frames(app);
    TEST("focus leaving the application closes it", !menu->IsVisible());

    // Focus going to another window of the same application - a second
    // document window brought to the front - closes it too: it floated above
    // the window that came to the front
    auto focusWindow = [&app](const std::shared_ptr<UltraCanvasWindowBase>& window, UCEventType type) {
        UCEvent event;
        event.type = type;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        app.DispatchEvent(event);
    };
    focusWindow(target, UCEventType::WindowFocus);
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    focusWindow(target, UCEventType::WindowBlur);
    focusWindow(cover, UCEventType::WindowFocus);
    Frames(app);
    TEST("another window of the application brought to the front closes it",
         !menu->IsVisible() && target->GetPopupWindow(*menu) == nullptr);

    // ...but not its own window taking the focus (focus follows the pointer
    // onto it with no window manager)
    {
        menu->OpenMenu(Point2Di(60, 40), *target, settings);
        Frames(app);
        auto ownWindow = Shared(app, target->GetPopupWindow(*menu));
        if (ownWindow) {
            focusWindow(target, UCEventType::WindowBlur);
            focusWindow(ownWindow, UCEventType::WindowFocus);
            Frames(app);
            TEST("its own window taking the focus leaves it open", menu->IsVisible());
        }
        menu->CloseMenu();
        Frames(app);
        focusWindow(target, UCEventType::WindowFocus);
    }

    // ...nor a dialog of its own window (one the popup opened, say)
    {
        auto dialog = OpenWindow("Dialog", 200, 200, 120, 80, kCoverColor);
        if (dialog) {
            dialog->SetTransientParent(target.get());
            focusWindow(cover, UCEventType::WindowBlur);
            focusWindow(target, UCEventType::WindowFocus);
            menu->OpenMenu(Point2Di(60, 40), *target, settings);
            Frames(app);
            focusWindow(target, UCEventType::WindowBlur);
            focusWindow(dialog, UCEventType::WindowFocus);
            Frames(app);
            TEST("a dialog of its window taking the focus leaves it open", menu->IsVisible());
            menu->CloseMenu();
            dialog->Close();
            Frames(app);
            focusWindow(target, UCEventType::WindowFocus);
        }
    }

    // A window kept above the others: its popups are above every window,
    // with no parent
    {
        WindowConfig config;
        config.title = "OnTop";
        config.type = WindowType::Borderless;
        config.x = 600;
        config.y = 100;
        config.width = 300;
        config.height = 200;
        config.alwaysOnTop = true;
        auto onTop = CreateWindow(config);
        if (onTop && onTop->IsCreated()) {
            onTop->Show();
            Frames(app);
            menu->OpenMenu(Point2Di(20, 20), *onTop, settings);
            Frames(app);
            UltraCanvasWindowBase* own = onTop->GetPopupWindow(*menu);
            TEST("an always-on-top window's menu has a window of its own with no parent (above every window)",
                 own && own->GetConfig().parentWindow == nullptr);
            menu->CloseMenu();
            Frames(app);
            onTop->Close();
            Frames(app);
        }
    }

    // Its window hidden: it closes, rather than floating on with nothing of
    // its window beneath it
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    target->Hide();
    Frames(app);
    TEST("its window hidden closes it", !menu->IsVisible() && target->GetPopupWindow(*menu) == nullptr);
    target->Show();
    Frames(app);

    // Its window moved - dragged by a title bar the window manager keeps the
    // press on to itself - closes it. The X11 backend reports a move as a
    // WindowResize (ConfigureNotify); one that only resizes leaves it open.
    auto configure = [&app, &target]() {
        UCEvent event;
        event.type = UCEventType::WindowResize;
        event.width = target->GetConfig().width;
        event.height = target->GetConfig().height;
        event.targetWindow = target;
        event.nativeWindowHandle = target->GetNativeHandle();
        app.DispatchEvent(event);
    };
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    configure();
    Frames(app);
    TEST("a configure that does not move its window leaves it open", menu->IsVisible());
    XMoveWindow(display, static_cast<Window>(target->GetNativeHandle()), 140, 130);
    XSync(display, False);
    configure();
    Frames(app);
    TEST("its window moved closes it", !menu->IsVisible() && target->GetPopupWindow(*menu) == nullptr);
    XMoveWindow(display, static_cast<Window>(target->GetNativeHandle()), 100, 100);
    XSync(display, False);
    configure();
    Frames(app);

    // A popup that reaches past the window's edge takes the pointer there too
    bool buttonClicked = false;
    auto button = CreateButton("EdgeButton", 0, 0, 160, 32, "Past the edge");
    button->SetOnClick([&buttonClicked]() { buttonClicked = true; });
    PopupElementSettings buttonSettings;
    target->OpenPopup(Point2Di(300, 200), *button, buttonSettings);
    Frames(app);
    UltraCanvasWindowBase* buttonWindow = target->GetPopupWindow(*button);
    TEST("a popup past the window's edge has its own window", buttonWindow != nullptr);
    if (buttonWindow) {
        // 150 px into the button: 50 px past the window's right edge
        Click(app, Shared(app, buttonWindow), Point2Di(150, 16));
        TEST("a click on it past the window's edge reaches it", buttonClicked);
    }
    target->ClosePopup(*button);
    Frames(app);

    // Left of and above the screen's corner - a monitor left of or above the
    // primary one - the menu's window is still where the menu is: a negative
    // place is a place, not "none given"
    target->SetWindowPosition(-150, -60);
    Frames(app);
    menu->OpenMenu(Point2Di(20, 10), *target, settings);
    Frames(app);
    if (UltraCanvasWindowBase* farWindow = target->GetPopupWindow(*menu)) {
        int farOriginX = 0, farOriginY = 0;
        target->GetContentScreenOrigin(farOriginX, farOriginY);
        const Point2Df farPos = menu->GetPositionInWindow();
        int farX = 0, farY = 0;
        farWindow->GetWindowPosition(farX, farY);
        std::cerr << "  window at " << farOriginX << "," << farOriginY << "; the menu's own window at "
                  << farX << "," << farY << std::endl;
        if (farOriginX + static_cast<int>(farPos.x) < 0 && farOriginY + static_cast<int>(farPos.y) < 0) {
            TEST("at a negative place on the screen, its window is where the menu is",
                 farX == farOriginX + static_cast<int>(farPos.x) && farY == farOriginY + static_cast<int>(farPos.y));
            TEST("and is mapped there", MapState(display, static_cast<Window>(farWindow->GetNativeHandle())) == IsViewable);
        } else {
            std::cerr << "  (the window manager kept the window on the screen: not checked)" << std::endl;
        }
    } else {
        TEST("at a negative place on the screen the menu has a window of its own", false);
    }
    menu->CloseMenu();
    target->SetWindowPosition(100, 100);
    Frames(app);

    // Turned off, popups are composited onto their window, as before
    UltraCanvasWindowBase::SetPopupsInOwnWindows(false);
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    TEST("turned off: no window of its own", target->GetPopupWindow(*menu) == nullptr);
    Color composited;
    target->GetPixelColor(static_cast<int>(menuPos.x) + menuSize.width - 6,
                          static_cast<int>(menuPos.y) + menuSize.height / 2, composited);
    TEST("turned off: the window composites it", NearlyEqual(composited, kMenuColor));
    menu->CloseMenu();
    UltraCanvasWindowBase::SetPopupsInOwnWindows(true);
    Frames(app);

    // A long list of rows with submenus: the thumb of its scrollbar, dragged
    // with a submenu open - which is the topmost popup, in a window of its own
    {
        auto countries = std::make_shared<UltraCanvasMenu>("Countries", 0, 0);
        countries->SetMenuType(MenuType::PopupMenu);
        countries->SetStyle(style);
        for (int i = 0; i < 40; ++i) {
            countries->AddItem(MenuItemData::Submenu("Country " + std::to_string(i),
                                                     {MenuItemData::Action("Feed", []() {})}));
        }
        int hovered = -1;
        countries->onItemHovered = [&hovered](int index) { hovered = index; };
        countries->OpenMenu(Point2Di(20, 0), *target, settings);
        Frames(app);
        auto countriesWindow = Shared(app, target->GetPopupWindow(*countries));
        const Size2Di size = countries->GetSize();
        const Point2Di row(40, 100);
        const Point2Di bar(size.width - style.borderWidth - style.scrollbarStyle.Gutter() / 2, 20);
        const auto submenuOpen = [&]() {
            PopupElement* top = target->GetActivePopupElement();
            return top && top->element != countries.get();
        };
        // Where an event in the menu's window is on the screen: a drag is measured there
        const auto at = [&](UCEventType type, const Point2Di& local) {
            int x = 0, y = 0;
            countriesWindow->GetWindowPosition(x, y);
            UCEvent event;
            event.type = type;
            event.button = (type == UCEventType::MouseMove) ? UCMouseButton::NoneButton : UCMouseButton::Left;
            event.pointer = event.pointerWindow = local;
            event.pointerGlobal = Point2Di(x + local.x, y + local.y);
            event.targetWindow = countriesWindow;
            event.nativeWindowHandle = countriesWindow->GetNativeHandle();
            app.DispatchEvent(event);
            Frames(app, 1);
        };
        TEST("the long menu has a window of its own and a scrollbar", countriesWindow && countries->HasScrollbar());
        if (countriesWindow) {
            at(UCEventType::MouseMove, row);
            const int before = hovered;
            TEST("a row under the pointer opens its submenu", before >= 0 && submenuOpen());
            at(UCEventType::MouseMove, bar);
            at(UCEventType::MouseDown, bar);
            TEST("a press on the scrollbar closes the submenu", !submenuOpen());
            at(UCEventType::MouseMove, Point2Di(bar.x, bar.y + 80));
            at(UCEventType::MouseMove, Point2Di(bar.x, bar.y + 500));
            at(UCEventType::MouseUp, Point2Di(bar.x, bar.y + 500));
            app.ReleaseMouse();   // the loop's, after the release
            TEST("the menu is open still", countries->IsVisible());
            at(UCEventType::MouseMove, Point2Di(row.x, size.height - style.paddingBottom - 10));
            std::cerr << "  the row under the pointer: " << before << " before the drag, " << hovered
                      << " at the end of it" << std::endl;
            TEST("the last row is reached by dragging the thumb", hovered == 39 && submenuOpen());

            // The wheel glides, on the application's timers: a notch is a row
            at(UCEventType::MouseMove, row);
            const int beforeWheel = hovered;
            UCEvent notch;
            notch.type = UCEventType::MouseWheel;
            notch.wheelDelta = 1;
            notch.pointer = notch.pointerWindow = row;
            notch.targetWindow = countriesWindow;
            notch.nativeWindowHandle = countriesWindow->GetNativeHandle();
            app.DispatchEvent(notch);
            app.DispatchEvent(notch);
            for (int i = 0; i < 40; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                app.ProcessTimers();
                Frames(app, 1);
            }
            at(UCEventType::MouseMove, Point2Di(row.x + 1, row.y));
            std::cerr << "  two notches of the wheel: from row " << beforeWheel << " to " << hovered << std::endl;
            TEST("two notches of the wheel turn it by two rows", hovered == beforeWheel - 2);
        }
        countries->CloseAllSubmenus();
        countries->CloseMenu();
        Frames(app);
    }

    // "Open with": the row opens its submenu when pointed at, and has an action
    {
        int ran = 0;
        MenuItemData with = MenuItemData::Submenu("Open with", {MenuItemData::Action("Texter", []() {})});
        with.onClick = [&ran]() { ++ran; };
        auto file = std::make_shared<UltraCanvasMenu>("File", 0, 0);
        file->SetMenuType(MenuType::PopupMenu);
        file->SetStyle(style);
        file->AddItem(with);
        file->AddItem(MenuItemData::Action("Copy", []() {}));
        file->OpenMenu(Point2Di(20, 0), *target, settings);
        Frames(app);
        auto fileWindow = Shared(app, target->GetPopupWindow(*file));
        const Point2Di row(40, style.paddingTop + style.itemHeight / 2);
        TEST("the menu with \"Open with\" has a window of its own", fileWindow != nullptr);
        if (fileWindow) {
            Pointer(app, fileWindow, UCEventType::MouseMove, row);
            Frames(app);
            PopupElement* top = target->GetActivePopupElement();
            TEST("pointing at the row opens its submenu", top && top->element != file.get());
            Click(app, fileWindow, row);
            Frames(app);
            TEST("a click on the row runs its own action", ran == 1);
            TEST("and closes the menus", !file->IsVisible() && !target->GetActivePopupElement());
        }
        file->CloseAllSubmenus();
        file->CloseMenu();
        Frames(app);
    }

    // A standing popup - a dock: part of its window for good, in a window of
    // its own above the others
    {
        auto dock = std::make_shared<UltraCanvasContainer>("TestDock", 0, 0, 200, 60);
        dock->SetBackgroundColor(kMenuColor);
        PopupElementSettings standing;
        standing.standing = true;
        dock->SetBounds(Rect2Df(60, 40, 200, 60));
        target->OpenPopup(Point2Di(60, 40), *dock, standing);
        XRaiseWindow(display, static_cast<Window>(cover->GetNativeHandle()));
        Frames(app);
        UltraCanvasWindowBase* dockWindow = target->GetPopupWindow(*dock);
        TEST("a standing popup has a window of its own", dockWindow && dockWindow->GetConfig().standing);
        TEST("it is not the popup a click or Escape closes", !target->GetActivePopupElement());
        if (dockWindow) {
            auto dockPtr = Shared(app, dockWindow);
            const Window dockX = static_cast<Window>(dockWindow->GetNativeHandle());

            // With no window manager here to keep a dock over the others, the
            // order of the two is the one they were raised in.
            XRaiseWindow(display, dockX);
            Frames(app);
            int dockWindowX = 0, dockWindowY = 0;
            dockWindow->GetWindowPosition(dockWindowX, dockWindowY);
            const Color there = ScreenPixel(display, dockWindowX + 100, dockWindowY + 30);
            std::cerr << "  standing popup at " << dockWindowX << "," << dockWindowY << ", the screen there: " << int(there.r)
                      << "," << int(there.g) << "," << int(there.b) << std::endl;
            TEST("the screen shows it over the window in front",
                 NearlyEqual(there, kMenuColor));

            Click(app, target, Point2Di(300, 250));
            Frames(app);
            TEST("a click elsewhere leaves it open", target->GetPopupWindow(*dock) == dockWindow);
            UCEvent escape;
            escape.type = UCEventType::KeyDown;
            escape.virtualKey = UCKeys::Escape;
            escape.targetWindow = target;
            escape.nativeWindowHandle = target->GetNativeHandle();
            app.DispatchEvent(escape);
            Frames(app);
            TEST("so does Escape", target->GetPopupWindow(*dock) == dockWindow && dock->IsPopupElement());

            // Only a part of it takes the pointer: what is beside that part
            // is the window under it.
            target->SetPopupInputRegion(*dock, {Rect2Di(0, 30, 200, 30)});
            Frames(app);
            int count = 0, ordering = 0;
            XRectangle* rects = XShapeGetRectangles(display, dockX, ShapeInput, &count, &ordering);
            TEST("its input region is what it was told",
                 count == 1 && rects && rects[0].y == 30 && rects[0].height == 30 && rects[0].width == 200);
            if (rects) XFree(rects);
            dock->SetBackgroundColor(Color(31, 161, 61));   // drawn anew
            dock->RequestRedraw();
            Frames(app);
            rects = XShapeGetRectangles(display, dockX, ShapeInput, &count, &ordering);
            TEST("and stays so when it is drawn again", count == 1 && rects && rects[0].y == 30);
            if (rects) XFree(rects);

            // A menu opens over it, and closing that leaves it
            menu->OpenMenu(Point2Di(60, 40), *target, settings);
            Frames(app);
            UltraCanvasWindowBase* over = target->GetPopupWindow(*menu);
            TEST("a menu opens above it",
                 over && StackIndex(display, static_cast<Window>(over->GetNativeHandle())) > StackIndex(display, dockX));
            TEST("the menu is the popup that closes", target->GetActivePopupElement() &&
                                                       target->GetActivePopupElement()->element == menu.get());
            Click(app, target, Point2Di(300, 250));
            Frames(app);
            TEST("the click that closes the menu leaves it open",
                 !menu->IsVisible() && target->GetPopupWindow(*dock) == dockWindow);

            target->ClosePopup(*dock, ClosePopupReason::Manual);
            Frames(app);
            TEST("its owner closes it", !target->GetPopupWindow(*dock) && dockPtr &&
                                         dockPtr->GetState() == WindowState::Closed);
        }
    }

    // A popup's window is no application window: with the other window
    // closed, closing the one the menu belongs to ends the application
    menu->OpenMenu(Point2Di(60, 40), *target, settings);
    Frames(app);
    auto lastWindow = Shared(app, target->GetPopupWindow(*menu));
    TEST("open once more", lastWindow != nullptr);
    cover->Close();
    TEST("closing the last window ends the application, its popup's window regardless",
         app.ClosingEndsApplication(target.get()));
    target->Close();
    TEST("closing the window closes its popup's window",
         lastWindow && lastWindow->GetState() == WindowState::Closed);
    bool liveLeft = false;
    for (const auto& window : app.GetWindows()) {
        if (window && window->GetState() != WindowState::Closed) liveLeft = true;
    }
    TEST("no window is left open to keep Run() going", !liveLeft);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Results: " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
#endif
}
