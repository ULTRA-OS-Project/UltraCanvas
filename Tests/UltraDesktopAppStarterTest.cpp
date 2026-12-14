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
// Version: 2.6.2 - a boxed sub-category's name small and centred
// Version: 2.6.1 - a mixed drop: the status says how many were added too
// Version: 2.6.0 - applications dropped on the window are added (AddFiles),
//                  removed (RemoveApp), Properties and the start options
// Version: 2.5.0 - the cards are the default display and the switch's first
//                  segment (cards, group boxes, tree); the settings button;
//                  the cards' boxed style and heading size (SetCardLook)
// Version: 2.4.1 - an application's name on its tile is in the regular weight
// Version: 2.4.0 - every tile on one grid of columns, in the cards and across
//                  the group boxes; the icon's plate only where asked for;
//                  SetOptions (what UOS-Settings changes while the desktop runs)
// Version: 2.3.0 - the group boxes are the default display
// Version: 2.2.0 - the tree beside a list is back, as the switch's third
//                  display (group boxes, cards, tree); a resize re-lines the
//                  tiles
// Version: 2.1.0 - the group boxes: Pinned only with pins, Recently used apps,
//                  the ULTRA OS app suite across the window, the categories in
//                  pairs; the switch between the two displays
// Version: 2.0.0 - the cards, the fitted and centred window; the tree view is gone
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"
#include "UltraDesktopAppStarter.h"
#include "DisplayRequired.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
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

// Where every tile of the window stands, left edge by left edge: the tiles
// are "appTile:0", "appTile:1" ... in the order they were made.
std::vector<float> TileLefts(const std::shared_ptr<UltraCanvasWindow>& window) {
    std::vector<float> lefts;
    for (int n = 0;; ++n) {
        auto* tile = window->FindChildById("appTile:" + std::to_string(n));
        if (!tile) break;
        lefts.push_back(tile->GetBoundsInWindow().x);
    }
    return lefts;
}

