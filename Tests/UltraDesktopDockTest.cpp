// Tests/UltraDesktopDockTest.cpp
// UltraDesktop's dock: how much of the screen it takes, and what it does
// under the pointer.
//
// The dock was part of the desktop's window, below every other one, and the
// work area ended above the gaps around it too - 88 px of a 1080 px screen.
// It is a window of its own above the programs' now, and this opens one on a
// window that stands for the desktop and checks what a person sees:
//
// - it is above the other windows, and only what is seen of it takes the
//   pointer - a click beside it or above it goes to the window there;
// - its icons grow under the pointer, and the name of the application is over
//   the one pointed at; away from it both go again;
// - a window that touches it has it lie down on the screen's edge, across the
//   whole width; no window there and it floats again;
// - told to hide it goes below the edge, and the pointer at the edge calls it;
//   told to go out of the way it does so for a window alone;
// - many applications: the icons stand closer together, then shrink, and the
//   whole stays inside the screen also while the pointer makes some grow - to
//   the size they always grow to; the dock keeps its height; only what even
//   the smallest have no room for scrolls;
// - a right click on its ground asks for the bar's menu;
// - another size and other items are taken over in place, its window kept.
//
// The taskbar that hides (UltraDesktopHidingBar) is the same kind of window:
//
// - on each edge: in sight, out of sight over its edge, called by the pointer
//   at the edge, gone again after it;
// - going out of the way for a window alone; away from a program that has the
//   whole screen;
// - beside a toolbar on the same edge: called at the screen's edge, in front
//   of the toolbar at no time.
//
// Needs a display; skips without one, and fails there under
// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopDock.h"
#include "UltraDesktopHidingBar.h"

#include "DisplayRequired.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

using namespace UltraCanvas;
using namespace UltraDesktop;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  ok   " : "  FAIL ") << what << std::endl;
    if (!condition) ++g_failures;
}

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
    using UltraCanvasApplication::ProcessTimers;
};

constexpr int kWidth = 1000;
constexpr int kHeight = 600;

struct Bench {
    TestApplication app;
    std::shared_ptr<UltraCanvasWindow> desktop;
    std::shared_ptr<UltraDesktopDock> dock;
    std::shared_ptr<UltraCanvasToolbar> apps, running, pinned;

    void Turn() {
        app.ProcessPostedTasks();
        app.ProcessTimers();
        const auto windows = app.GetWindows();
        for (const auto& window : windows) {
            if (window && window->IsCreated()) window->UpdateAndRender();
        }
    }
    void For(std::chrono::milliseconds time) {
        const auto until = std::chrono::steady_clock::now() + time;
        do {
            Turn();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        } while (std::chrono::steady_clock::now() < until);
    }
    // Until `done`, at most two seconds: a slow machine is no failure.
    bool Until(const std::function<bool()>& done) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (std::chrono::steady_clock::now() < until) {
            Turn();
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
        return done();
    }
    void Send(UCEventType type, float x, float y, UCMouseButton button = UCMouseButton::NoneButton) {
        UCEvent event;
        event.type = type;
        event.button = button;
        event.pointerWindow = Point2Di(static_cast<int>(x), static_cast<int>(y));
        event.pointer = event.pointerWindow;
        event.targetWindow = desktop;
        event.nativeWindowHandle = desktop->GetNativeHandle();
        app.DispatchEvent(event);
    }
    void MoveTo(float x, float y) { Send(UCEventType::MouseMove, x, y); }

