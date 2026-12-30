// Tests/SpaceWithModifierTest.cpp
// Space on the element that has the keyboard focus, alone and with Super,
// Ctrl or Alt held.
//
// Alone it does what a click would: it ticks, opens, picks. With one of those
// keys held it is somebody's shortcut - Super+Space, on a Mac Ctrl+Space, is
// the next keyboard layout - and the element leaves it alone. A person
// changing their layout used to open the dropdown they had just used, or
// start the entry they were on.
//
// Every element that acts on Space is here, each asked both ways, so that
// "nothing happened" is never just an element the key does not reach. One
// exception is meant: Ctrl+Space adds a row to a tree's multi-selection.
//
// Every event goes through the application's own dispatch. Opens a real
// window, so it runs under Xvfb (xvfb-run -a) and skips itself without a
// DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where that fails.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasChip.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFontPicker.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasProfilePicture.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasToolGroupButton.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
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

// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (CI's virtual-display step) makes a
// skip a failure: there it would pass for a run.
#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                   \
            std::cerr << "FAIL: a display was required, and " << reason << std::endl; \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

using Modifier = bool UCEvent::*;

struct Fixture {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    UCEvent Event(UCEventType type, Modifier held) const {
        UCEvent e;
        e.type = type;
        e.virtualKey = UCKeys::Space;
        e.character = ' ';
        e.text = " ";
        if (held) e.*held = true;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        return e;
    }

    // Space pressed and let go. The modifier goes up before it or after it:
    // people do both, and the release alone must not count either.
    void Space(Modifier held = nullptr, bool modifierUpFirst = false) const {
        app.DispatchEvent(Event(UCEventType::KeyDown, held));
        app.DispatchEvent(Event(UCEventType::KeyUp, modifierUpFirst ? nullptr : held));
    }

    void Down() const {
        UCEvent e = Event(UCEventType::KeyDown, nullptr);
        e.virtualKey = UCKeys::Down;
        e.character = 0;
        e.text.clear();
        app.DispatchEvent(e);
    }

    // `acted` says how often the element did what Space does to it. Asked
    // after every single press: two of them would undo each other in a box
    // that is ticked, and look like none.
    bool LeftAlone(Modifier held, const std::function<int()>& acted) const {
        const int before = acted();
        Space(held);
        const bool alone = acted() == before;
        const int between = acted();
        Space(held, true);
        return alone && acted() == between;
    }

    void Check(const std::string& name, const std::function<int()>& acted, bool ctrlIsItsOwn = false) const {
        TEST(name + ": Super+Space leaves it alone", LeftAlone(&UCEvent::meta, acted));
        if (!ctrlIsItsOwn) TEST(name + ": Ctrl+Space leaves it alone", LeftAlone(&UCEvent::ctrl, acted));
        TEST(name + ": Alt+Space leaves it alone", LeftAlone(&UCEvent::alt, acted));
        const int before = acted();
        Space();
        TEST(name + ": Space alone works", acted() == before + 1);
    }

    // The element in the window, with the focus, for as long as `work` runs.
    void With(const std::string& name, const std::shared_ptr<UltraCanvasUIElement>& element,
              const std::function<void()>& work) const {
        window->AddChild(element);
        DisplayTest::Frame(window, {element});
        TEST(name + ": it takes the focus", DisplayTest::FocusElement(app, window, element));
        work();
        window->RemoveChild(element);
    }
};

void TestToggles(const Fixture& f) {
    // A flip is counted, whichever way it goes.
    const auto flips = [](UltraCanvasLabeledToggleBase* toggle) {
        auto last = std::make_shared<bool>(toggle->IsChecked());
        auto count = std::make_shared<int>(0);
        return [toggle, last, count]() {
            if (toggle->IsChecked() != *last) ++*count;
            *last = toggle->IsChecked();
            return *count;
        };
    };
    auto checkbox = UltraCanvasCheckbox::CreateCheckbox("checkbox", 10, 10, 160, 24, "Remember it");
    f.With("checkbox", checkbox, [&] { f.Check("checkbox", flips(checkbox.get())); });
    auto toggle = UltraCanvasSwitch::Create("switch", 10, 10, "Bluetooth");
    f.With("switch", toggle, [&] { f.Check("switch", flips(toggle.get())); });
    auto radio = UltraCanvasRadio::Create("radio", 10, 10, "Always");
    f.With("radio button", radio, [&] { f.Check("radio button", flips(radio.get())); });
}

void TestDropdowns(const Fixture& f) {
    auto dropdown = CreateDropdown("dropdown", 10, 10, 160, 24);
    for (const char* item : {"One", "Two", "Three"}) dropdown->AddItem(item);
    dropdown->SetSelectedIndex(0, false);
    f.With("dropdown", dropdown, [&] {
        f.Check("dropdown", [&] { return dropdown->IsDropdownOpen() ? 1 : 0; });
        dropdown->CloseDropdown();
    });

    // Several to choose from: the open list's row is ticked by Space.
    auto several = CreateDropdown("several", 10, 10, 160, 24);
    for (const char* item : {"One", "Two", "Three"}) several->AddItem(item);
    several->SetMultiSelectEnabled(true);
    f.With("multi-selection dropdown", several, [&] {
        several->OpenDropdown();
        f.Down();
        const auto ticked = [&] {
            int count = 0;
            for (int i = 0; i < 3; ++i) count += several->IsItemSelected(i) ? 1 : 0;
            return count;
        };
        TEST("multi-selection dropdown: its list is open", several->IsDropdownOpen());
        f.Check("multi-selection dropdown", ticked);
        TEST("multi-selection dropdown: the list stayed open", several->IsDropdownOpen());
        several->CloseDropdown();
    });

    auto fonts = CreateFontPicker("fonts", 10, 10, 200);
    f.With("font picker", fonts, [&] {
        f.Check("font picker", [&] { return fonts->IsListOpen() ? 1 : 0; });
        fonts->CloseList();
    });
}

