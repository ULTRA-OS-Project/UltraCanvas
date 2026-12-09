// Tests/ScreenWindowStackTest.cpp
// UltraCanvasScreenWindowStack: which of a phone's windows has the screen.
//
// Android and iOS give an application one screen-sized surface, and every
// window fills it. Both backends sent every touch and key to the first window
// made, whatever was shown over it: UltraCanvas Demo's About window, modal
// over its main window, was drawn and its OK button could not be pressed.
// The stack both backends now keep is a template over the window type, so
// the order is checked here with windows that are nothing but a visibility
// flag. Needs no display.
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasScreenWindowStack.h"

#include <iostream>
#include <string>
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

namespace {

    struct FakeWindow {
        std::string name;
        bool visible = false;
        bool waits = false;   // hidden by the platform, to be shown again by it
        bool IsWindowVisible() { return visible; }
    };

    using Stack = UltraCanvasScreenWindowStack<FakeWindow>;

    // A stack and the names of the windows its callback was called for.
    struct Fixture {
        Stack stack;
        std::vector<std::string> changes;
        Fixture() {
            stack.onScreenChanged = [this](FakeWindow* top) { changes.push_back(top->name); };
        }
        void Show(FakeWindow& w) { w.visible = true; stack.Raise(&w); }
        void Hide(FakeWindow& w) { w.visible = false; stack.Refresh(); }
        FakeWindow* Input() {
            return stack.InputWindow([](const FakeWindow* w) { return w->waits; });
        }
    };

    using Names = std::vector<std::string>;

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Screen Window Stack Suite"            << std::endl;
    std::cerr << "========================================" << std::endl;

    // ===== The demo's start: the main window, then the About window =====
    {
        Fixture f;
        FakeWindow main{"main"}, about{"about"};
        TEST("an empty stack has no input window", f.Input() == nullptr && f.stack.Empty());

        f.stack.Add(&main);
        TEST("a window that was only created does not have the screen",
             f.stack.TopVisible() == nullptr && f.changes.empty());
        TEST("but it is where input goes meanwhile", f.Input() == &main);

        f.Show(main);
        TEST("shown, it has the screen", f.stack.HasScreen(&main) && f.changes == Names{"main"});

        f.stack.Add(&about);
        TEST("a second window, not yet shown, takes nothing",
             f.stack.HasScreen(&main) && f.Input() == &main && f.changes == Names{"main"});

        f.Show(about);
        TEST("shown over the first, the second has the screen and the input",
             f.stack.HasScreen(&about) && !f.stack.HasScreen(&main) && f.Input() == &about);
        TEST("the change was told once", (f.changes == Names{"main", "about"}));

        f.Hide(about);
        TEST("hidden, it uncovers the first", f.stack.HasScreen(&main) && f.Input() == &main &&
                                             (f.changes == Names{"main", "about", "main"}));

        f.Show(about);
        f.stack.Remove(&about);
        TEST("destroyed while on screen, it uncovers the first",
             f.stack.HasScreen(&main) && !f.stack.Contains(&about) &&
             (f.changes == Names{"main", "about", "main", "about", "main"}));

        f.stack.Remove(&about);
        f.stack.Raise(&about);
        TEST("a window that is not in the stack is ignored",
             f.stack.Windows().size() == 1 && f.changes.size() == 5);
        TEST("no window has the screen for a null pointer", !f.stack.HasScreen(nullptr));
    }

    // ===== Raising, and a covered window going away =====
    {
        Fixture f;
        FakeWindow a{"a"}, b{"b"}, c{"c"};
        f.stack.Add(&a); f.stack.Add(&b); f.stack.Add(&c);
        f.Show(a); f.Show(b); f.Show(c);
        f.changes.clear();

        f.stack.Raise(&a);
        TEST("a raised window goes to the top, the others keeping their order",
             (f.stack.Windows() == std::vector<FakeWindow*>{&b, &c, &a}) && f.changes == Names{"a"});

        f.stack.Raise(&a);
        TEST("raising the top window again changes nothing", f.changes == Names{"a"});

        f.Hide(b);
        f.stack.Remove(&c);
        TEST("a covered window hidden or destroyed changes nothing on screen",
             f.stack.HasScreen(&a) && f.changes == Names{"a"});

        f.Hide(a);
        TEST("with every window hidden none has the screen",
             f.stack.TopVisible() == nullptr && f.changes == Names{"a"});
        TEST("input then goes to the last one made", f.Input() == &a);

        b.waits = true;
        TEST("or to the topmost one that waits to be shown again", f.Input() == &b);

        f.Show(b);
        TEST("the screen going from nobody to a window is told", (f.changes == Names{"a", "b"}));
    }

    // ===== The surface going and coming back: every window, in order =====
    {
        Fixture f;
        FakeWindow main{"main"}, dialog{"dialog"}, hidden{"hidden"};
        f.stack.Add(&main); f.stack.Add(&hidden); f.stack.Add(&dialog);
        f.Show(main); f.Show(dialog);
        f.changes.clear();

        // Backgrounded: each visible window is hidden by the platform.
        std::vector<std::string> visited;
        f.stack.ForEach([&](FakeWindow* w) {
            visited.push_back(w->name);
            if (w->visible) { w->visible = false; w->waits = true; f.stack.Refresh(); }
        });
        // Showing a window raised it: the one never shown is at the bottom.
        TEST("every window is visited, bottom first", (visited == Names{"hidden", "main", "dialog"}));
        TEST("none is told it has the screen while they all go",
             f.changes.empty() && f.stack.TopVisible() == nullptr);
        TEST("input waits with the one that was on top", f.Input() == &dialog);

        // Back: each window that waited is shown again, which raises it.
        f.stack.ForEach([&](FakeWindow* w) {
            if (w->waits) { w->waits = false; f.Show(*w); }
        });
        TEST("shown again in turn, the one that was on top is on top",
             f.stack.HasScreen(&dialog) && (f.stack.Windows() == std::vector<FakeWindow*>{&hidden, &main, &dialog}));
        TEST("and the screen's window is told once, afterwards", f.changes == Names{"dialog"});

        // A window destroyed by another's callback is not visited.
        visited.clear();
        f.stack.ForEach([&](FakeWindow* w) {
            visited.push_back(w->name);
            if (w == &hidden) f.stack.Remove(&dialog);
        });
        TEST("a window destroyed during the visit is skipped", (visited == Names{"hidden", "main"}));
        TEST("and the window beneath it has the screen afterwards",
             f.stack.HasScreen(&main) && (f.changes == Names{"dialog", "main"}));
    }

    // ===== Without a callback =====
    {
        Stack stack;
        FakeWindow w{"w"};
        stack.Add(&w);
        w.visible = true;
        stack.Raise(&w);
        stack.Remove(&w);
        TEST("a stack nobody listens to works", stack.Empty() && stack.TopVisible() == nullptr);
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
