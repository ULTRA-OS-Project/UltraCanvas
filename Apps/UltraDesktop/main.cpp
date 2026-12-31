// Apps/UltraDesktop/main.cpp
// UltraDesktop - the ULTRA OS desktop: the taskbar with the running
// applications, the desktop organiser with the virtual desktops, the
// Sticker board, the notes, the clipboard and the screenshot, and the info panel with
// the devices and services - on one screen-sized window under everything
// else, built from UltraCanvas elements on the UltraCanvasDesktopShell
// module.
//
// Without arguments it opens the desktop. The headless modes print what the
// module sees and exit, which is what makes the module checkable over ssh:
// --windows lists the open windows, --apps the installed applications,
// --devices the device activity, --screenshot takes one.
//
// On Windows it can also take the place of the Windows desktop for this
// user: --use-as-desktop makes the sign-in start it (with --session) beside
// Explorer, whose taskbar hides; --use-instead-of-explorer makes it the
// session's shell from the next sign-in (with --shell, through
// UltraCanvasShellGuard, which brings Explorer back should it fail);
// --restore-desktop undoes either - the way back the installer's
// uninstaller and a stuck user (Ctrl+Shift+Esc, Run new task) take.
// Version: 0.5.0 - --set-layout: the layout kept in the settings without opening the desktop -
//                  what the Windows installer's choice of one runs
// Version: 0.4.0 - --command: a second start asks the running desktop for the
//                  applications, the clipboard panel, a snip, the lock ... - what a
//                  Wayland compositor's key bindings run, where no client may take a key
// Version: 0.3.1 - --use-instead-of-explorer is Windows 11's: on Windows 10 it prints why not
// Version: 0.3.0 - one desktop per user (UltraCanvasSingleInstance): a second start - the
//                  sign-in's and one from a menu - quits, and a newer build takes over
//                  from an older one; two desktops on one screen took turns in front
// Version: 0.2.0 - --use-instead-of-explorer, --shell
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "ui/UltraDesktopSettings.h"
#include "ui/UltraDesktopWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#ifdef __linux__
#include <X11/Xlib.h>
#endif

// ULTRADESKTOP_VERSION comes from the build alone: CMake reads the first line
// of Docs/UltraDesktop/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and
// passes it as a compile definition. No fallback, so a build that lost it
// fails instead of reporting a wrong number.
#ifndef ULTRADESKTOP_VERSION
#error "ULTRADESKTOP_VERSION is not defined: build through CMake, which reads it from Docs/UltraDesktop/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace {

const char* const kInstanceId = "org.ultraos.ultradesktop";

void SignalHandler(int) {
    UltraCanvasApplicationBase::RequestExitFromSignal();
}

void PrintUsage(const char* programName) {
    std::printf(
        "UltraDesktop - the ULTRA OS desktop\n"
        "Powered by the UltraCanvas framework (UltraCanvasDesktopShell)\n"
        "\n"
        "Usage: %s [options]\n"
        "\n"
        "  (no options)        Open the desktop\n"
        "  --edge <where>      Put the taskbar on the left (default), top, bottom or\n"
        "                      right for this run, without changing the settings file\n"
        "  --set-layout <name> Keep this layout in the settings and exit; a running desktop\n"
        "                      changes to it: bars (taskbar and toolbar, the default),\n"
        "                      dock (top strip and dock) or panel (one panel with labels)\n"
        "  --settings <file>   Use this settings file instead of the default\n"
        "  --windows           Print the open windows and exit\n"
        "  --apps              Print the installed applications and exit\n"
        "  --devices           Print the device activity and exit\n"
        "  --screenshot [file] Capture the screen to file (default: the Pictures folder)\n"
        "  --use-as-desktop    Windows: start UltraDesktop at sign-in in place of the\n"
        "                      Windows desktop (Explorer's taskbar hides), then open it\n"
        "  --use-instead-of-explorer\n"
        "                      Windows 11: from the next sign-in UltraDesktop is the\n"
        "                      desktop and Explorer does not start (it comes back by\n"
        "                      itself should UltraDesktop fail), then exit\n"
        "  --restore-desktop   Windows: back to the Windows desktop - no start at\n"
        "                      sign-in, the taskbar as it was - and exit\n"
        "  --command <name>    Ask the running desktop for one thing and exit:\n"
        "                      applications, clipboard, snip, lock, tasks or settings\n"
        "                      (for a compositor's key bindings)\n"
        "  --session           Started by the sign-in: close when switched back\n"
        "  --shell             Started as the session's shell: as --session, and host\n"
        "                      the notification area's icons\n"
        "  -v, --version       Show version information\n"
        "  -h, --help          Show this message\n",
        programName);
}

