// Tests/UltraDesktopAppStarterTest.cpp
// UltraDesktop's Apps window: a card per category, a window that fits them,
// and the user's place kept when the page is built again - which it is on
// every keystroke in the filter box, on every new list of applications, and
// after every application moved to another category.
//
// The window used to make a fresh scrolling area each time, so the place the
// user had scrolled to went with the elements that were thrown away. Nothing
// could catch that: the window read the machine's own .desktop files and
// opened a window of its own, with no way in for a fixture.
// Hooks::applications is that way in - a list handed to the window, with
// nothing read from disk - and UltraDesktopAppStarter::Window() lets a test
// look the page's elements up by their identifiers.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where a
// skip would pass for a run.
// Version: 2.0.0 - the cards, the fitted and centred window; the tree view is gone
// Version: 1.0.0
// Last Modified: 2026-12-03
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"
#include "UltraDesktopAppStarter.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraDesktop;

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

UCDesktopEntry Entry(const std::string& name, std::vector<std::string> categories) {
    UCDesktopEntry entry;
    entry.kind = UCDesktopEntry::Kind::Application;
    entry.name = name;
    entry.categories = std::move(categories);
    entry.program = "/usr/bin/" + name;
    entry.exec = entry.program;
    return entry;
}

// `each` applications of every kind, over enough categories and
// sub-categories that with many of them the cards are taller than any
// screen and scroll. splitAbove = 2 below, so with more than two in a
// category it really splits into the sections.
AppList Applications(int each) {
    auto apps = std::make_shared<std::vector<UCDesktopEntry>>();
    const std::vector<std::pair<std::string, std::vector<std::string>>> kinds = {
        {"Net",    {"Network", "WebBrowser"}},
        {"Mail",   {"Network", "Email"}},
        {"Chat",   {"Network", "InstantMessaging"}},
        {"Play",   {"AudioVideo", "Player"}},
        {"Rec",    {"AudioVideo", "Recorder"}},
        {"Tune",   {"AudioVideo", "Music"}},
        {"Paint",  {"Graphics", "RasterGraphics"}},
        {"Draw",   {"Graphics", "VectorGraphics"}},
        {"Photo",  {"Graphics", "Photography"}},
        {"Ide",    {"Development", "IDE"}},
        {"Debug",  {"Development", "Debugger"}},
        {"Write",  {"Office", "WordProcessor"}},
        {"Sheet",  {"Office", "Spreadsheet"}},
        {"Slides", {"Office", "Presentation"}},
        {"Arcade", {"Game", "ArcadeGame"}},
        {"Board",  {"Game", "BoardGame"}},
        {"Term",   {"Utility", "TerminalEmulator"}},
        {"Zip",    {"Utility", "Archiving"}},
    };
    for (const auto& kind : kinds) {
        for (int i = 1; i <= each; ++i) {
            apps->push_back(Entry(kind.first + " " + std::to_string(i), kind.second));
        }
    }
    return apps;
}

constexpr int kMany = 30;        // of each kind: far more than a screen holds
constexpr int kScreenMargin = 40;

UltraDesktopAppStarter::Hooks HooksFor(int each, size_t splitAbove) {
    UltraDesktopAppStarter::Hooks hooks;
    hooks.keyOf = [](const UCDesktopEntry& entry) { return entry.program; };
    hooks.splitAbove = splitAbove;
    hooks.screenMargin = kScreenMargin;
    hooks.applications = [each]() { return Applications(each); };
    return hooks;
}

UltraCanvasContainer* TilesOf(UltraDesktopAppStarter& starter) {
    if (!starter.Window()) return nullptr;
    return dynamic_cast<UltraCanvasContainer*>(starter.Window()->FindChildById("appsTiles"));
}

