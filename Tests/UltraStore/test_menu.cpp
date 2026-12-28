// Tests/UltraStore/test_menu.cpp
// The installed apps in the application menu (ApplicationMenu.h): the entry a
// package brings, made this machine's; one made from the catalog; the launcher
// with the runtime layer, run for real; an entry the person changed or
// deleted, and another program's of the same name, left alone; the whole path
// through the engine; nothing written for a store under another root.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "helpers.h"
#include "fixtures.h"

#include "ApplicationMenu.h"
#include "StoreEngine.h"
#include "Verifier.h"

#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasUtils.h"   // RunProcessCaptured

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace UltraStore;
using namespace ultrastore_test;
namespace fs = std::filesystem;

namespace {

void Write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// $XDG_DATA_HOME and $XDG_DATA_DIRS of its own for the test's length. The
// folder has a blank, a quote and a dollar in it: all of them have to survive
// the entry's quoting and the launcher's.
struct DataHome {
    std::string base = TempRoot("menu");
    fs::path home = fs::path(base) / "a person's $HOME";
    std::string oldHome, oldDirs;

    DataHome() {
        fs::create_directories(home);
#if !defined(_WIN32)
        if (const char* v = std::getenv("XDG_DATA_HOME")) oldHome = v;
        if (const char* v = std::getenv("XDG_DATA_DIRS")) oldDirs = v;
        setenv("XDG_DATA_HOME", home.c_str(), 1);
        setenv("XDG_DATA_DIRS", (base + "/system").c_str(), 1);
#endif
    }
    ~DataHome() {
#if !defined(_WIN32)
        if (oldHome.empty()) unsetenv("XDG_DATA_HOME"); else setenv("XDG_DATA_HOME", oldHome.c_str(), 1);
        if (oldDirs.empty()) unsetenv("XDG_DATA_DIRS"); else setenv("XDG_DATA_DIRS", oldDirs.c_str(), 1);
#endif
        std::error_code ec;
        fs::remove_all(base, ec);
    }
    std::string Root() const { return (home / "UltraStore").string(); }
    fs::path Entry(const std::string& name) const { return home / "applications" / name; }
};

const char* const kPaintEntry =
    "# a comment\n[Desktop Entry]\nType=Application\nName=Paint\nName[de]=Malen\nExec=Paint %F\nTryExec=Paint\n"
    "Icon=PaintIcon\nCategories=Graphics;\nMimeType=image/png;\nActions=New;\n\n"
    "[Desktop Action New]\nName=New Window\nExec=Paint --new\n";

// Paint 1.0 on a runtime, unpacked as the installer leaves it.
struct Paint {
    DataHome data;
    InstalledRecord app, runtime;
    std::vector<InstalledRecord> all;

    explicit Paint(bool shipsEntry) {
        const fs::path root = data.Root();
        runtime.kind = ComponentKind::Runtime;
        runtime.id = "org.x.runtime";
        runtime.version = "2";
        runtime.folder = (root / "components" / "org.x.runtime" / "2").string();
        fs::create_directories(fs::path(runtime.folder) / "lib");
        app.id = "org.x.paint";
        app.depends = {{"org.x.runtime", "2"}};
        Unpack("1.0", shipsEntry);
    }
    void Unpack(const std::string& version, bool shipsEntry) {
        const fs::path folder = fs::path(data.Root()) / "apps" / "org.x.paint" / version;
        app.version = version;
        app.folder = folder.string();
        app.entry = "Paint/Paint";
        Write(folder / "Paint" / "Paint", "#!/bin/sh\nprintf '%s|' \"" + version + "\" \"$LD_LIBRARY_PATH\" \"$ULTRACANVAS_RUNTIME_DIR\" \"$@\"\n");
        fs::permissions(folder / "Paint" / "Paint", fs::perms::owner_all);
        if (shipsEntry) {
            Write(folder / "Paint" / "share" / "applications" / "Paint.desktop", kPaintEntry);
            Write(folder / "Paint" / "share" / "icons" / "hicolor" / "256x256" / "apps" / "PaintIcon.png", "icon " + version);
        }
        std::error_code ec;
        const fs::path link = folder.parent_path() / "current";
        fs::remove(link, ec);
        fs::create_directory_symlink(version, link, ec);
        all = {app, runtime};
    }
};

UltraCanvas::UCDesktopEntry Read(const fs::path& file) {
    UltraCanvas::UCDesktopEntry entry;
    REQUIRE(UltraCanvas::ReadDesktopEntry(file.string(), entry));
    return entry;
}

} // namespace

