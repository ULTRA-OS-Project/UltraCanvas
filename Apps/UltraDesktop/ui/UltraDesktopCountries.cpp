// Apps/UltraDesktop/ui/UltraDesktopCountries.cpp
// The countries and their names. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopCountries.h"

#include "UltraCanvasClipboardHistory.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// Named anew each time: the desktop's language can change while it runs.
std::vector<Country> NamedCountries() {
    return {
            {"DZ", WorldPart::Africa, TrC("country", "Algeria")},
            {"AO", WorldPart::Africa, TrC("country", "Angola")},
            {"BJ", WorldPart::Africa, TrC("country", "Benin")},
            {"BW", WorldPart::Africa, TrC("country", "Botswana")},
            {"BF", WorldPart::Africa, TrC("country", "Burkina Faso")},
            {"BI", WorldPart::Africa, TrC("country", "Burundi")},
            {"CM", WorldPart::Africa, TrC("country", "Cameroon")},
            {"CV", WorldPart::Africa, TrC("country", "Cape Verde")},
            {"CF", WorldPart::Africa, TrC("country", "Central African Republic")},
            {"TD", WorldPart::Africa, TrC("country", "Chad")},
            {"KM", WorldPart::Africa, TrC("country", "Comoros")},
            {"CG", WorldPart::Africa, TrC("country", "Congo - Brazzaville")},
            {"CD", WorldPart::Africa, TrC("country", "Congo - Kinshasa")},
            {"CI", WorldPart::Africa, TrC("country", "Côte d’Ivoire")},
            {"DJ", WorldPart::Africa, TrC("country", "Djibouti")},
            {"EG", WorldPart::Africa, TrC("country", "Egypt")},
            {"GQ", WorldPart::Africa, TrC("country", "Equatorial Guinea")},
            {"ER", WorldPart::Africa, TrC("country", "Eritrea")},
            {"SZ", WorldPart::Africa, TrC("country", "Eswatini")},
            {"ET", WorldPart::Africa, TrC("country", "Ethiopia")},
            {"GA", WorldPart::Africa, TrC("country", "Gabon")},
            {"GM", WorldPart::Africa, TrC("country", "Gambia")},
            {"GH", WorldPart::Africa, TrC("country", "Ghana")},
            {"GN", WorldPart::Africa, TrC("country", "Guinea")},
            {"GW", WorldPart::Africa, TrC("country", "Guinea-Bissau")},
            {"KE", WorldPart::Africa, TrC("country", "Kenya")},
            {"LS", WorldPart::Africa, TrC("country", "Lesotho")},
            {"LR", WorldPart::Africa, TrC("country", "Liberia")},
            {"LY", WorldPart::Africa, TrC("country", "Libya")},
            {"MG", WorldPart::Africa, TrC("country", "Madagascar")},
            {"MW", WorldPart::Africa, TrC("country", "Malawi")},
            {"ML", WorldPart::Africa, TrC("country", "Mali")},
            {"MR", WorldPart::Africa, TrC("country", "Mauritania")},
            {"MU", WorldPart::Africa, TrC("country", "Mauritius")},
            {"MA", WorldPart::Africa, TrC("country", "Morocco")},
            {"MZ", WorldPart::Africa, TrC("country", "Mozambique")},
            {"NA", WorldPart::Africa, TrC("country", "Namibia")},
            {"NE", WorldPart::Africa, TrC("country", "Niger")},
            {"NG", WorldPart::Africa, TrC("country", "Nigeria")},
            {"RW", WorldPart::Africa, TrC("country", "Rwanda")},
            {"SN", WorldPart::Africa, TrC("country", "Senegal")},
            {"SC", WorldPart::Africa, TrC("country", "Seychelles")},
            {"SL", WorldPart::Africa, TrC("country", "Sierra Leone")},
            {"SO", WorldPart::Africa, TrC("country", "Somalia")},
            {"ZA", WorldPart::Africa, TrC("country", "South Africa")},
            {"SS", WorldPart::Africa, TrC("country", "South Sudan")},
            {"SD", WorldPart::Africa, TrC("country", "Sudan")},
            {"ST", WorldPart::Africa, TrC("country", "São Tomé and Príncipe")},
            {"TZ", WorldPart::Africa, TrC("country", "Tanzania")},
            {"TG", WorldPart::Africa, TrC("country", "Togo")},
            {"TN", WorldPart::Africa, TrC("country", "Tunisia")},
            {"UG", WorldPart::Africa, TrC("country", "Uganda")},
            {"ZM", WorldPart::Africa, TrC("country", "Zambia")},
            {"ZW", WorldPart::Africa, TrC("country", "Zimbabwe")},
            {"AG", WorldPart::Americas, TrC("country", "Antigua and Barbuda")},
            {"AR", WorldPart::Americas, TrC("country", "Argentina")},
            {"BS", WorldPart::Americas, TrC("country", "Bahamas")},
            {"BB", WorldPart::Americas, TrC("country", "Barbados")},
            {"BZ", WorldPart::Americas, TrC("country", "Belize")},
            {"BO", WorldPart::Americas, TrC("country", "Bolivia")},
            {"BR", WorldPart::Americas, TrC("country", "Brazil")},
            {"CA", WorldPart::Americas, TrC("country", "Canada")},
            {"CL", WorldPart::Americas, TrC("country", "Chile")},
            {"CO", WorldPart::Americas, TrC("country", "Colombia")},
            {"CR", WorldPart::Americas, TrC("country", "Costa Rica")},
            {"CU", WorldPart::Americas, TrC("country", "Cuba")},
            {"DM", WorldPart::Americas, TrC("country", "Dominica")},
            {"DO", WorldPart::Americas, TrC("country", "Dominican Republic")},
            {"EC", WorldPart::Americas, TrC("country", "Ecuador")},
            {"SV", WorldPart::Americas, TrC("country", "El Salvador")},
            {"GL", WorldPart::Americas, TrC("country", "Greenland")},
            {"GD", WorldPart::Americas, TrC("country", "Grenada")},
            {"GT", WorldPart::Americas, TrC("country", "Guatemala")},
            {"GY", WorldPart::Americas, TrC("country", "Guyana")},
            {"HT", WorldPart::Americas, TrC("country", "Haiti")},
            {"HN", WorldPart::Americas, TrC("country", "Honduras")},
            {"JM", WorldPart::Americas, TrC("country", "Jamaica")},
            {"MX", WorldPart::Americas, TrC("country", "Mexico")},
            {"NI", WorldPart::Americas, TrC("country", "Nicaragua")},
            {"PA", WorldPart::Americas, TrC("country", "Panama")},
            {"PY", WorldPart::Americas, TrC("country", "Paraguay")},
            {"PE", WorldPart::Americas, TrC("country", "Peru")},
            {"PR", WorldPart::Americas, TrC("country", "Puerto Rico")},
            {"KN", WorldPart::Americas, TrC("country", "St. Kitts and Nevis")},
            {"LC", WorldPart::Americas, TrC("country", "St. Lucia")},
            {"VC", WorldPart::Americas, TrC("country", "St. Vincent and Grenadines")},
            {"SR", WorldPart::Americas, TrC("country", "Suriname")},
            {"TT", WorldPart::Americas, TrC("country", "Trinidad and Tobago")},
            {"US", WorldPart::Americas, TrC("country", "United States")},
            {"UY", WorldPart::Americas, TrC("country", "Uruguay")},
            {"VE", WorldPart::Americas, TrC("country", "Venezuela")},
            {"AF", WorldPart::Asia, TrC("country", "Afghanistan")},
            {"AM", WorldPart::Asia, TrC("country", "Armenia")},
            {"AZ", WorldPart::Asia, TrC("country", "Azerbaijan")},
            {"BH", WorldPart::Asia, TrC("country", "Bahrain")},
            {"BD", WorldPart::Asia, TrC("country", "Bangladesh")},
            {"BT", WorldPart::Asia, TrC("country", "Bhutan")},
            {"BN", WorldPart::Asia, TrC("country", "Brunei")},
            {"KH", WorldPart::Asia, TrC("country", "Cambodia")},
            {"CN", WorldPart::Asia, TrC("country", "China")},
            {"GE", WorldPart::Asia, TrC("country", "Georgia")},
            {"HK", WorldPart::Asia, TrC("country", "Hong Kong")},
            {"IN", WorldPart::Asia, TrC("country", "India")},
            {"ID", WorldPart::Asia, TrC("country", "Indonesia")},
            {"IR", WorldPart::Asia, TrC("country", "Iran")},
            {"IQ", WorldPart::Asia, TrC("country", "Iraq")},
            {"IL", WorldPart::Asia, TrC("country", "Israel")},
            {"JP", WorldPart::Asia, TrC("country", "Japan")},
            {"JO", WorldPart::Asia, TrC("country", "Jordan")},
            {"KZ", WorldPart::Asia, TrC("country", "Kazakhstan")},
            {"KW", WorldPart::Asia, TrC("country", "Kuwait")},
            {"KG", WorldPart::Asia, TrC("country", "Kyrgyzstan")},
            {"LA", WorldPart::Asia, TrC("country", "Laos")},
            {"LB", WorldPart::Asia, TrC("country", "Lebanon")},
            {"MO", WorldPart::Asia, TrC("country", "Macao")},
            {"MY", WorldPart::Asia, TrC("country", "Malaysia")},
            {"MV", WorldPart::Asia, TrC("country", "Maldives")},
            {"MN", WorldPart::Asia, TrC("country", "Mongolia")},
            {"MM", WorldPart::Asia, TrC("country", "Myanmar")},
            {"NP", WorldPart::Asia, TrC("country", "Nepal")},
            {"KP", WorldPart::Asia, TrC("country", "North Korea")},
            {"OM", WorldPart::Asia, TrC("country", "Oman")},
            {"PK", WorldPart::Asia, TrC("country", "Pakistan")},
            {"PS", WorldPart::Asia, TrC("country", "Palestine")},
            {"PH", WorldPart::Asia, TrC("country", "Philippines")},
            {"QA", WorldPart::Asia, TrC("country", "Qatar")},
            {"SA", WorldPart::Asia, TrC("country", "Saudi Arabia")},
            {"SG", WorldPart::Asia, TrC("country", "Singapore")},
            {"KR", WorldPart::Asia, TrC("country", "South Korea")},
            {"LK", WorldPart::Asia, TrC("country", "Sri Lanka")},
            {"SY", WorldPart::Asia, TrC("country", "Syria")},
            {"TW", WorldPart::Asia, TrC("country", "Taiwan")},
            {"TJ", WorldPart::Asia, TrC("country", "Tajikistan")},
            {"TH", WorldPart::Asia, TrC("country", "Thailand")},
            {"TL", WorldPart::Asia, TrC("country", "Timor-Leste")},
            {"TM", WorldPart::Asia, TrC("country", "Turkmenistan")},
            {"AE", WorldPart::Asia, TrC("country", "United Arab Emirates")},
            {"UZ", WorldPart::Asia, TrC("country", "Uzbekistan")},
            {"VN", WorldPart::Asia, TrC("country", "Vietnam")},
            {"YE", WorldPart::Asia, TrC("country", "Yemen")},
            {"AL", WorldPart::Europe, TrC("country", "Albania")},
            {"AD", WorldPart::Europe, TrC("country", "Andorra")},
            {"AT", WorldPart::Europe, TrC("country", "Austria")},
            {"BY", WorldPart::Europe, TrC("country", "Belarus")},
            {"BE", WorldPart::Europe, TrC("country", "Belgium")},
            {"BA", WorldPart::Europe, TrC("country", "Bosnia and Herzegovina")},
            {"BG", WorldPart::Europe, TrC("country", "Bulgaria")},
            {"HR", WorldPart::Europe, TrC("country", "Croatia")},
            {"CY", WorldPart::Europe, TrC("country", "Cyprus")},
            {"CZ", WorldPart::Europe, TrC("country", "Czechia")},
            {"DK", WorldPart::Europe, TrC("country", "Denmark")},
            {"EE", WorldPart::Europe, TrC("country", "Estonia")},
            {"FO", WorldPart::Europe, TrC("country", "Faroe Islands")},
            {"FI", WorldPart::Europe, TrC("country", "Finland")},
            {"FR", WorldPart::Europe, TrC("country", "France")},
            {"DE", WorldPart::Europe, TrC("country", "Germany")},
            {"GR", WorldPart::Europe, TrC("country", "Greece")},
            {"HU", WorldPart::Europe, TrC("country", "Hungary")},
            {"IS", WorldPart::Europe, TrC("country", "Iceland")},
            {"IE", WorldPart::Europe, TrC("country", "Ireland")},
            {"IT", WorldPart::Europe, TrC("country", "Italy")},
            {"XK", WorldPart::Europe, TrC("country", "Kosovo")},
            {"LV", WorldPart::Europe, TrC("country", "Latvia")},
            {"LI", WorldPart::Europe, TrC("country", "Liechtenstein")},
            {"LT", WorldPart::Europe, TrC("country", "Lithuania")},
            {"LU", WorldPart::Europe, TrC("country", "Luxembourg")},
            {"MT", WorldPart::Europe, TrC("country", "Malta")},
            {"MD", WorldPart::Europe, TrC("country", "Moldova")},
            {"MC", WorldPart::Europe, TrC("country", "Monaco")},
            {"ME", WorldPart::Europe, TrC("country", "Montenegro")},
            {"NL", WorldPart::Europe, TrC("country", "Netherlands")},
            {"MK", WorldPart::Europe, TrC("country", "North Macedonia")},
            {"NO", WorldPart::Europe, TrC("country", "Norway")},
            {"PL", WorldPart::Europe, TrC("country", "Poland")},
            {"PT", WorldPart::Europe, TrC("country", "Portugal")},
            {"RO", WorldPart::Europe, TrC("country", "Romania")},
            {"RU", WorldPart::Europe, TrC("country", "Russia")},
            {"SM", WorldPart::Europe, TrC("country", "San Marino")},
            {"RS", WorldPart::Europe, TrC("country", "Serbia")},
            {"SK", WorldPart::Europe, TrC("country", "Slovakia")},
            {"SI", WorldPart::Europe, TrC("country", "Slovenia")},
            {"ES", WorldPart::Europe, TrC("country", "Spain")},
            {"SE", WorldPart::Europe, TrC("country", "Sweden")},
            {"CH", WorldPart::Europe, TrC("country", "Switzerland")},
            {"TR", WorldPart::Europe, TrC("country", "Türkiye")},
            {"UA", WorldPart::Europe, TrC("country", "Ukraine")},
            {"GB", WorldPart::Europe, TrC("country", "United Kingdom")},
            {"VA", WorldPart::Europe, TrC("country", "Vatican City")},
            {"AU", WorldPart::Oceania, TrC("country", "Australia")},
            {"FJ", WorldPart::Oceania, TrC("country", "Fiji")},
            {"KI", WorldPart::Oceania, TrC("country", "Kiribati")},
            {"MH", WorldPart::Oceania, TrC("country", "Marshall Islands")},
            {"FM", WorldPart::Oceania, TrC("country", "Micronesia")},
            {"NR", WorldPart::Oceania, TrC("country", "Nauru")},
            {"NZ", WorldPart::Oceania, TrC("country", "New Zealand")},
            {"PW", WorldPart::Oceania, TrC("country", "Palau")},
            {"PG", WorldPart::Oceania, TrC("country", "Papua New Guinea")},
            {"WS", WorldPart::Oceania, TrC("country", "Samoa")},
            {"SB", WorldPart::Oceania, TrC("country", "Solomon Islands")},
            {"TO", WorldPart::Oceania, TrC("country", "Tonga")},
            {"TV", WorldPart::Oceania, TrC("country", "Tuvalu")},
            {"VU", WorldPart::Oceania, TrC("country", "Vanuatu")},
    };
}

} // namespace

