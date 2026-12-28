// Apps/UltraPaint/UltraPaintSettings.h
// UltraPaint's persistent settings: a key = value file in the shared
// UltraCanvas settings folder (UltraCanvasSettingsFolder()/UltraPaint/
// config.ini - ~/.config/UltraCanvas/UltraPaint/config.ini on Linux). The
// settings window (UltraPaintSettingsDialog) applies a change to the running
// editor at once and saves it right away, so there is no OK / Cancel.
// Version: 1.9.0 - the design of the image tabs (display.tabs.design)
// Version: 1.8.0 - the magnifying glass enlarges five times by default (it was three); a file that
//                  holds the default of its time follows it (display.magnifier.defaultfactor)
// Version: 1.7.0 - the Adjust panel's open sections (adjust.sections)
// Version: 1.6.0 - the magnifying glass enlarges up to six times (kMaxMagnifierFactor; it ended at four)
// Version: 1.5.0 - the text bar's recent fonts (text.recentfonts)
// Version: 1.4.0 - the palettes made with "Add palette" (picker.userpalettes)
// Version: 1.3.0 - the colour palettes under the picker (picker.palettes)
// Version: 1.2.1 - the designs' names are the framework's (ColorPickerWheelStyleName)
// Version: 1.2.0 - the colour picker's design and whether its channels are open
// Version: 1.1.0 - Tool palette: an adaptive or a static toolbar
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasColorPicker.h"    // ColorPickerWheelStyle and its names
#include "UltraCanvasPathUtf8.h"       // PathFromUtf8 / PathToUtf8
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasTabDesign.h"      // TabDesign and its words

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace UltraCanvas {

class UltraPaintSettings {
public:
    // ===== DISPLAY > MOUSE POINTER MAGNIFICATION GLASS =====
    // The magnifying glass is a small view over the canvas that shows the
    // pixels around the pointer enlarged, with a crosshair on the pointer's
    // own pixel, while a tool that places things to the pixel (the rectangle
    // selection) is active. It keeps out of the pointer's way: when the
    // pointer comes near it, it moves to another corner of the canvas.
    static constexpr int kMinMagnifierSize     = 100;   // px, the view is square
    static constexpr int kMaxMagnifierSize     = 400;
    static constexpr int kDefaultMagnifierSize = 180;
    static constexpr int kMinMagnifierFactor     = 2;   // times the view's own zoom
    static constexpr int kMaxMagnifierFactor     = 6;
    static constexpr int kDefaultMagnifierFactor = 5;
    static constexpr int kFirstMagnifierFactor   = 3;   // the default before the file named it

    bool magnifierEnabled = true;
    int  magnifierFactor  = kDefaultMagnifierFactor;
    int  magnifierSize    = kDefaultMagnifierSize;

    void RestoreMagnifierDefaults() {
        magnifierEnabled = true;
        magnifierFactor  = kDefaultMagnifierFactor;
        magnifierSize    = kDefaultMagnifierSize;
    }

    // ===== TOOL PALETTE =====
    // Tools of a kind share one button of the palette - the selections, the
    // pens, the shapes - and a bar with all of them folds out while the
    // pointer rests on it. An adaptive toolbar shows on that button the tool
    // last picked from its group; a static one always shows the group's
    // main tool.
    bool paletteAdaptive = true;

    void RestorePaletteDefaults() {
        paletteAdaptive = true;
    }

    // ===== DISPLAY > TAB STYLE =====
    // How the strip draws the tabs of the open images: one of the framework's
    // designs. The default is the one that says loudest which image is open.
    static constexpr TabDesign kDefaultTabDesign = TabDesign::FilledCapsule;
    TabDesign tabDesign = kDefaultTabDesign;

    void RestoreTabDefaults() {
        tabDesign = kDefaultTabDesign;
    }

    // ===== COLOUR PICKER =====
    // The design chosen in the colour picker's list (circle, slider + square,
    // rectangle, two sliders) and whether its channels - the HSV / HSL / RGB
    // tabs and sliders - are open: the picker opens the way it was left. Not
    // in the settings window; the picker itself changes them.
    ColorPickerWheelStyle pickerDesign = ColorPickerWheelStyle::Ring;
    bool pickerChannelsOpen = false;

    // Only the picker's two keys go into the file; the others keep what the
    // file has, which another editor window may have changed since this one
    // read it.
    bool SavePicker() const {
        UltraPaintSettings onDisk;
        onDisk.Load();
        onDisk.pickerDesign = pickerDesign;
        onDisk.pickerChannelsOpen = pickerChannelsOpen;
        return onDisk.Save();
    }

    // ===== COLOUR PALETTES =====
    // The palette rows under the colour picker, as
    // UltraCanvasColorPaletteManager::SerializePalettes writes them; empty
    // for the one default row. Changed by the rows' own buttons and saved as
    // they change.
    std::string palettes;
    // The user's own palettes, made with the palette manager's "Add
    // palette", in the same form; empty for none.
    std::string userPalettes;

    // Only the palettes go into the file, as SavePicker does.
    bool SavePalettes() const {
        UltraPaintSettings onDisk;
        onDisk.Load();
        onDisk.palettes = palettes;
        onDisk.userPalettes = userPalettes;
        return onDisk.Save();
    }

    // ===== TEXT =====
    // The fonts chosen last in the text bar's font list, newest first
    // (text.recentfonts, the names separated by commas, which no family
    // name has). Saved as they change.
    std::vector<std::string> recentFonts;

    // Only the recent fonts go into the file, as SavePicker does.
    bool SaveRecentFonts() const {
        UltraPaintSettings onDisk;
        onDisk.Load();
        onDisk.recentFonts = recentFonts;
        return onDisk.Save();
    }

    // ===== ADJUST PANEL =====
    // The sections of the Adjust panel that are unfolded ("light", "colour",
    // "levels", "curves", "effects", "alpha", "more"), so the panel opens
    // the way it was left (adjust.sections, the names separated by commas;
    // the key without a name is every section folded). Light and Colour
    // until the panel has been used: what is reached for first. Saved as a
    // section folds or unfolds.
    static std::vector<std::string> DefaultAdjustSections() { return {"light", "colour"}; }
    std::vector<std::string> adjustSections = DefaultAdjustSections();

    // Only the sections go into the file, as SavePicker does.
    bool SaveAdjustSections() const {
        UltraPaintSettings onDisk;
        onDisk.Load();
        onDisk.adjustSections = adjustSections;
        return onDisk.Save();
    }

    // ===== THE FILE =====
    // Empty when the environment names no home to keep settings in.
    static std::filesystem::path ConfigFolder() {
        const std::filesystem::path base = UltraCanvasSettingsFolder();
        return base.empty() ? base : base / "UltraPaint";
    }
    static std::filesystem::path ConfigPath() {
        const std::filesystem::path folder = ConfigFolder();
        return folder.empty() ? folder : folder / "config.ini";
    }

    // False when there is no file yet; the defaults then stand.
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

        auto it = kv.find("display.magnifier.enabled");
        if (it != kv.end()) magnifierEnabled = ParseBool(it->second, magnifierEnabled);
        it = kv.find("display.magnifier.factor");
        if (it != kv.end()) ParseInt(it->second, magnifierFactor, kMinMagnifierFactor, kMaxMagnifierFactor);
        // The factor is written whether anyone chose it or not. One equal to
        // the default the file was written under was left alone, not chosen:
        // it follows the default. A file that names none is from before 1.8.0.
        int defaultThen = kFirstMagnifierFactor;
        it = kv.find("display.magnifier.defaultfactor");
        if (it != kv.end()) ParseInt(it->second, defaultThen, kMinMagnifierFactor, kMaxMagnifierFactor);
        if (magnifierFactor == defaultThen) magnifierFactor = kDefaultMagnifierFactor;
        it = kv.find("display.magnifier.size");
        if (it != kv.end()) ParseInt(it->second, magnifierSize, kMinMagnifierSize, kMaxMagnifierSize);
        it = kv.find("palette.toolbar");
        if (it != kv.end()) {
            if (it->second == "adaptive") paletteAdaptive = true;
            else if (it->second == "static") paletteAdaptive = false;
        }
        it = kv.find("display.tabs.design");
        if (it != kv.end()) tabDesign = TabDesignFromId(it->second, tabDesign);
        it = kv.find("picker.design");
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
        it = kv.find("text.recentfonts");
        if (it != kv.end()) recentFonts = SplitNames(it->second);
        it = kv.find("adjust.sections");
        if (it != kv.end()) adjustSections = SplitNames(it->second);
        return true;
    }

    bool Save() const {
        const std::filesystem::path path = ConfigPath();
        if (path.empty()) return false;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << "# UltraPaint configuration\n\n";
        file << "display.magnifier.enabled = " << (magnifierEnabled ? "true" : "false") << "\n";
        file << "display.magnifier.factor = " << magnifierFactor << "\n";
        file << "display.magnifier.defaultfactor = " << kDefaultMagnifierFactor << "\n";
        file << "display.magnifier.size = " << magnifierSize << "\n";
        file << "palette.toolbar = " << (paletteAdaptive ? "adaptive" : "static") << "\n";
        file << "display.tabs.design = " << TabDesignId(tabDesign) << "\n";
        file << "picker.design = " << ColorPickerWheelStyleName(pickerDesign) << "\n";
        file << "picker.channels = " << (pickerChannelsOpen ? "open" : "folded") << "\n";
        if (!palettes.empty()) file << "picker.palettes = " << palettes << "\n";
        if (!userPalettes.empty()) file << "picker.userpalettes = " << userPalettes << "\n";
        if (!recentFonts.empty()) file << "text.recentfonts = " << JoinNames(recentFonts) << "\n";
        // Always written: no name is "every section folded", no key is the defaults.
        file << "adjust.sections = " << JoinNames(adjustSections) << "\n";
        return file.good();
    }

private:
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
    static bool ParseBool(const std::string& s, bool fallback) {
        if (s == "true" || s == "1" || s == "yes" || s == "on") return true;
        if (s == "false" || s == "0" || s == "no" || s == "off") return false;
        return fallback;
    }
    // A whole number in the file: a value outside [lo, hi] or not a number
    // leaves `out` as it was.
    static void ParseInt(const std::string& s, int& out, int lo, int hi) {
        if (s.empty()) return;
        char* end = nullptr;
        const long v = std::strtol(s.c_str(), &end, 10);   // locale-ok: a whole number
        if (end == s.c_str()) return;
        out = static_cast<int>(std::clamp<long>(v, lo, hi));
    }
};

} // namespace UltraCanvas
