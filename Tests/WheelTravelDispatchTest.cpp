// Tests/WheelTravelDispatchTest.cpp
// A wheel event that measured its travel (UCEvent::wheelNotches) - a
// fraction of a notch from a touchpad on Windows, macOS, Wayland and the web -
// and what the application makes of it before an element sees it.
//
// The rules this guards:
//  - An element that counts steps never sees a fraction: its OnEvent gets a
//    MouseWheel event with whole steps in wheelDelta, and wheelNotches 0,
//    each time the travel adds up to one. Ten tenths are one step - not ten,
//    which is what a touchpad's every small move used to be on Windows.
//  - An element that takes travel (OnWheelTravel) gets every event as it
//    comes, and no step event for that travel.
//  - A scroll view scrolls by the travel: a fraction of a notch moves its
//    share at once, a whole notch glides the distance it always did.
//  - The wheel climbs from the element under the pointer as it always has:
//    travel a child does not take reaches the scroll view around it.
//  - A step-counting element and the scroll view around it do not both
//    answer one swipe: once the element has taken a step, the view is no
//    longer offered the travel in between.
//  - A wheel turned round, or left to rest, starts a new count.
//  - A list view scrolls its rows by the travel.
//  - A window's event filter for the wheel sees travel an element takes.
//  - A sideways wheel's travel goes on as whole steps.
//  - An event with no measure (X11's wheel buttons) goes the way it always
//    went.
//
// Also, without a window: UltraCanvasWheelSteps, the scrollbar's
// ScrollByTravel, and the third a touch surface's travel counts for in a zoom.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasScrollbar.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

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

using Clock = std::chrono::steady_clock;

bool Near(double value, double expected, double tolerance = 0.001) {
    return std::abs(value - expected) <= tolerance;
}

// The timers (a glide runs on one), which Run() would fire.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessTimers;
};

// An element as every one written before travel was measured: it counts
// the wheel in steps, in OnEvent.
class StepCounter : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    bool takes = true;        // whether it answers the wheel
    int events = 0;           // MouseWheel events seen
    int steps = 0;            // their wheelDelta, added up
    bool sawFraction = false; // a wheelNotches that was not 0
    bool OnEvent(const UCEvent& event) override {
        if (event.type != UCEventType::MouseWheel) return false;
        ++events;
        steps += event.wheelDelta;
        if (event.wheelNotches != 0.0f) sawFraction = true;
        return takes;
    }
    void Clear() { events = steps = 0; sawFraction = false; }
};

// An element that moves by an amount.
class TravelTaker : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    int travelEvents = 0;
    double travel = 0.0;
    int wheelEvents = 0;      // MouseWheel through OnEvent
    bool OnWheelTravel(const UCEvent& event) override {
        ++travelEvents;
        travel += event.WheelTravel();
        return true;
    }
    bool OnEvent(const UCEvent& event) override {
        if (event.type != UCEventType::MouseWheel) return false;
        ++wheelEvents;
        return true;
    }
    void Clear() { travelEvents = wheelEvents = 0; travel = 0.0; }
};

struct Harness {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    Clock::time_point now = Clock::now();

    // A wheel event at `at`, `ms` after the one before. `notches` 0 is an
    // event with no measure, `delta` its whole steps.
    void Wheel(Point2Di at, float notches, int delta = 0, int ms = 10,
               UCEventType type = UCEventType::MouseWheel) {
        now += std::chrono::milliseconds(ms);
        UCEvent e;
        e.type = type;
        e.wheelNotches = notches;
        e.wheelDelta = delta != 0 ? delta : (notches < 0.0f ? -1 : 1);
        e.timestamp = now;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }

