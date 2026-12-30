// Apps/UltraPress/ui/main.cpp
// UltraPress: the one UltraPress program - the commands and the window.
// A command word first (new, check, page, publish, import, hosts, media, help) runs that
// command without a window (cli/UltraPressCli.h); a site folder opens it in
// the editor - the pages and the current page's blocks on the left, the
// page rendered on real elements in the middle, the selected block's
// properties on the right (ui/UltraPressWindow.h). The renderer is the one
// that becomes the published page under Emscripten.
// A folder that holds no site.json but HTML pages - a website that already
// exists - opens in the website editor instead (ui/UltraPressHtmlSiteWindow.h):
// its pages as a visitor sees them, walked by their own links, their text
// edited in place and saved back into the same files. (That came with
// 0.10; its history line is left out of the list below on purpose, where
// the look's change of the same version adds its own - two lines added at
// one place are a merge conflict.)
//
//   UltraPress                       the start window: open a site folder, or create a site
//   UltraPress <site-dir>            open a site folder in the editor
//   UltraPress <website-dir>         open an existing website's folder (or one of
//                                    its .html files) to edit its text
//   UltraPress <site-dir> --check    render every page without a window and
//                                    print the element counts and warnings
//   UltraPress <command> ...         new, check, page, publish, import, hosts, media, help
//   UltraPress --version
//
// There were two programs, ultrapress and UltraPress, until the macOS build
// showed that two names differing only in case are one name on a
// case-insensitive filesystem. One program, named UltraPress like the app. And like
// UltraFIBU, started with nothing it opens a window rather than printing
// its usage: a double-click on Windows gave that usage a console that
// closed before it could be read, which looked like a crash.
// Version: 0.11.2 - the scrollbars the person chose (TakeHostShape)
// Version: 0.11.1 - the editors open where the start window is, on its monitor
// Version: 0.11.0 - the application initialised by its name, not argv[0], so that its catalogue
//                   (media/locale/<language>/UltraPress.json) is found; the window's texts through Tr
// Version: 0.10.0 - the look is the application's own (SetAppLook, Appearance.UltraPress.conf): System,
//                   Light or Dark; a look kept in settings.json by 0.9 is taken over once
// Version: 0.9.0 - the theme under the Own policy: ThemeFor over the settings' look and the desktop, the host's fonts
// Version: 0.8.6 - the settings read once, written once as the editor closes
// Version: 0.8.4 - the settings in one file; the editor window's size remembered
// Version: 0.8.2 - the sites opened last are remembered for the start window
// Version: 0.8.1 - no argument, or a folder without a site, opens the start window
// Version: 0.8.0 - the look read from the settings folder before the window opens
// Version: 0.6.0 - media
// Version: 0.5.0 - hosts
// Version: 0.4.1 - one program: the commands and the window
// Version: 0.3.0 - editing: blocks added, moved, removed and their properties changed; Save
// Version: 0.2.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressBlocks.h"
#include "UltraPressCli.h"
#include "UltraPressHtmlSite.h"
#include "UltraPressHtmlSiteWindow.h"
#include "UltraPressModel.h"
#include "UltraPressRender.h"
#include "UltraPressSettings.h"
#include "UltraPressStart.h"
#include "UltraPressTheme.h"
#include "UltraPressWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#ifndef ULTRAPRESS_VERSION
#error "ULTRAPRESS_VERSION comes from the first line of Docs/UltraPress/CHANGELOG.md through CMake; never a literal here"
#endif

using namespace UltraCanvas;

