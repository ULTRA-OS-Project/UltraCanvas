// Apps/UltraStore/core/StoreQuery.cpp
// Version: 0.4.0 - PlanLaunch: the runtime layer on the library path
// Version: 0.3.0 - categories from the fixed list, named in the person's language
// Version: 0.2.1 - the code, price and size texts through Tr
// Version: 0.2.0 - codes
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreQuery.h"

#include "UltraCanvasConfig.h"     // kRuntimeDirVariable
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

namespace UltraStore {

using UltraCanvas::Tr;
using UltraCanvas::TrC;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace {

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool Contains(const std::string& haystackLower, const std::string& needleLower) {
    return haystackLower.find(needleLower) != std::string::npos;
}

const InstalledRecord* CurrentRecord(const std::vector<InstalledRecord>& installed, const std::string& id) {
    const InstalledRecord* fallback = nullptr;
    for (const InstalledRecord& r : installed) {
        if (r.id != id || r.kind != ComponentKind::App) continue;
        if (r.current) return &r;
        if (!fallback) fallback = &r;
    }
    return fallback;
}

// Whether the app may appear at all, given its visibility and lifecycle.
bool Shown(const Component& app, bool installed, const std::string& search) {
    if (installed) return true;   // what is on the machine is always shown, for its update and removal
    if (app.lifecycle == Lifecycle::Withdrawn) return false;
    switch (app.visibility) {
        case Visibility::Listed:   return true;
        case Visibility::Unlisted: return !search.empty() && search == app.id;
        case Visibility::Hidden:   return false;
    }
    return false;
}

} // namespace

std::vector<std::string> CatalogCategories(const Catalog& catalog) {
    std::set<std::string> used;
    for (const Component& app : catalog.apps) {
        if (app.visibility != Visibility::Listed || app.lifecycle == Lifecycle::Withdrawn) continue;
        for (const std::string& c : app.categories) used.insert(CategoryId(c));
    }
    std::vector<std::string> out;
    for (const std::string& id : StoreCategories()) if (used.count(id)) out.push_back(id);
    return out;
}

std::string CategoryName(const std::string& id) {
    const std::string key = CategoryId(id);
    if (key == "audio") return TrC("app category", "Music and audio");
    if (key == "video") return TrC("app category", "Video");
    if (key == "graphics") return TrC("app category", "Graphics and photos");
    if (key == "office") return TrC("app category", "Office");
    if (key == "communication") return TrC("app category", "Communication");
    if (key == "internet") return TrC("app category", "Internet");
    if (key == "development") return TrC("app category", "Developer tools");
    if (key == "education") return TrC("app category", "Education");
    if (key == "science") return TrC("app category", "Science");
    if (key == "finance") return TrC("app category", "Finance");
    if (key == "security") return TrC("app category", "Security");
    if (key == "games") return TrC("app category", "Games");
    if (key == "system") return TrC("app category", "System");
    if (key == "utilities") return TrC("app category", "Utilities");
    return id;
}

std::string GenreName(const std::string& id) {
    if (id == "action") return TrC("game genre", "Action");
    if (id == "3d") return TrC("game genre", "3D");
    if (id == "simulation") return TrC("game genre", "Simulation");
    if (id == "tactics") return TrC("game genre", "Tactics");
    if (id == "adventure") return TrC("game genre", "Adventure");
    if (id == "learning") return TrC("game genre", "Learning");
    if (id == "retro") return TrC("game genre", "Retro");
    if (id == "board") return TrC("game genre", "Board games");
    if (id == "puzzle") return TrC("game genre", "Puzzle");
    if (id == "racing") return TrC("game genre", "Racing");
    if (id == "rpg") return TrC("game genre", "Role-playing");
    if (id == "sports") return TrC("game genre", "Sports");
    return id;
}

std::string DescriptorName(const std::string& id) {
    if (id == "violence") return TrC("PEGI descriptor", "Violence");
    if (id == "bad-language") return TrC("PEGI descriptor", "Bad language");
    if (id == "fear") return TrC("PEGI descriptor", "Fear");
    if (id == "gambling") return TrC("PEGI descriptor", "Gambling");
    if (id == "sex") return TrC("PEGI descriptor", "Sex");
    if (id == "drugs") return TrC("PEGI descriptor", "Drugs");
    if (id == "discrimination") return TrC("PEGI descriptor", "Discrimination");
    if (id == "in-game-purchases") return TrC("PEGI descriptor", "In-game purchases");
    return id;
}

std::string ControllerName(const std::string& id) {
    if (id == "none") return Tr("Keyboard and mouse only");
    if (id == "supported") return Tr("Controller supported");
    if (id == "required") return Tr("Controller required");
    return std::string();
}

std::string PrimaryCategory(const Component& app) {
    for (const std::string& c : app.categories) {
        const std::string id = CategoryId(c);
        if (IsStoreCategory(id)) return id;
    }
    return {};
}

AppListing ListingFor(const Catalog& catalog, const Component& app, const PlatformInfo& platform,
                      const std::vector<InstalledRecord>& installed, std::string_view channel) {
    (void)catalog;
    AppListing l;
    l.app = &app;
    if (const InstalledRecord* rec = CurrentRecord(installed, app.id)) {
        l.installedVersion = rec->version;
        l.installedFolder = rec->folder;
        l.installedEntry = rec->entry;
        l.installedChannel = rec->channel;
    }
    // An installed app follows the channel it came from when that is wider
    // than the one asked for: a beta install keeps seeing betas.
    std::string effective(channel);
    if (!l.installedChannel.empty() && l.installedChannel == "beta") effective = "beta";
    l.resolution = PackageResolver::Resolve(app, platform, effective);
    l.updateAvailable = l.Installed() && l.resolution.Available() &&
                        VersionLess(l.installedVersion, l.resolution.release->version);
    return l;
}

bool MatchesSearch(const Component& app, const std::string& search, const std::string& language) {
    const std::string needle = Lower(search);
    if (needle.find_first_not_of(' ') == std::string::npos) return true;
    std::string hay = Lower(app.name) + '\n' + Lower(app.id) + '\n' + Lower(app.publisher) + '\n' +
                      Lower(app.summary.Text(language));
    for (const std::string& t : app.tags) hay += '\n' + Lower(t);
    for (const std::string& c : app.categories) hay += '\n' + Lower(c) + '\n' + Lower(CategoryName(c));
    if (!app.game.genre.empty()) hay += '\n' + Lower(app.game.genre) + '\n' + Lower(GenreName(app.game.genre));
    size_t pos = 0;
    while (pos < needle.size()) {
        const size_t end = needle.find(' ', pos);
        const std::string word = needle.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        if (!word.empty() && !Contains(hay, word)) return false;
        if (end == std::string::npos) break;
        pos = end + 1;
    }
    return true;
}

std::vector<AppListing> ListApps(const Catalog& catalog, const PlatformInfo& platform,
                                 const std::vector<InstalledRecord>& installed, const ListingFilter& filter) {
    std::vector<AppListing> out;
    for (const Component& app : catalog.apps) {
        if (app.kind != ComponentKind::App) continue;
        AppListing l = ListingFor(catalog, app, platform, installed, filter.channel);
        if (!Shown(app, l.Installed(), filter.search)) continue;
        if (filter.onlyInstalled && !l.Installed()) continue;
        if (filter.onlyUpdates && !l.updateAvailable) continue;
        if (!filter.includeUnavailable && !l.Available() && !l.Installed()) continue;
        if (!filter.category.empty() &&
            std::none_of(app.categories.begin(), app.categories.end(),
                         [&](const std::string& c) { return CategoryId(c) == CategoryId(filter.category); })) continue;
        if (!MatchesSearch(app, filter.search, filter.language)) continue;
        out.push_back(std::move(l));
    }
    std::sort(out.begin(), out.end(), [](const AppListing& a, const AppListing& b) {
        const std::string an = Lower(a.app->name), bn = Lower(b.app->name);
        if (an != bn) return an < bn;
        return a.app->id < b.app->id;
    });
    return out;
}

std::vector<InstalledRecord> CurrentApps(const std::vector<InstalledRecord>& records) {
    std::vector<InstalledRecord> out;
    for (const InstalledRecord& r : records) if (r.kind == ComponentKind::App && r.current) out.push_back(r);
    std::sort(out.begin(), out.end(), [](const InstalledRecord& a, const InstalledRecord& b) { return a.id < b.id; });
    return out;
}

std::vector<InstalledRecord> InstalledComponents(const std::vector<InstalledRecord>& records) {
    std::vector<InstalledRecord> out;
    for (const InstalledRecord& r : records) if (r.kind != ComponentKind::App) out.push_back(r);
    std::sort(out.begin(), out.end(), [](const InstalledRecord& a, const InstalledRecord& b) {
        return a.id != b.id ? a.id < b.id : VersionLess(b.version, a.version);
    });
    return out;
}

CodeCheck CheckCode(const Catalog& catalog, const std::string& text, const std::string& today) {
    CodeCheck out;
    if (NormalizeCode(text).empty()) { out.message = Tr("Enter a code"); return out; }
    const PromoCode* code = catalog.FindCode(text);
    if (!code) { out.message = Tr("Unknown code"); return out; }
    if (!code->validFrom.empty() && today < code->validFrom) { out.message = TrF("Valid from {0}", code->validFrom); return out; }
    if (!code->validUntil.empty() && today > code->validUntil) { out.message = TrF("Expired on {0}", code->validUntil); return out; }
    out.code = code;
    std::string what = DiscountLabel(*code);
    if (what.empty()) what = code->kind == CodeKind::Affiliate ? Tr("Partner code") : TrC("discount code", "Code");
    if (code->apps.empty()) what = TrF("{0} on every app", what);
    else {
        std::string names;
        for (const std::string& id : code->apps) {
            const Component* app = catalog.FindApp(id);
            names += (names.empty() ? "" : ", ") + (app ? app->name : id);
        }
        what = TrF("{0} on {1}", what, names);
    }
    if (!code->validUntil.empty()) what = TrF("{0}, until {1}", what, code->validUntil);
    out.message = what;
    return out;
}

std::string DiscountedPrice(const Pricing& pricing, const PromoCode* code) {
    if (pricing.model == PricingModel::Free || !code || !code->HasDiscount()) return pricing.price;
    // The price is a decimal string; the arithmetic is on hundredths, so no
    // float rounds a cent away.
    auto cents = [](const std::string& decimal, int64_t& out) {
        int64_t whole = 0, frac = 0;
        int fracDigits = 0;
        bool point = false;
        for (char c : decimal) {
            if (c == '.') { if (point) return false; point = true; continue; }
            if (c < '0' || c > '9') return false;
            if (!point) whole = whole * 10 + (c - '0');
            else if (fracDigits < 2) { frac = frac * 10 + (c - '0'); ++fracDigits; }
        }
        if (fracDigits == 1) frac *= 10;
        out = whole * 100 + frac;
        return !decimal.empty();
    };
    int64_t price = 0;
    if (!cents(pricing.price, price)) return pricing.price;
    int64_t off = 0;
    if (code->discountPercent > 0) off = (price * code->discountPercent + 50) / 100;
    else {
        if (!code->currency.empty() && code->currency != pricing.currency) return pricing.price;
        if (!cents(code->discountAmount, off)) return pricing.price;
    }
    const int64_t result = std::max<int64_t>(0, price - off);
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%lld.%02lld", static_cast<long long>(result / 100), static_cast<long long>(result % 100));   // locale-ok: a decimal point, as the catalog writes prices
    return buffer;
}

std::string DiscountLabel(const PromoCode& code) {
    if (code.discountPercent > 0) return TrF("{0}% off", code.discountPercent);
    if (!code.discountAmount.empty()) return TrF("{0} off", code.discountAmount + (code.currency.empty() ? "" : " " + code.currency));
    return {};
}

std::string PriceLabel(const Pricing& pricing, const PromoCode* code) {
    if (pricing.model == PricingModel::Free) return Tr("Free");
    const std::string discounted = DiscountedPrice(pricing, code);
    std::string label = PeriodPrice(pricing, discounted);
    if (discounted != pricing.price) label += " " + TrF("(was {0})", pricing.price);
    if (pricing.trialDays > 0) label += " " + TrN("({n}-day trial)", "({n}-day trial)", pricing.trialDays);
    return label;
}

std::string PeriodPrice(const Pricing& pricing, const std::string& amount) {
    std::string label = amount;
    if (!pricing.currency.empty()) label += " " + pricing.currency;
    if (pricing.model == PricingModel::Monthly) return TrF("{0} / month", label);
    if (pricing.model == PricingModel::Yearly) return TrF("{0} / year", label);
    return label;
}

std::string FormatBytes(uint64_t bytes) {
    // The units in the person's language (the standard set's "{0} MB" ...);
    // the number dot-decimal until the locale's number formatting exists.
    char buffer[32];
    if (bytes >= (uint64_t(1) << 30)) {
        std::snprintf(buffer, sizeof(buffer), "%.1f", bytes / double(uint64_t(1) << 30));   // locale-ok: a size shown to the user, in the classic form every store uses
        return TrF("{0} GB", std::string(buffer));
    }
    if (bytes >= (uint64_t(1) << 20)) {
        std::snprintf(buffer, sizeof(buffer), "%.1f", bytes / double(uint64_t(1) << 20));   // locale-ok: as above
        return TrF("{0} MB", std::string(buffer));
    }
    if (bytes >= 1024) return TrF("{0} KB", static_cast<unsigned long long>(bytes / 1024));
    return TrF("{0} bytes", static_cast<unsigned long long>(bytes));
}

std::string LaunchPath(const InstalledRecord& record) {
    if (record.entry.empty() || record.folder.empty()) return {};
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(record.folder) / UltraCanvas::PathFromUtf8(record.entry));
}

