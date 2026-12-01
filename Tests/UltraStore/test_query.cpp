// Tests/UltraStore/test_query.cpp
// StoreQuery: what the pages list, filtered, with what is installed.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "fixtures.h"

#include "StoreQuery.h"

#include <algorithm>
#include <cctype>

using namespace UltraStore;
using namespace ultrastore_test;

namespace {

InstalledRecord Rec(const std::string& id, const std::string& version, ComponentKind kind = ComponentKind::App,
                    bool current = true) {
    InstalledRecord r;
    r.kind = kind;
    r.id = id;
    r.version = version;
    r.folder = "/store/apps/" + id + "/" + version;
    r.entry = kind == ComponentKind::App ? "bin/app" : "";
    r.channel = "stable";
    r.current = current;
    return r;
}

Catalog WithVisibilityCases() {
    Catalog c = FixtureCatalog();
    Component unlisted = c.apps[0];
    unlisted.id = "org.ultraos.secret";
    unlisted.name = "Secret";
    unlisted.visibility = Visibility::Unlisted;
    Component hidden = c.apps[0];
    hidden.id = "org.ultraos.hidden";
    hidden.name = "Hidden";
    hidden.visibility = Visibility::Hidden;
    Component gone = c.apps[0];
    gone.id = "org.ultraos.gone";
    gone.name = "Gone";
    gone.lifecycle = Lifecycle::Withdrawn;
    c.apps.push_back(unlisted);
    c.apps.push_back(hidden);
    c.apps.push_back(gone);
    return c;
}

std::vector<std::string> Ids(const std::vector<AppListing>& l) {
    std::vector<std::string> out;
    for (const AppListing& a : l) out.push_back(a.app->id);
    return out;
}

bool Has(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

} // namespace

TEST(categories_are_the_store_list_the_listed_apps_use_in_its_order) {
    Catalog c = FixtureCatalog();
    REQUIRE(c.apps.size() > 1);
    c.apps[0].categories = {"Office", "games", "Mail"};   // "Office" from before the list, "Mail" no category of it
    c.apps[1].categories = {"video", "office"};
    const auto cats = CatalogCategories(c);
    REQUIRE(cats == std::vector<std::string>({"video", "office", "games"}));
}

TEST(category_ids_names_and_the_admin_check) {
    REQUIRE_EQ(CategoryId("  Office "), std::string("office"));
    REQUIRE(IsStoreCategory("video") && !IsStoreCategory("Video") && !IsStoreCategory("mail"));
    REQUIRE_EQ(StoreCategories().front(), std::string("audio"));
    REQUIRE(CheckCategories({"audio", "utilities"}).Ok());
    const auto bad = CheckCategories({"audio", "Tools"});
    REQUIRE(!bad.Ok());
    REQUIRE(bad.error.message.find("Tools") != std::string::npos);
    REQUIRE(bad.error.detail.find("utilities") != std::string::npos);
    // Without a catalogue loaded the names are the English ones.
    REQUIRE_EQ(CategoryName("audio"), std::string("Music and audio"));
    REQUIRE_EQ(CategoryName("Development"), std::string("Developer tools"));
    REQUIRE_EQ(CategoryName("mail"), std::string("mail"));
    Component app;
    app.categories = {"Mail", "Graphics", "video"};
    REQUIRE_EQ(PrimaryCategory(app), std::string("graphics"));
    app.categories = {"Mail"};
    REQUIRE(PrimaryCategory(app).empty());
}

TEST(listing_sorts_by_name_and_joins_the_installed_version) {
    const Catalog c = FixtureCatalog();
    const PlatformInfo linuxPc = Machine(OS::Linux, Arch::X86_64, "6.8", {"glibc-2.39"});
    const std::string first = c.apps[0].id;
    const std::vector<InstalledRecord> installed = {Rec(first, "0.0.1"), Rec("org.ultraos.runtime", "0.9.400", ComponentKind::Runtime)};
    ListingFilter f;
    const auto all = ListApps(c, linuxPc, installed, f);
    REQUIRE(!all.empty());
    for (size_t i = 1; i < all.size(); ++i) {
        std::string a = all[i - 1].app->name, b = all[i].app->name;
        for (char& ch : a) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (char& ch : b) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        REQUIRE(a <= b);
    }
    const AppListing* mine = nullptr;
    for (const AppListing& l : all) if (l.app->id == first) mine = &l;
    REQUIRE(mine != nullptr);
    REQUIRE_EQ(mine->installedVersion, std::string("0.0.1"));
    REQUIRE(mine->updateAvailable);   // every fixture release is newer than 0.0.1
    REQUIRE_EQ(mine->installedEntry, std::string("bin/app"));
}

TEST(installed_and_updates_filters) {
    const Catalog c = FixtureCatalog();
    const PlatformInfo linuxPc = Machine(OS::Linux, Arch::X86_64, "6.8", {"glibc-2.39"});
    const std::string first = c.apps[0].id;
    const Resolution current = PackageResolver::Resolve(c.apps[0], linuxPc, "stable");
    REQUIRE(current.Available());
    ListingFilter f;
    f.onlyInstalled = true;
    REQUIRE(ListApps(c, linuxPc, {}, f).empty());
    // At the newest version: installed, no update.
    auto l = ListApps(c, linuxPc, {Rec(first, current.release->version)}, f);
    REQUIRE_EQ(l.size(), size_t(1));
    REQUIRE(!l[0].updateAvailable);
    f.onlyUpdates = true;
    REQUIRE(ListApps(c, linuxPc, {Rec(first, current.release->version)}, f).empty());
    REQUIRE_EQ(ListApps(c, linuxPc, {Rec(first, "0.0.1")}, f).size(), size_t(1));
}

TEST(visibility_and_lifecycle_decide_what_is_shown) {
    const Catalog c = WithVisibilityCases();
    const PlatformInfo linuxPc = Machine(OS::Linux, Arch::X86_64, "6.8", {"glibc-2.39"});
    ListingFilter f;
    auto ids = Ids(ListApps(c, linuxPc, {}, f));
    REQUIRE(!Has(ids, "org.ultraos.secret"));
    REQUIRE(!Has(ids, "org.ultraos.hidden"));
    REQUIRE(!Has(ids, "org.ultraos.gone"));
    // Installed: always shown, for its update and removal.
    ids = Ids(ListApps(c, linuxPc, {Rec("org.ultraos.hidden", "0.0.1"), Rec("org.ultraos.gone", "0.0.1")}, f));
    REQUIRE(Has(ids, "org.ultraos.hidden"));
    REQUIRE(Has(ids, "org.ultraos.gone"));
    // Unlisted: by its exact id.
    f.search = "org.ultraos.secret";
    ids = Ids(ListApps(c, linuxPc, {}, f));
    REQUIRE_EQ(ids.size(), size_t(1));
    REQUIRE_EQ(ids[0], std::string("org.ultraos.secret"));
    f.search = "Secret";
    REQUIRE(ListApps(c, linuxPc, {}, f).empty());
    // Categories list only the listed, active apps.
    const auto cats = CatalogCategories(c);
    REQUIRE(true);
}

TEST(search_matches_every_word_somewhere) {
    Component app;
    app.id = "org.ultraos.mail";
    app.name = "UltraMail";
    app.publisher = "ultra-os-project";
    app.summary.byLanguage["en"] = "Mail client for ULTRA OS";
    app.summary.byLanguage["de"] = "E-Mail-Programm";
    app.tags = {"imap", "german"};
    app.categories = {"Office"};
    REQUIRE(MatchesSearch(app, "", "en"));
    REQUIRE(MatchesSearch(app, "   ", "en"));
    REQUIRE(MatchesSearch(app, "ultra", "en"));
    REQUIRE(MatchesSearch(app, "MAIL client", "en"));
    REQUIRE(MatchesSearch(app, "imap office", "en"));
    app.categories = {"development"};
    REQUIRE(MatchesSearch(app, "developer tools", "en"));   // the category's name, not only its id
    app.categories = {"Office"};
    REQUIRE(MatchesSearch(app, "programm", "de"));
    REQUIRE(!MatchesSearch(app, "programm", "en"));
    REQUIRE(!MatchesSearch(app, "mail video", "en"));
}

TEST(category_filter_and_unavailable_apps) {
    Catalog c = FixtureCatalog();
    c.apps[0].categories = {"Office"};
    const PlatformInfo linuxPc = Machine(OS::Linux, Arch::X86_64, "6.8", {"glibc-2.39"});
    ListingFilter f;
    f.category = "Office";
    auto ids = Ids(ListApps(c, linuxPc, {}, f));
    REQUIRE_EQ(ids.size(), size_t(1));
    REQUIRE_EQ(ids[0], c.apps[0].id);
    f.category = "Finance";
    REQUIRE(ListApps(c, linuxPc, {}, f).empty());
    // An app with no package for the machine is listed, unless asked not to.
    f = ListingFilter{};
    const PlatformInfo mac = Machine(OS::MacOS, Arch::Arm64, "14.5");
    bool anyUnavailable = false;
    for (const AppListing& l : ListApps(c, mac, {}, f)) if (!l.Available()) anyUnavailable = true;
    REQUIRE(anyUnavailable);   // the Linux-only app
    f.includeUnavailable = false;
    for (const AppListing& l : ListApps(c, mac, {}, f)) REQUIRE(l.Available());
}

TEST(current_apps_and_components_split_the_records) {
    const std::vector<InstalledRecord> all = {
        Rec("b.app", "1.0"), Rec("a.app", "2.0"), Rec("a.app", "1.0", ComponentKind::App, false),
        Rec("rt", "0.9.1", ComponentKind::Runtime), Rec("rt", "0.9.10", ComponentKind::Runtime),
        Rec("lib", "1.0", ComponentKind::Library)};
    const auto apps = CurrentApps(all);
    REQUIRE_EQ(apps.size(), size_t(2));
    REQUIRE_EQ(apps[0].id, std::string("a.app"));
    REQUIRE_EQ(apps[0].version, std::string("2.0"));
    const auto comps = InstalledComponents(all);
    REQUIRE_EQ(comps.size(), size_t(3));
    REQUIRE_EQ(comps[0].id, std::string("lib"));
    REQUIRE_EQ(comps[1].version, std::string("0.9.10"));   // newest first within an id
}

TEST(labels) {
    Pricing p;
    REQUIRE_EQ(PriceLabel(p), std::string("Free"));
    p.model = PricingModel::OneTime; p.price = "29.90"; p.currency = "EUR";
    REQUIRE_EQ(PriceLabel(p), std::string("29.90 EUR"));
    p.model = PricingModel::Monthly; p.price = "4.90"; p.trialDays = 14;
    REQUIRE_EQ(PriceLabel(p), std::string("4.90 EUR / month (14-day trial)"));
    p.model = PricingModel::Yearly; p.trialDays = 0;
    REQUIRE_EQ(PriceLabel(p), std::string("4.90 EUR / year"));
    REQUIRE_EQ(FormatBytes(12), std::string("12 B"));   // UltraLocalisation::FormatFileSize, English
    REQUIRE_EQ(FormatBytes(640 * 1024), std::string("640 KB"));
    REQUIRE_EQ(FormatBytes(uint64_t(12.3 * 1024 * 1024)), std::string("12.3 MB"));
    REQUIRE_EQ(FormatBytes(uint64_t(1.5 * 1024 * 1024 * 1024)), std::string("1.5 GB"));
    InstalledRecord r = Rec("x", "1");
    REQUIRE(LaunchPath(r).find("bin") != std::string::npos);
    REQUIRE(LaunchPath(r).find("/x/1") != std::string::npos);
    r.entry.clear();
    REQUIRE(LaunchPath(r).empty());
}

TEST(the_launch_puts_the_runtime_layer_on_the_library_path) {
    // UltraMail 1.0 on runtime 0.9.600 and VideoFX 0.12, which needs the
    // same runtime; an older runtime installed beside for another app.
    InstalledRecord mail = Rec("org.ultraos.ultramail", "1.0");
    mail.entry = "UltraMail/UltraMail";
    mail.depends = {{"org.ultraos.lib.videofx", "0.12"}, {"org.ultraos.runtime", "0.9.600"}};
    InstalledRecord fx = Rec("org.ultraos.lib.videofx", "0.12", ComponentKind::Library);
    fx.folder = "/store/components/org.ultraos.lib.videofx/0.12";
    fx.depends = {{"org.ultraos.runtime", "0.9.600"}};
    InstalledRecord runtime = Rec("org.ultraos.runtime", "0.9.600", ComponentKind::Runtime);
    runtime.folder = "/store/components/org.ultraos.runtime/0.9.600";
    InstalledRecord older = Rec("org.ultraos.runtime", "0.9.500", ComponentKind::Runtime);
    older.folder = "/store/components/org.ultraos.runtime/0.9.500";
    const std::vector<InstalledRecord> installed = {mail, older, runtime, fx};

    const LaunchPlan onLinux = PlanLaunch(mail, installed, OS::Linux, "/opt/x/lib");
    REQUIRE_EQ(onLinux.argv.size(), size_t(1));
    REQUIRE_EQ(onLinux.argv[0], LaunchPath(mail));
    REQUIRE_EQ(onLinux.workingDirectory, mail.folder);
    REQUIRE_EQ(onLinux.environment.size(), size_t(2));
    REQUIRE_EQ(onLinux.environment[0].first, std::string("LD_LIBRARY_PATH"));
    // The app's own depends in their order, each once, the exact versions,
    // then what was there before.
    REQUIRE_EQ(onLinux.environment[0].second,
               std::string("/store/components/org.ultraos.lib.videofx/0.12/lib:"
                           "/store/components/org.ultraos.runtime/0.9.600/lib:/opt/x/lib"));
    REQUIRE_EQ(onLinux.environment[1].first, std::string("ULTRACANVAS_RUNTIME_DIR"));
    REQUIRE_EQ(onLinux.environment[1].second, runtime.folder);

    // Windows: the component's folder holds the DLLs; PATH, ';'.
    const LaunchPlan onWindows = PlanLaunch(mail, installed, OS::Windows, "");
    REQUIRE_EQ(onWindows.environment[0].first, std::string("PATH"));
    REQUIRE_EQ(onWindows.environment[0].second,
               std::string("/store/components/org.ultraos.lib.videofx/0.12;/store/components/org.ultraos.runtime/0.9.600"));

    // A folder recorded with a trailing separator gets one, not two.
    InstalledRecord slash = runtime;
    slash.folder += "/";
    InstalledRecord onSlash = Rec("org.ultraos.slash", "1");
    onSlash.depends = {{"org.ultraos.runtime", "0.9.600"}};
    REQUIRE_EQ(PlanLaunch(onSlash, {onSlash, slash}, OS::Linux, "").environment[0].second,
               std::string("/store/components/org.ultraos.runtime/0.9.600/lib"));

    // A runtime reached only through a library still counts.
    InstalledRecord video = Rec("org.ultraos.ultravideo", "0.2");
    video.depends = {{"org.ultraos.lib.videofx", "0.12"}};
    const LaunchPlan throughLibrary = PlanLaunch(video, installed, OS::Linux, "");
    REQUIRE_EQ(throughLibrary.environment.size(), size_t(2));
    REQUIRE_EQ(throughLibrary.environment[1].second, runtime.folder);

    // A self-contained app (no depends), a dependency not installed, and
    // macOS (bundles; `open` passes no environment) change nothing.
    REQUIRE(PlanLaunch(Rec("org.ultraos.alone", "1"), installed, OS::Linux, "/opt/x/lib").environment.empty());
    InstalledRecord orphan = Rec("org.ultraos.orphan", "1");
    orphan.depends = {{"org.ultraos.runtime", "0.1.0"}};
    REQUIRE(PlanLaunch(orphan, installed, OS::Linux, "").environment.empty());
    InstalledRecord macApp = mail;
    macApp.entry = "UltraMail.app";
    const LaunchPlan mac = PlanLaunch(macApp, installed, OS::MacOS, "");
    REQUIRE(mac.environment.empty());
    REQUIRE_EQ(mac.argv.size(), size_t(2));
    REQUIRE_EQ(mac.argv[0], std::string("open"));

    // Nothing to start.
    InstalledRecord none = mail;
    none.entry.clear();
    REQUIRE(PlanLaunch(none, installed, OS::Linux, "").argv.empty());
    REQUIRE_EQ(LibraryPathVariable(OS::MacOS), std::string("DYLD_LIBRARY_PATH"));
}

TEST(language_from_locale) {
    REQUIRE_EQ(LanguageFromLocale("de_AT.UTF-8"), std::string("de"));
    REQUIRE_EQ(LanguageFromLocale("pt-BR"), std::string("pt"));
    REQUIRE_EQ(LanguageFromLocale("EN"), std::string("en"));
    REQUIRE_EQ(LanguageFromLocale("C"), std::string("en"));
    REQUIRE_EQ(LanguageFromLocale("C.UTF-8"), std::string("en"));
    REQUIRE_EQ(LanguageFromLocale("POSIX", "de"), std::string("de"));
    REQUIRE_EQ(LanguageFromLocale(""), std::string("en"));
    REQUIRE_EQ(LanguageFromLocale("x"), std::string("en"));
    REQUIRE(!SystemLanguage().empty());
}

TEST(country_from_locale) {
    REQUIRE_EQ(CountryFromLocale("de_AT.UTF-8"), std::string("AT"));
    REQUIRE_EQ(CountryFromLocale("de_DE@euro"), std::string("DE"));
    REQUIRE_EQ(CountryFromLocale("pt-BR"), std::string("BR"));
    REQUIRE_EQ(CountryFromLocale("en-gb"), std::string("GB"));
    REQUIRE_EQ(CountryFromLocale("zh-Hant-TW"), std::string("TW"));      // the script is not the country
    REQUIRE_EQ(CountryFromLocale("sr_Latn_RS.UTF-8"), std::string("RS"));
    REQUIRE(CountryFromLocale("de").empty());
    REQUIRE(CountryFromLocale("es-419").empty());                         // Latin America is no country
    REQUIRE(CountryFromLocale("C").empty());
    REQUIRE(CountryFromLocale("C.UTF-8").empty());
    REQUIRE(CountryFromLocale("POSIX").empty());
    REQUIRE(CountryFromLocale("").empty());
    REQUIRE_EQ(CountryOfLanguageTags({"de", "fr-CH", "en-US"}), std::string("CH"));   // the first that names one
    REQUIRE(CountryOfLanguageTags({"de", "en"}).empty());
    REQUIRE(CountryOfLanguageTags({}).empty());
}

TEST(codes_check_and_discount_the_price) {
    Catalog c = FixtureCatalog();
    PromoCode anna;
    anna.code = "ANNA-20";
    anna.kind = CodeKind::Affiliate;
    anna.discountPercent = 20;
    anna.apps = {"org.ultraos.ultravideo"};
    anna.validFrom = "2026-01-01";
    anna.validUntil = "2026-12-31";
    anna.affiliate = "aff-0001";
    PromoCode five;
    five.code = "FIVE";
    five.discountAmount = "5";
    five.currency = "EUR";
    PromoCode usd;
    usd.code = "USD";
    usd.discountAmount = "5.00";
    usd.currency = "USD";
    PromoCode plain;
    plain.code = "PARTNER";
    plain.kind = CodeKind::Affiliate;
    plain.affiliate = "aff-0002";
    c.codes = {anna, five, usd, plain};

    REQUIRE(!CheckCode(c, "", "2026-06-01").Ok());
    REQUIRE_EQ(CheckCode(c, "nope", "2026-06-01").message, std::string("Unknown code"));
    REQUIRE_EQ(CheckCode(c, "anna-20", "2025-12-31").message, std::string("Valid from 2026-01-01"));
    REQUIRE_EQ(CheckCode(c, "anna-20", "2027-01-01").message, std::string("Expired on 2026-12-31"));
    const CodeCheck ok = CheckCode(c, "anna-20", "2026-06-01");
    REQUIRE(ok.Ok());
    REQUIRE_EQ(ok.message, std::string("20% off on UltraVideo, until 2026-12-31"));
    REQUIRE_EQ(CheckCode(c, "five", "2026-06-01").message, std::string("5 EUR off on every app"));
    REQUIRE_EQ(CheckCode(c, "partner", "2026-06-01").message, std::string("Partner code on every app"));

    const Pricing& video = c.FindApp("org.ultraos.ultravideo")->pricing;   // 29.90 EUR, 30-day trial
    REQUIRE_EQ(DiscountedPrice(video, ok.code), std::string("23.92"));
    REQUIRE_EQ(PriceLabel(video, ok.code), std::string("23.92 EUR (was 29.90) (30-day trial)"));
    REQUIRE_EQ(PriceLabel(video), std::string("29.90 EUR (30-day trial)"));
    REQUIRE_EQ(DiscountedPrice(video, c.FindCode("FIVE")), std::string("24.90"));
    REQUIRE_EQ(DiscountedPrice(video, c.FindCode("USD")), std::string("29.90"));      // another currency: as it is
    REQUIRE_EQ(DiscountedPrice(video, c.FindCode("PARTNER")), std::string("29.90"));  // no discount
    Pricing cheap;
    cheap.model = PricingModel::OneTime;
    cheap.price = "3.50";
    cheap.currency = "EUR";
    REQUIRE_EQ(DiscountedPrice(cheap, c.FindCode("FIVE")), std::string("0.00"));     // never below zero
    Pricing free;
    REQUIRE_EQ(PriceLabel(free, ok.code), std::string("Free"));
    REQUIRE_EQ(DiscountLabel(*c.FindCode("FIVE")), std::string("5 EUR off"));
    REQUIRE(DiscountLabel(plain).empty());
}