namespace {

int Usage() {
    std::fprintf(stderr,
                 "UltraPress %s\n"
                 "  UltraPress                      the start window: open a site folder, or create a site\n"
                 "  UltraPress <site-dir>           open a site folder in the editor\n"
                 "  UltraPress <website-dir>        open an existing website's folder (or one of its .html files) to edit its text\n"
                 "  UltraPress <site-dir> --check   render every page without a window, print what was built\n"
                 "  UltraPress <command> ...        new, check, page, publish, import, hosts, media; `UltraPress help` lists them\n"
                 "  UltraPress --version\n",
                 ULTRAPRESS_VERSION);
    return 2;
}

// Whether the first argument is a command word rather than a site folder.
// A folder that happens to be called `check` is opened as `./check`.
bool IsCommand(const std::string& word) {
    static const char* const kCommands[] = {"new", "check", "page", "publish", "docs", "serve", "import", "hosts", "media",
                                            "help", "--help", "-h"};
    for (const char* command : kCommands) {
        if (word == command) return true;
    }
    return false;
}

int RunCheck(const UltraPress::Site& site, const std::string& siteDir) {
    UltraPress::RenderOptions options;
    options.mediaRoot = siteDir;
    options.onLink = [](const std::string&) {};
    UltraPress::PageRenderer renderer(site, options);
    int failures = 0;
    for (const UltraPress::Page& page : site.pages) {
        UltraPress::RenderedPage rendered = renderer.Render(page);
        std::printf("%s: %d elements\n", page.slug.c_str(), rendered.elementCount);
        for (const std::string& warning : rendered.warnings) {
            std::printf("  %s\n", warning.c_str());
            if (warning.rfind("unknown block", 0) == 0) ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}

// The site folder's errors as one line for the start window.
std::string FirstError(const std::vector<std::string>& errors, const std::string& siteDir) {
    for (const std::string& error : errors) std::fprintf(stderr, "%s\n", error.c_str());
    return errors.empty() ? TrF("\"{0}\" could not be opened as a site.", siteDir) : errors.front();
}

// Static lifetime: under Emscripten Run() never returns and unwinds
// main()'s frame while the loop keeps ticking.
std::unique_ptr<UltraPress::EditorWindow> g_editor;
std::unique_ptr<UltraPress::HtmlSiteWindow> g_website;
UltraPress::StartWindow g_start;
// The program's settings, read once at the start and written when they
// change: the recent list as the start window changes it, the look and the
// editor window's size once, as the editor closes. One object, so nothing
// here reads the file back before writing it.
std::string g_settingsDir;          // <settings folder>/UltraPress
UltraPress::UltraPressSettings g_settings;

// Opens the editor on a loaded site: the main window at the size it had
// last, the look, the site. Why not, as one line, or an empty string.
std::string OpenEditor(const std::string& siteDir, UltraPress::Site site) {
    for (const UltraPress::ValidationIssue& issue : UltraPress::ValidateSite(site)) {
        std::fprintf(stderr, "%s %s: %s\n", issue.page.c_str(), issue.path.c_str(), issue.message.c_str());
    }
    WindowConfig cfg;
    cfg.title = site.name + " - UltraPress " ULTRAPRESS_VERSION;
    cfg.width = g_settings.windowWidth >= 900 ? g_settings.windowWidth : 1500;
    cfg.height = g_settings.windowHeight >= 600 ? g_settings.windowHeight : 920;
    cfg.backgroundColor = UltraCanvasTheme::Current().roles.ground;
    auto window = CreateWindow(cfg);
    if (!window) return Tr("The editor window could not be created.");
    // Chosen in the start window: opens where that window is, on its
    // monitor. Opened from the command line there is none, and the
    // platform places it.
    window->CenterOnActiveWindow();
    // The size is read off the window as it closes, and the settings are
    // written once then: the size and the look the editor ended in. The
    // window is captured raw: it owns the callback, so a shared_ptr here
    // would be a cycle, and the pointer is valid for as long as it can run.
    UltraCanvasWindow* raw = window.get();
    window->onWindowClosed = [raw]() {
        int width = 0, height = 0;
        raw->GetWindowSize(width, height);
        if (width > 0 && height > 0) {
            g_settings.windowWidth = width;
            g_settings.windowHeight = height;
        }
        g_settings.Save(g_settingsDir);
    };
    g_editor = std::make_unique<UltraPress::EditorWindow>(std::move(site), siteDir);
    g_editor->SetDark(UltraCanvasTheme::Current().dark);
    g_editor->Build(window);
#if defined(__EMSCRIPTEN__)
    window->Maximize();
#endif
    window->Show();
    return std::string();
}

// Whether `path` is a website that already exists rather than a site of
// UltraPress's own: an HTML file, or a folder with HTML pages and no
// site.json.
bool IsWebsite(const std::string& path) {
    std::error_code ec;
    const std::filesystem::path fsPath = PathFromUtf8(path);
    if (std::filesystem::is_regular_file(fsPath, ec)) return UltraPress::HtmlSite::IsPageFile(path);
    if (std::filesystem::is_regular_file(fsPath / "site.json", ec)) return false;
    return UltraPress::HtmlSite::HoldsPages(path);
}

// Opens an existing website - its folder, or one of its HTML files, whose
// folder is then the site and which is the page shown first - in the
// website editor. Why not, as one line, or an empty string.
std::string OpenWebsite(const std::string& path) {
    std::error_code ec;
    std::filesystem::path folder = PathFromUtf8(path);
    std::string firstPage;
    if (std::filesystem::is_regular_file(folder, ec)) {
        firstPage = PathToUtf8(folder.filename());
        folder = folder.parent_path();
        if (folder.empty()) folder = ".";
    }
    UltraPress::HtmlSite site;
    std::string error;
    if (!site.Open(PathToUtf8(folder), error)) return error;
    WindowConfig cfg;
    cfg.title = site.Name() + " - UltraPress " ULTRAPRESS_VERSION;
    cfg.width = g_settings.windowWidth >= 900 ? g_settings.windowWidth : 1500;
    cfg.height = g_settings.windowHeight >= 600 ? g_settings.windowHeight : 920;
    cfg.backgroundColor = UltraCanvasTheme::Current().roles.ground;
    auto window = CreateWindow(cfg);
    if (!window) return Tr("The editor window could not be created.");
    // Chosen in the start window: opens where that window is, on its
    // monitor. Opened from the command line there is none, and the
    // platform places it.
    window->CenterOnActiveWindow();
    // As the block editor's window: the size is read off as it closes and
    // the settings written once; the window captured raw (it owns the
    // callback).
    UltraCanvasWindow* raw = window.get();
    window->onWindowClosed = [raw]() {
        int width = 0, height = 0;
        raw->GetWindowSize(width, height);
        if (width > 0 && height > 0) {
            g_settings.windowWidth = width;
            g_settings.windowHeight = height;
        }
        g_settings.Save(g_settingsDir);
    };
    g_website = std::make_unique<UltraPress::HtmlSiteWindow>(std::move(site));
    g_website->SetDark(UltraCanvasTheme::Current().dark);
    g_website->Build(window);
    if (!firstPage.empty() && g_website->Site().HasPage(firstPage)) g_website->ShowPage(firstPage);
#if defined(__EMSCRIPTEN__)
    window->Maximize();
#endif
    window->Show();
    return std::string();
}

} // namespace

int main(int argc, char* argv[]) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (!args.empty() && (args[0] == "--version" || args[0] == "-v")) {
        std::printf("UltraPress %s\n", ULTRAPRESS_VERSION);
        return 0;
    }
    if (!args.empty() && IsCommand(args[0])) return UltraPress::CommandLine(argc, argv);
    const std::string siteDir = args.empty() ? std::string() : args[0];
    bool check = false;
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--check") check = true;
        else return Usage();
    }

