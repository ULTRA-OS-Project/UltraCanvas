// Apps/UltraStore/core/StoreQuery.h
// What the window's pages show, computed without a window: the apps of a
// catalog joined with what is installed and with the package this machine
// gets, filtered by a search text, a category, "installed only" or "updates
// only", and sorted by name. The command line's `list` and the window's
// Discover, Categories, Installed and Updates pages are this one function
// with four filters, so they never disagree about what is shown or hidden.
//
// Shown or hidden follows the admin backend's settings: a *listed* app is
// always shown; an *unlisted* one only when it is installed or searched for
// by its exact id; a *hidden* one only when it is installed (it is served
// for updates); a *withdrawn* one only when it is installed (no new
// installs, existing ones keep updating).
//
// Version: 0.4.1 - the size helper documented as UltraLocalisation's FormatFileSize
// Version: 0.4.0 - PlanLaunch: the runtime layer on the library path, LibraryPathVariable
// Version: 0.3.0 - categories from the fixed list: CategoryName, PrimaryCategory; search finds the name
// Version: 0.2.1 - PeriodPrice; the texts through Tr
// Version: 0.2.0 - codes: CheckCode, DiscountedPrice, PriceLabel with a code
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Catalog.h"
#include "PackageInstaller.h"
#include "PackageResolver.h"
#include "PlatformInfo.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace UltraStore {

struct ListingFilter {
    std::string channel = "stable";
    std::string language = "en";      // for the summary the search looks into
    std::string search;               // case-insensitive, over name, id, publisher, summary, tags, categories
    std::string category;             // empty: every category
    bool onlyInstalled = false;
    bool onlyUpdates = false;         // installed, and a newer release has a package for the machine
    bool includeUnavailable = true;   // apps with no package for the machine stay listed (with the note)
};

struct AppListing {
    const Component* app = nullptr;
    Resolution resolution;            // the release and the package this machine gets
    std::string installedVersion;     // empty when the app is not installed
    std::string installedFolder;      // the current version's folder (UTF-8)
    std::string installedEntry;       // what to launch, relative to the folder
    std::string installedChannel;
    bool updateAvailable = false;     // installed, and resolution names a newer release

    bool Installed() const { return !installedVersion.empty(); }
    bool Available() const { return resolution.Available(); }
};

// The categories the listed apps are under, each once, in the order of
// StoreCategories (Catalog.h); one this store does not know is left out.
std::vector<std::string> CatalogCategories(const Catalog& catalog);

// A category's name in the person's language: "video" -> "Video",
// "audio" -> "Music and audio" (Tr, "app category|..." entries); an id the
// store does not know as it is written.
std::string CategoryName(const std::string& id);

// The first of the app's categories the store knows, or "": the one its
// card, its row and its page show.
std::string PrimaryCategory(const Component& app);

// A game's genre in the person's language: "rpg" -> "Role-playing"; an id
// the store does not know as it is written.
std::string GenreName(const std::string& id);
// A PEGI content descriptor's name: "bad-language" -> "Bad language".
std::string DescriptorName(const std::string& id);
// The controller fact: "supported" -> "Controller supported"; "" for "".
std::string ControllerName(const std::string& id);

// The apps the filter keeps, sorted by name (case-insensitive), ties by id.
std::vector<AppListing> ListApps(const Catalog& catalog, const PlatformInfo& platform,
                                 const std::vector<InstalledRecord>& installed, const ListingFilter& filter);

// One app's listing, whatever its visibility; nullptr app when the catalog
// does not have it.
AppListing ListingFor(const Catalog& catalog, const Component& app, const PlatformInfo& platform,
                      const std::vector<InstalledRecord>& installed, std::string_view channel);

// Whether a search text matches an app: every space-separated word must occur
// in the name, the id, the publisher, the summary in the language, a tag or
// a category, case-insensitively (ASCII; other scripts compare as typed).
bool MatchesSearch(const Component& app, const std::string& search, const std::string& language);

// The installed app records (kind App, current version) out of every record.
std::vector<InstalledRecord> CurrentApps(const std::vector<InstalledRecord>& records);
// The installed runtimes and libraries.
std::vector<InstalledRecord> InstalledComponents(const std::vector<InstalledRecord>& records);