    std::shared_ptr<UltraCanvasToolbar> Group(const std::string& id, const DockMeasures& size, int count) {
        auto group = std::make_shared<UltraCanvasToolbar>(id, 0, 0, 0, 0);
        ToolbarAppearance look = group->GetAppearance();
        look.itemSpacing = 6;
        group->SetAppearance(look);
        group->SetBorders(0);
        for (int i = 0; i < count; ++i) {
            auto item = group->AddButton(id + std::to_string(i), "", "", []() {});
            item->SetElementSize(Size2Df(static_cast<float>(size.button), static_cast<float>(size.button)));
            item->SetIconSize(size.icon, size.icon);
            item->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            item->SetAccessibleName(id + " " + std::to_string(i));
        }
        return group;
    }
    void Fill(const DockSettings& settings, int applications) {
        const DockMeasures size = settings.Measures();
        apps = Group("Apps", size, 1);
        running = Group("Running", size, applications);
        pinned = Group("Pinned", size, 2);
        dock->Fill(settings, {Color(70, 70, 70), Color(20, 20, 20), Color(255, 255, 255), Color(120, 120, 120),
                              Color(150, 150, 150), Color(90, 90, 90)}, 6, apps, running, pinned);
        For(std::chrono::milliseconds(60));
    }
    // An item as it is drawn now, in the desktop window's coordinates
    Rect2Df Item(const std::shared_ptr<UltraCanvasToolbar>& group, size_t i) { return group->GetItems()[i]->GetBoundsInWindow(); }
    std::shared_ptr<UltraCanvasLabel> Name() {
        for (const auto& child : dock->GetChildren()) {
            if (auto label = std::dynamic_pointer_cast<UltraCanvasLabel>(child)) return label;
        }
        return nullptr;
    }
    // Whether the dock takes the pointer there
    bool Takes(float x, float y) {
        const Point2Df at = dock->GetPositionInWindow();
        return dock->Contains(Point2Df(x - at.x, y - at.y));
    }
    float Middle(const std::shared_ptr<UltraCanvasToolbar>& group, size_t i) {
        const Rect2Df b = Item(group, i);
        return b.x + b.width / 2.0f;
    }
};

void TestFloating(Bench& b) {
    std::cout << "A floating dock" << std::endl;
    const DockSettings settings;
    const DockMeasures size = settings.Measures();
    const Rect2Df place = b.dock->PlaceInSight();
    Check(b.dock->HasOwnWindow() && b.desktop->GetPopupWindow(*b.dock)->GetConfig().standing,
          "it has a window of its own that stands over the others");
    Check(settings.Reserves() == size.Thickness() && settings.Reserves() <= 44,
          "the windows end above its own height and no more: " + std::to_string(settings.Reserves()) + " px");
    Check(std::fabs(place.x + place.width / 2.0f - kWidth / 2.0f) <= 1.0f, "it stands in the middle");
    Check(static_cast<int>(place.y + place.height) == kHeight - size.gap, "a gap above the screen's edge");
    Check(!b.desktop->GetActivePopupElement(), "it counts as no popup to close");

    const float middle = place.y + place.height / 2.0f;
    Check(b.Takes(place.x + 20, middle) && b.Takes(place.x + 20, kHeight - 1), "it takes the pointer, down to the screen's edge");
    Check(!b.Takes(place.x - 5, middle) && !b.Takes(place.x + 20, place.y - 5), "beside it and above it the pointer is another window's");
}

void TestPointer(Bench& b) {
    std::cout << "Under the pointer" << std::endl;
    const Rect2Df place = b.dock->PlaceInSight();
    const Rect2Df rest = b.Item(b.running, 1);
    const float at = rest.x + rest.width / 2.0f;
    const float middle = place.y + place.height / 2.0f;
    b.MoveTo(at, middle - 200);
    b.MoveTo(at, middle);
    Check(b.Until([&] { return b.Item(b.running, 1).width > rest.width * 1.8f; }),
          "the icon pointed at grows to twice its size");
    b.For(std::chrono::milliseconds(150));
    const Rect2Df grown = b.Item(b.running, 1);
    Check(std::fabs(grown.x + grown.width / 2.0f - at) < 2.0f, "under the pointer, not away from it");
    Check(std::fabs(grown.y + grown.height - (rest.y + rest.height)) < 1.0f, "upwards, out of the dock");
    Check(b.Takes(at, grown.y + 2), "and is clicked where it is seen");
    const float beside = b.Item(b.running, 0).width;
    Check(beside > rest.width * 1.05f && beside < grown.width, "the one beside it grows less");
    const auto ground1 = [&b] {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(b.running->GetItems()[1]);
        return button ? button->GetStyle().normalColor : Color();
    };
    Check(ground1() == Color(20, 20, 20), "without an icon it takes the dock's ground along, for its letter");
    auto name = b.Name();
    Check(name && name->IsVisible() && name->GetText() == "Running 1", "its name is shown");
    const Rect2Df over = name ? name->GetBoundsInWindow() : Rect2Df();
    Check(over.y + over.height <= grown.y && std::fabs(over.x + over.width / 2.0f - at) < 2.0f, "over the icon");

    b.MoveTo(at, middle - 300);
    Check(b.Until([&] { return std::fabs(b.Item(b.running, 1).width - rest.width) < 0.1f; }),
          "the pointer away, it goes back to its size");
    Check(name && !name->IsVisible(), "and the name goes");
    Check(b.Until([&] { return ground1().a == 0; }), "and so does the ground under it");

    int menus = 0;
    b.dock->onMenu = [&menus](int, int) { ++menus; };
    const float ground = place.x + 2;
    b.MoveTo(ground, middle);
    b.Send(UCEventType::MouseDown, ground, middle, UCMouseButton::Right);
    b.Send(UCEventType::MouseUp, ground, middle, UCMouseButton::Right);
    Check(menus == 1, "a right click on its ground asks for the menu");
    b.MoveTo(at, middle - 300);
    b.For(std::chrono::milliseconds(300));
}

