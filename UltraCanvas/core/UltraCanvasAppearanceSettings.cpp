// core/UltraCanvasAppearanceSettings.cpp
// Appearance.conf: the text and back, the choices over the host, the file.
// Version: 1.4.0 - scrollbar, scrollbarshow, corners; lines not known are written back
// Version: 1.3.0 - one application's own file: FileNameFor, FilePathFor, LoadFor, SaveFor
// Version: 1.2.0 - Save(error): the system's reason when the file cannot be written
// Version: 1.1.1 - Save: the replace is tried again while another program holds the file
//                  (Windows), then written in place - a quick second choice no longer fails
// Version: 1.1.0 - lighttext=firm|plain
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>
#include <thread>

namespace UltraCanvas {

    namespace {
        std::string Lower(std::string text) {
            for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return text;
        }
        std::string Number(double value) {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%g", value);
            return buffer;
        }
    }

    bool AppearanceSettings::IsSystem() const {
        return look == "system" && accent == "system" && font == "system" && fontSize <= 0.0
            && scale == 1.0 && contrast == "system" && lightText == "firm"
            && scrollbar.empty() && scrollbarShow.empty() && corners.empty();
    }

    AppearanceSettings AppearanceSettings::Parse(const std::string& text) {
        AppearanceSettings s;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t eq = line.find('=');
            if (eq == std::string::npos) {
                if (!SystemFontDetail::Trim(line).empty()) s.otherLines += line + "\n";   // a comment
                continue;
            }
            const std::string key = Lower(SystemFontDetail::Trim(line.substr(0, eq)));
            const std::string value = SystemFontDetail::Trim(line.substr(eq + 1));
            const std::string lower = Lower(value);
            if (key == "look") {
                if (lower == "system" || lower == "light" || lower == "dark") s.look = lower;
            } else if (key == "accent") {
                Color color;
                if (lower == "system") s.accent = "system";
                else if (ColorFromHex(value, color)) s.accent = HexOfColor(color);
            } else if (key == "font") {
                if (lower == "system") s.font = "system";
                else if (!value.empty()) s.font = value;
            } else if (key == "fontsize") {
                double points = 0;
                if (lower == "system") s.fontSize = 0.0;
                else if (SystemFontDetail::ParseSize(value, points) && points > 0 && points <= 200) s.fontSize = points;
            } else if (key == "scale") {
                double factor = 0;
                if (SystemFontDetail::ParseSize(value, factor) && factor >= 0.5 && factor <= 4.0) s.scale = factor;
            } else if (key == "contrast") {
                if (lower == "system" || lower == "high" || lower == "normal") s.contrast = lower;
            } else if (key == "lighttext") {
                if (lower == "firm" || lower == "plain") s.lightText = lower;
            } else if (key == "scrollbar") {
                if (ScrollbarWidthFromName(lower)) s.scrollbar = lower;
            } else if (key == "scrollbarshow") {
                if (ScrollbarShowFromName(lower)) s.scrollbarShow = lower;
            } else if (key == "corners") {
                if (CornerStyleFromName(lower)) s.corners = lower;
            } else {
                s.otherLines += line + "\n";
            }
        }
        return s;
    }

    std::string AppearanceSettings::Serialize() const {
        std::string out;
        out += "look=" + look + "\n";
        out += "accent=" + accent + "\n";
        out += "font=" + font + "\n";
        out += "fontsize=" + (fontSize > 0.0 ? Number(fontSize) : std::string("system")) + "\n";
        out += "scale=" + Number(scale) + "\n";
        out += "contrast=" + contrast + "\n";
        out += "lighttext=" + lightText + "\n";
        if (!scrollbar.empty()) out += "scrollbar=" + scrollbar + "\n";
        if (!scrollbarShow.empty()) out += "scrollbarshow=" + scrollbarShow + "\n";
        if (!corners.empty()) out += "corners=" + corners + "\n";
        out += otherLines;
        return out;
    }

    bool AppearanceSettings::ApplyTo(HostAppearance& host, const std::string& mark) const {
        bool applied = false;
        if (look == "light" || look == "dark") { host.dark = look == "dark"; applied = true; }
        if (accent != "system") {
            Color color;
            if (ColorFromHex(accent, color)) { host.accent = color; applied = true; }
        }
        if (font != "system" && !font.empty()) { host.uiFont.fontFamily = font; applied = true; }
        if (fontSize > 0.0) { host.uiFont.fontSize = fontSize; applied = true; }
        if (scale != 1.0 && scale >= 0.5 && scale <= 4.0) { host.textScale *= scale; applied = true; }
        if (contrast == "high" || contrast == "normal") { host.highContrast = contrast == "high"; applied = true; }
        if (lightText == "plain") { host.firmLightText = false; applied = true; }
        if (auto width = ScrollbarWidthFromName(scrollbar)) { host.scrollbarWidth = *width; applied = true; }
        if (auto show = ScrollbarShowFromName(scrollbarShow)) { host.scrollbarShow = *show; applied = true; }
        if (auto style = CornerStyleFromName(corners)) { host.corners = *style; applied = true; }
        if (applied) host.source += mark;
        return applied;
    }

    std::filesystem::path AppearanceSettings::FilePath() {
        const std::filesystem::path folder = UltraCanvasSettingsFolder();
        if (folder.empty()) return {};
        return folder / "Appearance.conf";
    }

    namespace {
        AppearanceSettings LoadFile(const std::filesystem::path& path) {
            if (path.empty()) return {};
            std::ifstream in(path, std::ios::binary);
            if (!in) return {};   // no file yet: the host's look
            std::ostringstream text;
            text << in.rdbuf();
            return AppearanceSettings::Parse(text.str());
        }

        bool SaveFile(const AppearanceSettings& settings, const std::filesystem::path& path, std::string* error);
    }

    AppearanceSettings AppearanceSettings::Load() {
        return LoadFile(FilePath());
    }

    bool AppearanceSettings::Save(std::string* error) const {
        return SaveFile(*this, FilePath(), error);
    }

    std::string AppearanceSettings::FileNameFor(const std::string& app) {
        // A program that names itself by argv[0] gives a path: the file is
        // named after the program, wherever it was started from - the part
        // after the last separator, without Windows' ".exe".
        std::string base = app;
        if (const size_t slash = base.find_last_of("/\\"); slash != std::string::npos) base.erase(0, slash + 1);
        if (base.size() > 4) {
            std::string tail = base.substr(base.size() - 4);
            for (char& c : tail) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (tail == ".exe") base.erase(base.size() - 4);
        }
        if (base.empty()) return {};
        std::string name;
        name.reserve(base.size());
        for (const char c : base) {
            const unsigned char u = static_cast<unsigned char>(c);
            // Letters, digits, '-', '_' and '.' as they are, and every byte
            // of a character outside ASCII (the name is UTF-8); the rest - a
            // separator, a space, what Windows refuses in a name - is '_'.
            const bool keep = u >= 0x80 || std::isalnum(u) || c == '-' || c == '_' || c == '.';
            name += keep ? c : '_';
        }
        return "Appearance." + name + ".conf";
    }

    std::filesystem::path AppearanceSettings::FilePathFor(const std::string& app) {
        const std::string name = FileNameFor(app);
        const std::filesystem::path folder = UltraCanvasSettingsFolder();
        if (name.empty() || folder.empty()) return {};
        return folder / PathFromUtf8(name);
    }

    AppearanceSettings AppearanceSettings::LoadFor(const std::string& app) {
        return LoadFile(FilePathFor(app));
    }

    bool AppearanceSettings::SaveFor(const std::string& app, std::string* error) const {
        if (error) error->clear();
        const std::filesystem::path path = FilePathFor(app);
        if (path.empty()) {
            if (error) *error = app.empty() ? "the application has no name" : "no settings folder";
            return false;
        }
        if (IsSystem()) {
            // Nothing of its own left: no file, as before the first choice.
            std::error_code ec;
            std::filesystem::remove(path, ec);
            if (ec && error) *error = "cannot remove " + PathToUtf8(path.filename()) + ": " + ec.message();
            return !ec;
        }
        return SaveFile(*this, path, error);
    }

    namespace {
    bool SaveFile(const AppearanceSettings& settings, const std::filesystem::path& path, std::string* error) {
        // The system's words for why a step failed, for the person to read
        // ("Access is denied", "The process cannot access the file because
        // it is being used by another process").
        auto fail = [error](const std::string& what, const std::error_code& why) {
            if (error) *error = why ? what + ": " + why.message() : what;
            return false;
        };
        auto lastErrno = [] { return std::error_code(errno, std::generic_category()); };
        if (error) error->clear();
        if (path.empty()) return fail("no settings folder", {});
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return fail("cannot create the settings folder", ec);
        const std::string text = settings.Serialize();
        std::filesystem::path temp = path;
        temp += ".tmp";
        {
            errno = 0;
            std::ofstream out(temp, std::ios::trunc | std::ios::binary);
            if (!out) return fail("cannot create " + PathToUtf8(temp.filename()), lastErrno());
            out << text;
            if (!out) return fail("cannot write " + PathToUtf8(temp.filename()), lastErrno());
        }
        // Into place in one step, so a reader never sees half a file. On
        // Windows that replace fails while anyone has Appearance.conf open -
        // and every running application opens it the moment it changes (the
        // settings watcher), as do the virus scanner and the search indexer.
        // A second choice made right after the first met those readers and
        // the save failed ("could not be written"), so nothing followed it.
        // They hold the file for milliseconds: the replace is tried again
        // for up to half a second.
        std::error_code renameError;
        for (int attempt = 0; attempt < 20; ++attempt) {
            std::filesystem::rename(temp, path, renameError);
            if (!renameError) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        // Still held: the text written over the file in place, which a
        // reader's share mode allows. A reader that catches it half written
        // reads it again on the change notice the finished write sends.
        std::filesystem::remove(temp, ec);
        errno = 0;
        std::ofstream out(path, std::ios::trunc | std::ios::binary);
        if (!out) {
            // Both ways refused: the rename's reason is the telling one (the
            // file in use), the open's follows it.
            const std::error_code openError = lastErrno();
            std::string why = "cannot replace it: " + renameError.message();
            if (openError) why += "; cannot open it: " + openError.message();
            if (error) *error = why;
            return false;
        }
        out << text;
        if (!out) return fail("cannot write it", lastErrno());
        return true;
    }
    }   // namespace

} // namespace UltraCanvas
