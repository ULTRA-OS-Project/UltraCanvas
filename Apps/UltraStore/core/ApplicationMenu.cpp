// Apps/UltraStore/core/ApplicationMenu.cpp
// The installed apps in the application menu (ApplicationMenu.h).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ApplicationMenu.h"
#include "StoreQuery.h"   // PlanLaunch, LibraryPathVariable

#include "UltraCanvasDataFolder.h"
#include "UltraCanvasDesktopShell.h"   // FindProgram
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"          // RunProcessCaptured

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <system_error>

namespace UltraStore {

namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

namespace {

constexpr const char* kOwnerKey = "X-UltraStore-App";
constexpr const char* kExtension = ".desktop";

bool ReadText(const fs::path& file, std::string& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// Beside the file and renamed over it: a desktop reads its entries whenever
// they change, and a running launcher script keeps the file it was read from.
Result<void> WriteText(const fs::path& file, const std::string& text, bool executable = false) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (ec) return Result<void>::Failure(ErrorCode::IoError, PathToUtf8(file.parent_path()) + ": " + ec.message());
    fs::path temp = file;
    temp += ".new";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        if (!out) {
            fs::remove(temp, ec);
            return Result<void>::Failure(ErrorCode::IoError, PathToUtf8(temp));
        }
    }
    if (executable) {
        fs::permissions(temp, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                        fs::perm_options::add, ec);
    }
    ec.clear();
    fs::rename(temp, file, ec);
    if (ec) {
        std::error_code ignored;
        fs::remove(temp, ignored);
        return Result<void>::Failure(ErrorCode::IoError, PathToUtf8(file) + ": " + ec.message());
    }
    return Result<void>::Succeed();
}

// ===== DESKTOP ENTRY TEXT =====

// A value of type string: a backslash, a newline, a tab and a carriage return
// escaped.
std::string EscapeValue(const std::string& value) {
    std::string out;
    for (char c : value) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

// A path as the program of Exec=, as the file spells it: in double quotes
// with ", `, $ and \ escaped, % doubled, and the value's own escaping over it.
std::string ExecProgram(const std::string& path) {
    std::string quoted = "\"";
    for (char c : path) {
        if (c == '"' || c == '`' || c == '$' || c == '\\') quoted += '\\';
        if (c == '%') quoted += '%';
        quoted += c;
    }
    return EscapeValue(quoted + "\"");
}

// Exec= split after its first word, as the file spells it: the program (its
// quotes off) and the rest, from its blank on.
void SplitExec(const std::string& exec, std::string& program, std::string& arguments) {
    program.clear();
    size_t i = 0;
    while (i < exec.size() && exec[i] == ' ') ++i;
    if (i < exec.size() && exec[i] == '"') {
        for (++i; i < exec.size() && exec[i] != '"'; ++i) {
            if (exec[i] == '\\' && i + 1 < exec.size()) ++i;
            program += exec[i];
        }
        if (i < exec.size()) ++i;
    } else {
        for (; i < exec.size() && exec[i] != ' '; ++i) program += exec[i];
    }
    arguments = exec.substr(i);
    while (!arguments.empty() && (arguments.back() == ' ' || arguments.back() == '\r')) arguments.pop_back();
}

std::string FileNameOf(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }

struct EntryLine {
    std::string group;      // "Desktop Entry", "Desktop Action NewWindow"
    std::string key;        // "Name[de]"; empty for the group's own line
    std::string value;
};

std::vector<EntryLine> ParseEntry(const std::string& text) {
    std::vector<EntryLine> lines;
    std::istringstream in(text);
    std::string line, group;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            const size_t end = line.find(']');
            group = line.substr(1, end == std::string::npos ? std::string::npos : end - 1);
            lines.push_back({group, {}, {}});
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos || group.empty()) continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        while (!key.empty() && key.back() == ' ') key.pop_back();
        while (!value.empty() && value.front() == ' ') value.erase(0, 1);
        lines.push_back({group, key, value});
    }
    return lines;
}

std::string MainValue(const std::vector<EntryLine>& lines, const std::string& key) {
    for (const EntryLine& line : lines) if (line.group == "Desktop Entry" && line.key == key) return line.value;
    return {};
}

// What the store's version of an entry says of this machine.
struct Placement {
    std::string id;
    std::string launcher;           // <root>/apps/<id>/launch
    std::string workingDirectory;   // <root>/apps/<id>/current, "" for none
    std::string icon;               // a file, or an icon name
};

