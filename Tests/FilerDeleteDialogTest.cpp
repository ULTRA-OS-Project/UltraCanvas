// Tests/FilerDeleteDialogTest.cpp
// The question a delete asks, in the progress window's look: the entry's
// icon beside the question and the folder it is in, a strip of figures
// under them, the list of what goes, and the note about what can be undone
// in a box of its own - and the answers doing what they did before.
//
// A folder asked about alone is called one (Delete folder "Old"?) and gets its size, files and folders in the strip, filled
// in once the background walk of the folder lands; a file its type, size and
// date, and no list. The dialog keeps the question and the facts as its
// message and details all the same. Cancel leaves everything where it was;
// Delete permanently deletes.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.2.0 - several entries handed in by path list with their dates; the Modified
//                  column as wide as its dates, the name taking the rest of the list;
//                  waits for a permanent delete to finish (the listing shows it gone)
//                  instead of leaving the operation open at the end
// Version: 1.1.0 - one folder is asked about as a folder: Delete folder "Old"?
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;
namespace fs = std::filesystem;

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

// The UI thread's work without the native wait, as FilerPaneDragTest runs
// it: the folder walk reports through a posted task.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
    void MarkRunning() { running = true; }
};

// Runs the queued events, timers and posted tasks until `done` says so or
// five seconds have passed.
bool PumpUntil(TestApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
               const std::function<bool()>& done) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        app.ProcessEvents();
        app.ProcessTimers();
        app.ProcessPostedTasks();
        window->UpdateAndRender();
        if (done()) return true;
    }
    return done();
}

// Answers the open question with the button labelled `label`.
bool Answer(const std::string& label) {
    auto dialog = UltraCanvasDialogManager::GetCurrentModalDialog();
    if (!dialog) return false;
    auto* button = dynamic_cast<UltraCanvasButton*>(
            dialog->FindChildById("DialogBtn_Custom_" + label));
    if (!button || !button->onClick) return false;
    button->onClick();
    return true;
}

// The text of the label `id` in the open question ("" when there is none).
std::string LabelText(const std::string& id) {
    auto dialog = UltraCanvasDialogManager::GetCurrentModalDialog();
    auto* label = dialog ? dynamic_cast<UltraCanvasLabel*>(dialog->FindChildById(id)) : nullptr;
    return label ? label->GetText() : std::string();
}

bool Has(const std::string& id) {
    auto dialog = UltraCanvasDialogManager::GetCurrentModalDialog();
    return dialog && dialog->FindChildById(id) != nullptr;
}

