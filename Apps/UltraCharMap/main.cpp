// Apps/UltraCharMap/main.cpp
// Entry point: UltraCharMap - every character of any font, inserted into a
// text or copied.
//
//   UltraCharMap                 the window, on the font used last
//   UltraCharMap <font file>     the window, on that font file
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/CharMapWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"

#ifdef __linux__
#include <X11/Xlib.h>
#include <csignal>
#endif

#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRACHARMAP_VERSION
#error "ULTRACHARMAP_VERSION must come from Docs/UltraCharMap/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace {

#ifdef __linux__
void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

void PrintUsage(const char* prog) {
    std::cout << "UltraCharMap - every character of any font, to insert or copy.\n"
              << "Usage: " << prog << " [options] [font file]\n"
              << "  -h, --help                show this message\n"
              << "  -v, --version             show version\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::string fontFile;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraCharMap " << ULTRACHARMAP_VERSION << "\n";
            return 0;
        }
        if (!a.empty() && a[0] == '-') {
            std::cerr << "Unknown option: " << a << "\n";
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
        fontFile = a;
    }

#ifdef __linux__
    if (!XInitThreads()) std::cerr << "warning: XInitThreads failed\n";
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    UltraCanvasApplication app;
    std::unique_ptr<CharMap::CharMapWindow> window;
    try {
        if (!app.Initialize("UltraCharMap")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraCharMap.png"));
        window = std::make_unique<CharMap::CharMapWindow>(app);
        if (!fontFile.empty()) window->SetStartFontFile(fontFile);
        if (!window->Create()) {
            std::cerr << "Failed to create the main window\n";
            return EXIT_FAILURE;
        }
        window->Show();
        app.Run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "Fatal: unknown exception\n";
        return EXIT_FAILURE;
    }
    window.reset();
    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