std::string PlacementLines(const Placement& place) {
    std::string out = "TryExec=" + EscapeValue(place.launcher) + "\n";
    if (!place.workingDirectory.empty()) out += "Path=" + EscapeValue(place.workingDirectory) + "\n";
    out += "Icon=" + EscapeValue(place.icon) + "\n";
    out += std::string(kOwnerKey) + "=" + place.id + "\n";
    return out;
}

// The package's own entry with the program, the icon and the folder this
// machine's; its names, types, categories and actions stay as they are.
std::string AdaptEntry(const std::vector<EntryLine>& lines, const Placement& place, const std::string& programName) {
    static const char* const kReplaced[] = {"TryExec", "Path", "Icon", "DBusActivatable", "Hidden", kOwnerKey};
    std::string out;
    for (const EntryLine& line : lines) {
        if (line.key.empty()) {
            out += (out.empty() ? "[" : "\n[") + line.group + "]\n";
            if (line.group == "Desktop Entry") out += PlacementLines(place);
            continue;
        }
        const std::string key = line.key.substr(0, line.key.find('['));
        if (std::any_of(std::begin(kReplaced), std::end(kReplaced), [&](const char* k) { return key == k; })) continue;
        if (key == "Exec") {
            std::string program, arguments;
            SplitExec(line.value, program, arguments);
            // Another program first (sh -c "...") has arguments of its own.
            if (FileNameOf(program) != programName) arguments.clear();
            out += "Exec=" + ExecProgram(place.launcher) + arguments + "\n";
            continue;
        }
        out += line.key + "=" + line.value + "\n";
    }
    return out;
}

// The freedesktop main categories of the store's (StoreCategories), so an app
// without an entry of its own still lands in the menu's right part.
std::string MenuCategories(const std::vector<std::string>& categories) {
    static const std::map<std::string, std::string> kCategories = {
        {"audio", "AudioVideo;Audio;"}, {"video", "AudioVideo;Video;"}, {"graphics", "Graphics;"},
        {"office", "Office;"}, {"communication", "Network;"}, {"internet", "Network;"},
        {"development", "Development;"}, {"education", "Education;"}, {"science", "Science;Education;"},
        {"finance", "Office;Finance;"}, {"security", "Utility;Security;"}, {"games", "Game;"},
        {"system", "System;"}, {"utilities", "Utility;"},
    };
    for (const std::string& category : categories) {
        const auto it = kCategories.find(CategoryId(category));
        if (it != kCategories.end()) return it->second;
    }
    return {};
}

std::string MakeEntry(const Placement& place, const std::string& programName, const Component* component) {
    std::string out = "[Desktop Entry]\nType=Application\nVersion=1.5\n";
    out += "Name=" + EscapeValue(component && !component->name.empty() ? component->name : programName) + "\n";
    if (component && !component->summary.Empty()) {
        out += "Comment=" + EscapeValue(component->summary.Text("en")) + "\n";
        for (const auto& [language, text] : component->summary.byLanguage) {
            std::string locale = language;
            std::replace(locale.begin(), locale.end(), '-', '_');
            if (locale != "en") out += "Comment[" + locale + "]=" + EscapeValue(text) + "\n";
        }
    }
    out += "Exec=" + ExecProgram(place.launcher) + "\n" + PlacementLines(place) + "Terminal=false\n";
    const std::string categories = component ? MenuCategories(component->categories) : std::string();
    if (!categories.empty()) out += "Categories=" + categories + "\n";
    return out;
}

// ===== THE PACKAGE =====

// The folders a package can keep its share/ in: the entry point's, and those
// above it up to the version's own.
std::vector<fs::path> ShareRoots(const InstalledRecord& app) {
    const fs::path folder = (PathFromUtf8(app.folder) / "").lexically_normal().parent_path();
    std::vector<fs::path> roots;
    for (fs::path dir = (folder / PathFromUtf8(app.entry)).lexically_normal().parent_path();
         dir != folder && dir.has_relative_path(); dir = dir.parent_path()) roots.push_back(dir);
    roots.push_back(folder);
    return roots;
}

