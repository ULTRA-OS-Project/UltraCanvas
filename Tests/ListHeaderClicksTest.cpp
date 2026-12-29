// Tests/ListHeaderClicksTest.cpp
// Quick clicks on a column heading, in UltraCanvasListView and in the file
// display's Details view. The platforms report the second of two quick
// presses as a double-click in place of the press, so a list that waited for
// the press lost every second click - and the file display took it for one on
// the file scrolled under its heading, and opened that.
// And the order both, and a tree, put names in: "Übersetzer" before "Zoom".
//
// Runs headless.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraCanvasFileRemoval.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTreeView.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int checks = 0, failures = 0;

void Check(bool condition, const std::string& what) {
    ++checks;
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++failures;
}

UCEvent Mouse(UCEventType type, int x, int y, UCMouseButton button = UCMouseButton::Left) {
    UCEvent event;
    event.type = type;
    event.button = button;
    event.pointer = Point2Di(x, y);
    return event;
}

// `count` clicks one after the other as a desktop reports them: every second
// press of a quick run is a double-click.
template <typename Element>
void QuickClicks(Element& element, int x, int y, int count) {
    for (int i = 0; i < count; ++i) {
        element.OnEvent(Mouse(i % 2 ? UCEventType::MouseDoubleClick : UCEventType::MouseDown, x, y));
        element.OnEvent(Mouse(UCEventType::MouseUp, x, y));
    }
}

void TestListView() {
    std::cout << "-- UltraCanvasListView --\n";
    auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
    model->SetColumns({ListColumnDef("Name", 120), ListColumnDef("Size", 120), ListColumnDef("Kind", 120)});
    std::vector<MultiColumnListItem> items;
    for (int i = 0; i < 50; ++i) items.push_back(MultiColumnListItem({"Row " + std::to_string(i), "1", "x"}));
    model->SetItems(std::move(items));
    UltraCanvasListView view("list");
    ListViewStyle style;
    style.showHeader = true;
    style.headerHeight = 22;
    style.rowHeight = 22;
    view.SetStyle(style);
    view.SetModel(model);
    view.SetBounds(Rect2Df(0, 0, 500, 300));

    std::vector<int> clicked;
    int opened = 0;
    view.onHeaderClicked = [&clicked](int column) { clicked.push_back(column); };
    view.onItemDoubleClicked = [&opened](int) { ++opened; };
    QuickClicks(view, 180, 10, 4);
    Check(clicked == std::vector<int>({1, 1, 1, 1}), "four quick clicks on a heading are four clicks on it");
    clicked.clear();
    view.OnEvent(Mouse(UCEventType::MouseDoubleClick, 180, 10));
    view.OnEvent(Mouse(UCEventType::MouseUp, 60, 10));
    Check(clicked.empty(), "a press let go on another heading is no click");
    Check(opened == 0, "no row was opened by them");
    QuickClicks(view, 60, 60, 2);
    Check(opened == 1 && clicked.empty(), "a double-click on a row still opens it");

    view.SetColumnsResizable(true);
    view.OnEvent(Mouse(UCEventType::MouseDown, 120, 10));
    view.OnEvent(Mouse(UCEventType::MouseUp, 120, 10));
    view.OnEvent(Mouse(UCEventType::MouseDoubleClick, 120, 10));
    view.OnEvent(Mouse(UCEventType::MouseMove, 150, 10));
    view.OnEvent(Mouse(UCEventType::MouseUp, 150, 10));
    Check(clicked.empty(), "quick presses on a column's border are no clicks on its heading");
    Check(view.GetColumnWidth(0) == 150, "and the second one drags the border as the first would");
}

void TestFileDisplay() {
    std::cout << "-- UltraCanvasFilerWidget, Details --\n";
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / PathFromUtf8("uc-list-header-clicks Überblick");
    RemoveFileSystemTree(root, ec);
    fs::create_directories(root, ec);
    for (int i = 10; i < 60; ++i) std::ofstream(root / ("file " + std::to_string(i) + ".txt")) << "x";
    for (const char* name : {"Übersetzer.txt", "Zoom.txt", "Uhr.txt", "Élan.txt"}) std::ofstream(root / PathFromUtf8(name)) << "x";

    auto filer = std::make_shared<UltraCanvasFilerWidget>("files", 0, 0, 700, 300);
    filer->SetViewType(FilerViewType::Details);
    filer->SetPath(PathToUtf8(root));
    // One paint lays the rows and the headings out.
    auto surface = CreateRenderContext(Size2Di(700, 300), nullptr);
    filer->Render(surface.get(), Rect2Df(0, 0, 700, 300));

    const auto place = [&filer](const std::string& name) {
        const auto& entries = filer->GetEntries();
        for (size_t i = 0; i < entries.size(); ++i) if (entries[i].name == name) return static_cast<int>(i);
        return -1;
    };
    Check(place("Élan.txt") == 0 && place("Uhr.txt") == place("Übersetzer.txt") + 1 && place("Zoom.txt") == place("Uhr.txt") + 1,
          "names with accents are with their letter");

    int activated = 0, sorts = 0;
    filer->onFileActivated = [&activated](const FilerEntry&) { ++activated; };
    filer->onSortChanged = [&sorts](FilerSortField, bool) { ++sorts; };
    const bool before = filer->IsSortAscending();
    QuickClicks(*filer, 60, 12, 2);
    Check(sorts == 2 && filer->IsSortAscending() == before, "two quick clicks on the sorted heading turn the order round and back");
    Check(activated == 0, "and open nothing");

    // Rows scrolled under the heading.
    for (int i = 0; i < 5; ++i) {
        UCEvent wheel = Mouse(UCEventType::MouseWheel, 60, 150);
        wheel.wheelDelta = -1;
        filer->OnEvent(wheel);
    }
    filer->Render(surface.get(), Rect2Df(0, 0, 700, 300));
    sorts = 0;
    QuickClicks(*filer, 60, 12, 2);
    Check(sorts == 2 && activated == 0, "nor the file scrolled under the heading");

    filer.reset();
    RemoveFileSystemTree(root, ec);
}

void TestTree() {
    std::cout << "-- UltraCanvasTreeView --\n";
    UltraCanvasTreeView tree("tree", 0, 0, 300, 300);
    TreeNode* root = tree.SetRootNode(TreeNodeData("root", "Root"));
    for (const char* name : {"Zoom", "Übersetzer", "uhr", "Ärzte", "Bilder"}) tree.AddNode("root", TreeNodeData(name, name));
    const auto order = [&root] {
        std::string names;
        for (const auto& node : root->children) names += node->data.text + " ";
        return names;
    };
    root->SortChildNodes();
    Check(order() == "Ärzte Bilder Übersetzer uhr Zoom ", "sorted by name: " + order());
    root->SortChildNodes(TreeSortMode::Alphabetic, false, false);
    Check(order() == "Zoom uhr Übersetzer Bilder Ärzte ", "and the other way: " + order());
}

}  // namespace

int main() {
    TestListView();
    TestFileDisplay();
    TestTree();
    std::cout << "ListHeaderClicksTest: " << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
