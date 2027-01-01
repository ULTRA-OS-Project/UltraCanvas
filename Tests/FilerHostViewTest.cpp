// Tests/FilerHostViewTest.cpp
// A display type the host draws (UltraCanvasFilerWidget::SetHostView): the
// view is a child of the widget, shown while its type is chosen and only
// then; it hears the keys first and leaves the widget those it does not take;
// taking it back gives the type back to the widget. Opens no window.
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasFileRemoval.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

    int g_failures = 0;

    void Check(bool condition, const std::string& what) {
        std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
        if (!condition) ++g_failures;
    }

    // Takes the arrow keys, nothing else.
    class View : public UltraCanvasUIElement {
    public:
        View() : UltraCanvasUIElement("host-view", 0, 0, 0, 0) {}
        bool OnEvent(const UCEvent& event) override {
            if (event.type != UCEventType::KeyDown) return false;
            ++keys;
            return event.virtualKey == UCKeys::Down;
        }
        int keys = 0;
    };

    bool Press(UltraCanvasFilerWidget& filer, UCKeys key) {
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.virtualKey = key;
        return filer.OnEvent(event);
    }

} // namespace

int main() {
    std::cout << "===== UltraCanvas Filer Host View Test =====\n";
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "uc-filer-host-view";
    RemoveFileSystemTree(root, ec);
    fs::create_directories(root / "inside", ec);
    std::ofstream(root / "one.txt") << "x";
    std::ofstream(root / "two.txt") << "x";

    auto filer = std::make_shared<UltraCanvasFilerWidget>("host-view-filer", 0, 0, 400, 300);
    filer->SetPath(PathToUtf8(root));
    auto view = std::make_shared<View>();

    std::cout << "-- Shown with its type --\n";
    Check(filer->GetHostView(FilerViewType::View3D) == nullptr, "no display type is the host's at first");
    filer->SetViewType(FilerViewType::Details);
    filer->SetHostView(FilerViewType::View3D, view);
    Check(filer->GetHostView(FilerViewType::View3D) == view, "the host's view is known by its type");
    Check(filer->GetHostView(FilerViewType::TreeMap) == nullptr, "and by no other");
    Check(!view->IsVisible(), "hidden while another type is shown");
    filer->SetViewType(FilerViewType::View3D);
    Check(view->IsVisible(), "shown with its own");
    filer->SetViewType(FilerViewType::List);
    Check(!view->IsVisible(), "and hidden again after it");

    std::cout << "-- The keys --\n";
    Press(*filer, UCKeys::Down);
    Check(view->keys == 0 && filer->GetSelectedEntries().size() == 1, "a hidden view hears none: the widget's selection moves");
    filer->SetViewType(FilerViewType::View3D);
    filer->ClearSelection();
    Check(Press(*filer, UCKeys::Down) && view->keys == 1 && filer->GetSelectedEntries().empty(), "the view takes its keys before the widget");
    filer->SelectPath(PathToUtf8(root / "inside"));
    Check(Press(*filer, UCKeys::Return) && view->keys == 2, "and hears the others");
    Check(PathFromUtf8(filer->GetPath()).filename() == "inside", "which then act as in every type: Enter opens the folder");
    filer->SetPath(PathToUtf8(root));

    std::cout << "-- Taken back --\n";
    filer->SetHostView(FilerViewType::View3D, nullptr);
    Check(filer->GetHostView(FilerViewType::View3D) == nullptr && view->GetParentContainer() == nullptr, "the widget lets go of it");
    Press(*filer, UCKeys::Down);
    Check(view->keys == 2, "it hears no key any more");

    filer.reset();
    RemoveFileSystemTree(root, ec);
    std::cout << "\n" << (g_failures == 0 ? "All passed" : std::to_string(g_failures) + " failed") << "\n";
    return g_failures == 0 ? 0 : 1;
}
