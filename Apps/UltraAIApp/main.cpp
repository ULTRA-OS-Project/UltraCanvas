// Apps/UltraAIApp/main.cpp
// Entry point for the UltraAI dashboard app: a grid of icon buttons,
// one per AI capability. Clicking an icon opens a modal dialog
// driven by the matching in-process mock adapter — no network or
// external models required.
// Version: 0.1.6 - Ultra AI Pool: sharing goes on where it was; --settings pool, pool-map
// Version: 0.1.5 - --settings colibri
// Version: 0.1.4 - --agents opens the Agents dialog at start
// Version: 0.1.3 - one UltraAI per user: a second start brings the running
//                  dashboard forward instead of opening another copy
// Version: 0.1.2
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "UltraAIDashboard.h"
#include "UltraAIEndpoints.h"
#include "UltraAIAppSettings.h"
#include "UltraAIPoolSharing.h"
#include "UltraAISettingsWindow.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMapView.h"
#include "UltraCanvasSingleInstance.h"
#ifdef ULTRAAI_HAS_ULTRAVAULT
#include <UltraVault/UltraVault.h>
#include <UltraVault/UltraVaultDeviceKeyVault.h>
#endif
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasUtils.h"

// ULTRAAI_APP_VERSION comes from the build alone: CMake reads the first line
// of Docs/UltraAI/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes
// it as a compile definition. No fallback here, so a build that lost it
// fails instead of reporting a wrong number.
#ifndef ULTRAAI_APP_VERSION
#error "ULTRAAI_APP_VERSION is not defined: build through CMake, which reads it from Docs/UltraAI/CHANGELOG.md"
#endif

#ifdef __linux__
#include <X11/Xlib.h>
#include <csignal>
#endif

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

using namespace UltraCanvas;
using namespace UltraAIApp;

namespace {

#ifdef __linux__
// The one call a signal handler may make: it sets a flag the main loop
// turns into RequestExit, so main returns and the destructors run in order.
void OnSignal(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}
#endif

void PrintUsage(const char* prog) {
    std::cout << "UltraAI — choose-a-service dashboard demo.\n"
              << "Usage: " << prog << " [options]\n"
              << "  -h, --help     show this message\n"
              << "  -v, --version  show version\n"
              << "  --settings [page]  open the settings window at start; page is one of\n"
              << "                 default-providers, local-models, topics, colibri, local-and-cloud,\n"
              << "                 endpoints, pool, pool-map\n"
              << "  --get-local-model  open the \"Get a local model\" dialog at start, as\n"
              << "                 Chat does when its model is not installed\n"
              << "  --agents       open the Agents dialog at start\n";
}

} // namespace

int main(int argc, char* argv[]) {
    // --settings [page]: the settings window opens with the dashboard, on
    // the page named - for a screenshot or a quick check of one page.
    bool openSettings = false;
    bool openGetModel = false;
    bool openAgents = false;
    UltraAIApp::UltraAISettingsWindow::Page settingsPage =
        UltraAIApp::UltraAISettingsWindow::Page::Default;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help")    { PrintUsage(argv[0]); return 0; }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraAI app " << ULTRAAI_APP_VERSION << "\n"; return 0;
        }
        if (a == "--get-local-model") openGetModel = true;
        if (a == "--agents") openAgents = true;
        if (a == "--settings") {
            openSettings = true;
            const std::string page = i + 1 < argc ? argv[i + 1] : "";
            using Page = UltraAIApp::UltraAISettingsWindow::Page;
            if (page == "default-providers") { settingsPage = Page::DefaultProviders; ++i; }
            else if (page == "local-models") { settingsPage = Page::LocalModels; ++i; }
            else if (page == "topics") { settingsPage = Page::Topics; ++i; }
            else if (page == "colibri") { settingsPage = Page::Colibri; ++i; }
            else if (page == "local-and-cloud") { settingsPage = Page::LocalAndCloud; ++i; }
            else if (page == "pool") { settingsPage = Page::PoolShare; ++i; }
            else if (page == "pool-map") { settingsPage = Page::PoolMap; ++i; }
            else if (page == "endpoints") { settingsPage = Page::Endpoints; ++i; }
        }
    }

