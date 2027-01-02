// Tests/OwnerGoesBeforeWindowTest.cpp
// What opened a window goes while the window is still up: the page of a
// program that showed a picture, a text area whose picture is open full size,
// the tab a slide show was started from, a media element with its file dialog
// open. The application keeps an open window on its own, so the window stays -
// and it must neither call the one that is gone nor be left with nobody to
// close it.
//
//  - the picture viewer (UltraCanvasImageViewer), on its own and opened by a
//    click on a picture in a Markdown text area: its window closes with it;
//    Escape called the freed viewer;
//  - a slide show (StartSlideShow) let go of: its full-screen window closes,
//    which no key did any more;
//  - a settings window (SettingsPageKit) let go of: its window closes;
//  - a file dialog answered after the element that asked is gone: the answer
//    is for nobody;
//  - a question of the file display (UltraCanvasFilerWidget): it closes with
//    the display.
//
// What is checked here is what is left; that nothing freed is read afterwards
// is for valgrind and AddressSanitizer to say. So no weak pointer that saw an
// object destroyed is kept: it keeps the memory of what make_shared made from
// being freed.
//
// Every event goes through the application's own dispatch, as the backend
// delivers it. Opens real windows, so it runs under Xvfb (xvfb-run -a) and
// skips itself without a DISPLAY.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasAudioPlayerElement.h"
#include "UltraCanvasAudioRecorderElement.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasSlideShowPlayer.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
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

using WindowPtr = std::shared_ptr<UltraCanvasWindow>;
using AnyWindow = std::shared_ptr<UltraCanvasWindowBase>;

// A picture of one colour, 64 x 48.
void WritePicture(const fs::path& file) {
    std::ofstream out(file);
    out << R"(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="48">)"
        << R"(<rect width="64" height="48" fill="#2563eb"/></svg>)";
}

bool Open(const AnyWindow& window) {
    return window && window->GetState() != WindowState::Closed && window->GetState() != WindowState::Closing;
}

size_t OpenWindows(UltraCanvasApplication& app) {
    size_t open = 0;
    for (const auto& window : app.GetWindows()) if (Open(window)) ++open;
    return open;
}

// The window `act` opened, null when it opened none.
AnyWindow OpenedBy(UltraCanvasApplication& app, const std::function<void()>& act) {
    const std::vector<AnyWindow> before = app.GetWindows();
    act();
    for (const auto& window : app.GetWindows())
        if (Open(window) && std::find(before.begin(), before.end(), window) == before.end()) return window;
    return nullptr;
}

void SendKey(UltraCanvasApplication& app, const AnyWindow& window, UCKeys key) {
    for (const UCEventType type : {UCEventType::KeyDown, UCEventType::KeyUp}) {
        UCEvent e;
        e.type = type;
        e.virtualKey = key;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        app.DispatchEvent(e);
    }
}

void SendMouse(UltraCanvasApplication& app, const WindowPtr& window, UCEventType type, const Point2Di& p) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    e.pointerWindow = p;
    e.pointer = p;
    app.DispatchEvent(e);
}