void TestSurroundings(Bench& b) {
    std::cout << "With a window on it" << std::endl;
    const Rect2Df place = b.dock->PlaceInSight();
    b.dock->SetSurroundings(true, false);
    Check(b.Until([&] { return b.Takes(2, kHeight - 2) && b.Takes(kWidth - 2, kHeight - 2); }),
          "it lies on the edge, the whole width");
    b.For(std::chrono::milliseconds(300));
    Check(!b.Takes(place.x + 20, kHeight - DockSettings().Reserves() - 3),
          "no higher than what the windows leave it");
    b.dock->SetSurroundings(false, false);
    Check(b.Until([&] { return !b.Takes(2, kHeight - 2); }), "the window gone, it floats again");
    b.For(std::chrono::milliseconds(300));
    b.dock->SetSurroundings(false, true);
    Check(b.Until([&] { return b.dock->IsHidden(); }), "a program with the whole screen has it hidden");
    b.dock->SetSurroundings(false, false);
    Check(b.Until([&] { return !b.dock->IsHidden(); }), "until that is gone");
}

void TestHiding(Bench& b) {
    std::cout << "Hiding" << std::endl;
    DockSettings settings;
    settings.show = "hide";
    Check(settings.Reserves() == 0, "a dock that hides has the windows use the whole height");
    b.Fill(settings, 3);
    b.MoveTo(500, 100);
    Check(b.Until([&] { return b.dock->IsHidden(); }), "it goes while the pointer is elsewhere");
    b.For(std::chrono::milliseconds(300));
    const float middle = b.Middle(b.running, 1);
    Check(!b.Takes(middle, kHeight - 20), "and takes no pointer where it was");
    b.MoveTo(middle, kHeight - 1);
    Check(b.Until([&] { return !b.dock->IsHidden(); }), "the pointer at the screen's edge calls it");
    b.For(std::chrono::milliseconds(700));
    Check(!b.dock->IsHidden(), "it stays while the pointer is there");
    b.MoveTo(500, 100);
    Check(b.Until([&] { return b.dock->IsHidden(); }), "and goes again after it");

    settings.show = "dodge";
    b.Fill(settings, 3);
    b.dock->SetSurroundings(false, false);
    Check(b.Until([&] { return !b.dock->IsHidden(); }), "one that goes out of the way is seen while no window needs the place");
    b.For(std::chrono::milliseconds(600));
    Check(!b.dock->IsHidden(), "and stays");
    b.dock->SetSurroundings(true, false);
    Check(b.Until([&] { return b.dock->IsHidden(); }), "a window over its place, it goes");
    b.dock->SetSurroundings(false, false);
    Check(b.Until([&] { return !b.dock->IsHidden(); }), "and comes back after it");
}