std::string LibraryPathVariable(OS os) {
    switch (os) {
        case OS::Windows: return "PATH";
        case OS::MacOS:   return "DYLD_LIBRARY_PATH";
        default:          return "LD_LIBRARY_PATH";
    }
}

LaunchPlan PlanLaunch(const InstalledRecord& app, const std::vector<InstalledRecord>& installed, OS os,
                      const std::string& currentLibraryPath) {
    LaunchPlan plan;
    const std::string path = LaunchPath(app);
    if (path.empty()) return plan;
    plan.workingDirectory = app.folder;
    const bool bundle = path.size() >= 4 && path.compare(path.size() - 4, 4, ".app") == 0;
    if (os == OS::MacOS && bundle) plan.argv = {"open", path};
    else plan.argv = {path};
    if (os == OS::MacOS) return plan;

    // The layer, breadth first from the app's own depends: each exact
    // version once, a component before the ones it needs in turn.
    std::vector<const InstalledRecord*> layers;
    std::set<std::string> seen;
    std::vector<Dependency> queue = app.depends;
    for (size_t next = 0; next < queue.size(); ++next) {
        const Dependency dep = queue[next];
        if (!seen.insert(dep.id + "@" + dep.version).second) continue;
        const auto it = std::find_if(installed.begin(), installed.end(), [&](const InstalledRecord& r) {
            return r.kind != ComponentKind::App && r.id == dep.id && r.version == dep.version;
        });
        if (it == installed.end()) continue;
        layers.push_back(&*it);
        queue.insert(queue.end(), it->depends.begin(), it->depends.end());
    }
    if (layers.empty()) return plan;

    // The paths are the target's, spelled as `os` spells them: a POSIX
    // component's lib/ joined with '/', whatever this host's separator is -
    // std::filesystem would join with a backslash on a Windows host, and the plan is
    // a function of `os` alone (the tests plan for every system on each).
    const char separator = os == OS::Windows ? ';' : ':';
    std::string value;
    for (const InstalledRecord* layer : layers) {
        if (!value.empty()) value += separator;
        if (os == OS::Windows) {
            value += layer->folder;
        } else {
            std::string folder = layer->folder;
            while (folder.size() > 1 && folder.back() == '/') folder.pop_back();
            value += folder + "/lib";
        }
    }
    if (!currentLibraryPath.empty()) value += separator + currentLibraryPath;
    plan.environment.emplace_back(LibraryPathVariable(os), value);
    for (const InstalledRecord* layer : layers) {
        if (layer->kind != ComponentKind::Runtime) continue;
        plan.environment.emplace_back(UltraCanvas::kRuntimeDirVariable, layer->folder);
        break;
    }
    return plan;
}