TEST(a_packages_desktop_entry_is_put_in_the_menu_for_this_machine) {
    Paint p(true);
    const ApplicationMenu menu(p.data.Root());
    if (!menu.Available()) SKIP("no application menu on this system");
    REQUIRE(menu.EntryName("org.x.paint").empty());
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE_EQ(menu.EntryName("org.x.paint"), std::string("Paint.desktop"));

    const fs::path folder = fs::path(p.data.Root()) / "apps" / "org.x.paint";
    const std::string launcher = (folder / "launch").string();
    const auto entry = Read(p.data.Entry("Paint.desktop"));
    REQUIRE_EQ(entry.tryExec, launcher);
    REQUIRE_EQ(entry.program, launcher);
    REQUIRE_EQ(entry.workingDirectory, (folder / "current").string());
    REQUIRE_EQ(ReadAll(entry.iconName), std::string("icon 1.0"));
    REQUIRE_EQ(entry.mimeTypes.size(), size_t(1));
    REQUIRE_EQ(entry.categories.size(), size_t(1));
    const std::string text = ReadAll(p.data.Entry("Paint.desktop"));
    REQUIRE(text.find("Name[de]=Malen\n") != std::string::npos);
    REQUIRE(text.find("X-UltraStore-App=org.x.paint\n") != std::string::npos);
    REQUIRE(text.find("/launch\" --new\n") != std::string::npos);   // the action, with its argument

    // The command as a desktop splits it, run: the runtime layer is there and
    // the file arrives as it is called.
    const std::vector<std::string> argv = UltraCanvas::DesktopEntryCommand(entry, {"/tmp/my photo.png"});
    REQUIRE_EQ(argv.size(), size_t(2));
    REQUIRE_EQ(argv[0], launcher);
    const auto run = UltraCanvas::RunProcessCaptured(argv, {}, {{"LD_LIBRARY_PATH", "/opt/lib"}});
    REQUIRE(run.Succeeded());
    REQUIRE_EQ(std::string(run.standardOutput.begin(), run.standardOutput.end()),
               "1.0|" + p.runtime.folder + "/lib:/opt/lib|" + p.runtime.folder + "|/tmp/my photo.png|");

    // An update starts the new version through the same entry.
    p.Unpack("1.1", true);
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE_EQ(ReadAll(p.data.Entry("Paint.desktop")), text);
    REQUIRE_EQ(ReadAll(entry.iconName), std::string("icon 1.1"));
    const auto updated = UltraCanvas::RunProcessCaptured(argv, {});
    REQUIRE_EQ(std::string(updated.standardOutput.begin(), updated.standardOutput.end()).substr(0, 4), std::string("1.1|"));

    menu.Remove("org.x.paint", menu.EntryName("org.x.paint"));
    REQUIRE(!fs::exists(p.data.Entry("Paint.desktop")));
}

TEST(an_app_without_a_desktop_entry_gets_one_from_the_catalog) {
    Paint p(false);
    const ApplicationMenu menu(p.data.Root());
    if (!menu.Available()) SKIP("no application menu on this system");
    // The ULTRA OS runtime carries the application icons.
    Write(fs::path(p.runtime.folder) / "share" / "media" / "appicon" / "Paint.png", "from the runtime");
    Component component;
    component.id = "org.x.paint";
    component.name = "X Paint";
    component.summary.byLanguage = {{"en", "Paints"}, {"de", "Malt"}, {"pt-BR", "Pinta"}};
    component.categories = {"graphics"};
    REQUIRE(menu.Put(p.app, p.all, &component));
    const auto entry = Read(p.data.Entry("org.x.paint.desktop"));
    REQUIRE_EQ(entry.name, std::string("X Paint"));
    REQUIRE_EQ(ReadAll(entry.iconName), std::string("from the runtime"));
    REQUIRE_EQ(entry.categories.size(), size_t(1));
    REQUIRE(!entry.terminal && !entry.noDisplay);
    REQUIRE(ReadAll(p.data.Entry("org.x.paint.desktop")).find("Comment[pt_BR]=Pinta\n") != std::string::npos);
    // Not in the catalog any more: named after its program.
    menu.Remove("org.x.paint", "org.x.paint.desktop");
    fs::remove(fs::path(p.data.Root()) / "apps" / "org.x.paint" / "org.x.paint.desktop");
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE_EQ(Read(p.data.Entry("org.x.paint.desktop")).name, std::string("Paint"));
}