void TestButtons(const Fixture& f) {
    int count = 0;
    const auto counted = [&count] { return count; };

    auto button = CreateButton("button", 10, 10, 100, 24, "Apply");
    button->onClick = [&count] { ++count; };
    f.With("button", button, [&] { f.Check("button", counted); });

    auto group = CreateToolGroupButton("group", 10, 10, 32, 32, {{"line", "", "Line"}, {"arrow", "", "Arrow"}});
    group->onItemSelected = [&count](const std::string&) { ++count; };
    f.With("tool group", group, [&] { f.Check("tool group", counted); });

    auto chip = CreateFilterChip("chip", 10, 10, "Photos");
    chip->onSelectedChanged = [&count](bool) { ++count; };
    f.With("filter chip", chip, [&] { f.Check("filter chip", counted); });
}

void TestLists(const Fixture& f) {
    int count = 0;
    const auto counted = [&count] { return count; };

    auto model = std::make_shared<UltraCanvasSimpleListModel>();
    for (const char* item : {"One", "Two", "Three"}) model->AddItem(item);
    auto list = std::make_shared<UltraCanvasListView>("list", 10, 10, 200, 120);
    list->SetModel(model);
    list->SetFocusedRow(1);
    list->onItemActivated = [&count](int) { ++count; };
    f.With("list", list, [&] { f.Check("list", counted); });

    auto sidebar = CreateSidebarNavigation("sidebar", 10, 10, 200, 160);
    sidebar->AddItem("home", "Home");
    sidebar->AddItem("music", "Music");
    sidebar->Select("music");
    sidebar->onItemActivated = [&count](const std::string&) { ++count; };
    f.With("sidebar", sidebar, [&] { f.Check("sidebar", counted); });

    auto calendar = CreateCalendarView("calendar", 10, 10);
    calendar->onDateActivated = [&count](const UCDate&) { ++count; };
    f.With("calendar", calendar, [&] {
        f.Space();   // the first one only shows the day the keys start from
        f.Check("calendar", counted);
    });
}

void TestTree(const Fixture& f) {
    auto tree = std::make_shared<UltraCanvasTreeView>("tree", 10, 10, 200, 160);
    tree->SetRootNode(TreeNodeData("root", "Root"));
    tree->AddNode("root", TreeNodeData("a", "A"));
    tree->AddNode("root", TreeNodeData("b", "B"));
    tree->ExpandNode(tree->FindNode("root"));
    f.With("tree", tree, [&] {
        tree->SetShowCheckboxes(true);
        f.Down();   // to the root, and to its first row
        f.Down();
        const auto ticked = [&] { return tree->FindNode("a")->data.checkState == TreeCheckState::Checked ? 1 : 0; };
        f.Check("tree with check boxes", ticked);

        // Ctrl+Space is the tree's own in a multi-selection: the row joins it.
        tree->SetShowCheckboxes(false);
        tree->SetSelectionMode(TreeSelectionMode::Multiple);
        tree->SelectNode(tree->FindNode("a"));
        tree->SelectNode(tree->FindNode("b"), true);
        const auto alone = [&] { return tree->GetSelectedNodes().size() == 1 ? 1 : 0; };
        f.Check("tree's multi-selection", alone, true);
    });
}

void TestMenu(const Fixture& f) {
    int count = 0;
    auto menu = std::make_shared<UltraCanvasMenu>("menu", 200, 0);
    menu->SetMenuType(MenuType::PopupMenu);
    menu->AddItem(MenuItemData::Action("Settings", [&count] { ++count; }));
    menu->OpenMenu(Point2Di(20, 20), *f.window, PopupElementSettings());
    f.Down();
    f.Check("menu", [&count] { return count; });
    if (menu->IsVisible()) menu->CloseMenu();
}

void TestProfilePicture(const Fixture& f) {
    // Space alone opens the file dialog, which nobody would answer here: that
    // the element does not take the key says as much.
    auto picture = std::make_shared<UltraCanvasProfilePicture>("picture", 10, 10, 96, 96);
    picture->SetEditable(true);
    f.With("profile picture", picture, [&] {
        for (const Modifier held : {&UCEvent::meta, &UCEvent::ctrl, &UCEvent::alt}) {
            TEST("profile picture: Space with a modifier is not its key",
                 !picture->OnEvent(f.Event(UCEventType::KeyDown, held)));
        }
    });
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Space With A Modifier Suite"          << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("SpaceWithModifierTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "SpaceWithModifierTest";
    cfg.width = 420;
    cfg.height = 420;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    const Fixture f{app, window};
    TestToggles(f);
    TestDropdowns(f);
    TestButtons(f);
    TestLists(f);
    TestTree(f);
    TestMenu(f);
    TestProfilePicture(f);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
