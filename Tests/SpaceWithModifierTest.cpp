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
// The viewer, the diagrams and the drawing surfaces, whose Space is no click,
// have it as well. The slide show is in SlideShowPlayerTest. An HTML page in
// the viewer scrolls by Space, which starts no slideshow there.
//
// The fields one types in are here as well: they typed the space of
// Super+Space, and the letter or digit of any other such shortcut.
//
// Every event goes through the application's own dispatch. Opens a real
// window, so it runs under Xvfb (xvfb-run -a) and skips itself without a
// DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where that fails.
// Version: 1.1.0 - the media viewer, the diagrams, the drawing surfaces and the screen area picker
// Version: 1.0.0
// Last Modified: 2026-12-31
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
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasPaintSurface.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasProfilePicture.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasScreenAreaPicker.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasToolGroupButton.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasVectorCanvas.h"
#include "UltraCanvasWindow.h"
#include "Plugins/Diagrams/UltraCanvasGourceTree.h"
#include "Plugins/Diagrams/UltraCanvasMatrixDiagram.h"
#include "Plugins/Diagrams/UltraCanvasMindMap.h"
#include "Plugins/Diagrams/UltraCanvasPerformanceMatrix.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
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

    // A key that types `text`, with a modifier held or without.
    void Type(UCKeys key, const std::string& text, Modifier held = nullptr) const {
        UCEvent e = Event(UCEventType::KeyDown, held);
        e.virtualKey = key;
        e.text = text;
        e.character = text.size() == 1 ? text[0] : 0;
        app.DispatchEvent(e);
        e.type = UCEventType::KeyUp;
        app.DispatchEvent(e);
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

// How often `state` was found the other way round, whichever way it went.
std::function<int()> Flips(std::function<bool()> state) {
    auto last = std::make_shared<bool>(state());
    auto count = std::make_shared<int>(0);
    return [state = std::move(state), last, count]() {
        const bool now = state();
        if (now != *last) ++*count;
        *last = now;
        return *count;
    };
}

void TestToggles(const Fixture& f) {
    const auto flips = [](UltraCanvasLabeledToggleBase* toggle) {
        return Flips([toggle] { return toggle->IsChecked(); });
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

// `content` is what stands in the field.
void CheckTyping(const Fixture& f, const std::string& name, const std::shared_ptr<UltraCanvasUIElement>& field,
                 const std::function<std::string()>& content) {
    f.With(name, field, [&] {
        const std::pair<const char*, Modifier> modifiers[] = {
            {"Super", &UCEvent::meta}, {"Ctrl", &UCEvent::ctrl}, {"Alt", &UCEvent::alt}};
        for (const auto& [modifier, held] : modifiers) {
            const std::string before = content();
            f.Space(held);
            f.Type(UCKeys::Key1, "1", held);
            // As X11 sends Ctrl+Space: no space, but a NUL.
            f.Type(UCKeys::Space, std::string(1, '\0'), held);
            TEST(name + ": " + modifier + " with Space or a digit types nothing", content() == before);
        }
        // AltGr is no modifier in an event: its character is typed.
        const std::string before = content();
        f.Type(UCKeys::Key1, "1");
        f.Space();
        f.Type(UCKeys::Q, "@");
        f.Type(UCKeys::E, "\xE2\x82\xAC");
        TEST(name + ": a digit, a space, @ and the Euro sign are typed",
             content() == before + "1 @\xE2\x82\xAC");
    });
}

void TestTextFields(const Fixture& f) {
    auto line = std::make_shared<UltraCanvasTextInput>("line", 10, 10, 200, 24);
    CheckTyping(f, "text field", line, [&] { return line->GetText(); });

    auto area = std::make_shared<UltraCanvasTextArea>("area", 10, 10, 200, 100);
    CheckTyping(f, "text area", area, [&] { return area->GetText(); });

    auto rich = std::make_shared<UltraCanvasRichTextEdit>("rich", 10, 10, 300, 200);
    CheckTyping(f, "rich text editor", rich, [&] {
        std::string text = rich->GetPlainText();
        while (!text.empty() && text.back() == '\n') text.pop_back();
        return text;
    });

    auto tags = CreateTagInput("tags", 10, 10, 200, 36);
    CheckTyping(f, "tag input", tags, [&] { return tags->GetInputText(); });

    // The bytes of a file: a digit writes over half of one.
    auto bytes = std::make_shared<UltraCanvasTextArea>("bytes", 10, 10, 380, 100);
    bytes->SetText("ABC");
    bytes->SetEditingMode(TextAreaEditingMode::Hex);
    f.With("bytes", bytes, [&] {
        const auto content = [&] {
            const std::vector<uint8_t> raw = bytes->GetRawBytes();
            return std::string(raw.begin(), raw.end());
        };
        for (const Modifier held : {&UCEvent::meta, &UCEvent::ctrl, &UCEvent::alt}) f.Type(UCKeys::Key5, "5", held);
        TEST("bytes: a digit with a modifier writes nothing", content() == "ABC");
        f.Type(UCKeys::Key5, "5");
        TEST("bytes: a digit alone writes", content() == "QBC");
    });
}

void TestDiagrams(const Fixture& f) {
    int count = 0;
    const auto counted = [&count] { return count; };

    auto map = CreateMindMap("map", 10, 10, 380, 300);
    MindMapTopic root;
    root.id = "root";
    root.text = "Root";
    map->AddTopic(root);
    const std::string branch = map->AddTopic("root", "Branch");
    map->AddTopic(branch, "Leaf");
    f.With("mind map", map, [&] {
        map->SelectTopic(branch);
        f.Check("mind map", Flips([&] { return map->IsCollapsed(branch); }));
    });

    auto gource = CreateGourceTree("gource", 10, 10, 380, 300);
    gource->SetRootNode("root", "root");
    gource->AddDirectory("root", "root/src", "src");
    gource->AddFile("root/src", "root/src/main.cpp", "main.cpp", GourceFileInfo());
    gource->onNodeExpand = [&count](const std::string&) { ++count; };
    gource->onNodeCollapse = [&count](const std::string&) { ++count; };
    f.With("repository tree", gource, [&] {
        gource->SelectNode("root/src");
        f.Check("repository tree", counted);
    });

    auto performance = CreatePerformanceMatrix("performance", 10, 10, 380, 300);
    performance->SetModel(PerformanceMatrixSamples::NineBox());
    performance->onCellClick = [&count](const PerformanceCellRef&) { ++count; };
    f.With("performance matrix", performance, [&] {
        performance->SetSelectedCell(PerformanceCellRef(0, 0));
        f.Check("performance matrix", counted);
    });

    auto matrix = CreateMatrixDiagramElement("matrix", 10, 10, 380, 300, MatrixSamples::HouseOfQuality());
    matrix->onCellClick = [&count](const MatrixRef&) { ++count; };
    f.With("matrix diagram", matrix, [&] {
        f.Down();   // to the first cell
        f.Check("matrix diagram", counted);
    });
}

void TestDrawingSurfaces(const Fixture& f) {
    // Space held is the hand that moves the page: the tool's pointer says so,
    // and goes back when it is let go.
    const auto check = [&f](const std::string& name, const std::shared_ptr<UltraCanvasUIElement>& surface) {
        f.With(name, surface, [&] {
            const auto hand = [&](Modifier held) {
                f.app.DispatchEvent(f.Event(UCEventType::KeyDown, held));
                const bool shown = surface->GetMouseCursor() == UCMouseCursor::Hand;
                f.app.DispatchEvent(f.Event(UCEventType::KeyUp, nullptr));
                return shown;
            };
            TEST(name + ": Super+Space, Ctrl+Space and Alt+Space are not the hand",
                 !hand(&UCEvent::meta) && !hand(&UCEvent::ctrl) && !hand(&UCEvent::alt));
            TEST(name + ": Space alone is", hand(nullptr));
            TEST(name + ": let go, the hand is gone", surface->GetMouseCursor() != UCMouseCursor::Hand);
            // Super pressed while Space moves the page: letting go still ends it.
            f.app.DispatchEvent(f.Event(UCEventType::KeyDown, nullptr));
            f.app.DispatchEvent(f.Event(UCEventType::KeyUp, &UCEvent::meta));
            TEST(name + ": let go with Super held, it is gone too", surface->GetMouseCursor() != UCMouseCursor::Hand);
        });
    };
    auto paint = std::make_shared<UltraCanvasPaintSurface>("paint");
    paint->SetBounds(Rect2Df(10, 10, 300, 200));
    check("paint surface", paint);
    check("vector canvas", std::make_shared<UltraCanvasVectorCanvas>("vector", 10, 10, 300, 200));
}

void TestViewer(const Fixture& f) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / PathFromUtf8(
        "uc-space-with-modifier-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    std::vector<std::string> files;
    for (const char* name : {"one.txt", "two.txt"}) {
        std::ofstream(dir / name) << name;
        files.push_back(PathToUtf8(dir / name));
    }
    auto viewer = CreateMediaViewer("viewer", 0, 0, 400, 400);
    viewer->SetFiles(files, 0);
    f.With("media viewer", viewer, [&] {
        f.Check("media viewer", Flips([&] { return viewer->IsSlideshowPlaying(); }));
        viewer->PauseSlideshow();
    });
    viewer.reset();
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}

// An HTML page in the viewer scrolls by Space, as in a browser; the slideshow
// has the key only while it plays, to be stopped by it.
void TestViewerPage(const Fixture& f) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / PathFromUtf8(
        "uc-space-page-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    {
        std::ofstream page(dir / "page.html");
        page << "<!DOCTYPE html><html><head><title>Long</title></head><body>";
        for (int i = 0; i < 200; ++i) page << "<p>Line " << i << "</p>";
        page << "</body></html>";
        std::ofstream(dir / "text.txt") << "text";
    }
    auto viewer = CreateMediaViewer("viewer", 0, 0, 390, 390);
    viewer->SetFiles({PathToUtf8(dir / "page.html"), PathToUtf8(dir / "text.txt")}, 0);
    f.With("HTML page", viewer, [&] {
        f.window->UpdateAndRender();
        auto* web = dynamic_cast<UltraCanvasContainer*>(viewer->FindChildById("MV_Web"));
        // The page scrolls in a container of the view's own.
        const auto scrolled = [&web] {
            int most = 0;
            if (!web) return most;
            for (const auto& child : web->GetChildren())
                if (auto* c = dynamic_cast<UltraCanvasContainer*>(child.get()))
                    most = std::max(most, c->GetVerticalScrollPosition());
            return most;
        };
        const auto shiftSpace = [&f] { f.Space(&UCEvent::shift); };
        auto* play = dynamic_cast<UltraCanvasButton*>(viewer->FindChildById("mv_play"));
        TEST("HTML page: at its top", web && scrolled() == 0);
        f.Space();
        const int once = scrolled();
        TEST("HTML page: Space scrolls it on", once > 0);
        TEST("HTML page: and starts no slideshow", !viewer->IsSlideshowPlaying());
        viewer->PauseSlideshow();
        f.Space();
        TEST("HTML page: Space again, further on", scrolled() > once);
        shiftSpace();
        TEST("HTML page: Shift+Space, back", scrolled() == once && !viewer->IsSlideshowPlaying());
        viewer->PauseSlideshow();
        f.Space(&UCEvent::meta);
        f.Space(&UCEvent::ctrl);
        f.Space(&UCEvent::alt);
        TEST("HTML page: Super+Space, Ctrl+Space and Alt+Space leave it alone",
             scrolled() == once && !viewer->IsSlideshowPlaying());
        TEST("HTML page: the slideshow button names no key", play && play->GetTooltip() == "Start the slideshow");

        viewer->PlaySlideshow();
        TEST("HTML page: while the slideshow plays its button does",
             play && play->GetTooltip() == "Pause the slideshow (Space)");
        f.Space();
        TEST("HTML page: and Space pauses it", !viewer->IsSlideshowPlaying() && scrolled() == once);

        // The page itself clicked: still scrolled.
        if (web) web->SetFocus(true);
        const int before = scrolled();
        f.Space();
        TEST("HTML page: Space scrolls with the page focused as well", scrolled() > before);
        viewer->PauseSlideshow();

        viewer->SetFocus(true);
        viewer->Next();
        // Asked first: started on the last file, the slideshow begins at the page.
        TEST("text file after it: the slideshow button names Space again",
             play && play->GetTooltip() == "Start the slideshow (Space)");
        f.Space();
        TEST("text file after it: and Space starts the slideshow", viewer->IsSlideshowPlaying());
        viewer->PauseSlideshow();
    });
    viewer.reset();
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}

void TestScreenAreaPicker(const Fixture& f) {
    DesktopScreenImage shot;
    shot.width = 200;
    shot.height = 100;
    shot.stride = shot.width * 4;
    shot.pixels.assign(static_cast<size_t>(shot.stride) * shot.height, 0x80);
    UltraCanvasScreenAreaPicker picker;
    int chosen = 0;
    picker.onSelected = [&chosen](const Rect2Di&) { ++chosen; };
    const std::vector<std::shared_ptr<UltraCanvasWindowBase>> before = f.app.GetWindows();
    const bool open = picker.Open(shot, ScreenAreaMode::Window, {});
    TEST("screen area picker: it opens", open);
    if (!open) return;
    std::shared_ptr<UltraCanvasWindowBase> overlay;
    for (const auto& window : f.app.GetWindows()) {
        if (std::find(before.begin(), before.end(), window) == before.end()) overlay = window;
    }
    TEST("screen area picker: its window is there", overlay != nullptr);
    if (!overlay) return;
    overlay->UpdateAndRender();   // laid out: unsized, there is nothing to choose
    const auto space = [&](Modifier held) {
        UCEvent e = f.Event(UCEventType::KeyDown, held);
        e.targetWindow = overlay;
        e.nativeWindowHandle = overlay->GetNativeHandle();
        f.app.DispatchEvent(e);
        return chosen;
    };
    TEST("screen area picker: Super+Space, Ctrl+Space and Alt+Space choose nothing",
         space(&UCEvent::meta) + space(&UCEvent::ctrl) + space(&UCEvent::alt) == 0 && picker.IsOpen());
    if (picker.IsOpen()) TEST("screen area picker: Space alone chooses", space(nullptr) == 1);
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
    TestTextFields(f);
    TestDiagrams(f);
    TestDrawingSurfaces(f);
    TestViewer(f);
    TestViewerPage(f);
    TestScreenAreaPicker(f);
    TestProfilePicture(f);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
