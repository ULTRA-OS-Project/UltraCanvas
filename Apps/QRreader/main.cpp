// Apps/QRreader/main.cpp
// Entry point: QRreader - reads the QR code in a picture and opens its link.
//
//   QRreader                 the window, on its start page
//   QRreader <picture>       the window, on that picture and its codes
//   QRreader --phone         the phone's pages, in a window of a phone's shape
//
// On Android the same code is libQRreader.so, whose ultracanvas_app_main()
// the framework's android_main() calls, and on iOS an app bundle whose
// main() does. A phone's pictures come from the camera, from its gallery and
// from other apps. Packaging: Apps/QRreader/android/README.md,
// Apps/QRreader/ios/README.md.
// Version: 0.2.0 - Android and iOS; --phone
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/QRreaderWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"

#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
#define QRREADER_MOBILE 1
#endif

#if defined(__linux__) && !defined(__ANDROID__)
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

#if defined(__linux__) && !defined(__ANDROID__)
void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

void PrintUsage(const char* prog) {
    std::cout << "QRreader - reads the QR code in a picture and opens its link.\n"
              << "Usage: " << prog << " [options] [picture ...]\n"
              << "  --phone          the pages a phone shows, in a window of its shape\n"
              << "  -h, --help       show this message\n"
              << "  -v, --version    show version\n";
}

} // namespace

#if defined(QRREADER_MOBILE)
extern "C" int ultracanvas_app_main(int argc, char** argv) {
#else
int main(int argc, char* argv[]) {
#endif
    std::vector<std::string> pictures;
#if defined(QRREADER_MOBILE)
    // A phone starts it with no command line; `xcrun simctl launch` can give
    // the iOS simulator's one (ios/README.md). Xcode adds options of its own,
    // with values, so only a whole path counts.
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i] ? argv[i] : "";
        if (!a.empty() && a[0] == '/') pictures.push_back(a);
    }
    const QRreader::QRreaderForm form = QRreader::QRreaderForm::Phone;
#else
    QRreader::QRreaderForm form = QRreader::QRreaderForm::Desktop;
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
        if (a == "--phone") {
            form = QRreader::QRreaderForm::Phone;
            continue;
        }
        if (!a.empty() && a[0] == '-') {
            std::cerr << "Unknown option: " << a << "\n";
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
        pictures.push_back(a);
    }
#endif

#if defined(__linux__) && !defined(__ANDROID__)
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
        window = std::make_unique<QRreader::QRreaderWindow>(app, form);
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