// ===== codes =====
// What entering a code means for this catalog today ("YYYY-MM-DD"): the
// code when it is known and in force, else why not. A code that applies to
// other apps than the one looked at is still accepted (AppliesTo decides per
// app); the message says what it is for.
struct CodeCheck {
    const PromoCode* code = nullptr;   // nullptr: refused, see message
    std::string message;               // "20% off UltraVideo", "Unknown code", "Expired on 2026-12-31"
    bool Ok() const { return code != nullptr; }
};
CodeCheck CheckCode(const Catalog& catalog, const std::string& text, const std::string& today);

// The price after a code's discount, "23.92" (two decimals, never below
// 0.00); the price as it is when the code does not apply to the app, has no
// discount, or names another currency. Free stays free.
std::string DiscountedPrice(const Pricing& pricing, const PromoCode* code);

// "Free", "29.90 EUR", "4.99 EUR / month", with the trial when there is one;
// with a code that applies, "23.92 EUR (was 29.90)". These texts, the code's
// and the sizes below are in the person's language (Tr) in the window and
// English everywhere no catalogue is loaded (the command line, the tests).
std::string PriceLabel(const Pricing& pricing, const PromoCode* code = nullptr);
// An amount with the price's currency and period: "4.99 EUR / month".
std::string PeriodPrice(const Pricing& pricing, const std::string& amount);
// What a code takes off, for the buyer: "20% off", "5.00 EUR off"; "" when nothing.
std::string DiscountLabel(const PromoCode& code);

// "1.5 GB", "12.3 MB", "640 KB", "12 B" - in the person's formats
// (UltraLocalisation::FormatFileSize).
std::string FormatBytes(uint64_t bytes);

// The file to start for an installed app: its folder joined with its entry
// (UTF-8); empty when the record names no entry.
std::string LaunchPath(const InstalledRecord& record);

// How an installed app is started: the program and its arguments, the
// folder it starts in, and what its runtime layer adds to the environment.
struct LaunchPlan {
    std::vector<std::string> argv;    // empty: nothing to start
    std::string workingDirectory;     // the app's version folder
    std::vector<std::pair<std::string, std::string>> environment;
};

// The variable the dynamic loader searches on `os`: LD_LIBRARY_PATH (Linux
// and the other POSIX systems), PATH (Windows), DYLD_LIBRARY_PATH (macOS).
std::string LibraryPathVariable(OS os);

// The plan for starting `app` (its registry row) on `os`. argv is
// LaunchPath (a macOS bundle through `open`). The app's runtime layer - the
// components it was installed with, at the exact versions of its `depends`,
// and theirs in turn, as `installed` holds them - goes first on the library
// path, the app's own before any of theirs: a component's lib/ on Linux,
// its folder on Windows (the suite package's layouts), ahead of
// `currentLibraryPath`, the variable's value now. The first runtime among
// them is named in the framework's kRuntimeDirVariable
// (ULTRACANVAS_RUNTIME_DIR, UltraCanvasConfig.h), where the framework looks
// for media/ and UltraNet's plug-ins after the app's own folders. A dependency not installed is
// skipped (the installer put it there; nothing else can). On macOS nothing
// is added: an app there is a bundle with its own Frameworks/, and `open`
// passes no environment.
LaunchPlan PlanLaunch(const InstalledRecord& app, const std::vector<InstalledRecord>& installed, OS os,
                      const std::string& currentLibraryPath);

// The two-letter language of a POSIX locale string: "de_AT.UTF-8" -> "de",
// "pt-BR" -> "pt"; "C", "POSIX" and an empty string give the fallback.
std::string LanguageFromLocale(const std::string& locale, const std::string& fallback = "en");

// LanguageFromLocale over the environment (LC_ALL, LC_MESSAGES, LANG), "en"
// when none says.
std::string SystemLanguage();

// The country a locale or a language tag names, two capital letters:
// "de_AT.UTF-8" -> "AT", "pt-BR" -> "BR", "zh-Hant-TW" -> "TW"; "" when it
// names none ("de", "C", "es-419"). The region of somebody's language is a
// guess at where they are - the last one the store makes (Purchase.h,
// BuyerCountry).
std::string CountryFromLocale(const std::string& locale);

// The first country any of these tags names (the system's languages, best
// first), "" when none does.
std::string CountryOfLanguageTags(const std::vector<std::string>& tags);

// CountryFromLocale over the environment (LC_ALL, LC_MESSAGES, LANG), ""
// when none says.
std::string SystemCountry();

} // namespace UltraStore