// A file dialog opened by an element, which is taken out of `window` and
// destroyed, and then the dialog cancelled. `make` returns the element with
// its dialog open and counts what it hears from it in `heard`.
template <typename Make>
void AnswerWithoutAsker(UltraCanvasApplication& app, const WindowPtr& window, const std::string& who, Make make) {
    int heard = 0;
    std::shared_ptr<UltraCanvasUIElement> element;
    const AnyWindow opened = OpenedBy(app, [&]() { element = make(window, heard); });
    auto dialog = std::dynamic_pointer_cast<UltraCanvasModalDialog>(opened);
    TEST(who + ": its file dialog opens", dialog != nullptr);
    if (!dialog) return;
    window->RemoveChild(element);
    element.reset();
    dialog->CloseDialog(DialogResult::Cancel);
    TEST(who + ": gone with its dialog open, it hears nothing of the answer", heard == 0);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Owner Goes Before Window Suite"        << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    std::error_code ec;
    const fs::path folder = fs::temp_directory_path() / "OwnerGoesBeforeWindowTest";
    fs::remove_all(folder, ec);
    fs::create_directories(folder / "home", ec);
#ifndef _WIN32
    // A home of the test's own: a file dialog keeps its size, and the file
    // saved with it goes on the list of recent files.
    for (const char* name : {"HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME"}) setenv(name, (folder / "home").c_str(), 1);
#endif
    const std::string picture = PathToUtf8(folder / "picture.svg");
    WritePicture(PathFromUtf8(picture));

    UltraCanvasApplication app;
    if (!app.Initialize("OwnerGoesBeforeWindowTest")) SKIP_ALL("application would not initialise");
    UltraCanvasDialogManager::SetUseNativeDialogs(false);

    WindowConfig cfg;
    cfg.title = "OwnerGoesBeforeWindowTest";
    cfg.width = 500;
    cfg.height = 400;
    const WindowPtr window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window would not open");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    std::cerr << "\n-- a picture viewer --\n";
    {
        auto viewer = std::make_unique<UltraCanvasImageViewer>();
        ImageViewerInfo info;
        info.title = "Picture";
        const AnyWindow shown = OpenedBy(app, [&]() { viewer->Show(picture, info, window.get()); });
        TEST("the picture opens in a window of its own", shown != nullptr);
        if (shown) {
            viewer.reset();
            TEST("the viewer gone, its window is closed", !Open(shown));
            SendKey(app, shown, UCKeys::Escape);
            TEST("and Escape there calls nobody", !Open(shown));
        }
    }
    {
        auto viewer = std::make_unique<UltraCanvasImageViewer>();
        const AnyWindow shown = OpenedBy(app, [&]() { viewer->Show(picture, ImageViewerInfo(), window.get()); });
        if (shown) SendKey(app, shown, UCKeys::Escape);
        TEST("Escape closes the picture of a viewer that is there", shown && !Open(shown));
    }

    std::cerr << "\n-- a picture opened from a text area --\n";
    {
        auto text = std::make_shared<UltraCanvasTextArea>("text", 10, 10, 460, 360);
        text->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        text->SetReadOnly(true);
        text->SetText("![Blue](" + picture + ")\n");
        window->AddChild(text);
        for (int i = 0; i < 4; ++i) DisplayTest::Frame(window, {text});
        // Where the picture is drawn is found by clicking down the text.
        const AnyWindow shown = OpenedBy(app, [&]() {
            const size_t before = OpenWindows(app);
            for (int y = 16; y < 200 && OpenWindows(app) == before; y += 8) {
                SendMouse(app, window, UCEventType::MouseDown, Point2Di(40, y));
                SendMouse(app, window, UCEventType::MouseUp, Point2Di(40, y));
            }
        });
        TEST("a click on the picture in the text opens it", shown != nullptr);
        window->RemoveChild(text);
        text.reset();
        if (shown) {
            TEST("the text area gone (its tab closed), the picture is closed", !Open(shown));
            SendKey(app, shown, UCKeys::Escape);
            TEST("and Escape there calls nobody", !Open(shown));
        }
    }

    std::cerr << "\n-- a slide show --\n";
    {
        auto deck = std::make_shared<PptxPresentation>();
        deck->slideWidth = 12192000;
        deck->slideHeight = 6858000;
        deck->slides.resize(2);
        std::shared_ptr<SlideShowWindows> show;
        const size_t before = OpenWindows(app);
        const AnyWindow shown = OpenedBy(app, [&]() { show = StartSlideShow(deck, 0); });
        TEST("the show opens", show != nullptr && shown != nullptr);
        int ended = 0;
        if (show) show->onEnd = [&ended]() { ++ended; };
        show.reset();
        TEST("let go of, its windows are closed", OpenWindows(app) == before);
        TEST("without a word to the one that let it go", ended == 0);
    }

    std::cerr << "\n-- a settings window --\n";
    {
        using SettingsPageKit::UltraCanvasSettingsWindow;
        auto settings = std::make_shared<UltraCanvasSettingsWindow>();
        int closed = 0;
        settings->onClosed = [&closed]() { ++closed; };
        const bool made = settings->Create(window.get(), "Settings");
        settings->AddSection("page", "Page");
        settings->AddPage("page", std::make_shared<UltraCanvasContainer>("settings-page"));
        settings->Finish("page");
        const WindowPtr shown = settings->window;
        TEST("the settings open", made && Open(shown));
        settings.reset();
        TEST("let go of, their window is closed", !Open(shown));
        if (shown) shown->Close();
        TEST("without a word to the one that let them go", closed == 0);
    }

    std::cerr << "\n-- a file dialog --\n";
    AnswerWithoutAsker(app, window, "An audio player", [](const WindowPtr& host, int& heard) {
        auto player = std::make_shared<UltraCanvasAudioPlayerElement>("audio", 10, 10, 400, 60);
        host->AddChild(player);
        player->onOpenCancelled = [&heard]() { ++heard; };
        player->ShowOpenDialog();
        return player;
    });
    AnswerWithoutAsker(app, window, "A video player", [](const WindowPtr& host, int& heard) {
        auto player = std::make_shared<UltraCanvasVideoPlayerElement>("video", 10, 10, 400, 300);
        host->AddChild(player);
        player->onOpenCancelled = [&heard]() { ++heard; };
        player->ShowOpenDialog();
        return player;
    });
    {
        // The picture viewer with the toolbar: its answer writes the file.
        const fs::path target = folder / "saved.svg";
        auto viewer = CreateMediaViewer("viewer", 10, 10, 460, 360);
        viewer->OpenFile(picture);
        window->AddChild(viewer);
        DisplayTest::Frame(window, {viewer});
        auto dialog = std::dynamic_pointer_cast<UltraCanvasFileDialog>(
                OpenedBy(app, [&]() { viewer->ShowSaveDialog(); }));
        TEST("A media viewer: its save dialog opens", dialog != nullptr);
        window->RemoveChild(viewer);
        viewer.reset();
        if (dialog) {
            dialog->SetCurrentDirectory(PathToUtf8(folder));
            dialog->SetDefaultFileName("saved.svg");
            SendKey(app, dialog, UCKeys::Return);
            TEST("A media viewer: Return answers the dialog", !Open(dialog));
        }
        TEST("A media viewer: gone with its dialog open, the answer writes nothing", !fs::exists(target, ec));
    }
    {
        // One that is still there hears it.
        int heard = 0;
        auto player = std::make_shared<UltraCanvasAudioPlayerElement>("audio", 10, 10, 400, 60);
        window->AddChild(player);
        player->onOpenCancelled = [&heard]() { ++heard; };
        auto dialog = std::dynamic_pointer_cast<UltraCanvasModalDialog>(
                OpenedBy(app, [&]() { player->ShowOpenDialog(); }));
        if (dialog) dialog->CloseDialog(DialogResult::Cancel);
        TEST("An audio player that is there hears that its dialog was cancelled", heard == 1);
        window->RemoveChild(player);
    }

    std::cerr << "\n-- a question of the file display --\n";
    {
        const fs::path shownFolder = folder / "shown";
        fs::create_directories(shownFolder, ec);
        const fs::path file = shownFolder / "note.txt";
        std::ofstream(file) << "note";
        auto filer = std::make_shared<UltraCanvasFilerWidget>("display", 10, 10, 460, 360);
        filer->SetFolderWatchEnabled(false);
        filer->SetPath(PathToUtf8(shownFolder));
        window->AddChild(filer);
        int answered = 0;
        auto question = std::dynamic_pointer_cast<UltraCanvasModalDialog>(OpenedBy(app, [&]() {
            filer->ConfirmDeletePaths({PathToUtf8(file)}, [&answered](bool) { ++answered; },
                                      FilerDeleteMode::Permanently);
        }));
        TEST("the file display asks before it deletes", question != nullptr);
        window->RemoveChild(filer);
        filer.reset();
        TEST("the display gone, its question is closed", !Open(question));
        TEST("and the file is still there", fs::exists(file, ec));
    }

    TEST("only the test's own window is open at the end", OpenWindows(app) == 1);
    window->Close();
    fs::remove_all(folder, ec);

    std::cerr << "\n" << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