bool Exists(const fs::path& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

void Write(const fs::path& p, size_t bytes) {
    std::ofstream(p, std::ios::binary) << std::string(bytes, 'x');
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Filer Delete Dialog Suite"             << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("FilerDeleteDialogTest")) SKIP_ALL("application would not initialise");
    app.MarkRunning();
    UltraCanvasDialogManager::SetUseNativeDialogs(false);

    WindowConfig cfg;
    cfg.title = "FilerDeleteDialogTest";
    cfg.width = 700;
    cfg.height = 480;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();   // UpdateAndRender() is a no-op on an unmapped window

    // root/  Old/ (a.txt b.txt c.txt, and Inner/ d.txt)  note.txt
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / "FilerDeleteDialogTest";
    fs::remove_all(root, ec);
    const fs::path old = root / "Old";
    fs::create_directories(old / "Inner", ec);
    Write(old / "a.txt", 1000);
    Write(old / "b.txt", 2000);
    Write(old / "c.txt", 3000);
    Write(old / "Inner" / "d.txt", 4000);
    Write(root / "note.txt", 500);

    auto filer = std::make_shared<UltraCanvasFilerWidget>("filer", 0, 0, 700, 480);
    filer->SetFolderWatchEnabled(false);
    window->AddChild(filer);
    filer->SetPath(PathToUtf8(root));
    PumpUntil(app, window, [&]() { return filer->GetEntries().size() == 2; });

    // ----- A folder: what goes with it, counted -----
    filer->ConfirmDeletePaths({PathToUtf8(old)});
    PumpUntil(app, window, [&]() { return UltraCanvasDialogManager::GetCurrentModalDialog() != nullptr; });
    auto question = UltraCanvasDialogManager::GetCurrentModalDialog();
    TEST("deleting a folder asks first", question != nullptr && Exists(old));
    TEST("the question is drawn as elements: the icon, the question and where",
         question && !question->IsMessageVisible() && Has("FilerOpHead") && Has("FilerOpIcon") &&
         Has("FilerOpQuestion") && Has("FilerOpFromPath"));
    TEST("the question says it is a folder, and names it",
         LabelText("FilerOpQuestion") == TrF("Delete folder \"{0}\"?", "Old"));
    TEST("the dialog still answers with the folder the entries are in",
         question && question->GetDetails().find(PathToUtf8(root)) != std::string::npos);
    TEST("a strip of figures: size, files and folders",
         Has("FilerOpFigures") && LabelText("FilerOpFigure0Name") == Tr("Size") &&
         LabelText("FilerOpFigure1Name") == Tr("Files") &&
         LabelText("FilerOpFigure2Name") == Tr("Folders"));
    // Four files and one folder inside, once the background walk lands.
    PumpUntil(app, window, [&]() {
        return LabelText("FilerOpFigure1Value") == UltraLocalisation::FormatInteger(4);
    });
    TEST("the walk's files fill in",
         LabelText("FilerOpFigure1Value") == UltraLocalisation::FormatInteger(4));
    TEST("and its folders", LabelText("FilerOpFigure2Value") == UltraLocalisation::FormatInteger(1));
    TEST("and the size is no longer being counted",
         !LabelText("FilerOpFigure0Value").empty() && LabelText("FilerOpFigure0Value") != Tr("counting…"));
    TEST("what the folder holds is listed", Has("FilerOpList"));
    TEST("the note about undoing sits in a box of its own",
         Has("FilerOpNoteBox") && !LabelText("FilerOpNote").empty());
    TEST("Cancel is offered", Answer(Tr("Cancel")));
    PumpUntil(app, window, [&]() { return UltraCanvasDialogManager::GetCurrentModalDialog() == nullptr; });
    TEST("Cancel leaves the folder where it was", Exists(old) && Exists(old / "a.txt"));

    // ----- A file: its type, size and date, and no list -----
    filer->ConfirmDeletePaths({PathToUtf8(root / "note.txt")}, nullptr, FilerDeleteMode::Permanently);
    PumpUntil(app, window, [&]() { return UltraCanvasDialogManager::GetCurrentModalDialog() != nullptr; });
    TEST("deleting a file asks first", UltraCanvasDialogManager::GetCurrentModalDialog() != nullptr);
    TEST("a file is named without a word for what it is",
         LabelText("FilerOpQuestion") == TrF("Delete \"{0}\"?", "note.txt"));
    TEST("a file's strip: type, size and date",
         LabelText("FilerOpFigure0Name") == Tr("Type") && LabelText("FilerOpFigure1Name") == Tr("Size") &&
         LabelText("FilerOpFigure2Name") == Tr("Modified"));
    TEST("a file gets no list: the question names it", !Has("FilerOpList"));
    TEST("Delete permanently is offered", Answer(Tr("Delete permanently")));
    // Until the widget has finished the delete, not only until the file is
    // gone: the worker removes it a poll (100 ms) before the widget closes
    // the operation and lists the folder again. Left open, the operation was
    // still running when the window was torn down, and the widget's end of it
    // reached into the half-destroyed window.
    PumpUntil(app, window, [&]() {
        return UltraCanvasDialogManager::GetCurrentModalDialog() == nullptr && !Exists(root / "note.txt") &&
               filer->GetEntries().size() == 1;
    });
    TEST("answered with Delete permanently, the file is gone", !Exists(root / "note.txt"));
    TEST("and the listing no longer shows it", filer->GetEntries().size() == 1);

    // ----- Several entries handed in by their paths (a delete from the folder
    // tree): each row is read as the display lists it, and the Modified
    // column is as wide as its dates, the name taking the rest -----
    filer->ConfirmDeletePaths({PathToUtf8(old / "a.txt"), PathToUtf8(old / "b.txt"),
                               PathToUtf8(old / "Inner")});
    PumpUntil(app, window, [&]() { return UltraCanvasDialogManager::GetCurrentModalDialog() != nullptr; });
    question = UltraCanvasDialogManager::GetCurrentModalDialog();
    auto* list = question ? dynamic_cast<UltraCanvasListView*>(question->FindChildById("FilerOpList"))
                          : nullptr;
    auto* rows = list ? dynamic_cast<UltraCanvasMultiColumnListModel*>(list->GetModel()) : nullptr;
    TEST("several entries are listed", rows && rows->GetItemCount() == 3 && rows->GetColumnCount() == 3);
    bool dated = rows && rows->GetItemCount() == 3;
    for (int r = 0; dated && r < rows->GetItemCount(); ++r)
        dated = rows->GetItem(r).labels.size() == 3 && !rows->GetItem(r).labels[2].empty();
    TEST("each row handed in by its path has its date", dated);
    if (rows && rows->GetColumnCount() == 3 && list) {
        const int name = rows->GetColumnDef(0).width, size = rows->GetColumnDef(1).width,
                  modified = rows->GetColumnDef(2).width;
        const int listWidth = static_cast<int>(list->GetWidth());
        TEST("the Modified column is at least as wide as before", modified >= 110);
        TEST("the columns use the list's width (" + std::to_string(name + size + modified) + " of " +
             std::to_string(listWidth) + ")",
             name + size + modified <= listWidth && name + size + modified >= listWidth - 24);
    }
    Answer(Tr("Cancel"));
    PumpUntil(app, window, [&]() { return UltraCanvasDialogManager::GetCurrentModalDialog() == nullptr; });
    TEST("Cancel keeps them", Exists(old / "a.txt") && Exists(old / "Inner"));

    fs::remove_all(root, ec);
    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
