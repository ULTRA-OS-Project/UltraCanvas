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
// Version: 2.3.0 - the group boxes are the default display
// Version: 2.2.0 - the tree beside a list is back, as the switch's third
//                  display (group boxes, cards, tree); a resize re-lines the
//                  tiles
// Version: 2.1.0 - the group boxes: Pinned only with pins, Recently used apps,
//                  the ULTRA OS app suite across the window, the categories in
//                  pairs; the switch between the two displays
// Version: 2.0.0 - the cards, the fitted and centred window; the tree view is gone
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"
#include "UltraDesktopAppStarter.h"
#include "DisplayRequired.h"

#include <cmath>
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
    hooks.display = "cards";   // the cards' blocks; the others ask for theirs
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

    // ----- the default display: the group boxes -----
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        hooks.display = UltraDesktopAppStarter::Hooks{}.display;
        TEST("the hooks ask for the group boxes by default", hooks.display == "groups");
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        starter.ShowApps(Applications(1));
        Frames(starter.Window());
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(starter.Window()->FindChildById("appsDisplay"));
        TEST("the switch shows the group boxes, the first", display && display->GetSelectedIndex() == 0);
        TEST("and the window shows them", starter.Window()->FindChildById("appsBox:office") != nullptr);
    }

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

        TEST("no category tree in the cards", window->FindChildById("appsTree") == nullptr);
        TEST("nor a list beside one", window->FindChildById("appsList") == nullptr);
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(window->FindChildById("appsDisplay"));
        TEST("a switch between group boxes, cards and the tree", display && display->GetSegmentCount() == 3);
        TEST("on the cards, the second, as the hooks ask", display && display->GetSelectedIndex() == 1);
        TEST("no group boxes in the cards", window->FindChildById("appsBox:office") == nullptr);
        auto* filter = dynamic_cast<UltraCanvasTextInput*>(window->FindChildById("appsFilter"));
        TEST("the filter box has a magnifier in it",
             filter && filter->GetLeadingIcon().find("search.svg") != std::string::npos);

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

    // ----- the tree beside a list -----
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(2, 2);   // every category splits into its sections
        hooks.display = "tree";
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        starter.ShowApps(Applications(2));
        Frames(starter.Window());

        auto* tree = dynamic_cast<UltraCanvasTreeView*>(starter.Window()->FindChildById("appsTree"));
        TEST("the tree display shows a category tree", tree != nullptr);
        TEST("with a list beside it", starter.Window()->FindChildById("appsList") != nullptr);
        TEST("and no cards", TilesOf(starter) == nullptr);
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(starter.Window()->FindChildById("appsDisplay"));
        TEST("the switch shows the tree, the last", display && display->GetSelectedIndex() == 2);
        if (!tree) return failCount == 0 ? 0 : 1;
        auto selectedRow = [](UltraCanvasTreeView* t) {
            TreeNode* node = t ? t->GetFirstSelectedNode() : nullptr;
            return node ? node->data.nodeId : std::string();
        };
        TEST("a category is chosen to begin with", !selectedRow(tree).empty());

        // What the user does: open the categories, pick one. Through
        // ExpandNode, as a click on the expander does, so the window hears
        // about it.
        const auto rows = tree->GetRootNode() ? tree->GetRootNode()->children.size() : 0u;
        TEST("every category has a row", rows >= 6);
        for (auto& row : tree->GetRootNode()->children) {
            if (row->HasChildren()) tree->ExpandNode(row.get());
        }
        TreeNode* middle = tree->GetRootNode()->children[rows / 2].get();
        const std::string chosen = middle->data.nodeId;
        tree->SelectNode(middle);
        Frames(starter.Window());
        const bool openBefore = middle->IsExpanded();

        // A new list of applications: the page is built again.
        starter.ShowApps(Applications(2));
        Frames(starter.Window());
        auto* after = dynamic_cast<UltraCanvasTreeView*>(starter.Window()->FindChildById("appsTree"));
        TEST("the tree itself is kept, not made again", after == tree);
        TEST("the category the user chose is still chosen", selectedRow(after) == chosen);
        TreeNode* chosenNow = after ? after->FindNode(chosen) : nullptr;
        TEST("the category they opened is still open", !openBefore || (chosenNow && chosenNow->IsExpanded()));
    }

    // ----- the group boxes -----
    {
        // The suite's applications, two of them; and one pin.
        auto apps = std::make_shared<std::vector<UCDesktopEntry>>(*Applications(1));
        apps->push_back(Entry("UltraFiler", {"System", "FileManager"}));
        apps->push_back(Entry("UltraSnip", {"Graphics"}));
        const AppList list = apps;
        std::string kept;
        std::vector<std::string> pins;
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        hooks.applications = [list]() { return list; };
        hooks.display = "groups";
        hooks.setDisplay = [&kept](const std::string& display) { kept = display; };
        hooks.pinned = [&pins]() { return pins; };
        hooks.recent = []() { return std::vector<std::string>{"/usr/bin/Net 1"}; };
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        starter.ShowApps(list);
        Frames(window);

        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(window->FindChildById("appsDisplay"));
        TEST("the switch shows the group boxes chosen, the first", display && display->GetSelectedIndex() == 0);
        TEST("no cards in the group boxes", window->FindChildById("appsCard:office") == nullptr);
        TEST("no Pinned box without pins", window->FindChildById("appsBox:pinned") == nullptr);
        auto* recent = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:recent"));
        auto* suite = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:suite"));
        auto* office = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:office"));
        auto* internet = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:internet"));
        TEST("Recently used apps is a group box", recent && recent->GetTitle() == "Recently used apps");
        TEST("the ULTRA OS app suite is one", suite && suite->GetTitle() == "ULTRA OS app suite");
        TEST("and every category", office && office->GetTitle() == "Office" && internet);
        if (recent && suite && office) {
            const Rect2Df recentBox = recent->GetBoundsInWindow();
            const Rect2Df suiteBox = suite->GetBoundsInWindow();
            const Rect2Df officeBox = office->GetBoundsInWindow();
            TEST("Recent alone takes the whole row", recentBox.width >= suiteBox.width - 1);
            TEST("the suite comes under it, across the window", suiteBox.y > recentBox.y);
            TEST("the categories under the suite", officeBox.y > suiteBox.y);
            TEST("two side by side", officeBox.width < suiteBox.width * 0.6f);
            auto* firstSuiteTile = window->FindChildById("appsGrid:suite:0");
            TEST("the suite's tiles inside its box", firstSuiteTile &&
                 firstSuiteTile->GetBoundsInWindow().y > suiteBox.y &&
                 firstSuiteTile->GetBoundsInWindow().y + firstSuiteTile->GetBoundsInWindow().height <=
                     suiteBox.y + suiteBox.height + 1);
        }

        // A narrower window: a box's tiles take more lines, at once (Office's
        // three, in one of two boxes side by side, no longer fit on one).
        {
            auto* section = window->FindChildById("appsSection:office:0");
            const float before = section ? section->GetBoundsInWindow().height : 0;
            int w = 0, h = 0;
            window->GetWindowSize(w, h);
            window->SetWindowSize(600, h);
            if (window->onWindowResize) window->onWindowResize(600, h);
            Frames(window);
            section = window->FindChildById("appsSection:office:0");
            TEST("a narrower window puts a box's tiles on more lines",
                 section && section->GetBoundsInWindow().height > before + 50);
            window->SetWindowSize(w, h);
            if (window->onWindowResize) window->onWindowResize(w, h);
            Frames(window);
            section = window->FindChildById("appsSection:office:0");
            TEST("and a wider one back on one", section && std::abs(section->GetBoundsInWindow().height - before) < 1);
        }

        // A pin: Pinned beside Recent, each half the row.
        pins = {"/usr/bin/Mail 1"};
        starter.ShowApps(list);
        Frames(window);
        auto* pinned = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:pinned"));
        recent = dynamic_cast<UltraCanvasGroupBox*>(window->FindChildById("appsBox:recent"));
        TEST("a Pinned box once there is a pin", pinned && pinned->GetTitle() == "Pinned apps");
        if (pinned && recent) {
            const Rect2Df a = pinned->GetBoundsInWindow();
            const Rect2Df b = recent->GetBoundsInWindow();
            TEST("Pinned beside Recently used apps", std::abs(a.y - b.y) < 1 && a.x + a.width <= b.x);
            TEST("the two the same height", std::abs(a.height - b.height) < 1);
        }

        // Back to the cards: remembered, and the cards are shown.
        // (The switch rebuilds the page a moment later, on the UI thread's
        // queue, which this test does not run: a new list rebuilds it now.)
        if (display) {
            display->SetSelectedIndex(1);
            if (display->onSegmentSelected) display->onSegmentSelected(1);
        }
        Frames(window);
        TEST("the switch to the cards is kept", kept == "cards");
        TEST("and the cards are shown", window->FindChildById("appsCard:office") != nullptr &&
                                            window->FindChildById("appsBox:office") == nullptr);

        // And to the tree, the last.
        if (display) {
            display->SetSelectedIndex(2);
            if (display->onSegmentSelected) display->onSegmentSelected(2);
        }
        Frames(window);
        TEST("the switch to the tree is kept", kept == "tree");
        TEST("and the tree is shown, the cards gone", window->FindChildById("appsTree") != nullptr &&
                                                         window->FindChildById("appsCard:office") == nullptr);
    }

    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
