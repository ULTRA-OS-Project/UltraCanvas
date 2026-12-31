// Apps/UltraDBAdmin/main.cpp
// UltraDBAdmin - browse and query the databases UltraDatabase reaches, SQLite
// files, PostgreSQL and MySQL / MariaDB servers - directly or through an SSH
// tunnel - in the spirit of phpMyAdmin
// (Docs/Research/UltraDBAdminDesignProposal.md). This is the application:
// the single-instance claim, the window, the event loop. The window is
// ui/DbAdminWindow; what needs no window is in engine/.
//
// One window per user: a second start brings the running one forward and
// quits (UltraCanvasSingleInstance.h).
//
// Built for the browser (Emscripten, ULTRADBADMIN_WEB) the same window is a
// page: it reaches its databases through the relay the page came from
// (web/DbAdminRelayWeb.h) and asks for the user's token first; no file, no
// server and no password of its own.
// Version: 0.4.1 - the scrollbars the person chose (TakeHostShape)
// Version: 0.4.0 - the texts in the person's language (Tr / TrF / TrN): the usage and an unknown option,
//                  the catalogues read for them before the application starts
// Version: 0.3.0 - the theme under the Own policy with AppTheme as the provider: the host's fonts
// Version: 0.3.0 - relay connections (UltraDatabaseRelayUltraNet.h); the browser build
// Version: 0.2.0 - SSH tunnels through UltraNet (UltraDatabaseSshTunnel.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/DbAdminTheme.h"
#include "ui/DbAdminWindow.h"

#include "engine/DbAdminPaths.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasSystemLanguage.h"
#include "UltraCanvasUtils.h"
#include <UltraLocalisation/UltraLocalisation.h>
#if defined(ULTRADBADMIN_WEB)
#include "web/DbAdminRelayWeb.h"
#ifdef ULTRACANVAS_HAS_VECTOR_PLUGIN
#include "UltraCanvasVectorFormatsPlugin.h"
#endif
#else
#include <UltraDatabase/UltraDatabaseRelayUltraNet.h>
#include <UltraDatabase/UltraDatabaseSshTunnel.h>
#endif

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>

#ifdef __linux__
#include <X11/Xlib.h>
#endif

// ULTRADBADMIN_VERSION comes from the build alone: CMake reads the first line
// of Docs/UltraDBAdmin/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and
// passes it as a compile definition. No fallback here, so a build that lost
// it fails instead of reporting a wrong number.
#ifndef ULTRADBADMIN_VERSION
#error "ULTRADBADMIN_VERSION is not defined: build through CMake, which reads it from Docs/UltraDBAdmin/CHANGELOG.md"
#endif

using namespace UltraCanvas;

#if !defined(ULTRADBADMIN_WEB)
namespace {

// Ctrl-C and SIGTERM: one flag store, nothing else - a handler may not log,
// lock or exit. The next loop iteration ends the loop on the main thread, and
// the window's destructor stops its threads before any static destructor runs.
void SignalHandler(int) { UltraCanvasApplicationBase::RequestExitFromSignal(); }

// The terminal's texts in the person's language: --help and an unknown
// option end before the application starts, which is where the catalogues
// are read otherwise (UltraCanvasApplicationBase::Initialize), so they are
// read here the same way.
void LoadTerminalLanguage() {
    static bool loaded = false;
    if (loaded) return;
    loaded = true;
    const std::filesystem::path settings = UltraCanvasSettingsFolder();
    UltraLocalisation::SetFolders(NormalizePath(GetResourcesDir() + "media/locale/"),
                                  settings.empty() ? std::string() : PathToUtf8(settings));
    UltraLocalisation::Initialize("UltraDBAdmin", SystemLanguageTags());
}

// An option and what it does, the description in a column of its own
// whatever length the option's text has in the language.
std::string OptionLine(const std::string& option, const std::string& what) {
    constexpr size_t kColumn = 16;
    size_t width = 0;
    for (const unsigned char c : option) width += (c & 0xC0) != 0x80;   // characters, not bytes
    return "  " + option + std::string(width < kColumn ? kColumn - width : 1, ' ') + what + "\n";
}

void PrintUsage(const char* programName) {
    LoadTerminalLanguage();
    const std::string text =
        Tr("UltraDBAdmin - browse and query SQLite files, PostgreSQL and MySQL / MariaDB servers") + "\n" +
        Tr("Powered by the UltraCanvas framework") + "\n\n" +
        TrF("Usage: {0} [options]", programName) + "\n\n" +
        OptionLine(Tr("(no options)"), Tr("Open the UltraDBAdmin window")) +
        OptionLine("-v, --version", Tr("Show version information")) +
        OptionLine("-h, --help", Tr("Show this message")) + "\n" +
        TrF("Connections are kept in {0}\n(connections.json, no passwords; those are in vault/, encrypted).",
            UltraDBAdmin::DataDirectory()) +
        "\n";
    std::fputs(text.c_str(), stdout);
}

} // namespace
#endif