int PrintWindows() {
    if (!UltraCanvasDesktopShell::IsAvailable()) {
        std::printf("The window list is not available here (backend: %s).\n",
                    UltraCanvasDesktopShell::GetBackendName().c_str());
        return EXIT_FAILURE;
    }
    const int current = UltraCanvasDesktopShell::GetCurrentVirtualDesktop();
    std::printf("Virtual desktops: %d, current: %d\n", UltraCanvasDesktopShell::GetVirtualDesktopCount(),
                current + 1);
    for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
        std::printf("%s%s %-24s %s%s%s\n",
                    w.active ? "*" : " ", w.skipTaskbar ? "-" : " ",
                    w.appClass.c_str(), w.title.c_str(),
                    w.minimized ? " [minimized]" : "",
                    w.virtualDesktop < 0 ? " [every desktop]" : "");
    }
    return EXIT_SUCCESS;
}

int PrintApplications() {
    const auto apps = UltraCanvasDesktopShell::ListApplications();
    for (const UCDesktopEntry& app : apps) {
        std::printf("%-30s %s\n", app.name.c_str(), app.program.c_str());
    }
    std::printf("%zu applications\n", apps.size());
    return EXIT_SUCCESS;
}

int PrintDevices() {
    const DesktopDeviceActivity a = UltraCanvasDesktopShell::ReadDeviceActivity();
    const auto yesNo = [](bool b) { return b ? "yes" : "no"; };
    std::printf("Webcam in use:     %s\n", yesNo(a.webcamInUse));
    std::printf("Microphone in use: %s\n", yesNo(a.microphoneInUse));
    std::printf("Speaker playing:   %s\n", yesNo(a.speakerPlaying));
    std::printf("Bluetooth:         %s%s, %d connected\n", a.bluetoothPresent ? "" : "no adapter; ",
                yesNo(a.bluetoothPowered), a.bluetoothConnectedDevices);
    std::printf("Wi-Fi:             %s%s %s\n", a.wifiPresent ? "" : "no adapter; ",
                yesNo(a.wifiConnected), a.wifiSsid.c_str());
    std::printf("LAN:               %s\n", yesNo(a.lanConnected));
    std::printf("VPN:               %s\n", yesNo(a.vpnConnected));
    std::printf("Traffic:           %s received, %s sent\n",
                FormatFileSize(static_cast<size_t>(a.bytesReceived)).c_str(),
                FormatFileSize(static_cast<size_t>(a.bytesSent)).c_str());
    std::printf("USB devices:       %d\n", a.usbDeviceCount);
    if (a.batteryPresent) std::printf("Battery:           %d%%%s\n", a.batteryPercent, a.batteryCharging ? ", charging" : "");
    else std::printf("Battery:           none\n");
    std::printf("Keyboard layout:   %s\n", a.keyboardLayout.empty() ? "unknown" : a.keyboardLayout.c_str());
    for (const std::string& warning : a.warnings) std::printf("Note: %s\n", warning.c_str());
    return EXIT_SUCCESS;
}

// The way back: no start at sign-in, the taskbar as it was. A running
// session desktop sees the switch is gone and closes within a second.
int RestoreDesktop() {
    std::string error;
    if (!UltraCanvasDesktopShell::RestoreSystemDesktop(&error)) {
        std::printf("The Windows desktop could not be restored: %s\n", error.c_str());
        return EXIT_FAILURE;
    }
    std::printf("The Windows desktop is back: UltraDesktop no longer starts at sign-in.\n");
    return EXIT_SUCCESS;
}

