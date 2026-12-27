// Apps/QRreader/main.cpp
// Entry point: QRreader - reads the QR code in a picture and opens its link.
//
//   QRreader                 the window, on its start page
//   QRreader <picture>       the window, on that picture and its codes
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/QRreaderWindow.h"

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
#include <vector>

#ifndef QRREADER_VERSION
#error "QRREADER_VERSION must come from Docs/QRreader/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace {

#ifdef __linux__
void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

void PrintUsage(const char* prog) {
    std::cout << "QRreader - reads the QR code in a picture and opens its link.\n"
              << "Usage: " << prog << " [options] [picture ...]\n"
              << "  -h, --help       show this message\n"
              << "  -v, --version    show version\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::vector<std::string> pictures;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "QRreader " << QRREADER_VERSION << "\n";
            return 0;
        }
        if (!a.empty() && a[0] == '-') {
            std::cerr << "Unknown option: " << a << "\n";
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
        pictures.push_back(a);
    }

#ifdef __linux__
    if (!XInitThreads()) std::cerr << "warning: XInitThreads failed\n";
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    UltraCanvasApplication app;
    std::unique_ptr<QRreader::QRreaderWindow> window;
    try {
        if (!app.Initialize("QRreader")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/QRreader.png"));
        window = std::make_unique<QRreader::QRreaderWindow>(app);
        if (!window->Create()) {
            std::cerr << "Failed to create the main window\n";
            return EXIT_FAILURE;
        }
        window->Show();
        window->OpenFiles(pictures);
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