#if defined(ULTRADBADMIN_WEB)
int main(int, char*[]) {
    // Static lifetimes: in the browser Run() hands the loop to the page and
    // never returns, and the window must outlive main().
    static UltraCanvasApplication app;
    if (!app.Initialize("UltraDBAdmin")) {
        debugOutput << "Failed to initialize the UltraCanvas application" << std::endl;
        return EXIT_FAILURE;
    }
    // The icons are SVG, which the browser's libvips cannot read: the Vector
    // plugin reads them.
#ifdef ULTRACANVAS_HAS_VECTOR_PLUGIN
    RegisterVectorFormatsPlugin();
#endif
    // The app's own theme under the policy: its colours, light or dark as
    // the host asks, the host's fonts, again on every change of the desktop.
    app.SetThemePolicy(ThemePolicy::Own);
    app.SetThemeProvider([](const HostAppearance& host) {
        UltraCanvasTheme theme = UltraDBAdmin::AppTheme(host.dark);
        theme.TakeHostFonts(host);
        theme.TakeHostShape(host);
        return theme;
    });
    UltraCanvasUIElement::SetFollowThemeByDefault(true);   // an Own policy leaves it to the app
    UltraDBAdmin::UseBrowserRelay();
    static UltraDBAdmin::DbAdminWindow window;
    if (!window.Initialize(std::string())) {   // nothing kept: the relay is the list
        debugOutput << "Failed to create the UltraDBAdmin window" << std::endl;
        return EXIT_FAILURE;
    }
    window.Show();
    app.Run();
    return EXIT_SUCCESS;
}
#else
int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "-h") || !std::strcmp(argv[i], "--help")) {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        }
        if (!std::strcmp(argv[i], "-v") || !std::strcmp(argv[i], "--version")) {
            std::printf("UltraDBAdmin %s\n", ULTRADBADMIN_VERSION);
            return EXIT_SUCCESS;
        }
        LoadTerminalLanguage();
        std::fprintf(stderr, "%s\n\n", TrF("Unknown option: {0}", argv[i]).c_str());
        PrintUsage(argv[0]);
        return EXIT_FAILURE;
    }

    UltraCanvasSingleInstance instance("org.ultraos.ultradbadmin", "UltraDBAdmin");
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;   // the running copy came forward

    UltraCanvasApplication app;

#ifdef __linux__
    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);
    // The window's queries and the SQL console run on threads of their own.
    if (!XInitThreads()) {
        debugOutput << "Warning: X11 threading initialization failed" << std::endl;
    }
#endif

    try {
        if (!app.Initialize("UltraDBAdmin")) {
            debugOutput << "Failed to initialize the UltraCanvas application" << std::endl;
            return EXIT_FAILURE;
        }
        if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
            return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraDBAdmin");
        // One icon, everywhere the app is drawn: the window and its taskbar
        // entry read this file; the .ico embedded in the Windows binary and
        // the desktop entry's theme icon are rendered from the same
        // media/appicon/UltraDBAdmin.svg (see CMakeLists.txt).
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraDBAdmin.png"));
        UltraCanvasDialogManager::SetUseNativeDialogs(true);
        // Before the window: its elements are styled from the theme as they
        // are made, and follow it. The app's own theme under the policy: its
        // colours, light or dark as the host asks (the desktop, Appearance.conf,
        // the app's own look), the host's fonts, again on every change.
        app.SetThemePolicy(ThemePolicy::Own);
        app.SetThemeProvider([](const HostAppearance& host) {
            UltraCanvasTheme theme = UltraDBAdmin::AppTheme(host.dark);
            theme.TakeHostFonts(host);
            theme.TakeHostShape(host);
            return theme;
        });
        UltraCanvasUIElement::SetFollowThemeByDefault(true);   // an Own policy leaves it to the app
        // A connection behind a bastion reaches its server through UltraNet's
        // SSH plug-in, and a relay's connections through its WebSocket.
        UltraDb_UseUltraNetSshTunnels();
        UltraDb_UseUltraNetRelay();

        UltraDBAdmin::DbAdminWindow window;
        if (!window.Initialize(UltraDBAdmin::DataDirectory())) {
            debugOutput << "Failed to create the UltraDBAdmin window" << std::endl;
            return EXIT_FAILURE;
        }
        window.Show();
        instance.ListenRaise();   // a later start brings this window forward
        app.Run();
        instance.Close();         // no request reaches the window once it starts to go
    } catch (const std::exception& e) {
        debugOutput << "Unhandled exception: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
#endif
