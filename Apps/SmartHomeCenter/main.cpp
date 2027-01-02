// Apps/SmartHomeCenter/main.cpp
// SmartHome Center - the home control window on the SmartHome module.
//
// Every built-in radio the build carries is offered to the module; when none
// can start (no stick, no gateway - or, today, none compiled in), the window
// opens the simulated demo home instead and says so. --demo asks for the
// demo home outright.
//
// Two ways in. With an action (--list, --set, --scene, --history, --log) it
// starts the home, does that and exits - usable over ssh, scriptable, and
// checked in CI by SmartHomeCenterCliTest through the same functions
// (ui/SmartHomeCenterCli.h). Otherwise it opens the window. One window per
// user: a second start brings the first one forward.
// Author: UltraCanvas Framework / ULTRA OS

#include "ui/SmartHomeCenterCli.h"
#include "ui/SmartHomeCenterDemo.h"
#include "ui/SmartHomeCenterModel.h"
#include "ui/SmartHomeCenterPaths.h"
#include "ui/SmartHomeCenterWindow.h"

#include "UltraCanvasSmartHome.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasSystemLanguage.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <clocale>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <system_error>
#include <string>
#include <vector>

#ifdef __linux__
#include <X11/Xlib.h>
#endif

#ifndef SMARTHOMECENTER_VERSION
#error "SMARTHOMECENTER_VERSION is not defined: build through CMake, which reads it from Docs/SmartHomeCenter/CHANGELOG.md"
#endif

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace {

void SignalHandler(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}

// The terminal's texts in the person's language. The actions, --help and a
// wrong option end before the application starts, which is where the
// catalogues are read otherwise (UltraCanvasApplicationBase::Initialize), so
// they are read here the same way.
void LoadTerminalLanguage() {
    const std::filesystem::path settings = UltraCanvasSettingsFolder();
    UltraLocalisation::SetFolders(NormalizePath(GetResourcesDir() + "media/locale/"),
                                  settings.empty() ? std::string() : PathToUtf8(settings));
    UltraLocalisation::Initialize("SmartHomeCenter", SystemLanguageTags());
}

void PrintUsage(const char* programName) {
    // One text, so a translation can reflow it; {0} is the program as it was started.
    std::fputs(UltraCanvas::TrF(
        "SmartHome Center - control the lights, heating, locks and blinds of your home\n"
        "Powered by the UltraCanvas framework (SmartHome module)\n"
        "\n"
        "Usage: {0} [options]\n"
        "\n"
        "  (no options)        Open the SmartHome Center window\n"
        "  --demo              Use the simulated demo home even if a radio is available\n"
        "\n"
        "Actions (no window; each starts the home, does one thing and exits):\n"
        "  --list [--csv]      Print the home room by room\n"
        "  --set <device> <attribute>=<value>\n"
        "                      Set a device, by name or id. Attributes: on, brightness (0-100),\n"
        "                      colorTemp (K), target (°C), mode (heat/cool/auto/off),\n"
        "                      locked, position (0-100)\n"
        "  --scene <name|id>   Run a scene\n"
        "  --history <device> [--since 24h] [--csv]\n"
        "                      Print a device's recorded readings\n"
        "  --log [--since 1h]  Print the event log\n"
        "\n"
        "Window options:\n"
        "  --page <name>       Open on a page: home, rooms, devices, scenes, energy, network, activity,\n"
        "                      settings, or device (the one --select names)\n"
        "  --first-run         Open on the getting-started guide, as on the very first start\n"
        "  --select <device>   Open with a device selected, by its name\n"
        "  --trigger <device>  Demo home: set a sensor off as the window opens\n"
        "                      (\"Under-sink leak sensor\", \"Hallway motion\", ...)\n"
        "  -v, --version       Show version information\n"
        "  -h, --help          Show this message",
        programName).c_str(), stdout);
    std::fputs("\n", stdout);
}

bool ParsePage(const std::string& text, SmartHomeCenter::Page& page) {
    using SmartHomeCenter::Page;
    if (text == "home") page = Page::Home;
    else if (text == "rooms") page = Page::Rooms;
    else if (text == "devices") page = Page::Devices;
    else if (text == "scenes") page = Page::Scenes;
    else if (text == "energy") page = Page::Energy;
    else if (text == "network") page = Page::Network;
    else if (text == "activity") page = Page::Activity;
    else if (text == "settings") page = Page::Settings;
    else if (text == "device") page = Page::Device;   // with --select
    else return false;
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    enum class Action { Window, List, Set, Scene, History, Log };
    Action action = Action::Window;
    bool demo = false;
    bool csv = false;
    std::string since;
    std::vector<std::string> actionArgs;   // the device, the assignment, the scene
    SmartHomeCenter::Page page = SmartHomeCenter::Page::Home;
    std::string select;
    std::vector<std::string> triggers;
    bool forceFirstRun = false;

    if (argc > 1) LoadTerminalLanguage();
    auto takeAction = [&](Action a, int args, int& i, const std::string& what) {
        if (action != Action::Window) {
            std::fprintf(stderr, "%s\n", UltraCanvas::Tr("Give one action at a time").c_str());
            return false;
        }
        if (i + args >= argc) {
            std::fprintf(stderr, "%s\n", what.c_str());
            return false;
        }
        action = a;
        for (int k = 0; k < args; ++k) actionArgs.push_back(argv[++i]);
        return true;
    };

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        } else if (arg == "--version" || arg == "-v") {
            std::printf("SmartHome Center %s\nUltraCanvas Framework %s\n",
                        SMARTHOMECENTER_VERSION, UltraCanvas::versionString);
            return EXIT_SUCCESS;
        } else if (arg == "--list") {
            if (!takeAction(Action::List, 0, i, "")) return EXIT_FAILURE;
        } else if (arg == "--set") {
            if (!takeAction(Action::Set, 2, i, UltraCanvas::Tr("--set needs a device and <attribute>=<value>"))) return EXIT_FAILURE;
        } else if (arg == "--scene") {
            if (!takeAction(Action::Scene, 1, i, UltraCanvas::Tr("--scene needs a scene name or id"))) return EXIT_FAILURE;
        } else if (arg == "--history") {
            if (!takeAction(Action::History, 1, i, UltraCanvas::Tr("--history needs a device"))) return EXIT_FAILURE;
        } else if (arg == "--log") {
            if (!takeAction(Action::Log, 0, i, "")) return EXIT_FAILURE;
        } else if (arg == "--csv") {
            csv = true;
        } else if (arg == "--since") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s\n", UltraCanvas::Tr("--since needs a duration, such as 30m, 24h or 7d").c_str());
                return EXIT_FAILURE;
            }
            since = argv[++i];
        } else if (arg == "--demo") {
            demo = true;
        } else if (arg == "--first-run") {
            forceFirstRun = true;
        } else if (arg == "--page") {
            if (i + 1 >= argc || !ParsePage(argv[++i], page)) {
                std::fprintf(stderr, "%s\n", UltraCanvas::Tr("--page needs one of: home, rooms, devices, scenes, energy, network, activity, settings, device").c_str());
                return EXIT_FAILURE;
            }
        } else if (arg == "--select") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s\n", UltraCanvas::Tr("--select needs a device name").c_str());
                return EXIT_FAILURE;
            }
            select = argv[++i];
        } else if (arg == "--trigger") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s\n", UltraCanvas::Tr("--trigger needs a device name").c_str());
                return EXIT_FAILURE;
            }
            triggers.push_back(argv[++i]);
        } else {
            std::fprintf(stderr, "%s\n", UltraCanvas::TrF("Unknown argument: {0}\nUse --help for usage.", arg).c_str());
            return EXIT_FAILURE;
        }
    }

    if (action != Action::Window) {
        int64_t sinceSeconds = action == Action::History ? 86400 : 3600;
        if (!since.empty() && !SmartHomeCenter::ParseDuration(since, sinceSeconds)) {
            std::fprintf(stderr, "%s\n", UltraCanvas::Tr("--since needs a duration, such as 30m, 24h or 7d").c_str());
            return EXIT_FAILURE;
        }
        // 19,4 °C where the person writes it so; --csv is for a program.
        if (!csv) std::setlocale(LC_NUMERIC, "");
        const bool simulated = SmartHomeCenter::StartHome(demo);
        std::string storeError;
        // The list needs no store; the others read or write the home's own.
        if (action != Action::List && !SmartHomeCenter::OpenHome(simulated, "", &storeError))
            std::fprintf(stderr, "%s\n", UltraCanvas::TrF("SmartHome store not opened: {0}", storeError).c_str());
        if (simulated) std::fprintf(stderr, "%s\n", UltraCanvas::Tr("Demo home - simulated devices, no radio").c_str());
        SmartHomeCenter::CliResult result;
        switch (action) {
            case Action::List:
                // --csv is for a program: the same types and states in every language.
                if (csv) UltraLocalisation::SetLanguage("en");
                else if (simulated) SmartHomeCenter::LocaliseDemoHome();   // the others do it with the store
                result = SmartHomeCenter::ListHome(csv);
                break;
            case Action::Set: result = SmartHomeCenter::SetAttribute(actionArgs[0], actionArgs[1]); break;
            case Action::Scene: result = SmartHomeCenter::RunScene(actionArgs[0]); break;
            case Action::History: result = SmartHomeCenter::ShowHistory(actionArgs[0], sinceSeconds, csv); break;
            case Action::Log: result = SmartHomeCenter::ShowLog(sinceSeconds); break;
            case Action::Window: break;
        }
        std::fputs(result.out.c_str(), stdout);
        std::fputs(result.err.c_str(), stderr);
        SmartHomeAPI::Instance().Shutdown();
        return result.exitCode;
    }

    // Only the window claims the one copy per user: it owns the radios.
    UltraCanvasSingleInstance instance("org.ultraos.smarthomecenter", "SmartHomeCenter");
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;

    UltraCanvasApplication app;