#ifdef __linux__
    if (!XInitThreads()) {
        std::cerr << "warning: XInitThreads failed\n";
    }
    std::signal(SIGINT,  OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    // One UltraAI per user: a second start brings the running dashboard
    // forward and quits. Decided after the command line (--help/--version
    // never claim) and before anything is opened.
    UltraCanvasSingleInstance instance("org.ultraos.ultraai", "UltraAI");
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;

    UltraCanvasApplication app;

    try {
        if (!app.Initialize("UltraAI")) {
            std::cerr << "Failed to initialize UltraCanvas application\n";
            return EXIT_FAILURE;
        }
        // Another copy holds the lock but did not answer: say so, quit.
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraAI");
        // One icon, everywhere the app is drawn: the window and the taskbar
        // entry that follows it read this file; the .ico embedded in the
        // Windows binary and the desktop entry's theme icon are the same
        // media/appicon/UltraAI.{png,svg} (see CMakeLists.txt).
        app.SetDefaultWindowIcon(
            NormalizePath(GetResourcesDir() + "media/appicon/UltraAI.png"));

        UltraCanvasDialogManager::SetUseNativeDialogs(false);

#ifdef ULTRAAI_HAS_ULTRAVAULT
        // Open the credential vault for the session. ULTRAVAULT_FILE /
        // ULTRAVAULT_PASSPHRASE still win when both are set; otherwise persist
        // to an encrypted vault file in the app config dir, unlocked without a
        // prompt by a random device key beside it — so API keys entered in the
        // Settings dialog survive a restart. A bare Initialize() with no env
        // config falls back to an in-memory store that is wiped on exit, which
        // is why a key set one session failed with "no api key passed in" the
        // next. DeviceKeyVault::TryAutoUnlock opens the same global UltraVault
        // the Settings dialog and the adapters Put/Get against.
        const char* vaultFile = std::getenv("ULTRAVAULT_FILE");
        const char* vaultPass = std::getenv("ULTRAVAULT_PASSPHRASE");
        if (vaultFile && *vaultFile && vaultPass && *vaultPass) {
            UltraVault::Initialize();
        } else {
            UltraVault::DeviceKeyVault vault(
                UltraAIApp::EndpointStore::ConfigDir(),
                UltraVault::DeviceKeyVaultProfile{"credentials.vault",
                                                  "ai.endpoint."});
            if (!vault.TryAutoUnlock()) {
                std::cerr << "UltraVault: could not open the persistent "
                             "credential vault ("
                          << UltraVault::DeviceKeyVault::DescribeUnlockStatus(
                                 vault.GetLastUnlockStatus())
                          << "); API keys will not persist this session\n";
                UltraVault::Initialize();   // session-only in-memory fallback
            }
        }
#endif

        // Load the configured endpoints (endpoints.json). A missing file is
        // fine — the Settings dialog starts empty and writes it on first save.
        UltraAIApp::EndpointStore::Instance().Load();

        // The routing settings (config.ini): local AI is the default, and
        // cloud fallback stays off unless the user turned it on. Applied
        // before any service dialog can resolve "(default route)".
        UltraAIApp::UltraAIAppSettings::Instance().Load();
        UltraAIApp::UltraAIAppSettings::Instance().Apply();

        // Ultra AI Pool: a computer that shared when UltraAI was closed goes
        // on. The map's tiles are asked for under this program's name.
        MapTiles::SetUserAgent("UltraAI/" ULTRAAI_APP_VERSION " (ULTRA OS)");
        UltraAIApp::UltraAIPoolSharing::Instance().Load();
        UltraAIApp::UltraAIPoolSharing::Instance().Resume();

        UltraAIDashboard dashboard(app);
        if (!dashboard.Create()) {
            std::cerr << "Failed to create dashboard window\n";
            return EXIT_FAILURE;
        }
        dashboard.Show();
        if (openSettings) dashboard.OpenSettingsDialog(settingsPage);
        if (openGetModel) dashboard.OpenLocalModelDialog();
        if (openAgents) dashboard.OpenAgentDialog();
        instance.ListenRaise();   // a later start brings the dashboard forward

        app.Run();
        instance.Close();         // no request reaches the window once it starts to go
        UltraAIApp::UltraAISettingsWindow::Shutdown();
        UltraAIApp::UltraAIPoolSharing::Instance().Shutdown();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "Fatal: unknown exception\n";
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
