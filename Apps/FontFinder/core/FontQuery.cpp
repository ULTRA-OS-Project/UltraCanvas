// Apps/FontFinder/core/FontQuery.cpp
// See FontQuery.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontQuery.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <sstream>

namespace FontFinder {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

std::vector<std::string> Words(const std::string& text) {
    std::vector<std::string> words;
    std::istringstream in(LowerAscii(text));
    std::string word;
    while (in >> word) words.push_back(word);
    return words;
}

bool Matches(const FontFamilyEntry& family, const std::vector<std::string>& words) {
    if (words.empty()) return true;
    std::string haystack = LowerAscii(family.name);
    for (const std::string& designer : family.designers) haystack += "\n" + LowerAscii(designer);
    for (const std::string& word : words)
        if (haystack.find(word) == std::string::npos) return false;
    return true;
}

} // namespace

std::string LowerAscii(const std::string& text) {
    std::string out = text;
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

bool InstallState::OnSystem(const FontFamilyEntry& family) const {
    return systemFamilies.count(LowerAscii(family.name)) != 0;
}

std::vector<const FontFamilyEntry*> FilterFamilies(const FontCatalog& catalog, const FontFilter& filter,
                                                   const InstallState& installed) {
    const std::vector<std::string> words = Words(filter.search);
    std::vector<const FontFamilyEntry*> out;
    for (const FontFamilyEntry& family : catalog.families) {
        const bool isInstalled = installed.Installed(family);
        if (filter.view == FontView::Installed && !isInstalled) continue;
        if (filter.view == FontView::All && filter.hideInstalled && isInstalled) continue;
        if (!filter.category.empty() && !family.HasCategory(filter.category)) continue;
        if (!filter.subset.empty() && !family.HasSubset(filter.subset)) continue;
        if (filter.variableOnly && !family.variable) continue;
        if (!Matches(family, words)) continue;
        out.push_back(&family);
    }
    auto byName = [](const FontFamilyEntry* a, const FontFamilyEntry* b) {
        const std::string x = LowerAscii(a->name), y = LowerAscii(b->name);
        return x != y ? x < y : a->id < b->id;
    };
    if (filter.sort == FontSort::Newest) {
        std::stable_sort(out.begin(), out.end(), [&byName](const FontFamilyEntry* a, const FontFamilyEntry* b) {
            if (a->dateAdded != b->dateAdded) return a->dateAdded > b->dateAdded;
            return byName(a, b);
        });
    } else {
        std::stable_sort(out.begin(), out.end(), byName);
    }
    return out;
}

std::vector<std::pair<std::string, int>> SubsetsByCount(const FontCatalog& catalog) {
    std::map<std::string, int> counts;
    for (const FontFamilyEntry& family : catalog.families)
        for (const std::string& subset : family.subsets) ++counts[subset];
    std::vector<std::pair<std::string, int>> out(counts.begin(), counts.end());
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return out;
}

const std::vector<std::string>& Categories() {
    static const std::vector<std::string> categories = {"serif", "sans-serif", "display", "handwriting",
                                                        "monospace"};
    return categories;
}

std::string CategoryLabel(const std::string& category) {
    if (category == "serif") return Tr("Serif");
    if (category == "sans-serif") return Tr("Sans serif");
    if (category == "display") return Tr("Display");
    if (category == "handwriting") return Tr("Handwriting");
    if (category == "monospace") return Tr("Monospace");
    return category;
}

std::string SubsetLabel(const std::string& subset) {
    // Literal Tr calls, so extract_ui_strings.py finds each name.
    const std::map<std::string, std::string> names = {
        {"latin", Tr("Latin")},
        {"latin-ext", Tr("Latin Extended")},
        {"cyrillic", Tr("Cyrillic")},
        {"cyrillic-ext", Tr("Cyrillic Extended")},
        {"greek", Tr("Greek")},
        {"greek-ext", Tr("Greek Extended")},
        {"vietnamese", Tr("Vietnamese")},
        {"arabic", Tr("Arabic")},
        {"hebrew", Tr("Hebrew")},
        {"thai", Tr("Thai")},
        {"devanagari", Tr("Devanagari")},
        {"bengali", Tr("Bengali")},
        {"tamil", Tr("Tamil")},
        {"telugu", Tr("Telugu")},
        {"kannada", Tr("Kannada")},
        {"malayalam", Tr("Malayalam")},
        {"gujarati", Tr("Gujarati")},
        {"gurmukhi", Tr("Gurmukhi")},
        {"oriya", Tr("Odia")},
        {"sinhala", Tr("Sinhala")},
        {"khmer", Tr("Khmer")},
        {"lao", Tr("Lao")},
        {"myanmar", Tr("Myanmar")},
        {"tibetan", Tr("Tibetan")},
        {"georgian", Tr("Georgian")},
        {"armenian", Tr("Armenian")},
        {"ethiopic", Tr("Ethiopic")},
        {"japanese", Tr("Japanese")},
        {"korean", Tr("Korean")},
        {"chinese-simplified", Tr("Chinese (Simplified)")},
        {"chinese-traditional", Tr("Chinese (Traditional)")},
        {"chinese-hongkong", Tr("Chinese (Hong Kong)")},
        {"math", Tr("Mathematics")},
        {"symbols", Tr("Symbols")},
        {"emoji", Tr("Emoji")},
        {"music", Tr("Music")},
    };
    const auto it = names.find(subset);
    if (it != names.end()) return it->second;
    // A script this FontFinder has no name for: its id, readable.
    std::string out = subset;
    bool start = true;
    for (char& c : out) {
        if (c == '-' || c == '_') {
            c = ' ';
            start = true;
        } else if (start && c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
            start = false;
        } else {
            start = false;
        }
    }
    return out;
}

std::string LicenseLabel(const std::string& license) {
    if (license == "OFL-1.1") return Tr("SIL Open Font License 1.1");
    if (license == "Apache-2.0") return Tr("Apache License 2.0");
    if (license == "UFL-1.0") return Tr("Ubuntu Font Licence 1.0");
    return license;
}

std::string WeightLabel(int weight) {
    switch ((weight + 50) / 100 * 100) {
        case 100: return Tr("Thin");
        case 200: return Tr("Extra Light");
        case 300: return Tr("Light");
        case 400: return Tr("Regular");
        case 500: return Tr("Medium");
        case 600: return Tr("Semi Bold");
        case 700: return Tr("Bold");
        case 800: return Tr("Extra Bold");
        case 900: return Tr("Black");
        default: return std::to_string(weight);
    }
}

std::string SizeLabel(int64_t bytes) {
    char buffer[32];
    if (bytes >= 1024 * 1024) {
        std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(bytes) / (1024.0 * 1024.0));
        return TrF("{0} MB", std::string(buffer));
    }
    const int64_t kb = std::max<int64_t>(1, (bytes + 1023) / 1024);
    return TrF("{0} KB", std::to_string(kb));
}

} // namespace FontFinder