void TestOtherContents(Bench& b) {
    std::cout << "Other sizes and contents" << std::endl;
    UltraCanvasWindowBase* window = b.desktop->GetPopupWindow(*b.dock);
    DockSettings large;
    large.size = "large";
    large.magnify = 100;
    large.names = false;
    b.Fill(large, 3);
    Check(b.desktop->GetPopupWindow(*b.dock) == window, "another size is taken over in the same window");
    Rect2Df place = b.dock->PlaceInSight();
    Check(static_cast<int>(place.height) == large.Measures().Thickness(), "the dock is as high as that size is");
    const float middle = b.Middle(b.running, 1);
    const float before = b.Item(b.running, 1).width;
    b.MoveTo(middle, place.y + place.height / 2.0f);
    b.For(std::chrono::milliseconds(250));
    Check(b.Item(b.running, 1).width == before && !b.Name()->IsVisible(), "told not to, its icons do not grow and name nothing");

    b.Fill(DockSettings(), 80);
    place = b.dock->PlaceInSight();
    Check(place.x >= 0 && place.x + place.width <= kWidth, "eighty applications: it stays inside the screen");
    b.MoveTo(kWidth / 2.0f, place.y + place.height / 2.0f);
    b.For(std::chrono::milliseconds(250));
    Check(!b.dock->IsGrown(), "and its icons, which scroll then, keep their size");
    const Rect2Df last = b.Item(b.pinned, 1);
    Check(last.x + last.width <= kWidth, "the pinned ones stay in sight");
}

void TestShrinking(Bench& b) {
    std::cout << "Many applications" << std::endl;
    const DockSettings settings;
    b.MoveTo(500, 50);   // off the dock: what it measures is at rest
    b.Fill(settings, 3);
    Check(b.Until([&] { return !b.dock->IsGrown(); }), "with the pointer elsewhere the icons are at rest");
    const Rect2Df few = b.Item(b.running, 1);
    const UltraDesktopDock::ItemSize full = b.dock->Items();
    Check(full.icon == settings.Measures().icon && full.button == settings.Measures().button && full.spacing == 6,
          "a few have the size of the setting");
    const float middle = b.dock->PlaceInSight().y + b.dock->PlaceInSight().height / 2.0f;
    // How high an icon grows with a few: with many it has to be the same.
    const auto grownIcon = [&](size_t i) {
        const float at = b.Middle(b.running, i);
        b.MoveTo(at, middle - 200);
        b.MoveTo(at, middle);
        b.For(std::chrono::milliseconds(300));
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(b.running->GetItems()[i]);
        return static_cast<float>(b.dock->Items().icon) * (button ? button->GetIconScale() : 0.0f);
    };
    const float usual = grownIcon(1);
    b.MoveTo(500, 50);
    b.For(std::chrono::milliseconds(250));

    UltraDesktopDock::ItemSize last = full;
    for (const int count : {18, 22, 26, 30, 34}) {
        b.Fill(settings, count);
        const std::string with = std::to_string(count) + " applications: ";
        const UltraDesktopDock::ItemSize size = b.dock->Items();
        std::cout << "  " << count << ": icon " << size.icon << ", button " << size.button << ", apart " << size.spacing
                  << std::endl;
        Check(size.button + size.spacing <= last.button + last.spacing && size.icon <= last.icon,
              with + "no larger than with fewer");
        Check(size.icon == full.icon || (size.spacing == 2 && size.button == size.icon + 4),
              with + "an icon shrinks only once they stand as close as they can");
        last = size;
        const Rect2Df place = b.dock->PlaceInSight();
        Check(place.x >= 0 && place.x + place.width <= kWidth && place.height == few.height + 8,
              with + "the dock is inside the screen, as high as ever");
        const Rect2Df first = b.Item(b.running, 0), second = b.Item(b.running, 1), end = b.Item(b.running, count - 1);
        Check(std::fabs(first.width - size.button) < 0.1f && std::fabs(second.x - first.x - size.button - size.spacing) < 0.1f &&
                  end.x + end.width <= b.Item(b.pinned, 0).x,
              with + "the items stand as they were measured");
        Check(std::fabs(first.y + first.height / 2.0f - middle) <= 1.0f, with + "in the middle of its height");
        const float grown = grownIcon(static_cast<size_t>(count / 2));
        Check(b.dock->IsGrown() && std::fabs(grown - usual) < 2.0f,
              with + "under the pointer an icon is as large as with a few: " + std::to_string(grown));
        const Rect2Df left = b.Item(b.apps, 0), right = b.Item(b.pinned, 1);
        Check(left.x >= 0 && right.x + right.width <= kWidth, with + "and the dock's ends stay on the screen then");
        b.MoveTo(500, 50);
        b.For(std::chrono::milliseconds(250));
    }
    Check(last.icon < full.icon, "many shrink the icons");

    // One that starts while the dock is open, and its end
    b.Fill(settings, 30);
    const UltraDesktopDock::ItemSize before = b.dock->Items();
    for (int i = 0; i < 2; ++i) {
        auto item = b.running->AddButton("late" + std::to_string(i), "", "", []() {});
        item->SetElementSize(Size2Df(static_cast<float>(full.button), static_cast<float>(full.button)));
        item->SetIconSize(full.icon, full.icon);
        item->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    }
    b.dock->Fit();
    b.For(std::chrono::milliseconds(60));
    Check(b.Item(b.running, 31).width == static_cast<float>(b.dock->Items().button) &&
              b.dock->Items().button < before.button, "one that joins is as small as the others, which make room for it");
    while (b.running->GetItemCount() > 3) b.running->RemoveItem(b.running->GetItemOrder().back());
    b.dock->Fit();
    b.For(std::chrono::milliseconds(60));
    Check(b.dock->Items() == full && b.Item(b.running, 1).width == few.width, "the others gone, they have their size again");
}

