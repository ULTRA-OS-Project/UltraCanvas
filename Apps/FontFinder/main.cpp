// Apps/FontFinder/main.cpp
// Entry point: FontFinder - openly licensed fonts not yet on this computer,
// from our own signed font mirror, tried and installed for the user.
//
//   FontFinder                          the window
//   FontFinder --mirror <URL or folder> a mirror tried before the built-in
//                                       servers (repeatable): a test mirror
//                                       the builder (Server/FontMirror) wrote
//   FontFinder --trust-key <hex>        a public key the font list may also be
//                                       signed with (repeatable)
//
// One copy per user (UltraCanvasSingleInstance): a later start brings the
// running one forward.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/FontFinderWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasSingleInstance.h"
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

#ifndef FONTFINDER_VERSION
#error "FONTFINDER_VERSION must come from Docs/FontFinder/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace {

#ifdef __linux__
void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

void PrintUsage(const char* prog) {
    std::cout << "FontFinder - openly licensed fonts, tried and installed for you.\n"
              << "Usage: " << prog << " [options]\n"
              << "  --mirror <URL or folder>  try this font mirror first (repeatable)\n"
              << "  --trust-key <hex>         also accept a font list signed with this key (repeatable)\n"
              << "  -h, --help                show this message\n"
              << "  -v, --version             show version\n";
}

} // namespace

int main(int argc, char* argv[]) {
    FontFinder::StartOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "FontFinder " << FONTFINDER_VERSION << "\n";
            return 0;
        }
        if ((a == "--mirror" || a == "--trust-key") && i + 1 < argc) {
            const std::string value = argv[++i];
            if (a == "--mirror") {
                options.mirrors.push_back(value);
            } else {
                std::vector<uint8_t> key;
                if (!FontFinder::ParsePublicKeyHex(value, key)) {
                    std::cerr << "--trust-key needs a public key of 64 hex digits\n";
                    return EXIT_FAILURE;
                }
                options.extraKeys.push_back(key);
            }
            continue;
        }
        std::cerr << "Unknown option: " << a << "\n";
        PrintUsage(argv[0]);
        return EXIT_FAILURE;
    }

#ifdef __linux__
    if (!XInitThreads()) std::cerr << "warning: XInitThreads failed\n";
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    UltraCanvasApplication app;
    std::unique_ptr<FontFinder::FontFinderWindow> window;
    // Declared after the window, so it stops listening before the window goes.
    UltraCanvasSingleInstance instance("org.ultraos.fontfinder", "FontFinder");
    const UltraCanvasSingleInstance::Start start = instance.Claim(JSONValue::MakeObject());
    if (start == UltraCanvasSingleInstance::Start::HandedOff) {
        std::cout << UltraCanvasSingleInstance::HandOffMessage(
                         "FontFinder", UltraCanvasSingleInstance::HandOffNote::BroughtForward)
                  << "\n";
        return EXIT_SUCCESS;
    }
    try {
        if (!app.Initialize("FontFinder")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/FontFinder.png"));
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "FontFinder");
        window = std::make_unique<FontFinder::FontFinderWindow>(app, std::move(options));
        if (!window->Create()) {
            std::cerr << "Failed to create the main window\n";
            return EXIT_FAILURE;
        }
        window->Show();
        FontFinder::FontFinderWindow* shown = window.get();
        instance.Listen([shown](const JSONValue&) { shown->Present(); });
        app.Run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "Fatal: unknown exception\n";
        return EXIT_FAILURE;
    }
    instance.Close();
    window.reset();
    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
