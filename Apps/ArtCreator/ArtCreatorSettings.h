// Apps/ArtCreator/ArtCreatorSettings.h
// ArtCreator's persistent settings: a key = value file in the shared
// UltraCanvas settings folder (UltraCanvasSettingsFolder()/ArtCreator/
// config.ini - ~/.config/UltraCanvas/ArtCreator/config.ini on Linux). It
// keeps the colour picker the way it was left: the design chosen in its list
// and whether its channels are open. The picker changes them, so they are
// saved as they change. It also keeps the
// colour palettes under the picker (picker.palettes) and the palettes the
// user made in the palette manager (picker.userpalettes), the look of the
// rotation handle (handles.rotation) and whether the transform bar shows
// the rotation centre on the page or from the middle of the selection
// (transform.centre); the Selector's panel and the bar change those. And the
// fonts chosen last in the text bar's font list (text.recentfonts),
// whether the page manager shows (view.pages), the syntax chosen in the
// Script Editor (script.syntax), and how the tabs look (display.tabs.design),
// which is chosen in the settings window (Edit > Settings).
//
// Every open window - in this process or another - keeps its own copy, read
// when it opened, and changes the file through Update: the file is read
// again, only the change is made to it, and it is written whole by a rename,
// so a window never writes another's changes back to what they were.
// Version: 1.10.0 - display.tabs.design: how the drawings' tabs look
// Version: 1.9.0 - script.syntax: the syntax scripts are written in
// Version: 1.8.0 - panels.folded: the right-hand cards folded to their title (colour, gradient,
//                  layers, pages, icon)
// Version: 1.7.0 - view.pages: whether the page manager shows
// Version: 1.6.0 - look: View > Look (desktop / light / dark)
// Version: 1.5.0 - text.recentfonts: the text bar's recent fonts
// Version: 1.4.0 - Update: a change made to the file as it is now, not to the copy the
//                  window opened with; Save writes through a temporary file and a rename
// Version: 1.3.0 - handles.rotation (dial / stem) and transform.centre (absolute / relative)
// Version: 1.2.0 - picker.userpalettes: the palettes made with "Add palette"
// Version: 1.1.0 - picker.palettes: the palette rows under the colour picker
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasColorPicker.h"    // ColorPickerWheelStyle and its names
#include "UltraCanvasVectorCanvas.h"   // VectorRotationHandleStyle
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasTabDesign.h"
#include "UltraScript/UltraScriptParser.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace UltraCanvas {

class ArtCreatorSettings {
public:
    // ===== COLOUR PICKER =====
    // The design chosen in the colour picker's list (circle, slider + square,
    // rectangle, two sliders) and whether its channels - the HSV / HSL / RGB
    // tabs and sliders - are open (picker.design, picker.channels).
    ColorPickerWheelStyle pickerDesign = ColorPickerWheelStyle::Ring;
    bool pickerChannelsOpen = false;

    // ===== COLOUR PALETTES =====
    // The palette rows under the colour picker, as
    // UltraCanvasColorPaletteManager::SerializePalettes writes them; empty
    // for the one default row.
    std::string palettes;
    // The user's own palettes, made with the palette manager's "Add
    // palette", in the same form; empty for none.
    std::string userPalettes;

    // ===== ROTATION =====
    // Rotate mode's handle: a dial round the centre, or a stem from it.
    VectorRotationHandleStyle rotationHandle = VectorRotationHandleStyle::Dial;
    // The transform bar's centre fields: the centre's place on the page,
    // or how far it lies from the middle of the selection.
    bool centreRelative = false;

    // ===== PAGES =====
    // View > Page Manager: the Pages card in the right-hand panel.
    bool showPageManager = true;

    // ===== THE RIGHT-HAND CARDS =====
    // The cards folded to their title bar, by name - "colour", "gradient",
    // "layers", "pages", "icon" (panels.folded, comma separated).
    std::vector<std::string> foldedPanels;
    bool IsPanelFolded(const std::string& name) const {
        for (const auto& n : foldedPanels) if (n == name) return true;
        return false;
    }
    void SetPanelFolded(const std::string& name, bool folded) {
        std::vector<std::string> kept;
        for (const auto& n : foldedPanels) if (n != name) kept.push_back(n);
        if (folded) kept.push_back(name);
        foldedPanels = std::move(kept);
    }

    // ===== LOOK =====
    // View > Look: as the desktop (light or dark as it says), or always
    // light, or always dark. The drawing's page stays white either way.
    enum class Look { Desktop, Light, Dark };
    Look look = Look::Desktop;

    // ===== TABS =====
    // Edit > Settings > Display > Tab style: how the tabs of the open
    // drawings look, one of the framework's designs.
    static constexpr TabDesign kDefaultTabDesign = TabDesign::FilledCapsule;
    TabDesign tabDesign = kDefaultTabDesign;

    // ===== TEXT =====
    // The fonts chosen last in the text bar's font list, newest first, the
    // names separated by commas (which no family name has).
    std::vector<std::string> recentFonts;

    // ===== SCRIPTS =====
    // The syntax chosen in the Script Editor's list; a recorded script is
    // written in it too.
    UltraScriptSyntax scriptSyntax = UltraScriptSyntax::Modern;

    // ===== THE FILE =====
    // Empty when the environment names no home to keep settings in.
    static std::filesystem::path ConfigFolder() {
        const std::filesystem::path base = UltraCanvasSettingsFolder();
        return base.empty() ? base : base / "ArtCreator";
    }
    static std::filesystem::path ConfigPath() {
        const std::filesystem::path folder = ConfigFolder();
        return folder.empty() ? folder : folder / "config.ini";
    }

