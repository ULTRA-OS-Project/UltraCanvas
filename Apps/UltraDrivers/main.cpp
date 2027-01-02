// Apps/UltraDrivers/main.cpp
// Entry point: UltraDrivers - what this computer lacks to play videos, print
// and scan, and installing it.
//
//   UltraDrivers               the window, on the videos
//   UltraDrivers --videos      the same
//   UltraDrivers --sounds      on the sound files
//   UltraDrivers --devices     on the printers and scanners
//   UltraDrivers --drivers     on the list of all drivers
//   UltraDrivers --list        what was found, as text, without a window
//
// One copy per user (UltraCanvasSingleInstance): a later start brings the
// running one forward, on the page asked for.
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/UltraDriversWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"

#include <X11/Xlib.h>

#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRADRIVERS_VERSION
#error "ULTRADRIVERS_VERSION must come from Docs/UltraDrivers/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace {

void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}

void PrintUsage(const char* prog) {
    std::cout << "UltraDrivers - codecs for videos, drivers for printers and scanners.\n"
              << "Usage: " << prog << " [options]\n"
              << "  --videos       open on the kinds of video (the default)\n"
              << "  --sounds       open on the kinds of sound file\n"
              << "  --devices      open on the printers and scanners\n"
              << "  --drivers      open on the list of all drivers\n"
              << "  --list         print what was found and quit\n"
              << "  -h, --help     show this message\n"
              << "  -v, --version  show version\n";
}

void PrintList() {
    std::cout << "Videos\n";
    bool sounds = false;
    for (const MediaFormatSupport& format : CheckMediaFormats()) {
        if (format.sound && !sounds) std::cout << "Sound files\n";
        sounds = format.sound;
        std::cout << "  " << format.name << (format.files.empty() ? "" : " (" + format.files + ")") << ": "
                  << (format.missing.empty() ? "plays" : "missing");
        for (const MissingVideoDecoder& decoder : format.missing)
            std::cout << " [" << decoder.format << (decoder.broughtBy.empty() ? "" : " <- " + decoder.broughtBy) << "]";
        std::cout << "\n";
    }
    std::cout << "Printers and scanners\n";
    const UltraDrivers::Computer computer = UltraDrivers::ReadComputer();
    const std::vector<UltraDrivers::Device> devices = UltraDrivers::JudgeDevices(computer);
    for (const UltraDrivers::Device& device : devices) {
        std::cout << "  " << device.name << ": " << UltraDrivers::DescribeDevice(device);
        if (!device.driver.empty()) std::cout << " [" << device.driver << "]";
        for (const std::string& package : device.packages) std::cout << " <- " << package;
        std::cout << "\n";
    }
    if (devices.empty()) std::cout << "  none found\n";
    std::cout << "Drivers\n";
    for (const UltraDrivers::DriverSet& set : UltraDrivers::DriverSets()) {
        const auto state = computer.packages.find(set.package);
        std::cout << "  " << set.package << " (" << (set.maker.empty() ? "" : set.maker + ": ") << set.what << ")"
                  << (state != computer.packages.end() && state->second == UltraDrivers::PackageState::Installed
                          ? ": installed" : "")
                  << "\n";
    }
}

} // namespace

int main(int argc, char* argv[]) {
    std::string page;
    bool list = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraDrivers " << ULTRADRIVERS_VERSION << "\n";
            return EXIT_SUCCESS;
        }
        if (a == "--videos") page = UltraDrivers::kPageVideos;
        else if (a == "--sounds") page = UltraDrivers::kPageSounds;
        else if (a == "--devices") page = UltraDrivers::kPageDevices;
        else if (a == "--drivers") page = UltraDrivers::kPageDrivers;
        else if (a == "--list") list = true;
        else {
            std::cerr << "Unknown option: " << a << "\n";
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (list) {
        PrintList();
        return EXIT_SUCCESS;
    }

    if (!XInitThreads()) std::cerr << "warning: XInitThreads failed\n";
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);

    UltraCanvasApplication app;
    std::unique_ptr<UltraDrivers::UltraDriversWindow> window;
    // Declared after the window, so it stops listening before the window goes.
    UltraCanvasSingleInstance instance("org.ultraos.ultradrivers", "UltraDrivers");
    JSONValue request = JSONValue::MakeObject();
    if (!page.empty()) request.Set("page", JSONValue(page));
    const UltraCanvasSingleInstance::Start start = instance.Claim(request);
    if (start == UltraCanvasSingleInstance::Start::HandedOff) {
        std::cout << UltraCanvasSingleInstance::HandOffMessage(
                         "UltraDrivers", UltraCanvasSingleInstance::HandOffNote::BroughtForward)
                  << "\n";
        return EXIT_SUCCESS;
    }
    try {
        if (!app.Initialize("UltraDrivers")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraDrivers.png"));
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraDrivers");
        window = std::make_unique<UltraDrivers::UltraDriversWindow>();
        if (!window->Create(page)) {
            std::cerr << "Failed to create the main window\n";
            return EXIT_FAILURE;
        }
        window->Show();
        UltraDrivers::UltraDriversWindow* shown = window.get();
        instance.Listen([shown](const JSONValue& asked) { shown->Present(asked.GetString("page")); });
        app.Run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return EXIT_FAILURE;
    }
    instance.Close();
    window.reset();
    return EXIT_SUCCESS;
}
