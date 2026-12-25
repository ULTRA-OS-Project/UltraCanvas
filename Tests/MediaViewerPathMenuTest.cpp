// Tests/MediaViewerPathMenuTest.cpp
// The right-click menu of the media viewer's path bar: on a node, beside the
// nodes and on "Computer", its entries Open folder and Copy path, the folder
// they are for; a drop-down and that menu close each other; a strip without a
// menu has none.
// On Linux what Open folder starts is watched too, with programs of this
// test's own registered for folders: the file manager, not the first program
// that takes folders, also for a folder whose name ends in ".jpg", the
// default the user set before any file manager, and UltraFiler where none is
// registered. The file being viewed goes with it, to be selected: to
// UltraFiler on its command line, to another file manager over D-Bus
// (org.freedesktop.FileManager1, on a private bus of the test's own).
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - the file being viewed, selected
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasBreadcrumb.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#    include <fcntl.h>
#    include <signal.h>
#    include <sys/wait.h>
#    include <unistd.h>
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    ++g_checks;
    if (!condition) ++g_failures;
}

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cout << "FAIL: a display was required, and " << why << "\n";
        return 1;
    }
    std::cout << "SKIP: " << why << "\n";
    return 0;
}

void WriteFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

struct Bench {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Pump(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            app.ProcessPostedTasks();
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        } while (std::chrono::steady_clock::now() < end);
    }
    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
    void Press(UCMouseButton button, Point2Di at) {
        for (const UCEventType type : { UCEventType::MouseDown, UCEventType::MouseUp }) {
            UCEvent e;
            e.type = type;
            e.button = button;
            e.targetWindow = window;
            e.nativeWindowHandle = window->GetNativeHandle();
            e.pointerWindow = e.pointer = e.pointerGlobal = at;
            app.DispatchEvent(e);
        }
        Pump(30);
        Frame();
    }
    UltraCanvasMenu* Menu() {
        auto* popup = window->GetActivePopupElement();
        return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
    }
};

#if defined(__linux__)
// A program registered for folders that notes its name and the folder it got.
void Register(const fs::path& data, const std::string& id, const std::string& categories, const fs::path& note) {
    const fs::path script = data / (id + ".sh");
    WriteFile(script, "#!/bin/sh\nprintf '%s' \"" + id + " $1\" > '" + PathToUtf8(note) + ".part'\nmv '" +
                              PathToUtf8(note) + ".part' '" + PathToUtf8(note) + "'\n");
    fs::permissions(script, fs::perms::owner_all);
    WriteFile(data / "applications" / (id + ".desktop"),
              "[Desktop Entry]\nType=Application\nName=" + id + "\nExec=" + PathToUtf8(script) + " %f\nCategories=" +
                      categories + "\nMimeType=inode/directory;image/jpeg;\n");
}

std::string ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// A program of the system's, its output to `output`; the end of the object
// ends it.
struct Child {
    pid_t pid = -1;
    Child(std::vector<std::string> argv, const fs::path& output) {
        pid = fork();
        if (pid != 0) return;
        const int fd = open(output.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);   // path-string-ok: ASCII temp path
        dup2(fd, 1);
        dup2(fd, 2);
        std::vector<char*> args;
        for (std::string& a : argv) args.push_back(a.data());
        args.push_back(nullptr);
        execvp(args[0], args.data());
        _exit(127);
    }
    ~Child() {
        if (pid <= 0) return;
        kill(pid, SIGTERM);
        waitpid(pid, nullptr, 0);
    }
};
#endif

} // namespace