void Frames(const std::shared_ptr<UltraCanvasWindow>& window, int count = 3) {
    for (int frame = 0; frame < count; ++frame) window->UpdateAndRender();
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   UltraDesktop Apps window suite"       << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("UltraDesktopAppStarterTest")) SKIP_ALL("application would not initialise");

    // ----- a few applications: the cards, and a window that fits them -----
    {
        UltraDesktopAppStarter starter(HooksFor(1, 0));   // never split
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        int openedWidth = 0, openedHeight = 0;
        window->GetWindowSize(openedWidth, openedHeight);
        starter.ShowApps(Applications(1));
        Frames(window);

        TEST("the Apps window has no category tree", window->FindChildById("appsTree") == nullptr);
        TEST("nor a list beside one", window->FindChildById("appsList") == nullptr);
        TEST("nor a switch between views", window->FindChildById("appsView") == nullptr);

        UltraCanvasContainer* tiles = TilesOf(starter);
        TEST("it shows the cards", tiles != nullptr);
        if (!tiles) return failCount == 0 ? 0 : 1;
        TEST("one card for each category", tiles->GetChildren().size() >= 6);

        auto* card = dynamic_cast<UltraCanvasContainer*>(window->FindChildById("appsCard:office"));
        auto* title = dynamic_cast<UltraCanvasLabel*>(window->FindChildById("appsTitle:office"));
        auto* count = dynamic_cast<UltraCanvasLabel*>(window->FindChildById("appsCount:office"));
        TEST("Office has a card", card != nullptr);
        TEST("with its name on it", title && title->GetText() == "Office");
        TEST("and how many applications it holds", count && count->GetText() == "3 apps");
        TEST("a bar at its left edge", window->FindChildById("appsBar:office") != nullptr);
        if (card && title) {
            const Rect2Df cardBox = card->GetBoundsInWindow();
            const Rect2Df titleBox = title->GetBoundsInWindow();
            auto* first = window->FindChildById("appsGrid:office:0");
            TEST("the tiles stand to the right of the name",
                 first && first->GetBoundsInWindow().x >= titleBox.x + titleBox.width);
            TEST("inside the card", first && first->GetBoundsInWindow().y >= cardBox.y &&
                 first->GetBoundsInWindow().y + first->GetBoundsInWindow().height <= cardBox.y + cardBox.height + 1);
        }

        // The window: as high as the cards need, so nothing scrolls, centred,
        // and clear of the screen's edges.
        int width = 0, height = 0;
        window->GetWindowSize(width, height);
        int sx = 0, sy = 0, sw = 0, sh = 0;
        window->GetScreenBounds(sx, sy, sw, sh);
        TEST("the window took the height its cards need", height != openedHeight || width != openedWidth);
        tiles->ScrollToVertical(200);
        Frames(window);
        // On a screen too low for them the window stops at the margin and
        // the cards scroll, which the next block is about.
        if (height < sh - 2 * kScreenMargin) {
            TEST("so that every card fits and nothing scrolls", tiles->GetVerticalScrollPosition() == 0);
        }
        TEST("a margin is left to the screen's sides", width <= sw - 2 * kScreenMargin);
        TEST("and to its top and bottom", height <= sh - 2 * kScreenMargin);
    }

    // ----- many applications: the window stops at the margin and scrolls -----
    {
        UltraDesktopAppStarter starter(HooksFor(kMany, 2));   // every category splits
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        starter.ShowApps(Applications(kMany));
        Frames(starter.Window());

        UltraCanvasContainer* tiles = TilesOf(starter);
        TEST("the Apps window shows the cards", tiles != nullptr);
        if (!tiles) return failCount == 0 ? 0 : 1;
        TEST("a split category has its sub-categories' headings in the card",
             starter.Window()->FindChildById("appsSub:office:0") != nullptr);

        int width = 0, height = 0;
        starter.Window()->GetWindowSize(width, height);
        int sx = 0, sy = 0, sw = 0, sh = 0;
        starter.Window()->GetScreenBounds(sx, sy, sw, sh);
        TEST("the window is no higher than the screen less its margins", height <= sh - 2 * kScreenMargin);

        tiles->ScrollToVertical(200);
        Frames(starter.Window());
        const int wasAt = tiles->GetVerticalScrollPosition();
        TEST("the cards scroll", wasAt > 0);

        starter.ShowApps(Applications(kMany));
        Frames(starter.Window());

        UltraCanvasContainer* tilesAfter = TilesOf(starter);
        TEST("the scrolling area is kept, not made again", tilesAfter == tiles);
        TEST("and the cards are still where the user scrolled to",
             tilesAfter && tilesAfter->GetVerticalScrollPosition() == wasAt);
        int widthAfter = 0, heightAfter = 0;
        starter.Window()->GetWindowSize(widthAfter, heightAfter);
        TEST("the window is sized once, not again with every list",
             widthAfter == width && heightAfter == height);
    }

    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