// The package's desktop entry for the program: the one that starts it, or the
// only one there is. "" when it brings none.
std::string ShippedEntry(const std::vector<fs::path>& roots, const std::string& programName, std::vector<EntryLine>& lines) {
    for (const fs::path& root : roots) {
        std::vector<fs::path> files;
        std::error_code ec;
        for (fs::directory_iterator it(root / "share" / "applications", ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() == kExtension) files.push_back(it->path());
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& file : files) {
            std::string text;
            if (!ReadText(file, text)) continue;
            std::vector<EntryLine> parsed = ParseEntry(text);
            if (MainValue(parsed, "Type") != "Application" || MainValue(parsed, "Name").empty()) continue;
            std::string program, arguments;
            SplitExec(MainValue(parsed, "Exec"), program, arguments);
            if (FileNameOf(program) != programName && files.size() > 1) continue;
            lines = std::move(parsed);
            return PathToUtf8(file.filename());
        }
    }
    return {};
}

fs::path FindIcon(const std::vector<fs::path>& roots, const std::string& name) {
    if (name.empty() || name.find('/') != std::string::npos) return {};
    const fs::path png = PathFromUtf8(name + ".png"), svg = PathFromUtf8(name + ".svg");
    std::error_code ec;
    for (const fs::path& root : roots) {
        const fs::path theme = root / "share" / "icons" / "hicolor";
        for (const fs::path& file : {theme / "256x256" / "apps" / png, theme / "scalable" / "apps" / svg,
                                     theme / "512x512" / "apps" / png, theme / "128x128" / "apps" / png,
                                     theme / "64x64" / "apps" / png, theme / "48x48" / "apps" / png,
                                     root / "share" / "media" / "appicon" / png}) {
            if (fs::is_regular_file(file, ec)) return file;
        }
    }
    return {};
}

// ===== THE LAUNCHER =====

std::string ShellQuote(const std::string& text) {
    std::string out = "'";
    for (char c : text) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    return out + "'";
}

std::string LauncherScript(const InstalledRecord& app, const std::vector<InstalledRecord>& installed) {
    const LaunchPlan plan = PlanLaunch(app, installed, OS::Linux, {});
    if (plan.argv.empty()) return {};
    std::string out = "#!/bin/sh\n"
                      "# Starts " + app.id + " " + app.version + " on the runtime it was installed with.\n"
                      "# UltraStore writes this file again with every update.\n";
    const std::string libraryPath = LibraryPathVariable(OS::Linux);
    for (const auto& [name, value] : plan.environment) {
        out += "export " + name + "=" + ShellQuote(value);
        if (name == libraryPath) out += "\"${" + name + ":+:$" + name + "}\"";
        out += "\n";
    }
    return out + "exec " + ShellQuote(plan.argv.back()) + " \"$@\"\n";
}

// Whether no other program's entry has this name: the person's folder and the
// system's are one list to a desktop, and an entry of ours would hide theirs.
bool NameIsFree(const fs::path& applications, const std::string& name) {
    std::error_code ec;
    const fs::path file = PathFromUtf8(name);
    if (fs::exists(fs::symlink_status(applications / file, ec))) return false;
    std::string dirs = UltraCanvas::GetEnvUtf8("XDG_DATA_DIRS");
    if (dirs.empty()) dirs = "/usr/local/share:/usr/share";
    std::istringstream list(dirs);
    std::string dir;
    while (std::getline(list, dir, ':')) {
        if (!dir.empty() && fs::exists(PathFromUtf8(dir) / "applications" / file, ec)) return false;
    }
    return true;
}

} // namespace

ApplicationMenu::ApplicationMenu(const std::string& rootUtf8) : root_(rootUtf8) {
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
    const fs::path dataHome = UltraCanvas::UltraCanvasLocalDataFolderRoot();
    if (dataHome.empty() || (PathFromUtf8(root_) / "").lexically_normal() != (dataHome / "UltraStore" / "").lexically_normal()) return;
    applications_ = PathToUtf8(dataHome / "applications");
#endif
}

std::string ApplicationMenu::AppFolder(std::string_view id) const {
    return PathToUtf8(PathFromUtf8(root_) / "apps" / PathFromUtf8(std::string(id)));
}

std::string ApplicationMenu::EntryName(std::string_view id) const {
    if (!Available()) return {};
    std::error_code ec;
    for (fs::directory_iterator it(PathFromUtf8(AppFolder(id)), ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == kExtension) return PathToUtf8(it->path().filename());
    }
    return {};
}

