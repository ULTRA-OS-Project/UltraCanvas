// Apps/UltraAlbum/main.cpp
// UltraAlbum - the photos and videos of a phone, by day, month and year.
//
//   UltraAlbum                   the user's Pictures and Videos folders
//   UltraAlbum <folder> ...      those folders instead
//   UltraAlbum --version / --help
//
// It is a phone's application first: on Android the same code is
// libUltraAlbum.so, whose ultracanvas_app_main() the framework's
// android_main() calls, and the photos are the phone's gallery
// (UltraCanvasPhotoLibrary). On a desktop it reads folders, which is how it
// is developed and tested. Packaging: Apps/UltraAlbum/android/README.md.
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/UltraAlbumWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
#define ULTRAALBUM_MOBILE 1
#endif

#if defined(__linux__) && !defined(__ANDROID__)
#include <X11/Xlib.h>
#include <csignal>
#endif

#ifndef ULTRAALBUM_VERSION
#error "ULTRAALBUM_VERSION must come from Docs/UltraAlbum/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace {

#if defined(__linux__) && !defined(__ANDROID__)
void OnSignal(int) { UltraCanvasApplicationBase::RequestExitFromSignal(); }
#endif

void PrintUsage(const char* prog) {
    std::cout << "UltraAlbum - your photos and videos, by day, month and year.\n"
              << "Usage: " << prog << " [folder ...]\n"
              << "  folder         read these folders in place of Pictures and Videos\n"
              << "  -h, --help     show this message\n"
              << "  -v, --version  show version\n";
}

} // namespace

#if defined(ULTRAALBUM_MOBILE)
extern "C" int ultracanvas_app_main(int argc, char** argv) {
#else
int main(int argc, char* argv[]) {
#endif
    std::vector<std::string> folders;
#if defined(ULTRAALBUM_MOBILE)
    (void)argc;
    (void)argv;
#else
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraAlbum " << ULTRAALBUM_VERSION << "\n";
            return EXIT_SUCCESS;
        }
        if (!a.empty() && a[0] == '-') {
            std::cerr << "Unknown option: " << a << "\n";
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
        folders.push_back(a);
    }
#endif

#if defined(__linux__) && !defined(__ANDROID__)
    if (!XInitThreads()) std::cerr << "warning: XInitThreads failed\n";
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    UltraCanvasApplication app;
    std::unique_ptr<UltraAlbum::UltraAlbumWindow> window;
#if !defined(ULTRAALBUM_MOBILE)
    // Declared after the window, so it stops listening before the window
    // goes. A phone keeps one copy itself.
    UltraCanvasSingleInstance instance("org.ultraos.ultraalbum", "UltraAlbum");
    const UltraCanvasSingleInstance::Start start = instance.Claim(JSONValue::MakeObject());
    if (start == UltraCanvasSingleInstance::Start::HandedOff) {
        std::cout << UltraCanvasSingleInstance::HandOffMessage(
                         "UltraAlbum", UltraCanvasSingleInstance::HandOffNote::BroughtForward)
                  << "\n";
        return EXIT_SUCCESS;
    }
#endif
    int exitCode = EXIT_SUCCESS;
    try {
        if (!app.Initialize("UltraAlbum")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraAlbum.png"));
#if !defined(ULTRAALBUM_MOBILE)
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraAlbum");
#endif
        // The album's own colours, light or dark as the system is, and again
        // whenever that changes.
        app.SetThemePolicy(ThemePolicy::Own);
        UltraCanvasUIElement::SetFollowThemeByDefault(true);
        app.SetThemeProvider(UltraAlbum::ThemeFor);

        window = std::make_unique<UltraAlbum::UltraAlbumWindow>(app, folders);
        if (window->Create()) {
            window->Show();
#if !defined(ULTRAALBUM_MOBILE)
            UltraAlbum::UltraAlbumWindow* shown = window.get();
            instance.Listen([shown](const JSONValue&) { shown->Present(); });
#endif
            app.Run();
        } else {
            std::cerr << "Failed to create the main window\n";
            exitCode = EXIT_FAILURE;
        }
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        exitCode = EXIT_FAILURE;
    }
#if !defined(ULTRAALBUM_MOBILE)
    instance.Close();
#endif
    window.reset();
    return exitCode;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