std::vector<Country> Countries() {
    std::vector<std::pair<std::string, Country>> named;   // Österreich among the O's
    for (Country& country : NamedCountries()) {
        std::string key = FoldForClipboardSearch(country.name);
        named.emplace_back(std::move(key), std::move(country));
    }
    std::sort(named.begin(), named.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Country> countries;
    for (auto& [key, country] : named) countries.push_back(std::move(country));
    return countries;
}

std::string CountryName(const std::string& code) {
    for (const Country& country : NamedCountries()) {
        if (country.code == code) return country.name;
    }
    return code;
}

const std::vector<WorldPart>& WorldParts() {
    static const std::vector<WorldPart> parts = {WorldPart::Africa, WorldPart::Americas, WorldPart::Asia,
                                                 WorldPart::Europe, WorldPart::Oceania};
    return parts;
}

std::string WorldPartName(WorldPart part) {
    switch (part) {
        case WorldPart::Africa: return Tr("Africa");
        case WorldPart::Americas: return Tr("Americas");
        case WorldPart::Asia: return Tr("Asia");
        case WorldPart::Europe: return Tr("Europe");
        case WorldPart::Oceania: return Tr("Oceania");
    }
    return {};
}

std::string RegionOfLocale(const std::string& locale) {
    std::string part;
    bool first = true;
    for (size_t i = 0; i <= locale.size(); ++i) {
        const char c = i < locale.size() ? locale[i] : '\0';
        if (std::isalpha(static_cast<unsigned char>(c))) {
            part += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            continue;
        }
        if (!first && part.size() == 2) return part;
        if (c != '-' && c != '_') break;
        first = false;
        part.clear();
    }
    return {};
}

} // namespace UltraDesktop
