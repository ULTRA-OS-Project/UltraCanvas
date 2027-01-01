// Apps/UltraPaint/main.cpp
// UltraPaint - bitmap editor built on the UltraCanvas framework: layers,
// selections, brushes and shapes on the framework's raster-editing layer
// (UCRasterDocument / UltraCanvasPaintSurface), adjustments and filters
// through PixelFX (libvips).
// One UltraPaint per user: a second start hands its images to the running
// copy, which opens each in a tab of the window used last (UltraCanvasSingleInstance.h);
// --help and --version print and quit without asking it.
// Version: 1.7.0 - told to quit without a question (a logout, a newer copy, the display gone), a copy of each
//                  unsaved image is kept and offered at the next start; SIGHUP is answered like SIGTERM
// Version: 1.6.1 - a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from
//                  inside the handler could crash or hang
// Version: 1.6.0 - the browser build: the window fills the browser window, and follows it
// Version: 1.5.0 - the browser build: a main() for the page, one window, no single-instance lock
// Version: 1.4.0 - the fatal-error box in the person's language and in Unicode (the native
//                  dialog's MessageBoxW, not MessageBoxA)
// Version: 1.3.0 - a second start's images open as tabs of the window used last
// Version: 1.2.0 - one UltraPaint per user: a second start's images open in
//                  the running copy, a start without images brings it forward
// Version: 1.1.1
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraPaintWindow.h"

// The 3D formats. Registering the plugin is what turns "UltraPaint reads STL"
// into "UltraPaint reads every model format this build has a reader for" —
// the importer asks the registry, not a hard-coded list.
#ifdef ULTRACANVAS_HAS_MODELS_PLUGIN
#include "Models/UltraCanvasModelFormatsPlugin.h"
#endif
// The browser build reads its SVG tool icons through the Vector plugin.
#if defined(__EMSCRIPTEN__) && defined(ULTRACANVAS_HAS_VECTOR_PLUGIN)
#include "UltraCanvasVectorFormatsPlugin.h"
#endif

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef __linux__
#include <X11/Xlib.h>
#include <signal.h>
#endif

using namespace UltraCanvas;

#ifdef __EMSCRIPTEN__
// The browser build (UltraPaint.html, CMakeLists.txt): a page has no command line
// and no second copy to hand files to, so there is no single-instance lock;
// one window with a new document. Static lifetimes: in the browser Run()
// hands the loop to the page and never returns, so a stack-local application
// would be destroyed under its own windows (UltraCanvas/OS/WASM/README.md,
// "Application lifetime rule"); the window list is UltraPaintWindow's own.
int main(int, char*[]) {
    static UltraCanvasApplication app;
    if (!app.Initialize("UltraPaint")) {
        debugOutput << "Failed to initialize the UltraCanvas application" << std::endl;
        return EXIT_FAILURE;
    }
    app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraPaint.png"));
    UltraCanvasDialogManager::SetUseNativeDialogs(true);
#ifdef ULTRACANVAS_HAS_VECTOR_PLUGIN
    // The tool icons are SVG, which the browser's libvips does not read:
    // the Vector plugin does (UltraCanvas/OS/WASM/README.md).
    RegisterVectorFormatsPlugin();
#endif
#ifdef ULTRACANVAS_HAS_MODELS_PLUGIN
    RegisterModelFormatsPlugin();
#endif
    if (!UltraPaintWindow::OpenWindow({})) {
        debugOutput << "Failed to create the UltraPaint window" << std::endl;
        return EXIT_FAILURE;
    }
    // The page is the application's whole screen: its window fills the
    // browser window and keeps filling it when that is resized or zoomed
    // (UltraCanvasWASMWindow::FollowViewport).
    for (const auto& window : app.GetWindows()) {
        if (window && window->GetConfig().type == WindowType::Standard) window->Maximize();
    }
    app.Run();
    return EXIT_SUCCESS;
}
#else

// `error` is already in the person's language (Tr); before the application
// has loaded the catalogues, Tr answers in English, so the earliest failure
// still says something. The log keeps `logText`, in English.
static void HandleFatalError(const std::string& error, const std::string& logText) {
    debugOutput << "FATAL ERROR: " << logText << std::endl;
#ifdef _WIN32
    // The native error box: MessageBoxW, so a translation in any script
    // reads as it should (MessageBoxA would take it in the ANSI code page)
    UltraCanvasNativeDialogs::ShowError(error, Tr("UltraPaint - Fatal Error"));
#else
    (void)error;
#endif
    std::exit(EXIT_FAILURE);
}