// From the next sign-in UltraDesktop is the session's shell; this session
// keeps the desktop it has.
int UseInsteadOfExplorer() {
    std::string error;
    if (!UltraCanvasDesktopShell::ReplaceSystemDesktop(UltraCanvasDesktopShell::FindProgram("UltraDesktop"),
                                                       {"--shell"}, &error, DesktopReplacement::Instead)) {
        std::printf("UltraDesktop cannot take the place of Explorer: %s\n", error.c_str());
        return EXIT_FAILURE;
    }
    std::printf("From the next sign-in UltraDesktop is the desktop, and Explorer does not start.\n"
                "Should UltraDesktop fail to start, Explorer starts in its place for that session.\n");
    return EXIT_SUCCESS;
}

// `--command <name>`: hands the name to the running desktop and quits. Never
// becomes the desktop itself - a key pressed while none runs must not open
// one - and never takes over from an older copy: it only asks.
int SendCommand(const std::string& name) {
    UltraCanvasSingleInstance instance(kInstanceId, "UltraDesktop");
    JSONValue request = JSONValue::MakeObject();
    request.Set("command", JSONValue(name));
    switch (instance.Claim(request)) {
        case UltraCanvasSingleInstance::Start::HandedOff:
            return EXIT_SUCCESS;
        case UltraCanvasSingleInstance::Start::First:
            std::printf("UltraDesktop is not running for this user.\n");
            return EXIT_FAILURE;
        case UltraCanvasSingleInstance::Start::AlreadyRunning:
            std::printf("UltraDesktop is running but did not answer.\n");
            return EXIT_FAILURE;
    }
    return EXIT_FAILURE;
}

int SetLayout(const std::string& settingsPath, const std::string& layout) {
    std::string error;
    if (!UltraDesktop::DesktopSettings::ChooseLayoutIn(settingsPath, layout, &error)) {
        std::printf("The layout was not changed: %s\n", error.c_str());
        return EXIT_FAILURE;
    }
    std::printf("The desktop's layout is now \"%s\".\n", layout.c_str());
    return EXIT_SUCCESS;
}