    void RunTimers(int ms) {
        const auto end = Clock::now() + std::chrono::milliseconds(ms);
        while (Clock::now() < end) {
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }

    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
};

Point2Di Centre(const UltraCanvasUIElement& e) {
    const Rect2Df b = e.GetBoundsInWindow();
    return Point2Di(static_cast<int>(b.x + b.width / 2), static_cast<int>(b.y + b.height / 2));
}

void TestWheelSteps() {
    const Clock::time_point t0 = Clock::now();
    auto at = [&](int ms) { return t0 + std::chrono::milliseconds(ms); };

    UltraCanvasWheelSteps steps;
    int whole = 0;
    for (int i = 0; i < 9; ++i) whole += steps.Add(0.1, at(i * 10));
    TEST("steps: nine tenths of a notch are no step", whole == 0);
    TEST("steps: the tenth makes one", steps.Add(0.1, at(90)) == 1);
    TEST("steps: a detent is a step", steps.Add(1.0, at(200)) == 1);
    TEST("steps: two and a half notches are two", steps.Add(2.5, at(210)) == 2);
    TEST("steps: ... and the half waits for the next", steps.Add(0.5, at(220)) == 1);
    TEST("steps: down counts down", steps.Add(-1.0, at(230)) == -1);

    UltraCanvasWheelSteps turned;
    turned.Add(0.6, at(0));
    TEST("steps: turned round, the wheel starts a new count", turned.Add(-0.6, at(10)) == 0);
    TEST("steps: ... which the same way again completes", turned.Add(-0.4, at(20)) == -1);

    UltraCanvasWheelSteps rested;
    rested.Add(0.6, at(0));
    TEST("steps: what is left after a rest is dropped", rested.Add(0.6, at(5000)) == 0);
    TEST("steps: ... and the count goes on from there", rested.Add(0.4, at(5010)) == 1);

    UCEvent plain;
    plain.type = UCEventType::MouseWheel;
    plain.wheelDelta = -3;
    UltraCanvasWheelSteps passes;
    TEST("steps: an event with no measure is its wheelDelta", passes.Add(plain) == -3);

    // A zoom takes a third of a touch surface's travel.
    UCEvent wheel;
    wheel.type = UCEventType::MouseWheel;
    wheel.wheelDelta = 1;
    wheel.wheelNotches = 0.9f;
    wheel.timestamp = at(0);
    UltraCanvasWheelZoomStep zoom;
    TEST("zoom: a wheel's travel counts in full", Near(zoom.Weight(wheel), 0.9));
    wheel.wheelTouchpad = true;
    TEST("zoom: a touch surface's travel counts a third", Near(zoom.Weight(wheel), 0.3));
}

void TestScrollbarTravel() {
    UltraCanvasScrollbar bar("bar", 0, 0, 12, 200, ScrollbarOrientation::Vertical);
    bar.SetScrollDimensions(200, 2000);
    ScrollbarStyle style = bar.GetStyle();
    const int notch = style.scrollSpeed * std::max(1, style.wheelScrollLines);

    bar.ScrollByTravel(-0.5f);
    TEST("scrollbar: half a notch down moves half a notch's distance at once",
         bar.GetScrollPosition() == notch / 2);
    bar.ScrollByTravel(0.25f);
    TEST("scrollbar: a quarter back up moves a quarter back",
         bar.GetScrollPosition() == notch / 2 - notch / 4);
    bar.SetScrollPosition(0);
    // Parts of a pixel are kept: a hundred hundredths are one notch.
    for (int i = 0; i < 100; ++i) bar.ScrollByTravel(-0.01f);
    TEST("scrollbar: a hundred hundredths of a notch are a notch (" +
         std::to_string(bar.GetScrollPosition()) + " of " + std::to_string(notch) + ")",
         std::abs(bar.GetScrollPosition() - notch) <= 1);
    TEST("scrollbar: no travel is no move", !bar.ScrollByTravel(0.0f));
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Wheel Travel Dispatch Suite"            << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("WheelTravelDispatchTest")) SKIP_ALL("application would not initialise");

    TestWheelSteps();
    TestScrollbarTravel();

    WindowConfig cfg;
    cfg.title = "WheelTravelDispatchTest";
    cfg.width = 800;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    // Two elements on the window itself ...
    auto counter = std::make_shared<StepCounter>("counter", 20, 20, 150, 100);
    auto taker = std::make_shared<TravelTaker>("taker", 200, 20, 150, 100);
    window->AddChild(counter);
    window->AddChild(taker);

    // ... and a scroll view with three more in it: one that takes nothing,
    // one that counts steps and takes them, one that takes travel.
    auto view = CreateScrollableContainer("view", 20, 160, 400, 300);
    auto passive = std::make_shared<StepCounter>("passive", 0, 0, 360, 80);
    passive->takes = false;
    auto stepper = std::make_shared<StepCounter>("stepper", 0, 100, 360, 80);
    auto inner = std::make_shared<TravelTaker>("inner", 0, 200, 360, 80);
    auto filler = std::make_shared<StepCounter>("filler", 0, 300, 360, 1700);
    filler->takes = false;
    view->AddChild(passive);
    view->AddChild(stepper);
    view->AddChild(inner);
    view->AddChild(filler);
    window->AddChild(view);
    h.Frame();

    const int notch = view->GetVerticalScrollBar().GetStyle().scrollSpeed *
                      std::max(1, view->GetVerticalScrollBar().GetStyle().wheelScrollLines);
    auto scrollY = [&view] { return view->GetVerticalScrollPosition(); };

    // ===== An element that counts steps =====
    const Point2Di onCounter = Centre(*counter);
    for (int i = 0; i < 9; ++i) h.Wheel(onCounter, 0.1f);
    TEST("nine tenths of a notch: the step counter has seen nothing", counter->events == 0);
    h.Wheel(onCounter, 0.1f);
    TEST("the tenth tenth: one wheel event", counter->events == 1);
    TEST("... of one step", counter->steps == 1);
    TEST("... and no fraction in it", !counter->sawFraction);
    counter->Clear();
    h.Wheel(onCounter, 1.0f);
    TEST("a wheel's detent, measured: one step", counter->events == 1 && counter->steps == 1);
    counter->Clear();
    h.Wheel(onCounter, -2.5f);
    TEST("two and a half notches down in one event: two steps down",
         counter->events == 1 && counter->steps == -2);
    counter->Clear();
    h.Wheel(onCounter, 0.0f, 1);
    TEST("an event with no measure: as it always went", counter->events == 1 && counter->steps == 1);
    counter->Clear();

    // A wheel turned round starts a new count; so does a rest.
    h.Wheel(onCounter, 0.6f, 0, 2000);   // (after a rest, so the half above is gone)
    h.Wheel(onCounter, -0.6f);
    TEST("six tenths up, six down: no step", counter->events == 0);
    h.Wheel(onCounter, 0.6f, 0, 2000);
    h.Wheel(onCounter, 0.6f, 0, 2000);
    TEST("six tenths, a rest, six tenths: no step", counter->events == 0);
    counter->Clear();

    // ===== An element that takes travel =====
    const Point2Di onTaker = Centre(*taker);
    h.now += std::chrono::milliseconds(2000);
    for (int i = 0; i < 10; ++i) h.Wheel(onTaker, 0.1f);
    TEST("ten tenths over a travel taker: ten calls", taker->travelEvents == 10);
    TEST("... a notch of travel in all", Near(taker->travel, 1.0));
    TEST("... and no step event for it", taker->wheelEvents == 0);
    taker->Clear();
    h.Wheel(onTaker, 0.0f, 1);
    TEST("an event with no measure reaches its OnEvent, not OnWheelTravel",
         taker->wheelEvents == 1 && taker->travelEvents == 0);
    taker->Clear();

    // ===== A scroll view =====
    const Point2Di onPassive = Centre(*passive);
    h.now += std::chrono::milliseconds(2000);
    h.Wheel(onPassive, -0.25f);
    TEST("a quarter notch over a child that takes nothing scrolls the view a quarter (" +
         std::to_string(scrollY()) + ")", scrollY() == notch / 4);
    TEST("... at once, with no glide", !view->GetVerticalScrollBar().IsScrollAnimating());
    h.Wheel(onPassive, 0.25f);
    TEST("a quarter back scrolls it back", scrollY() == 0);
    TEST("the child was offered no step on the way", passive->events == 0);
    h.Wheel(onPassive, -1.0f, 0, 2000);
    TEST("a whole notch glides", view->GetVerticalScrollBar().IsScrollAnimating());
    h.RunTimers(400);
    TEST("... the distance a notch always scrolled (" + std::to_string(scrollY()) + ")",
         scrollY() == notch);
    TEST("the child that takes nothing saw the step, and left it", passive->events == 1);
    view->ScrollToVertical(0);
    passive->Clear();

    // Travel the element under the pointer takes stays with it.
    h.now += std::chrono::milliseconds(2000);
    h.Wheel(Centre(*inner), -0.5f);
    TEST("travel a child takes does not scroll the view", scrollY() == 0 && inner->travelEvents == 1);
    inner->Clear();

    // ===== A step-counting element inside the scroll view =====
    const Point2Di onStepper = Centre(*stepper);
    h.now += std::chrono::milliseconds(2000);
    h.Wheel(onStepper, -0.5f);
    const int leaked = scrollY();
    TEST("before it ever took a step, the travel over it scrolls the view", leaked == notch / 2);
    h.Wheel(onStepper, -0.5f);
    TEST("the travel adds up to a step: the element takes it", stepper->events == 1 && stepper->steps == -1);
    TEST("... and that event scrolls nothing", scrollY() == leaked);
    TEST("... nor shows it a fraction", !stepper->sawFraction);
    h.Wheel(onStepper, -0.5f);
    TEST("from then on the view is not offered the travel in between", scrollY() == leaked);
    h.Wheel(onStepper, -0.5f);
    TEST("... and the element goes on counting steps", stepper->events == 2 && stepper->steps == -2);
    TEST("... with the view where it was", scrollY() == leaked);
    // It stops answering (a mode in which the wheel is not its own): the
    // view gets the steps it leaves, whole, as before travel was measured.
    stepper->takes = false;
    view->ScrollToVertical(0);
    h.Wheel(onStepper, -0.5f, 0, 2000);
    TEST("an element that took steps before and leaves this one: no travel for the view", scrollY() == 0);
    h.Wheel(onStepper, -0.5f);
    h.RunTimers(400);
    TEST("... which scrolls by the whole step instead (" + std::to_string(scrollY()) + ")",
         scrollY() == notch);
    view->ScrollToVertical(0);

    // ===== A list view =====
    {
        auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
        model->SetColumns({ ListColumnDef("Words", 280) });
        std::vector<MultiColumnListItem> items;
        for (int i = 0; i < 80; ++i) items.push_back(MultiColumnListItem({ "Row " + std::to_string(i) }));
        model->SetItems(std::move(items));
        auto table = std::make_shared<UltraCanvasListView>("table", 440, 160, 300, 220);
        table->SetModel(model);
        window->AddChild(table);
        h.Frame();
        const Point2Di onTable = Centre(*table);
        h.now += std::chrono::milliseconds(2000);
        h.Wheel(onTable, -0.5f);
        const int half = table->GetVerticalScrollOffset();
        TEST("list view: half a notch scrolls its rows at once (" + std::to_string(half) + ")", half > 0);
        h.Wheel(onTable, -0.5f);
        TEST("list view: the second half as far again", table->GetVerticalScrollOffset() == 2 * half);
        h.Wheel(onTable, 0.0f, -1, 2000);
        h.RunTimers(400);
        TEST("list view: an unmeasured notch scrolls what the two halves did (" +
             std::to_string(table->GetVerticalScrollOffset()) + ")",
             table->GetVerticalScrollOffset() == 4 * half);
    }

    // ===== A window event filter =====
    // One that notes activity must see a scroll an element takes as travel,
    // for which no step event follows.
    {
        int seen = 0, seenTravel = 0;
        window->InstallEventFilter("wheel-test-activity", [&](const UCEvent& e) {
            ++seen;
            if (e.wheelNotches != 0.0f) ++seenTravel;
            return false;
        }, {UCEventType::MouseWheel});
        h.now += std::chrono::milliseconds(2000);
        h.Wheel(onTaker, 0.1f);
        TEST("a wheel filter sees travel an element takes", seen >= 1 && seenTravel >= 1);
        TEST("... and passes it on", taker->travelEvents == 1);
        taker->Clear();
        window->UnInstallWindowEventFilter("wheel-test-activity");
    }

    // ===== A sideways wheel =====
    int sideways = 0, sidewaysSteps = 0;
    bool sidewaysFraction = false;
    window->InstallEventFilter("wheel-test-sideways", [&](const UCEvent& e) {
        ++sideways;
        sidewaysSteps += e.wheelDelta;
        if (e.wheelNotches != 0.0f) sidewaysFraction = true;
        return true;
    }, {UCEventType::MouseWheelHorizontal});
    h.now += std::chrono::milliseconds(2000);
    for (int i = 0; i < 9; ++i) h.Wheel(onCounter, 0.1f, 0, 10, UCEventType::MouseWheelHorizontal);
    TEST("sideways: nine tenths are no event", sideways == 0);
    h.Wheel(onCounter, 0.1f, 0, 10, UCEventType::MouseWheelHorizontal);
    TEST("sideways: the tenth makes one step", sideways == 1 && sidewaysSteps == 1 && !sidewaysFraction);

    std::cerr << "========================================" << std::endl;
    std::cerr << testCount << " checks, " << failCount << " failed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