#ifdef __linux__
static void SignalHandler(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

static void PrintUsage(const char* programName) {
    std::cout << "UltraPaint - Bitmap Editor powered by UltraCanvas Framework" << std::endl;
    std::cout << std::endl;
    std::cout << "Usage: " << programName << " [options] [image...]" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -h, --help        Show this help message" << std::endl;
    std::cout << "  -v, --version     Show version information" << std::endl;
    std::cout << std::endl;
    std::cout << "Examples:" << std::endl;
    std::cout << "  " << programName << "                 # blank canvas" << std::endl;
    std::cout << "  " << programName << " photo.jpg       # open an image" << std::endl;
    std::cout << "  " << programName << " work.ucraster   # open a layered project" << std::endl;
    std::cout << "  " << programName << " logo.svg        # a drawing: asks for the raster size" << std::endl;
    std::cout << "  " << programName << " part.stl        # a 3D model: asks for the view and the size" << std::endl;
    std::cout << "  " << programName << " a.png b.png     # one window each - what a drop on the" << std::endl;
    std::cout << "                                   # application icon expands to" << std::endl;
}

int main(int argc, char* argv[]) {
    std::vector<std::string> pathsToOpen;

    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        } else if (arg == "--version" || arg == "-v") {
            std::cout << "UltraPaint version " << ULTRAPAINT_VERSION << std::endl;
            std::cout << "UltraCanvas Framework" << std::endl;
            return EXIT_SUCCESS;
        } else if (arg[0] != '-') {
            pathsToOpen.push_back(arg);
        } else {
            std::cerr << "Unknown argument: " << arg << std::endl;
            std::cerr << "Use --help for usage information" << std::endl;
            return EXIT_FAILURE;
        }
    }

    // Only a start that opens a window claims the one copy per user; the
    // print-and-quit options above never get here. The paths go over as
    // absolute ones: the running copy was started in another folder. Declared
    // before the application, so it outlives app.Run().
    UltraCanvasSingleInstance instance("org.ultraos.ultrapaint", "UltraPaint");
    const UltraCanvasSingleInstance::Start start =
        instance.Claim(UltraCanvasSingleInstance::MakeOpenRequest(pathsToOpen));
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;   // the running copy opened them

    UltraCanvasApplication app;

#ifdef __linux__
    signal(SIGINT, SignalHandler);
    signal(SIGTERM, SignalHandler);
    // The end of a login session sends it right behind SIGTERM. A start under
    // nohup, which ignores it, goes on ignoring it.
    if (signal(SIGHUP, SIG_IGN) != SIG_IGN) signal(SIGHUP, SignalHandler);
    if (!XInitThreads()) {
        debugOutput << "Warning: X11 threading initialization failed" << std::endl;
    }
#endif

    try {
        debugOutput << "=== UltraPaint - Bitmap Editor ===" << std::endl;
        if (!app.Initialize("UltraPaint")) {
            HandleFatalError(Tr("Failed to initialize UltraCanvas application"),
                             "Failed to initialize UltraCanvas application");
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraPaint.png"));
        UltraCanvasDialogManager::SetUseNativeDialogs(true);
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraPaint");
#ifdef ULTRACANVAS_HAS_MODELS_PLUGIN
        RegisterModelFormatsPlugin();
#endif

        // Quit asks about unsaved images before it gets here, so what is still
        // unsaved then is so because nobody was asked: the system ends the
        // session, a newer UltraPaint takes over, or the display is gone.
        app.onApplicationExitRequest = []() { UltraPaintWindow::KeepUnsavedImages(); return true; };
        app.onDisplayLost = []() { UltraPaintWindow::KeepUnsavedImages(); };

        // The editor is multi-document and multi-window: a window holds its
        // images in tabs, UltraPaintWindow keeps every open window alive
        // itself (File > New Window adds to that list), and the application
        // exits with the last of them.
        // Listening starts before the command line's files are opened: a
        // file that cannot be read shows a native error dialog that holds the
        // start-up, and a start made meanwhile is still answered.
        //
        // A later start's images open here, each in a new tab of the window
        // used last (OpenInRunningWindow), never in place of an image open
        // now, so nothing unsaved is touched. That window comes to the front.
        instance.ListenOpen([](const std::vector<std::string>& paths) {
            const std::shared_ptr<UltraPaintWindow> opened = UltraPaintWindow::OpenInRunningWindow(paths);
            if (opened) opened->BringForward();
            else UltraCanvasSingleInstance::BringToFront();
        });

        // Not held on to: a window closed is gone, with its images.
        if (const auto window = UltraPaintWindow::OpenWindow(pathsToOpen)) {
            window->OfferKeptImages();
        } else {
            HandleFatalError(Tr("Failed to create main window"), "Failed to create main window");
            return EXIT_FAILURE;
        }

        debugOutput << "=== UltraPaint Ready ===" << std::endl;
        app.Run();
        instance.Close();   // no request reaches a window once they start to go
    } catch (const std::exception& e) {
        HandleFatalError(TrF("Unhandled exception: {0}", e.what()), std::string("Unhandled exception: ") + e.what());
        return EXIT_FAILURE;
    } catch (...) {
        HandleFatalError(Tr("Unknown exception occurred"), "Unknown exception occurred");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

#endif // __EMSCRIPTEN__

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;
    return main(__argc, __argv);
}
#endif