int main() {
    std::cout << "MediaViewerPathMenuTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");

    const fs::path root = fs::weakly_canonical(fs::temp_directory_path()) /
            ("mediaviewer-path-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path shown = root / "Trip 1" / "Holiday.jpg";
    std::error_code ec;
    fs::create_directories(shown / "more");
    WriteFile(shown / "a.txt", "one\n");

#if defined(__linux__)
    // This test's programs alone, so that no real one is started.
    const fs::path data = root / "data", config = root / "config", note = root / "opened";
    fs::create_directories(data / "applications");
    fs::create_directories(data / "mime");
    fs::create_directories(config);
    for (const char* name : { "XDG_DATA_HOME", "XDG_DATA_DIRS" }) setenv(name, PathToUtf8(data).c_str(), 1);
    for (const char* name : { "XDG_CONFIG_HOME", "XDG_CONFIG_DIRS" }) setenv(name, PathToUtf8(config).c_str(), 1);
    unsetenv("XDG_CURRENT_DESKTOP");
    Register(data, "a-viewer", "Graphics;Viewer;", note);
    Register(data, "b-files", "System;FileTools;FileManager;", note);
    WriteFile(data / "mime" / "globs2", "50:image/jpeg:*.jpg\n");
    WriteFile(data / "applications" / "mimeinfo.cache",
              "[MIME Cache]\ninode/directory=a-viewer.desktop;b-files.desktop;\nimage/jpeg=a-viewer.desktop;\n");
    // A session bus of this test's own - or an address with none behind it:
    // the session's file manager is never asked.
    const fs::path services = data / "dbus-1" / "services", busLog = root / "bus";
    fs::create_directories(services);
    setenv("DBUS_SESSION_BUS_ADDRESS", ("unix:path=" + PathToUtf8(root / "socket")).c_str(), 1);
    Child bus({ "dbus-daemon", "--session", "--nofork", "--nopidfile", "--nosyslog",
                "--address=unix:path=" + PathToUtf8(root / "socket") }, root / "daemon.log");
    for (int i = 0; i < 200 && !fs::exists(root / "socket", ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    Child monitor({ "dbus-monitor", "--session", "interface='org.freedesktop.FileManager1'" }, busLog);
    for (int i = 0; i < 200 && ReadFile(busLog).find("NameLost") == std::string::npos; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif

    TestApplication app;
    if (!app.Initialize("MediaViewerPathMenuTest")) return Skip("the application would not initialise");
    WindowConfig cfg;
    cfg.title = "MediaViewerPathMenuTest";
    cfg.width = 1100;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) return Skip("the window could not be created");
    window->Show();
    auto viewer = std::make_shared<UltraCanvasMediaViewer>("viewer", 0, 0, 1100, 600);
    window->AddChild(viewer);
    viewer->OpenFolder(PathToUtf8(shown));
    Bench b{ app, window };
    b.Pump(100);
    b.Frame();

    auto* crumb = dynamic_cast<UltraCanvasBreadcrumb*>(viewer->FindChildById("MV_Breadcrumb"));
    Check(crumb && crumb->IsVisible() && crumb->GetItemCount() > 3, "the path bar shows the folder");
    if (!crumb) return 1;
    const Rect2Df bar = crumb->GetBoundsInWindow();
    const int y = static_cast<int>(bar.y + bar.height / 2);
    const int last = static_cast<int>(crumb->GetItemCount()) - 1;

    std::cout << "\nThe menu\n";
    auto folderMenu = [&] {
        UltraCanvasMenu* menu = b.Menu();
        return menu && menu->GetItems().size() == 2 && menu->GetItems()[0].label == "Open folder" &&
               menu->GetItems()[1].label == "Copy path";
    };
    const Point2Di computer(static_cast<int>(bar.x) + 20, y), beside(static_cast<int>(bar.x + bar.width) - 10, y);
    b.Press(UCMouseButton::Right, computer);
    Check(folderMenu(), "a right-click on Computer offers Open folder and Copy path");
    Check(crumb->IsDropdownOpen() && crumb->GetOpenDropdownItemIndex() == -1, "a menu of the strip, not a node's drop-down");
    crumb->CloseDropdown();
    b.Press(UCMouseButton::Right, beside);
    Check(folderMenu(), "so does one beside the nodes");
    if (folderMenu()) {
        b.Menu()->GetItems()[1].onClick();
        std::string copied;
        GetClipboardText(copied);
        Check(copied == PathToUtf8(shown), "whose Copy path copies the folder shown (" + copied + ")");
        for (const MenuItemData& item : b.Menu()->GetItems()) Check(!item.iconPath.empty() &&
                fs::exists(PathFromUtf8(item.iconPath)), item.label + " has its icon");
    }
    Check(viewer->GetCurrentPath().find("a.txt") != std::string::npos, "the viewer stays where it is");

    // The chevron of the folder shown lists its one sub-folder.
    crumb->CloseDropdown();
    int chevron = 0;
    for (int x = static_cast<int>(bar.x) + 2; x < static_cast<int>(bar.x + bar.width) && !chevron; x += 4) {
        b.Press(UCMouseButton::Right, Point2Di(x, y));
        crumb->CloseDropdown();
        UCEvent move;
        move.type = UCEventType::MouseMove;
        move.targetWindow = window;
        move.nativeWindowHandle = window->GetNativeHandle();
        move.pointerWindow = move.pointer = move.pointerGlobal = Point2Di(x, y);
        app.DispatchEvent(move);
        if (crumb->GetMouseCursor() == UCMouseCursor::ContextMenu && x > bar.x + 150) chevron = x;
    }
    Check(chevron > 0, "a node with a drop-down");
    b.Press(UCMouseButton::Left, Point2Di(chevron, y));
    Check(crumb->GetOpenDropdownItemIndex() > 0, "its drop-down opens on a click");
    b.Press(UCMouseButton::Right, beside);
    Check(folderMenu() && crumb->GetOpenDropdownItemIndex() == -1, "a right-click puts the menu in its place");
    b.Press(UCMouseButton::Left, Point2Di(chevron, y));
    Check(crumb->GetOpenDropdownItemIndex() > 0 && !folderMenu(), "and the drop-down replaces the menu");
    crumb->CloseDropdown();
    Check(!b.Menu(), "one menu at a time: none is left behind");

    std::cout << "\nThe folder of each node\n";
    std::vector<std::string> asked;
    UltraCanvasBreadcrumb strip("strip", 0, 0, 800, 30);
    FolderBreadcrumbOptions options;
    options.folderMenu = [&asked](const std::string& folder) {
        asked.push_back(folder);
        return std::vector<MenuItemData>{ MenuItemData::Action("x", [] {}) };
    };
    BuildFolderBreadcrumb(&strip, PathToUtf8(shown), [](const std::string&) {}, options);
    for (const BreadcrumbItem& item : strip.GetItems())
        if (item.contextMenuProvider) item.contextMenuProvider();
    Check(asked.size() == strip.GetItemCount() && asked.back() == PathToUtf8(shown) &&
          asked[asked.size() - 2] == PathToUtf8(shown.parent_path()), "every node's menu is given its own folder");
    Check(asked.front() == PathToUtf8(shown.root_path()), "Computer's the drive's root, where a click on it goes");
    options.onComputerClick = [] {};
    BuildFolderBreadcrumb(&strip, PathToUtf8(shown), [](const std::string&) {}, options);
    Check(!strip.GetItem(0)->contextMenuProvider && strip.GetItem(1)->contextMenuProvider,
          "a Computer with a page of its own is no folder: no menu");
    BuildFolderBreadcrumb(&strip, PathToUtf8(shown), [](const std::string&) {});
    Check(!strip.GetItem(1)->contextMenuProvider, "a strip that asks for no menu has none");

#if defined(__linux__)
    std::cout << "\nWhat Open folder starts\n";
    auto opened = [&](int item) {
        fs::remove(note, ec);
        const std::vector<MenuItemData> menu = crumb->GetItem(item)->contextMenuProvider();
        menu[0].onClick();
        for (int i = 0; i < 500 && !fs::exists(note, ec); ++i) b.Pump(10);
        return ReadFile(note);
    };
    const std::string viewed = PathToUtf8(shown / "a.txt");
    std::string got = opened(last);
    Check(got == "b-files " + PathToUtf8(shown),
          "the file manager, though a viewer registers for folders first and the name ends in .jpg (" + got + ")");
    got = opened(last - 1);
    Check(got == "b-files " + PathToUtf8(shown.parent_path()), "a parent's node opens the parent, blank and all (" + got + ")");
    WriteFile(config / "mimeapps.list", "[Default Applications]\ninode/directory=a-viewer.desktop\n");
    got = opened(last);
    Check(got == "a-viewer " + PathToUtf8(shown), "the default the user set comes first (" + got + ")");
    // The file selected, by a file manager on the bus: one the bus would have
    // to start, as a desktop's is after signing in. Nothing here answers it.
    WriteFile(services / "org.freedesktop.FileManager1.service",
              "[D-BUS Service]\nName=org.freedesktop.FileManager1\nExec=/bin/sleep 30\n");
    if (std::system("dbus-send --session --print-reply --dest=org.freedesktop.DBus /org/freedesktop/DBus "
                    "org.freedesktop.DBus.ReloadConfig > /dev/null 2>&1") == 0) {
        fs::remove(note, ec);
        crumb->GetItem(last)->contextMenuProvider()[0].onClick();
        std::string asked;
        for (int i = 0; i < 300 && asked.find("Holiday.jpg/a.txt\"") == std::string::npos; ++i) {
            b.Pump(10);
            asked = ReadFile(busLog);
        }
        Check(asked.find("member=ShowItems") != std::string::npos &&
              asked.find("Trip%201/Holiday.jpg/a.txt\"") != std::string::npos && !fs::exists(note, ec),
              "a file manager on the bus is asked to show the file being viewed");
        got = opened(last - 1);
        Check(got == "a-viewer " + PathToUtf8(shown.parent_path()), "a parent has no file to show (" + got + ")");
    } else {
        std::cout << "  (no dbus-daemon and dbus-send here: a file manager on the bus not tried)\n";
    }
    // UltraFiler gets it on its command line.
    Register(data, "UltraFiler", "System;FileTools;FileManager;", note);
    WriteFile(config / "mimeapps.list", "[Default Applications]\ninode/directory=UltraFiler.desktop\n");
    got = opened(last);
    Check(got == "UltraFiler " + viewed, "UltraFiler is given the file being viewed (" + got + ")");
    // Nothing registered: UltraFiler, where it is installed - and for a file
    // with no xdg-open to ask either, a reason, not a silent click.
    fs::remove_all(data / "applications", ec);
    fs::remove(config / "mimeapps.list", ec);
    const std::string path = std::getenv("PATH") ? std::getenv("PATH") : "";
    setenv("PATH", PathToUtf8(data).c_str(), 1);
    std::string error;
    Check(!FileAssociations::OpenWithDefaultApplication({ PathToUtf8(shown / "a.txt") }, error) &&
          error.find("a.txt") != std::string::npos, "with no program for it, why it did not open (" + error + ")");
    fs::rename(data / "b-files.sh", data / "UltraFiler", ec);
    if (UltraCanvasDesktopShell::FindProgram("UltraFiler") == PathToUtf8(data / "UltraFiler")) {
        setenv("PATH", (PathToUtf8(data) + ":" + path).c_str(), 1);   // the script needs mv
        got = opened(last);
        Check(got == "b-files " + viewed, "with no file manager registered, UltraFiler (" + got + ")");
    } else {
        std::cout << "  (a real UltraFiler lies beside this test: not started)\n";
    }
    setenv("PATH", path.c_str(), 1);
#endif

    window->Close();
    b.Pump(30);
    fs::remove_all(root, ec);
    std::cout << "\n" << (g_failures ? "FAILED" : "All checks passed") << " (" << g_checks << " checks, " << g_failures
              << " failed)\n";
    return g_failures ? 1 : 0;
}
