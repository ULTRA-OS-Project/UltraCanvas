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
// - more applications than the screen is wide: it stays inside the screen and
//   its icons keep their size;
// - a right click on its ground asks for the bar's menu;
// - another size and other items are taken over in place, its window kept.
//
// Needs a display; skips without one, and fails there under
// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1.
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopDock.h"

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
    const Rect2Df place = b.dock->FloatingPlace();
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
    const Rect2Df place = b.dock->FloatingPlace();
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
    auto name = b.Name();
    Check(name && name->IsVisible() && name->GetText() == "Running 1", "its name is shown");
    const Rect2Df over = name ? name->GetBoundsInWindow() : Rect2Df();
    Check(over.y + over.height <= grown.y && std::fabs(over.x + over.width / 2.0f - at) < 2.0f, "over the icon");

    b.MoveTo(at, middle - 300);
    Check(b.Until([&] { return std::fabs(b.Item(b.running, 1).width - rest.width) < 0.1f; }),
          "the pointer away, it goes back to its size");
    Check(name && !name->IsVisible(), "and the name goes");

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
    const Rect2Df place = b.dock->FloatingPlace();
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
    Rect2Df place = b.dock->FloatingPlace();
    Check(static_cast<int>(place.height) == large.Measures().Thickness(), "the dock is as high as that size is");
    const float middle = b.Middle(b.running, 1);
    const float before = b.Item(b.running, 1).width;
    b.MoveTo(middle, place.y + place.height / 2.0f);
    b.For(std::chrono::milliseconds(250));
    Check(b.Item(b.running, 1).width == before && !b.Name()->IsVisible(), "told not to, its icons do not grow and name nothing");

    b.Fill(DockSettings(), 60);
    place = b.dock->FloatingPlace();
    Check(place.x >= 0 && place.x + place.width <= kWidth, "sixty applications: it stays inside the screen");
    b.MoveTo(kWidth / 2.0f, place.y + place.height / 2.0f);
    b.For(std::chrono::milliseconds(250));
    Check(!b.dock->IsGrown(), "and its icons, which scroll then, keep their size");
    const Rect2Df last = b.Item(b.pinned, 1);
    Check(last.x + last.width <= kWidth, "the pinned ones stay in sight");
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

    bench.dock->CloseDock();
    bench.For(std::chrono::milliseconds(30));
    Check(!bench.dock->IsOpen() && !bench.desktop->GetPopupWindow(*bench.dock), "closed, its window goes");
    bench.desktop->Close();
    std::cout << (g_failures ? "FAILED" : "all passed") << std::endl;
    return g_failures ? 1 : 0;
}
