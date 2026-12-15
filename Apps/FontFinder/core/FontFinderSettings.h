// Apps/FontFinder/core/FontFinderSettings.h
// What FontFinder remembers between starts (settings.json in its data
// folder): the sample text and its size, the order, the script, the two
// switches, and font servers the user added in front of the built-in ones.
// Version: 0.2.0 - listShowsName: the cards show the names, the sample text on the page
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontQuery.h"

#include <string>
#include <vector>

namespace FontFinder {

constexpr int kMinSampleSize = 12;
constexpr int kMaxSampleSize = 96;

struct FontFinderSettings {
    std::string sampleText;              // "" shows each family's name
    bool listShowsName = false;          // the cards show each family's name, whatever the sample text
    int sampleSize = 36;
    FontSort sort = FontSort::Name;
    std::string subset;
    bool variableOnly = false;
    bool hideInstalled = false;
    std::vector<std::string> sources;    // tried before the built-in servers

    static FontFinderSettings Load(const std::string& folder);
    bool Save(const std::string& folder) const;
};

} // namespace FontFinder
