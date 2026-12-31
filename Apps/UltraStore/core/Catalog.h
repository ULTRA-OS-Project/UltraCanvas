// Apps/UltraStore/core/Catalog.h
// The catalog: what the store knows about the apps and the shared-library
// components they run on, read from catalog.json. Apps and components share
// one shape - releases with packages per target - and a release names the
// component versions it was built against (depends), so an install is the
// app plus whatever of those the machine does not have yet.
// Version: 0.10.1 - Release::published: the moment, beside the day
// Version: 0.10.0 - rating: what the app's reviews say, as the marketplace counted them
// Version: 0.9.1 - account_url is gone: Sign in is the UltraAccount's
// Version: 0.9.0 - promote_url: the service that says which advertisements the pages show
// Version: 0.8.1 - MediaVariant::height (a variant's "height", optional)
// Version: 0.8.0 - icon_variants / screenshot_variants: a picture at fixed sizes and browser formats, for the web store
// Version: 0.7.2 - account_url: the account service the store signs in to
// Version: 0.7.1 - market_url: the marketplace service the app page reports a problem to
// Version: 0.7.0 - categories from one fixed list (StoreCategories), read case-insensitively
// Version: 0.6.0 - featured: the admin's pick for the store's hero and Editor's picks
// Version: 0.5.0 - payment_url and licence_key: the payment service the store buys through
// Version: 0.4.0 - codes: the discount and affiliate codes the store applies
// Version: 0.3.0 - schema 2: trusted_keys, the keys that may sign the next catalogs
// Version: 0.2.0 - ParseComponent / SerializeComponent for the admin backend
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraStoreTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraStore {

// The newest catalog schema this build reads. A catalog with a higher
// "schema" needs a newer UltraStore (SchemaTooNew). Schema 2 added
// trusted_keys; a schema 1 catalog is read as one without them.
inline constexpr int kSupportedSchema = 2;

// What a catalog entry is. Apps are what the store shows; a runtime is the
// general shared libraries every app needs (libUltraCanvas and what it
// loads); a library is a specialised set some apps need (VideoFX, the PDF
// plug-in, ...). Components are installed where the apps find them and
// shown only on the Installed page.
enum class ComponentKind { App, Runtime, Library };
ComponentKind ParseComponentKind(std::string_view text);
std::string   ComponentKindName(ComponentKind kind);

struct Dependency {
    std::string id;        // the component's id
    std::string version;   // the exact version the release was built against
};

struct Package {
    Target target;
    std::string minOs;     // the lowest OS version that runs it ("14.0", "10.0.19041", "2.31" glibc on Linux); empty: any
    std::string format;    // "zip", "7z", "tar.zst", "appimage"
    std::string url;       // absolute
    std::string sha256;    // 64 lower-case hex chars
    std::string entry;     // the file to launch, relative to the install folder (apps)
    uint64_t size = 0;
};

struct Release {
    std::string version;   // SemVer-like, see CompareVersions
    std::string channel;   // "stable" or "beta"
    std::string date;      // "2026-10-01"
    LocalizedText notes;
    std::vector<Dependency> depends;
    std::vector<Package> packages;
    std::string published; // "2026-10-01T14:26:37Z", for the order of two releases of one day; empty: the catalog says the day only
};

// ===== COMMERCIAL TERMS =====
// How an app is paid for. The store shows the terms; the purchase itself is
// a later milestone (see Docs/UltraStore/README.md, "Payment"), so a v1
// store installs free apps and shows the price of the others.
enum class PricingModel { Free, OneTime, Monthly, Yearly };
PricingModel ParsePricingModel(std::string_view text);   // "free" / "one-time" / "monthly" / "yearly"
std::string  PricingModelName(PricingModel model);

struct Pricing {
    PricingModel model = PricingModel::Free;
    std::string price;      // "29.90" as written, decimal point; empty for Free
    std::string currency;   // ISO 4217, "EUR"
    int trialDays = 0;      // a paid app that runs free this long first; 0: no trial
};

// How long a purchase includes updates: always, never (the bought version
// only), or until a date - after it the store shows updates as a new purchase.
enum class UpdatePeriod { Unlimited, Never, Until };   // "always" in the catalog; not Always, an X11 macro
UpdatePeriod ParseUpdatePeriod(std::string_view text);    // "always" / "never" / "until"
std::string  UpdatePeriodName(UpdatePeriod period);

struct UpdatePolicy {
    UpdatePeriod period = UpdatePeriod::Unlimited;
    std::string until;      // "2027-12-31" when period == Until
};

// Whether the store lists an app: listed on the pages, unlisted (found by
// id or link only - a beta programme, a customer-specific app), or hidden
// (served to those who have it installed, for updates, shown to no one else).
enum class Visibility { Listed, Unlisted, Hidden };
Visibility  ParseVisibility(std::string_view text);       // "listed" / "unlisted" / "hidden"
std::string VisibilityName(Visibility visibility);

// Where the app is in its life: active, deprecated (still installs, with a
// notice and the successor), or withdrawn (no new installs; existing ones
// keep updating while releases are published).
enum class Lifecycle { Active, Deprecated, Withdrawn };
Lifecycle   ParseLifecycle(std::string_view text);        // "active" / "deprecated" / "withdrawn"
std::string LifecycleName(Lifecycle lifecycle);

// ===== CATEGORIES =====
// An app is listed under categories from one fixed list, so the store can
// name each in the person's language (CategoryName, StoreQuery.h): the
// catalog writes these ids, in this order of the store's browser.
//   audio video graphics office communication internet development
//   education science finance security games system utilities
// A catalog from before the list may name one in other case or with spaces
// around it ("Office"): CategoryId reads it as the id. An id this store does
// not know - a later list's - is kept, and the store does not show it; the
// admin backend writes only the list's (CheckCategories).
const std::vector<std::string>& StoreCategories();
std::string CategoryId(std::string_view text);     // " Office" -> "office"
bool        IsStoreCategory(std::string_view id);
// Ok when every one is a StoreCategories id; else InvalidArgument naming the
// first that is not, the list in the detail.
Result<void> CheckCategories(const std::vector<std::string>& categories);

// An app or a component: the id is reverse-DNS, stable forever, the key of
// the local registry and the install folder's name.
// A picture at one size in one format, published beside the original: the
// web store asks the browser which format it decodes (AVIF, WebP) and picks
// the smallest width at or above its slot, the native store keeps the
// original. The url is relative to the catalog like every media path.
// `height` (optional in the catalog, 0 when not said) gives the picture's
// shape, so a page can size a slot of fixed height before it loads.
struct MediaVariant {
    std::string format;    // "avif", "webp", "png", "jpeg"
    int width = 0;         // pixels
    std::string url;
    int height = 0;        // pixels, 0: not said
};

// A game's facts (the catalog's "game" object on an app in the Games
// category): what the Games shop sorts by and the app page shows.
struct GameFacts {
    std::string genre;                    // "action", "puzzle", ... (GenreName), empty: not said
    std::vector<std::string> descriptors; // PEGI content descriptors: "violence", "fear", ...
    int players = 0;                      // most players at once, 0: not said
    bool localCoop = false;               // played together at one screen
    std::string controller;               // "", "none", "supported", "required"
    std::string trailer;                  // a video URL
    std::string requirementsMinimum, requirementsRecommended;
    bool demo = false;                    // the free download is a demo; buying unlocks the rest
    bool Empty() const {
        return genre.empty() && descriptors.empty() && players == 0 && !localCoop && controller.empty() &&
               trailer.empty() && requirementsMinimum.empty() && requirementsRecommended.empty() && !demo;
    }
};

// What the people who use an app gave it, as the marketplace counted their
// reviews (Server/UltraStorePortal, reviews/). Nobody types it: it comes with
// the marketplace's app object or it is not there.
struct Rating {
    std::string average;                  // "4.6", out of five
    int64_t count = 0;
    bool Empty() const { return count <= 0 || average.empty(); }
    double Value() const;                 // 4.6; 0 when Empty()
};

struct Component {
    ComponentKind kind = ComponentKind::App;
    std::string id;
    std::string publisher;
    std::string name;
    std::string license;
    std::string homepage;
    std::string icon;                     // relative to the catalog URL
    LocalizedText summary, description;
    // The language the creator wrote the texts in ("de"), and the languages
    // the server's local UltraAI translated them into: the store shows those
    // with an "automatically translated" note and offers the original.
    std::string sourceLanguage;
    std::vector<std::string> machineTranslated;
    std::vector<std::string> categories;
    std::vector<std::string> screenshots; // relative to the catalog URL
    // The pictures at fixed sizes and browser formats, when the admin backend
    // published them (icon_variants, screenshot_variants: one list per
    // screenshot, in the screenshots' order). Empty for a catalog without.
    std::vector<MediaVariant> iconVariants;
    std::vector<std::vector<MediaVariant>> screenshotVariants;
    // The admin backend's settings beyond the builds (apps; components keep
    // the defaults): the terms, the update period, the flags.
    Pricing pricing;
    UpdatePolicy updates;
    Visibility visibility = Visibility::Listed;
    Lifecycle lifecycle = Lifecycle::Active;
    std::string successor;                // the id to install instead, when deprecated / withdrawn
    std::string ageRating;                // "3", "7", "12", "16", "18" (PEGI-like), empty: everyone
    GameFacts game;                       // a game's facts; Empty() on anything else
    bool requiresAccount = false;         // the app needs a user account of its own to be useful
    bool openSource = false;              // sourceUrl shows where
    bool featured = false;                // the admin's pick: the store's hero and its Editor's picks
    std::string sourceUrl, supportUrl, privacyUrl;
    Rating rating;                        // an app's stars; Empty() until somebody reviewed it
    std::vector<std::string> tags;        // free-form, for search ("accounting", "german")
    std::vector<Release> releases;        // newest first after parsing

    // The newest release on a channel ("stable" also takes nothing else;
    // "beta" takes beta and stable). nullptr when there is none.
    const Release* Newest(std::string_view channel = "stable") const;
    // The release with exactly this version, or nullptr.
    const Release* Find(std::string_view version) const;
};

struct Publisher {
    std::string id, name, url;
};

// ===== CODES =====
// A code the buyer enters, or arrives with from an affiliate's QR code or
// link (ultrastore://code/<CODE>): a discount code takes something off the
// price; an affiliate code credits the partner it names when the purchase
// goes through, and may take something off the price as well. What the
// catalog carries is public by nature (a code is made to be passed around);
// what a partner earns stays in the admin backend. The redemption itself,
// its limits and the partner's credit are the payment service's
// (Docs/UltraStore/README.md, *Affiliates and codes*).
enum class CodeKind { Discount, Affiliate };
CodeKind    ParseCodeKind(std::string_view text);   // "discount" / "affiliate"
std::string CodeKindName(CodeKind kind);

struct PromoCode {
    std::string code;                  // as typed, case does not matter; letters, digits, '-'
    CodeKind kind = CodeKind::Discount;
    int discountPercent = 0;           // 0..100; or
    std::string discountAmount;        // a decimal, in currency
    std::string currency;              // ISO 4217; empty: the app's
    std::vector<std::string> apps;     // the ids it applies to; empty: every app
    std::string validFrom, validUntil; // "YYYY-MM-DD", either empty
    std::string affiliate;             // the partner's id (an opaque handle), for affiliate codes

    bool AppliesTo(std::string_view appId) const;
    bool ValidOn(std::string_view date) const;   // "YYYY-MM-DD"
    bool HasDiscount() const { return discountPercent > 0 || !discountAmount.empty(); }
};

// Codes compare without case and surrounding space: "anna-20" is "ANNA-20".
std::string NormalizeCode(std::string_view code);

struct Catalog {
    int schema = 0;
    uint64_t sequence = 0;
    std::string generated;
    // Schema 2: the public keys (32 bytes, lower-case hex) that may sign the
    // catalogs after this one, signed along with everything else. A store
    // that accepted this catalog trusts them beside its compiled-in keys
    // until the next accepted catalog announces its own list, so a key is
    // rotated by publishing once with the old key and the new one listed
    // here, then with the new key. The list adds; it cannot drop a
    // compiled-in key (Docs/UltraStore/README.md, *Keys*).
    std::vector<std::string> trustedKeys;
    std::vector<PromoCode> codes;       // the discount and affiliate codes in force
    // The payment service the store buys through - the UltraStore portal
    // (Server/UltraStorePortal, *Buying*), which speaks the protocol of the
    // earlier Server/UltraStorePay, removed 2026-12-04 -
    // and the hex Ed25519 key its licences are signed with; both empty when
    // the store has none, and Buy goes to the publisher's page then.
    std::string paymentUrl;
    std::string licenceKey;
    // The service the store's app page reports a problem to - the UltraStore
    // portal (POST /v1/reports), as the earlier Server/UltraStoreMarket,
    // removed 2026-12-04, took them; empty when there is none.
    std::string marketUrl;
    // The service that says which advertisements the store's pages show
    // (Promote.h; the UltraStore portal's /v1/promote); empty when the store
    // shows none.
    std::string promoteUrl;
    std::vector<Publisher> publishers;
    std::vector<Component> apps;        // kind == App
    std::vector<Component> components;  // kind == Runtime or Library

    // An app or component by id, or nullptr.
    const Component* FindApp(std::string_view id) const;
    const Component* FindComponent(std::string_view id) const;
    const Component* FindAny(std::string_view id) const;
    // A code, compared without case; nullptr when the catalog has none like it.
    const PromoCode* FindCode(std::string_view code) const;
};

// Parses catalog.json. Strict about what the store relies on (ids, versions,
// package url / sha256 / target) and lenient about the rest; a catalog whose
// schema is higher than kSupportedSchema fails with SchemaTooNew, with the
// schema number in the detail. The text is the exact bytes the signature was
// made over; nothing here changes them.
Result<Catalog> ParseCatalog(const std::string& jsonText);

// The catalog as JSON, pretty-printed: what the admin application writes and
// signs, and what the tests build their fixtures with. Releases are written
// newest first.
std::string SerializeCatalog(const Catalog& catalog);

// One component as the catalog writes it (an object of the "apps" or
// "components" array), for the admin backend's import and export: what it
// keeps is what the store reads. The kind defaults when the object names
// none. The admin backend keeps a package before it is published, when it
// has no URL yet: requirePackageUrls = false lets that through; the catalog
// itself always requires them.
Result<Component> ParseComponent(const std::string& jsonText, ComponentKind defaultKind = ComponentKind::App,
                                 bool requirePackageUrls = true);
std::string SerializeComponent(const Component& component);

} // namespace UltraStore