Result<void> ApplicationMenu::Put(const InstalledRecord& app, const std::vector<InstalledRecord>& installed,
                                  const Component* component) const {
    if (!Available() || app.kind != ComponentKind::App) return Result<void>::Succeed();
    const std::string script = LauncherScript(app, installed);
    if (script.empty()) return Result<void>::Succeed();   // nothing to start
    const fs::path folder = PathFromUtf8(AppFolder(app.id));
    const fs::path applications = PathFromUtf8(applications_);
    const std::string programName = PathToUtf8(PathFromUtf8(app.entry).filename());

    std::vector<fs::path> roots = ShareRoots(app);
    std::vector<EntryLine> shipped;
    const std::string shippedName = ShippedEntry(roots, programName, shipped);
    const std::string previous = EntryName(app.id);
    const std::string name = !previous.empty() ? previous
                           : !shippedName.empty() && NameIsFree(applications, shippedName) ? shippedName
                           : app.id + kExtension;

    Placement place;
    place.id = app.id;
    const fs::path launcher = folder / "launch";
    place.launcher = PathToUtf8(launcher);
    if (const auto written = WriteText(launcher, script, true); !written) return written;
    std::error_code ec;
    if (fs::is_directory(folder / "current", ec)) place.workingDirectory = PathToUtf8(folder / "current");

    // The icon in the package, or in the runtime it stands on (which carries
    // the icons of the ULTRA OS applications): copied, so its path stays the
    // same from one version to the next.
    for (const InstalledRecord& layer : installed) {
        if (layer.kind == ComponentKind::App) continue;
        if (std::any_of(app.depends.begin(), app.depends.end(), [&](const Dependency& d) { return d.id == layer.id && d.version == layer.version; }))
            roots.push_back(PathFromUtf8(layer.folder));
    }
    const std::string iconName = MainValue(shipped, "Icon");
    fs::path icon = FindIcon(roots, iconName);
    if (icon.empty()) icon = FindIcon(roots, programName);
    place.icon = !iconName.empty() && iconName[0] != '/' ? iconName : "application-x-executable";
    if (!icon.empty()) {
        fs::path own = folder / PathFromUtf8(name);
        own.replace_extension(icon.extension());
        fs::copy_file(icon, own, fs::copy_options::overwrite_existing, ec);
        if (!ec) place.icon = PathToUtf8(own);
    }

    const std::string text = shipped.empty() ? MakeEntry(place, programName, component) : AdaptEntry(shipped, place, programName);
    const fs::path menuFile = applications / PathFromUtf8(name), copy = folder / PathFromUtf8(name);
    if (!previous.empty()) {
        std::string before, now;
        ReadText(copy, before);
        // Changed or deleted by the person: theirs. It starts the launcher
        // written above, so it goes on working.
        if (!ReadText(menuFile, now) || now != before) return Result<void>::Succeed();
        if (now == text) return Result<void>::Succeed();
    }
    // The menu first: with the copy alone the entry would count as deleted.
    if (const auto written = WriteText(menuFile, text); !written) return written;
    if (const auto written = WriteText(copy, text); !written) return written;
    Refresh();
    return Result<void>::Succeed();
}

void ApplicationMenu::Remove(std::string_view id, const std::string& name) const {
    if (!Available() || name.empty()) return;
    const fs::path file = PathFromUtf8(applications_) / PathFromUtf8(name);
    std::string text;
    if (!ReadText(file, text)) return;
    const std::string launcher = PathToUtf8(PathFromUtf8(AppFolder(id)) / "launch");
    if (MainValue(ParseEntry(text), kOwnerKey) != id && text.find(ExecProgram(launcher)) == std::string::npos) return;
    std::error_code ec;
    fs::remove(file, ec);
    Refresh();
}

// The desktops that look file types up in mimeinfo.cache (GLib) need it
// rebuilt; the others watch the folder. Not there, or failing: the menu itself
// is right either way.
void ApplicationMenu::Refresh() const {
    const std::string program = UltraCanvas::UltraCanvasDesktopShell::FindProgram("update-desktop-database");
    if (program.empty()) return;
    // The system's program, on the system's libraries.
    UltraCanvas::RunProcessCaptured({program, "-q", applications_}, {}, {{"LD_LIBRARY_PATH", ""}});
}

} // namespace UltraStore