    // False when there is no file yet; the defaults then stand. A value the
    // file cannot mean leaves the setting as it was.
    bool Load() {
        const std::filesystem::path path = ConfigPath();
        if (path.empty()) return false;
        std::ifstream file(path);
        if (!file.is_open()) return false;

        std::map<std::string, std::string> kv;
        std::string line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            kv[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
        }

        auto it = kv.find("picker.design");
        if (it != kv.end()) ColorPickerWheelStyleFromName(it->second, pickerDesign);
        it = kv.find("picker.channels");
        if (it != kv.end()) {
            if (it->second == "open") pickerChannelsOpen = true;
            else if (it->second == "folded") pickerChannelsOpen = false;
        }
        it = kv.find("picker.palettes");
        if (it != kv.end()) palettes = it->second;
        it = kv.find("picker.userpalettes");
        if (it != kv.end()) userPalettes = it->second;
        it = kv.find("handles.rotation");
        if (it != kv.end()) {
            if (it->second == "dial") rotationHandle = VectorRotationHandleStyle::Dial;
            else if (it->second == "stem") rotationHandle = VectorRotationHandleStyle::Stem;
        }
        it = kv.find("transform.centre");
        if (it != kv.end()) {
            if (it->second == "relative") centreRelative = true;
            else if (it->second == "absolute") centreRelative = false;
        }
        it = kv.find("view.pages");
        if (it != kv.end()) {
            if (it->second == "shown") showPageManager = true;
            else if (it->second == "hidden") showPageManager = false;
        }
        it = kv.find("panels.folded");
        if (it != kv.end()) foldedPanels = SplitNames(it->second);
        it = kv.find("look");
        if (it != kv.end()) {
            if (it->second == "desktop") look = Look::Desktop;
            else if (it->second == "light") look = Look::Light;
            else if (it->second == "dark") look = Look::Dark;
        }
        it = kv.find("display.tabs.design");
        if (it != kv.end()) tabDesign = TabDesignFromId(it->second, tabDesign);
        it = kv.find("script.syntax");
        if (it != kv.end())
            for (const auto s : { UltraScriptSyntax::Modern, UltraScriptSyntax::Natural, UltraScriptSyntax::Classic })
                if (it->second == UltraScriptSyntaxName(s)) scriptSyntax = s;
        it = kv.find("text.recentfonts");
        if (it != kv.end()) recentFonts = SplitNames(it->second);
        return true;
    }

    // Makes `change` (a callable taking ArtCreatorSettings&) to the file as
    // it is now and to this copy, and saves the file. What another window
    // changed since this one read the file stays as that window left it.
    template <class Change>
    bool Update(Change&& change) {
        ArtCreatorSettings current = *this;   // what a missing file or key falls back to
        current.Load();
        change(current);
        change(*this);
        return current.Save();
    }

    // Writes every setting of this copy. A window changes the file through
    // Update; Save alone would put back what this copy holds of the others.
    bool Save() const {
        const std::filesystem::path path = ConfigPath();
        if (path.empty()) return false;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
        // Written beside it and renamed over it: a window reading the file
        // meanwhile finds the old one or the new one, never half of one.
        std::filesystem::path temporary = path;
        temporary += ".new";
        if (!WriteTo(temporary)) { std::filesystem::remove(temporary, ec); return false; }
        std::filesystem::rename(temporary, path, ec);
        if (ec) { std::filesystem::remove(temporary, ec); return false; }
        return true;
    }

private:
    bool WriteTo(const std::filesystem::path& target) const {
        std::ofstream file(target, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) return false;
        file << "# ArtCreator configuration\n\n";
        file << "picker.design = " << ColorPickerWheelStyleName(pickerDesign) << "\n";
        file << "picker.channels = " << (pickerChannelsOpen ? "open" : "folded") << "\n";
        if (!palettes.empty()) file << "picker.palettes = " << palettes << "\n";
        if (!userPalettes.empty()) file << "picker.userpalettes = " << userPalettes << "\n";
        file << "handles.rotation = " << (rotationHandle == VectorRotationHandleStyle::Stem ? "stem" : "dial") << "\n";
        file << "transform.centre = " << (centreRelative ? "relative" : "absolute") << "\n";
        file << "view.pages = " << (showPageManager ? "shown" : "hidden") << "\n";
        file << "panels.folded = " << JoinNames(foldedPanels) << "\n";
        file << "look = " << (look == Look::Light ? "light" : look == Look::Dark ? "dark" : "desktop") << "\n";
        file << "display.tabs.design = " << TabDesignId(tabDesign) << "\n";
        file << "script.syntax = " << UltraScriptSyntaxName(scriptSyntax) << "\n";
        if (!recentFonts.empty()) file << "text.recentfonts = " << JoinNames(recentFonts) << "\n";
        file.flush();
        return file.good();
    }

    static std::vector<std::string> SplitNames(const std::string& s) {
        std::vector<std::string> out;
        size_t start = 0;
        while (start <= s.size()) {
            const size_t comma = s.find(',', start);
            const std::string name = Trim(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (!name.empty()) out.push_back(name);
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        return out;
    }
    static std::string JoinNames(const std::vector<std::string>& names) {
        std::string out;
        for (const auto& name : names) {
            if (name.empty() || name.find_first_of(",\n") != std::string::npos) continue;
            if (!out.empty()) out += ", ";
            out += name;
        }
        return out;
    }
    static std::string Trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t");
        if (a == std::string::npos) return {};
        const size_t b = s.find_last_not_of(" \t");
        return s.substr(a, b - a + 1);
    }
};

} // namespace UltraCanvas
