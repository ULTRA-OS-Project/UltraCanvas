// Apps/FontFinder/core/FontQuery.h
// Which families the window shows, in what order: all of them or the
// installed ones, one category, one script, a search over names and
// designers, variable fonts only, the installed ones hidden; by name or the
// newest first. And the names a person reads for the catalogue's
// categories, scripts and licences.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontCatalog.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace FontFinder {

enum class FontView { All, Installed };
enum class FontSort { Name, Newest };

struct FontFilter {
    FontView view = FontView::All;
    std::string category;      // "" for every category
    std::string subset;        // "" for every script
    std::string search;        // words, each found in the name or a designer
    bool variableOnly = false;
    bool hideInstalled = false;
    FontSort sort = FontSort::Name;
};

// What is installed: the families FontFinder installed (by id), and the
// family names the text engine knows (lower case) - a family installed
// another way, or shipped with the system, is installed too.
struct InstallState {
    std::set<std::string> ownedIds;
    std::set<std::string> systemFamilies;

    bool Owned(const FontFamilyEntry& family) const { return ownedIds.count(family.id) != 0; }
    bool OnSystem(const FontFamilyEntry& family) const;
    bool Installed(const FontFamilyEntry& family) const { return Owned(family) || OnSystem(family); }
};

std::vector<const FontFamilyEntry*> FilterFamilies(const FontCatalog& catalog, const FontFilter& filter,
                                                   const InstallState& installed);

// The catalogue's scripts, the most families first, with how many have each.
std::vector<std::pair<std::string, int>> SubsetsByCount(const FontCatalog& catalog);

// The five categories, in the order the window lists them.
const std::vector<std::string>& Categories();

std::string CategoryLabel(const std::string& category);   // "sans-serif" -> "Sans serif"
std::string SubsetLabel(const std::string& subset);       // "latin-ext" -> "Latin Extended"
std::string LicenseLabel(const std::string& license);     // "OFL-1.1" -> "SIL Open Font License 1.1"
std::string WeightLabel(int weight);                      // 700 -> "Bold"
// "1.2 MB", "640 KB".
std::string SizeLabel(int64_t bytes);

std::string LowerAscii(const std::string& text);

} // namespace FontFinder