int Screenshot(const std::string& file) {
    const std::string path = file.empty() ? UltraCanvasDesktopShell::DefaultScreenshotPath() : file;
    std::string error;
    if (!UltraCanvasDesktopShell::CaptureScreen(path, &error)) {
        std::printf("Screenshot failed: %s\n", error.c_str());
        return EXIT_FAILURE;
    }
    std::printf("Saved %s\n", path.c_str());
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char* argv[]) {
    std::string settingsPath = UltraDesktop::DesktopSettings::DefaultPath();
    bool haveEdge = false;
    UltraDesktop::TaskbarEdge edge = UltraDesktop::TaskbarEdge::Left;
    std::string layout;
    bool sessionDesktop = false;
    bool shellSession = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        } else if (arg == "--version" || arg == "-v") {
            std::printf("UltraDesktop %s\nUltraCanvas Framework %s\n", ULTRADESKTOP_VERSION, UltraCanvas::versionString);
            return EXIT_SUCCESS;
        } else if (arg == "--windows") {
            return PrintWindows();
        } else if (arg == "--apps") {
            return PrintApplications();
        } else if (arg == "--devices") {
            return PrintDevices();
        } else if (arg == "--screenshot") {
            std::string file;
            if (i + 1 < argc && argv[i + 1][0] != '-') file = argv[++i];
            return Screenshot(file);
        } else if (arg == "--command") {
            const std::string name = i + 1 < argc ? argv[i + 1] : "";
            if (!UltraDesktop::UltraDesktopWindow::IsCommand(name)) {
                std::printf("--command needs one of: applications, clipboard, snip, lock, tasks, settings\n");
                return EXIT_FAILURE;
            }
            return SendCommand(name);
        } else if (arg == "--restore-desktop") {
            return RestoreDesktop();
        } else if (arg == "--use-as-desktop") {
            std::string error;
            if (!UltraCanvasDesktopShell::ReplaceSystemDesktop(UltraCanvasDesktopShell::FindProgram("UltraDesktop"),
                                                               {"--session"}, &error)) {
                std::printf("UltraDesktop cannot take the place of the desktop: %s\n", error.c_str());
                return EXIT_FAILURE;
            }
            sessionDesktop = true;
        } else if (arg == "--use-instead-of-explorer") {
            return UseInsteadOfExplorer();
        } else if (arg == "--session") {
            sessionDesktop = true;
        } else if (arg == "--shell") {
            sessionDesktop = true;
            shellSession = true;
        } else if (arg == "--edge") {
            if (i + 1 >= argc || !UltraDesktop::ParseTaskbarEdge(argv[i + 1], edge)) {
                std::printf("--edge needs a value: left, top, bottom or right\n");
                return EXIT_FAILURE;
            }
            ++i;
            haveEdge = true;
        } else if (arg == "--set-layout") {
            layout = i + 1 < argc ? argv[++i] : "";
            if (!UltraDesktop::DesktopSettings::IsLayout(layout)) {
                std::printf("--set-layout needs a value: bars, dock or panel\n");
                return EXIT_FAILURE;
            }
        } else if (arg == "--settings") {
            if (i + 1 >= argc) {
                std::printf("--settings needs a file name\n");
                return EXIT_FAILURE;
            }
            settingsPath = argv[++i];
        } else {
            std::printf("Unknown argument: %s\nUse --help for usage.\n", arg.c_str());
            return EXIT_FAILURE;
        }
    }

    // After every argument, so --settings counts wherever it stands.
    if (!layout.empty()) return SetLayout(settingsPath, layout);

    // One desktop per user. Two - the sign-in's and one started again from a
    // menu or a terminal, or an old build still running beside an update -
    // each keep a full-screen window at the bottom of the stack and each run
    // the taskbar: a click on one lifted the other into view, with its own
    // slightly different bars, and the two fought over the foreground. A
    // later start of the same build quits; a newer build takes over from an
    // older one (the desktop keeps nothing unsaved: every change is written
    // to its settings at once). Before the application exists: a start that
    // quits opens no window.
    UltraCanvasSingleInstance instance(kInstanceId, "UltraDesktop");
    instance.TakeOverOlderCopies(ULTRADESKTOP_VERSION, true);
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start != UltraCanvasSingleInstance::Start::First) {
        std::printf("UltraDesktop is already running for this user.\n");
        return EXIT_SUCCESS;
    }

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
        if (!app.Initialize("UltraDesktop")) {
            debugOutput << "Failed to initialize the UltraCanvas application" << std::endl;
            return EXIT_FAILURE;
        }
        app.SetDefaultWindowIcon(NormalizePath(GetResourcesDir() + "media/appicon/UltraDesktop.png"));
        UltraCanvasDialogManager::SetUseNativeDialogs(true);

        // The desktop outlives the loop it runs: its destructor stops the
        // monitor and the device poll before the application goes.
        UltraDesktop::UltraDesktopWindow desktop;
        desktop.SetSessionDesktop(sessionDesktop);
        desktop.SetShellSession(shellSession);
        if (!desktop.Initialize(settingsPath, haveEdge ? &edge : nullptr)) {
            debugOutput << "Failed to create the desktop window" << std::endl;
            exitCode = EXIT_FAILURE;
        } else {
            desktop.Show();
            // A later start asks the desktop to come forward: it stays where
            // it is, under the applications - it is already there. One with
            // --command asks for something the desktop does.
            instance.Listen([&desktop](const JSONValue& request) {
                desktop.RunCommand(request["command"].GetString());
            });
            app.Run();
        }
        instance.Close();   // before the desktop's windows go
    } catch (const std::exception& e) {
        debugOutput << "Unhandled exception: " << e.what() << std::endl;
        exitCode = EXIT_FAILURE;
    }
    return exitCode;
}