std::string LanguageFromLocale(const std::string& locale, const std::string& fallback) {
    if (locale.empty() || locale == "C" || locale == "POSIX" || locale.rfind("C.", 0) == 0) return fallback;
    std::string lang;
    for (char c : locale) {
        if (!std::isalpha(static_cast<unsigned char>(c))) break;
        lang += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (lang.size() < 2 || lang.size() > 3) return fallback;
    return lang;
}

std::string SystemLanguage() {
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        const std::string value = UltraCanvas::GetEnvUtf8(name);   // path-string-ok: GetEnvUtf8 is the UTF-8 read
        if (value.empty()) continue;
        return LanguageFromLocale(value);
    }
    return "en";
}

std::string CountryFromLocale(const std::string& locale) {
    // The subtags up to the encoding or the modifier: de_AT.UTF-8@euro -> de, AT.
    std::vector<std::string> parts(1);
    for (char c : locale) {
        if (c == '.' || c == '@') break;
        if (c == '_' || c == '-') { parts.emplace_back(); continue; }
        parts.back() += c;
    }
    // The region is the first two-letter subtag after the language; a
    // four-letter one before it is the script (zh-Hant-TW), three digits a
    // region of the world and no country (es-419).
    for (size_t i = 1; i < parts.size(); ++i) {
        const std::string& part = parts[i];
        if (part.size() != 2 || !std::isalpha(static_cast<unsigned char>(part[0])) || !std::isalpha(static_cast<unsigned char>(part[1]))) continue;
        std::string country;
        for (char c : part) country += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return country;
    }
    return {};
}

std::string CountryOfLanguageTags(const std::vector<std::string>& tags) {
    for (const std::string& tag : tags) {
        const std::string country = CountryFromLocale(tag);
        if (!country.empty()) return country;
    }
    return {};
}

std::string SystemCountry() {
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        const std::string value = UltraCanvas::GetEnvUtf8(name);   // path-string-ok: GetEnvUtf8 is the UTF-8 read
        if (value.empty()) continue;
        return CountryFromLocale(value);
    }
    return {};
}

} // namespace UltraStore