// ===== THE TASKBAR THAT HIDES =====

void TestHidingBar(Bench& b) {
    constexpr float kThick = 52;
    constexpr float kToolbar = 48;
    struct Case {
        TaskbarEdge edge;
        const char* name;
        float toolbar;       // of a toolbar on the same edge, at the screen's edge
        Rect2Df place;
        Point2Df inside, atEdge, away;
    };
    const Case cases[] = {
        {TaskbarEdge::Left, "left", 0, Rect2Df(0, 0, kThick, kHeight), {20, 300}, {0, 300}, {500, 300}},
        {TaskbarEdge::Right, "right", 0, Rect2Df(kWidth - kThick, 0, kThick, kHeight), {kWidth - 20, 300},
         {kWidth - 1, 300}, {500, 300}},
        {TaskbarEdge::Top, "top", 0, Rect2Df(0, 0, kWidth, kThick), {500, 20}, {500, 0}, {500, 300}},
        {TaskbarEdge::Bottom, "bottom", 0, Rect2Df(0, kHeight - kThick, kWidth, kThick), {500, kHeight - 20},
         {500, kHeight - 1}, {500, 300}},
        {TaskbarEdge::Bottom, "bottom, behind the toolbar", kToolbar,
         Rect2Df(0, kHeight - kToolbar - kThick, kWidth, kThick), {500, kHeight - kToolbar - 20}, {500, kHeight - 1},
         {500, 300}},
        {TaskbarEdge::Left, "left, behind the toolbar", kToolbar, Rect2Df(kToolbar, 0, kThick, kHeight),
         {kToolbar + 20, 300}, {0, 300}, {500, 300}},
    };
    auto bar = std::make_shared<UltraDesktopHidingBar>("Hiding");
    for (const Case& c : cases) {
        std::cout << "The taskbar that hides, " << c.name << std::endl;
        auto content = std::make_shared<UltraCanvasContainer>("Content", 0, 0, 0, 0);
        content->SetBackgroundColor(Color(70, 70, 70));
        const auto takes = [&bar](const Point2Df& at) {
            const Point2Df origin = bar->GetPositionInWindow();
            return bar->Contains(Point2Df(at.x - origin.x, at.y - origin.y));
        };
        b.MoveTo(c.away.x, c.away.y);
        bar->SetSurroundings(false, false);
        bar->Fill("dodge", c.edge, Color(90, 90, 90), content);
        bar->OpenOn(*b.desktop, c.place, kWidth, kHeight);
        b.For(std::chrono::milliseconds(600));
        Check(bar->HasOwnWindow() && !bar->IsHidden() && takes(c.inside),
              "out of the windows' way: in sight while none needs the place");
        Check(content->GetBoundsInWindow() == c.place, "in its place");
        bar->SetSurroundings(true, false);
        Check(b.Until([&] { return bar->IsHidden() && !takes(c.inside); }), "a window there: it goes");
        b.For(std::chrono::milliseconds(300));
        const Rect2Df gone = content->GetBoundsInWindow();
        Check(!gone.Intersects(Rect2Df(c.place.x + 3, c.place.y + 3, c.place.width - 6, c.place.height - 6)),
              "over its edge");
        b.MoveTo(c.atEdge.x, c.atEdge.y);
        Check(b.Until([&] { return !bar->IsHidden() && takes(c.inside); }), "the pointer at the screen's edge calls it");
        b.MoveTo(c.inside.x, c.inside.y);
        b.For(std::chrono::milliseconds(700));
        Check(!bar->IsHidden() && content->GetBoundsInWindow() == c.place, "it stays while the pointer is on it");
        if (c.toolbar > 0) {
            Check(!takes(c.atEdge), "the toolbar keeps its pointer");
            b.MoveTo(c.away.x, c.away.y);
            b.Until([&] { return bar->IsHidden(); });
            const float across = c.toolbar / 2.0f;
            if (IsVerticalEdge(c.edge)) b.MoveTo(across, 300);
            else b.MoveTo(500, kHeight - across);
            b.For(std::chrono::milliseconds(300));
            Check(bar->IsHidden(), "a pointer on the toolbar does not call it");
        }
        b.MoveTo(c.away.x, c.away.y);
        Check(b.Until([&] { return bar->IsHidden(); }), "and goes after it");
        bar->SetSurroundings(false, false);
        Check(b.Until([&] { return !bar->IsHidden(); }), "the window gone, it comes back");

        bar->Fill("hide", c.edge, Color(90, 90, 90), content);
        bar->OpenOn(*b.desktop, c.place, kWidth, kHeight);
        bar->SetSurroundings(false, false);
        Check(b.Until([&] { return bar->IsHidden(); }), "told to hide, it does with no window there too");
        b.For(std::chrono::milliseconds(300));
        bar->SetSurroundings(true, true);
        b.For(std::chrono::milliseconds(50));
        b.MoveTo(c.atEdge.x, c.atEdge.y);
        b.For(std::chrono::milliseconds(300));
        Check(bar->IsHidden(), "a program with the whole screen keeps the edge");
        bar->SetSurroundings(false, false);
        b.MoveTo(c.away.x, c.away.y);
        b.For(std::chrono::milliseconds(50));
    }
    UltraCanvasWindowBase* window = b.desktop->GetPopupWindow(*bar);
    bar->CloseBar();
    b.For(std::chrono::milliseconds(30));
    Check(window && !bar->IsOpen() && !b.desktop->GetPopupWindow(*bar), "closed, its window goes");
}

}  // namespace