// The tiles stand in one grid of columns: the left edges are a first one
// plus whole multiples of one pitch - the smallest distance between two
// columns that are in use. `columns` is how many of them are.
bool OnOneGrid(std::vector<float> lefts, int* columns = nullptr, float* pitchOut = nullptr) {
    std::sort(lefts.begin(), lefts.end());
    std::vector<float> distinct;
    for (float x : lefts) {
        if (distinct.empty() || x - distinct.back() > 0.75f) distinct.push_back(x);
    }
    if (columns) *columns = static_cast<int>(distinct.size());
    if (distinct.size() < 2) return false;   // nothing to compare: not a grid shown
    float pitch = distinct[1] - distinct[0];
    for (size_t i = 2; i < distinct.size(); ++i) pitch = std::min(pitch, distinct[i] - distinct[i - 1]);
    if (pitchOut) *pitchOut = pitch;
    for (float x : distinct) {
        const float steps = (x - distinct.front()) / pitch;
        if (std::abs(steps - std::round(steps)) * pitch > 1.0f) return false;
    }
    return true;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   UltraDesktop Apps window suite"       << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("UltraDesktopAppStarterTest")) SKIP_ALL("application would not initialise");

    // ----- the default display: the cards -----
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        hooks.display = UltraDesktopAppStarter::Hooks{}.display;
        TEST("the hooks ask for the cards by default", hooks.display == "cards");
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        starter.ShowApps(Applications(1));
        Frames(starter.Window());
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(starter.Window()->FindChildById("appsDisplay"));
        TEST("the switch shows the cards, the first", display && display->GetSelectedIndex() == 0);
        TEST("and the window shows them", starter.Window()->FindChildById("appsCard:office") != nullptr);
        TEST("no settings button without Hooks::openSettings",
             starter.Window()->FindChildById("appsSettings") == nullptr);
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
        TEST("on the cards, the first, as the hooks ask", display && display->GetSelectedIndex() == 0);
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

    // ----- one grid of columns, in the cards and across the group boxes -----
    // One application of each kind, and a category of three splits: its
    // three sub-categories stand side by side, each a heading over one tile.
    // Each used to be as wide as its heading (140 px at least) and 12 px from
    // the next, so those tiles stood between the tiles of the categories that
    // are not split.
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 2);
        hooks.display = "groups";
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        starter.ShowApps(Applications(1));
        Frames(window);

        TEST("a category of three is split into sub-categories side by side",
             window->FindChildById("appsSub:internet:0") && window->FindChildById("appsSub:internet:2") &&
             window->FindChildById("appsSection:internet:0") && window->FindChildById("appsSection:internet:2") &&
             std::abs(window->FindChildById("appsSection:internet:0")->GetBoundsInWindow().y -
                      window->FindChildById("appsSection:internet:2")->GetBoundsInWindow().y) < 1);
        int columns = 0;
        float pitch = 0;
        const std::vector<float> lefts = TileLefts(window);
        TEST("every application has a tile", lefts.size() >= 18);
        TEST("the group boxes' tiles stand in one grid of columns, across the window",
             OnOneGrid(lefts, &columns, &pitch));
        TEST("which has more than one box's columns", columns > 4);
        auto* office = window->FindChildById("appsBox:office");
        auto* internet = window->FindChildById("appsBox:internet");
        auto* officeTile = window->FindChildById("appsGrid:office:0");
        auto* internetTile = window->FindChildById("appsGrid:internet:0");
        if (office && internet && officeTile && internetTile && pitch > 0) {
            // Two boxes of one row: the second one's first column is a whole
            // number of columns after the first one's.
            const bool sameRow = std::abs(office->GetBoundsInWindow().y - internet->GetBoundsInWindow().y) < 1;
            const float apart = std::abs(officeTile->GetBoundsInWindow().x - internetTile->GetBoundsInWindow().x);
            TEST("the box beside another continues its columns",
                 !sameRow || std::abs(apart / pitch - std::round(apart / pitch)) * pitch <= 1.0f);
        }
        // A heading over one tile has that tile's column and, with another
        // sub-category after it on the line, most of the gap beside it too.
        auto* firstHeading = window->FindChildById("appsSub:internet:0");
        auto* firstTiles = window->FindChildById("appsGrid:internet:0");
        auto* nextHeading = window->FindChildById("appsSub:internet:1");
        TEST("a sub-category of one application has one column of tiles",
             firstTiles && window->FindChildById("appTile:0") &&
             std::abs(firstTiles->GetBoundsInWindow().width -
                      window->FindChildById("appTile:0")->GetBoundsInWindow().width) < 1);
        if (firstHeading && firstTiles && nextHeading) {
            const Rect2Df heading = firstHeading->GetBoundsInWindow();
            const Rect2Df tiles = firstTiles->GetBoundsInWindow();
            TEST("its heading reaches into the gap beside it", heading.x + heading.width > tiles.x + tiles.width);
            TEST("and stops short of the next heading", heading.x + heading.width < nextHeading->GetBoundsInWindow().x);
        }

        // A narrower and a wider window: the grid is laid out again, a grid still.
        int w = 0, h = 0;
        window->GetWindowSize(w, h);
        for (int width : {700, 905}) {
            window->SetWindowSize(width, h);
            if (window->onWindowResize) window->onWindowResize(width, h);
            Frames(window);
            TEST("still one grid in a window " + std::to_string(width) + " wide", OnOneGrid(TileLefts(window)));
        }

        // The cards: a split category's tiles under those of the others.
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(window->FindChildById("appsDisplay"));
        if (display) {
            display->SetSelectedIndex(0);
            if (display->onSegmentSelected) display->onSegmentSelected(0);
        }
        Frames(window);
        TEST("the cards are shown", window->FindChildById("appsCard:internet") != nullptr);
        TEST("the cards' tiles stand in one grid of columns", OnOneGrid(TileLefts(window)));
    }

    // ----- the icon's plate: only where asked for -----
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        TEST("the hooks ask for no plate by default", !hooks.iconPlate);
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        starter.ShowApps(Applications(1));
        Frames(window);
        auto* button = window->FindChildById("app:0");
        TEST("a tile has its button", button != nullptr);
        auto* named = dynamic_cast<UltraCanvasButton*>(button);
        TEST("with the application's name in the regular weight, not bold",
             named && named->GetStyle().fontWeight == FontWeight::Normal);
        TEST("and no plate behind the icon", window->FindChildById("appPlate:0") == nullptr);
        const float buttonLeft = button ? button->GetBoundsInWindow().x : 0;

        // UOS-Settings ticks "On a background plate" while the window is open.
        starter.SetOptions("cards", 0, 8, true);
        Frames(window);
        auto* plate = window->FindChildById("appPlate:0");
        button = window->FindChildById("app:0");
        TEST("the open window gets its plates", plate != nullptr);
        if (plate && button) {
            const Rect2Df plateBox = plate->GetBoundsInWindow();
            const Rect2Df buttonBox = button->GetBoundsInWindow();
            TEST("a plate is in the middle of its tile",
                 std::abs((plateBox.x + plateBox.width / 2) - (buttonBox.x + buttonBox.width / 2)) < 1);
            TEST("and the tile is where it was", std::abs(buttonBox.x - buttonLeft) < 1);
        }
        starter.SetOptions("cards", 0, 8, false);
        Frames(window);
        TEST("and loses them again", window->FindChildById("appPlate:0") == nullptr);

        // The display, changed there too: shown, and on the window's switch.
        starter.SetOptions("groups", 0, 8, false);
        Frames(window);
        auto* display = dynamic_cast<UltraCanvasSegmentedControl*>(window->FindChildById("appsDisplay"));
        TEST("a display chosen in UOS-Settings is shown", window->FindChildById("appsBox:office") != nullptr &&
                                                             window->FindChildById("appsCard:office") == nullptr);
        TEST("and the window's switch shows it", display && display->GetSelectedIndex() == 1);
        // Sub-categories, changed there: a category of three splits.
        TEST("no sub-categories while a category is never split",
             window->FindChildById("appsSub:internet:0") == nullptr);
        starter.SetOptions("groups", 2, 8, false);
        Frames(window);
        TEST("Sub-categories chosen in UOS-Settings split the category",
             window->FindChildById("appsSub:internet:0") != nullptr);
    }
    {
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        hooks.iconPlate = true;
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        starter.ShowApps(Applications(1));
        Frames(starter.Window());
        TEST("a window opened with the plate asked for has it",
             starter.Window()->FindChildById("appPlate:0") != nullptr);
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
        TEST("the switch shows the group boxes chosen, the second", display && display->GetSelectedIndex() == 1);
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
            display->SetSelectedIndex(0);
            if (display->onSegmentSelected) display->onSegmentSelected(0);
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

    // ----- the settings button, and the cards' look -----
    {
        int opened = 0;
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 2);   // a category of three splits
        TEST("the cards are classic by default", hooks.cardStyle == "classic");
        TEST("with 13 px headings", hooks.headingSize == 13);
        hooks.openSettings = [&opened]() { ++opened; };
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        starter.ShowApps(Applications(1));
        Frames(window);
        auto* settings = dynamic_cast<UltraCanvasButton*>(window->FindChildById("appsSettings"));
        auto* filter = window->FindChildById("appsFilter");
        TEST("a settings button", settings != nullptr);
        if (settings && filter) {
            const Rect2Df gear = settings->GetBoundsInWindow();
            const Rect2Df field = filter->GetBoundsInWindow();
            TEST("on the search field's line", std::abs((gear.y + gear.height / 2) - (field.y + field.height / 2)) < 2);
            TEST("right of it", gear.x > field.x + field.width);
            int w = 0, h = 0;
            window->GetWindowSize(w, h);
            TEST("at the head's right end", gear.x + gear.width > w - 20);
            if (settings->onClick) settings->onClick();
            TEST("which opens the settings", opened == 1);
        }
        auto* title = dynamic_cast<UltraCanvasLabel*>(window->FindChildById("appsTitle:internet"));
        TEST("a card's heading at 13 px", title && std::abs(title->GetStyle().fontStyle.fontSize - 13.0f) < 0.01f);
        auto* section = dynamic_cast<UltraCanvasContainer*>(window->FindChildById("appsSection:internet:0"));
        TEST("a classic sub-category has no box", section && section->GetBackgroundColor().a == 0);

        starter.SetCardLook("boxed", 18);
        Frames(window);
        title = dynamic_cast<UltraCanvasLabel*>(window->FindChildById("appsTitle:internet"));
        TEST("the heading size chosen is taken", title && std::abs(title->GetStyle().fontStyle.fontSize - 18.0f) < 0.01f);
        section = dynamic_cast<UltraCanvasContainer*>(window->FindChildById("appsSection:internet:0"));
        auto* card = dynamic_cast<UltraCanvasContainer*>(window->FindChildById("appsCard:internet"));
        TEST("a boxed sub-category has a box", section && section->GetBackgroundColor().a > 0);
        if (section && card) {
            const Color box = section->GetBackgroundColor();
            const Color panel = card->GetBackgroundColor();
            TEST("of another shade than its card", box.r != panel.r || box.g != panel.g || box.b != panel.b);
        }
        auto* heading = window->FindChildById("appsSub:internet:0");
        auto* tiles = window->FindChildById("appsGrid:internet:0");
        if (section && heading && tiles) {
            const Rect2Df boxBounds = section->GetBoundsInWindow();
            const Rect2Df headingBounds = heading->GetBoundsInWindow();
            const Rect2Df tileBounds = tiles->GetBoundsInWindow();
            TEST("its name on top, inside it", headingBounds.y >= boxBounds.y &&
                                               headingBounds.y + headingBounds.height <= tileBounds.y + 1);
            auto* label = dynamic_cast<UltraCanvasLabel*>(heading);
            TEST("its name small and centred over it",
                 label && label->GetStyle().fontStyle.fontSize < 10.0f &&
                     label->GetStyle().horizontalAlign == TextAlignment::Center &&
                     std::abs((headingBounds.x + headingBounds.width / 2) - (boxBounds.x + boxBounds.width / 2)) < 2.0f);
            TEST("its tiles inside it", tileBounds.x > boxBounds.x &&
                                        tileBounds.x + tileBounds.width < boxBounds.x + boxBounds.width &&
                                        tileBounds.y + tileBounds.height < boxBounds.y + boxBounds.height);
        }
        auto* next = window->FindChildById("appsSection:internet:1");
        if (section && next) {
            const Rect2Df a = section->GetBoundsInWindow();
            const Rect2Df b = next->GetBoundsInWindow();
            TEST("two boxes do not overlap", a.x + a.width <= b.x || b.x + b.width <= a.x ||
                                             a.y + a.height <= b.y || b.y + b.height <= a.y);
        }
        // Every box inside its card.
        bool inside = true;
        for (int s = 0; s < 8; ++s) {
            auto* part = window->FindChildById("appsSection:internet:" + std::to_string(s));
            if (!part || !card) break;
            const Rect2Df p = part->GetBoundsInWindow();
            const Rect2Df c = card->GetBoundsInWindow();
            if (p.x < c.x || p.x + p.width > c.x + c.width || p.y < c.y || p.y + p.height > c.y + c.height) inside = false;
        }
        TEST("every box inside its card", inside);

        starter.SetCardLook("classic", 13);
        Frames(window);
        section = dynamic_cast<UltraCanvasContainer*>(window->FindChildById("appsSection:internet:0"));
        TEST("and classic again: no box", section && section->GetBackgroundColor().a == 0);
    }

    // ----- added, removed, Properties, how an application starts -----
    {
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() / "UltraDesktopAppStarterTest-added";
        fs::remove_all(dir);
        fs::create_directories(dir);
        const fs::path tool = dir / "MyTool";
        { std::ofstream(tool) << "#!/bin/sh\nexit 0\n"; }
        fs::permissions(tool, fs::perms::owner_all, fs::perm_options::add);
        const fs::path desktop = dir / "notes-app.desktop";
        {
            std::ofstream(desktop) << "[Desktop Entry]\nType=Application\nName=Dropped Notes\n"
                                      "Exec=/usr/bin/true %F\nCategories=Office;\n";
        }
        const fs::path text = dir / "readme.txt";
        { std::ofstream(text) << "not a program\n"; }

        std::vector<std::string> hidden, added;
        std::map<std::string, std::string> moves;
        std::map<std::string, DesktopLaunchOptions> starts;
        std::vector<std::pair<std::string, DesktopLaunchOptions>> launched;
        UltraDesktopAppStarter::Hooks hooks = HooksFor(1, 0);
        hooks.hidden = [&hidden]() { return hidden; };
        hooks.hide = [&hidden](const std::string& key) { hidden.push_back(key); };
        hooks.added = [&added]() { return added; };
        hooks.add = [&added](const std::string& path) { added.push_back(path); };
        hooks.removeAdded = [&added](const std::string& path) {
            added.erase(std::remove(added.begin(), added.end(), path), added.end());
        };
        hooks.moved = [&moves]() { return moves; };
        hooks.setMoved = [&moves](const std::string& key, const std::string& group) { moves[key] = group; };
        hooks.startOptions = [&starts](const std::string& key) {
            const auto found = starts.find(key);
            return found == starts.end() ? DesktopLaunchOptions() : found->second;
        };
        hooks.setStartOptions = [&starts](const std::string& key, const DesktopLaunchOptions& options) {
            starts[key] = options;
        };
        hooks.launch = [&launched](const UCDesktopEntry& entry, const DesktopLaunchOptions& options, std::string*) {
            launched.emplace_back(entry.name, options);
            return true;
        };
        UltraDesktopAppStarter starter(hooks);
        starter.Open();
        if (!starter.Window()) SKIP_ALL("window could not be created");
        const auto& window = starter.Window();
        starter.ShowApps(Applications(1));
        Frames(window);
        auto has = [&starter](const std::string& name) {
            const AppList& apps = starter.Applications();
            return apps && std::any_of(apps->begin(), apps->end(),
                                       [&name](const UCDesktopEntry& e) { return e.name == name; });
        };
        const size_t before = starter.Applications() ? starter.Applications()->size() : 0;

        const int count = starter.AddFiles({PathToUtf8(tool), PathToUtf8(desktop), PathToUtf8(text)}, "office");
        Frames(window);
        TEST("a program and a desktop entry dropped are added, a text file is not", count == 2);
        TEST("both are kept", added.size() == 2);
        TEST("and listed", has("MyTool") && has("Dropped Notes"));
        TEST("the list grows by two", starter.Applications() && starter.Applications()->size() == before + 2);
        TEST("dropped on a category, they are put there", moves.size() == 2 && moves.begin()->second == "office");
        auto* status = dynamic_cast<UltraCanvasLabel*>(window->FindChildById("appsStatus"));
        TEST("the status names the file that is no application",
             status && status->GetText().find("readme.txt") != std::string::npos);
        TEST("and, in the same line, says how many were added",
             status && status->GetText().find("2 applications added") != std::string::npos);

        // Properties of the dropped program.
        UCDesktopEntry tool_;
        for (const UCDesktopEntry& e : *starter.Applications()) {
            if (e.name == "MyTool") tool_ = e;
        }
        starter.ShowProperties(tool_);
        auto properties = starter.PropertiesWindow();
        TEST("Properties opens a window", properties != nullptr);
        if (properties) {
            Frames(properties);
            auto* program = dynamic_cast<UltraCanvasLabel*>(properties->FindChildById("appProps:program"));
            TEST("it names the program's file", program && program->GetText() == PathToUtf8(tool));
            TEST("with a button to its folder", properties->FindChildById("appProps:openLocation") != nullptr);
            auto* admin = dynamic_cast<UltraCanvasCheckbox*>(properties->FindChildById("appProps:admin"));
            TEST("and Run as administrator", admin != nullptr);
            TEST("compatibility modes only where there are any",
                 (properties->FindChildById("appProps:compat") != nullptr) ==
                         !UltraCanvasDesktopShell::CompatibilityModes().empty());
            auto* ok = dynamic_cast<UltraCanvasButton*>(properties->FindChildById("appProps:ok"));
            if (admin && ok) {
                const bool canElevate = !admin->IsDisabled();
                if (canElevate) admin->SetChecked(true);
                if (ok->onClick) ok->onClick();
                TEST("OK keeps the choice", starts.size() == 1 &&
                                            starts.begin()->second.asAdministrator == canElevate);
            }
        }
        // A start from the window uses it. (The window rebuilds after an
        // addition on the UI thread's queue, which this test does not run:
        // a new list rebuilds it now.)
        starter.ShowApps(Applications(1));
        Frames(window);
        for (int n = 0;; ++n) {
            auto* button = dynamic_cast<UltraCanvasButton*>(window->FindChildById("app:" + std::to_string(n)));
            if (!button) break;
            if (button->GetText().find("MyTool") == std::string::npos && button->GetText().find("My") != 0) continue;
            if (button->onClick) button->onClick();
            break;
        }
        TEST("a start uses the kept options", !launched.empty() && launched.back().first == "MyTool" &&
                                                  launched.back().second.asAdministrator ==
                                                          (!starts.empty() && starts.begin()->second.asAdministrator));

        // Removed: the dropped one is let go of, an installed one hidden.
        starter.RemoveApp(tool_);
        Frames(window);
        TEST("a dropped application removed is let go of", added.size() == 1 && !has("MyTool"));
        UCDesktopEntry installed = (*starter.Applications())[0];
        for (const UCDesktopEntry& e : *starter.Applications()) {
            if (e.name != "Dropped Notes") { installed = e; break; }
        }
        starter.RemoveApp(installed);
        Frames(window);
        TEST("an installed one removed is hidden", hidden.size() == 1 && !has(installed.name));
        TEST("and stays hidden when the list is read again", (starter.ShowApps(Applications(1)), !has(installed.name)));
        fs::remove_all(dir);
    }

    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