TEST(what_the_person_or_another_program_put_in_the_menu_stays) {
    Paint p(true);
    const ApplicationMenu menu(p.data.Root());
    if (!menu.Available()) SKIP("no application menu on this system");
    // The system has a Paint of its own, which an entry of that name would hide.
    const fs::path system = fs::path(p.data.base) / "system" / "applications" / "Paint.desktop";
    Write(system, "[Desktop Entry]\nType=Application\nName=Other\nExec=other\n");
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE(!fs::exists(p.data.Entry("Paint.desktop")));
    const fs::path ours = p.data.Entry("org.x.paint.desktop");
    REQUIRE_EQ(Read(ours).name, std::string("Paint"));

    // Changed by the person: an update leaves it, and it starts the new version.
    const std::string changed = ReadAll(ours) + "NoDisplay=true\n";
    Write(ours, changed);
    p.Unpack("1.1", true);
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE_EQ(ReadAll(ours), changed);
    REQUIRE(ReadAll(fs::path(p.data.Root()) / "apps" / "org.x.paint" / "launch").find("/1.1/") != std::string::npos);
    // Deleted by the person: it stays away.
    fs::remove(ours);
    REQUIRE(menu.Put(p.app, p.all, nullptr));
    REQUIRE(!fs::exists(ours));

    // Someone else's file under our name is not ours to remove.
    Write(ours, "[Desktop Entry]\nType=Application\nName=Other\nExec=other\n");
    menu.Remove("org.x.paint", "org.x.paint.desktop");
    REQUIRE(fs::exists(ours));
    REQUIRE(fs::exists(system));
}

TEST(the_engine_puts_apps_in_the_menu_and_takes_them_out) {
    RequireUnpacking();
    DataHome data;
    if (!ApplicationMenu(data.Root()).Available()) SKIP("no application menu on this system");
    const std::string site = TempRoot("menu-site");
    StaticServer server;
    if (!MakeZip(site + "/paint.zip", {{"Paint/Paint", "#!/bin/sh\n"}, {"Paint/share/applications/Paint.desktop", kPaintEntry}}) ||
        !server.Start(site, 18437)) SKIP("the local server could not be started");
    Catalog catalog;
    catalog.schema = 1;
    Component app;
    app.kind = ComponentKind::App;
    app.id = "org.x.paint";
    app.name = "X Paint";
    Release release;
    release.version = "1.0";
    release.channel = "stable";
    Package package;
    package.target.os = OS::Linux;
    package.target.arch = Arch::X86_64;
    package.format = "zip";
    package.url = server.baseUrl + "/paint.zip";
    package.size = fs::file_size(site + "/paint.zip");
    package.sha256 = Sha256HexOfFile(site + "/paint.zip");
    package.entry = "Paint/Paint";
    release.packages = {package};
    app.releases = {release};
    catalog.apps = {app};
    const PlatformInfo machine = Machine(OS::Linux, Arch::X86_64, "6.8", {"glibc-2.39"});

    // A store elsewhere is not this desktop's.
    const std::string elsewhere = TempRoot("menu-elsewhere");
    {
        StoreEngine other(elsewhere);
        REQUIRE(other.Open());
        REQUIRE(!other.Menu().Available());
        REQUIRE(other.Install(catalog, "org.x.paint", machine));
        REQUIRE(!fs::exists(data.home / "applications"));
        REQUIRE(!fs::exists(fs::path(elsewhere) / "apps" / "org.x.paint" / "launch"));
    }

    StoreEngine engine(data.Root());
    REQUIRE(engine.Open());
    const auto outcome = engine.Install(catalog, "org.x.paint", machine);
    REQUIRE(outcome);
    REQUIRE(outcome.Value().menuError.empty());
    REQUIRE(fs::is_regular_file(data.Entry("Paint.desktop")));

    // As an earlier UltraStore left it: installed, and never in the menu.
    fs::remove(data.Entry("Paint.desktop"));
    fs::remove(fs::path(data.Root()) / "apps" / "org.x.paint" / "Paint.desktop");
    engine.AddMissingMenuEntries(catalog);
    REQUIRE(fs::is_regular_file(data.Entry("Paint.desktop")));

    REQUIRE(engine.Remove("org.x.paint"));
    REQUIRE(!fs::exists(data.Entry("Paint.desktop")));
    REQUIRE(!fs::exists(fs::path(data.Root()) / "apps" / "org.x.paint"));

    // A menu that cannot be written is said, and is no failed install.
    fs::remove_all(data.home / "applications");
    Write(data.home / "applications", "not a folder");
    const auto noMenu = engine.Install(catalog, "org.x.paint", machine);
    REQUIRE(noMenu);
    REQUIRE(!noMenu.Value().menuError.empty());

    server.Stop();
    std::error_code ec;
    fs::remove_all(site, ec);
    fs::remove_all(elsewhere, ec);
}