int main() {
    std::cout << "=== UltraDesktop dock test ===" << std::endl;
#if defined(__linux__) && !defined(__ANDROID__)
    const bool display = std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY");
#else
    const bool display = true;
#endif
    const auto skip = [](const char* why) {
        if (UltraCanvas::DisplayTest::DisplayRequired()) {
            std::cout << "  FAIL a display was required, and " << why << std::endl;
            return 1;
        }
        std::cout << "skipped: " << why << std::endl;
        return 0;
    };
    if (!display) return skip("there is none");
    Bench bench;
    if (!bench.app.Initialize("UltraDesktopDockTest")) return skip("the application would not initialise");
    WindowConfig config;
    config.title = "Desktop";
    config.type = WindowType::Borderless;
    config.x = 0;
    config.y = 0;
    config.width = kWidth;
    config.height = kHeight;
    bench.desktop = CreateWindow(config);
    if (!bench.desktop || !bench.desktop->IsCreated()) return skip("no window could be created");
    bench.desktop->Show();
    bench.dock = std::make_shared<UltraDesktopDock>("Dock");
    bench.Fill(DockSettings(), 3);
    bench.dock->OpenOn(*bench.desktop, kWidth, kHeight);
    bench.For(std::chrono::milliseconds(150));

    TestFloating(bench);
    TestPointer(bench);
    TestSurroundings(bench);
    TestHiding(bench);
    TestOtherContents(bench);
    TestShrinking(bench);

    bench.dock->CloseBar();
    bench.For(std::chrono::milliseconds(30));
    Check(!bench.dock->IsOpen() && !bench.desktop->GetPopupWindow(*bench.dock), "closed, its window goes");
    TestHidingBar(bench);
    bench.desktop->Close();
    std::cout << (g_failures ? "FAILED" : "all passed") << std::endl;
    return g_failures ? 1 : 0;
}
