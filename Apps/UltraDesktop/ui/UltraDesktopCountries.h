// Apps/UltraDesktop/ui/UltraDesktopCountries.h
// The countries the widget board sorts news feeds and radio stations by: each
// with its part of the world and its name in the desktop's language. No
// window and no network in here.
//
// "Country" is what ISO 3166-1 gives a code of its own and a news feed or a
// station is for - Hong Kong, Greenland and Puerto Rico too - and Kosovo under
// XK, the code everybody uses for it.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraDesktop {

enum class WorldPart { Africa, Americas, Asia, Europe, Oceania };

struct Country {
    std::string code;                      // "AT"
    WorldPart part = WorldPart::Europe;    // Cyprus and Türkiye are under Europe
    std::string name;                      // in the desktop's language: "Austria"
};

// Every country, by its name in the desktop's language.
std::vector<Country> Countries();
// "AT" -> "Austria"; the code itself for one that is not on the list.
std::string CountryName(const std::string& code);

// Every part of the world, and what the desktop's language calls each.
const std::vector<WorldPart>& WorldParts();
std::string WorldPartName(WorldPart part);

// The country a locale is of: "de_AT.UTF-8@euro" -> "AT", "zh-Hant-TW" -> "TW", "de" -> "".
std::string RegionOfLocale(const std::string& locale);

} // namespace UltraDesktop