    if (check) {
        // Without a window: the folder has to be a site, and the answer goes
        // to the prompt that asked.
        UltraPress::Site site;
        std::vector<std::string> errors;
        if (!UltraPress::LoadSite(siteDir, site, errors)) {
            FirstError(errors, siteDir);
            return 1;
        }
        for (const UltraPress::ValidationIssue& issue : UltraPress::ValidateSite(site)) {
            std::fprintf(stderr, "%s %s: %s\n", issue.page.c_str(), issue.path.c_str(), issue.message.c_str());
        }
        return RunCheck(site, siteDir);
    }

    static UltraCanvasApplication app;
    // By name, not argv[0]: the name is also the one the application's
    // catalogue is looked up by (media/locale/<language>/UltraPress.json),
    // and a path finds none.
    if (!app.Initialize("UltraPress")) return 1;

    // The settings - the look chosen last, or the desktop's - before any
    // window is built, so that every element that follows the theme is born
    // in it: the app's own theme under the policy, built from the settings
    // over the host and again on every change of the desktop, with the
    // host's fonts. The editor takes the look the theme has.
    g_settingsDir = UltraPress::UltraPressSettings::Directory();
    g_settings = UltraPress::UltraPressSettings::Load(g_settingsDir);
    // The look is the application's own now (SetAppLook): System, Light or
    // Dark, chosen in the side column. A light or dark kept in settings.json
    // by 0.9 is taken over once, so nobody's choice is lost.
    if (g_settings.look == "light" || g_settings.look == "dark") {
        app.SetAppLook(g_settings.look);
        g_settings.look = "system";
        g_settings.Save(g_settingsDir);
    }
    app.SetThemePolicy(ThemePolicy::Own);
    app.SetThemeProvider([](const HostAppearance& host) {
        UltraCanvasTheme theme = UltraPress::ThemeFor(g_settings.DarkFor(host.dark));
        theme.TakeHostFonts(host);
        theme.TakeHostShape(host);
        return theme;
    });
    UltraCanvasTheme::AddChangeHandler([](const UltraCanvasTheme& theme) {
        if (g_editor && g_editor->IsDark() != theme.dark) g_editor->SetDark(theme.dark);
        if (g_website && g_website->IsDark() != theme.dark) g_website->SetDark(theme.dark);
    });

    // Open a site folder in the editor - or an existing website in the
    // website editor; why not, or an empty string. A site that opened is
    // remembered for the start window's list.
    auto open = [](const std::string& dir) -> std::string {
        if (IsWebsite(dir)) {
            const std::string error = OpenWebsite(dir);
            if (error.empty()) {
                g_settings.RememberSite(dir);
                g_settings.Save(g_settingsDir);
            }
            return error;
        }
        UltraPress::Site site;
        std::vector<std::string> errors;
        if (!UltraPress::LoadSite(dir, site, errors)) return FirstError(errors, dir);
        const std::string error = OpenEditor(dir, std::move(site));
        if (error.empty()) {
            g_settings.RememberSite(dir);
            g_settings.Save(g_settingsDir);
        }
        return error;
    };

    // With a site folder that opens, the editor and nothing else. Without
    // one, or with a folder that is not a site, the start window says so and
    // offers to open or create one.
    std::string hint;
    if (siteDir.empty()) {
        hint = Tr("No site is open yet. Open a site folder or an existing website's folder, or create a new site.");
    } else {
        const std::string error = open(siteDir);
        if (error.empty()) {
            app.Run();
            return 0;
        }
        hint = error;
    }
    g_start.onSiteChosen = open;
    g_start.onSiteGone = [](const std::string& dir) {
        g_settings.ForgetSite(dir);
        g_settings.Save(g_settingsDir);
    };
    auto start = g_start.Build(hint, siteDir, g_settings.recentSites);
    if (!start) return 1;
    start->Show();
    app.Run();
    return 0;
}