#ifdef __linux__
    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);
    if (!XInitThreads()) {
        debugOutput << "Warning: X11 threading initialization failed" << std::endl;
    }
#endif

    int exitCode = EXIT_SUCCESS;
    try {
        if (!app.Initialize("SmartHomeCenter")) {
            debugOutput << "Failed to initialize the UltraCanvas application" << std::endl;
            return EXIT_FAILURE;
        }
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "SmartHome Center");
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/SmartHomeCenter.png"));
        UltraCanvasDialogManager::SetUseNativeDialogs(true);

        const bool simulated = SmartHomeCenter::StartHome(demo);
        // A home whose data file does not exist yet is new: the window opens
        // on the getting-started guide.
        const std::string storeFile = SmartHomeCenter::DefaultStorePath(simulated);
        std::error_code ec;
        const bool firstRun = forceFirstRun ||
                              (!storeFile.empty() && !std::filesystem::exists(PathFromUtf8(storeFile), ec));
        // The home's own database: rooms, scenes, automations, names, the
        // log and the history. Without one the window still works; it just
        // forgets on exit, and says so in the log.
        std::string storeError;
        if (!SmartHomeCenter::OpenHome(simulated, "", &storeError))
            debugOutput << "SmartHome store not opened: " << storeError << std::endl;
        {
            SmartHomeCenter::SmartHomeCenterWindow window;
            if (!window.Initialize(simulated, firstRun)) {
                debugOutput << "Failed to create the SmartHome Center window" << std::endl;
                exitCode = EXIT_FAILURE;
            } else {
                if (!firstRun) window.ShowPage(page == SmartHomeCenter::Page::Device ? SmartHomeCenter::Page::Home : page);
                if (!select.empty()) {
                    const std::string id = window.FindDeviceByName(select);
                    if (!id.empty()) {
                        window.SelectDevice(id);
                        if (page == SmartHomeCenter::Page::Device && !firstRun) window.OpenDevice(id);
                    }
                }
                // Through the API like any command; only the demo home's
                // devices answer these.
                for (const std::string& name : triggers) {
                    const std::string id = window.FindDeviceByName(name);
                    if (simulated && !id.empty()) SmartHomeAPI::Instance().SendCommand({id, "simulateTrigger", {}});
                }
                window.Show();
                instance.ListenRaise();
                app.Run();
                instance.Close();
            }
        }
    } catch (const std::exception& e) {
        debugOutput << "Unhandled exception: " << e.what() << std::endl;
        exitCode = EXIT_FAILURE;
    }
    // After the window, whose destructor unhooks its callbacks.
    SmartHomeAPI::Instance().Shutdown();
    return exitCode;
}
