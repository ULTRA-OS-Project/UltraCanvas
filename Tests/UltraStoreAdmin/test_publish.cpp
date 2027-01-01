// Tests/UltraStoreAdmin/test_publish.cpp
// The whole way: the database, the package store, the key, the publish
// folder, and the store's own reader and verifier over the result.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "admin_helpers.h"

#include "CatalogPublisher.h"
#include "CatalogSite.h"
#include "WebStoreHtml.h"
#include "KeyVault.h"
#include "PackageStore.h"
#include "Verifier.h"
#include "WebSite.h"

#include "UltraCrypt/UltraCryptCore.h"
#if __has_include("UltraSite/UltraSite.h")
#include "UltraSite/UltraSite.h"
#define ULTRASTOREADMIN_TEST_HTML_STORE 1
#endif

#include <algorithm>
#include <cstdlib>
#include <filesystem>

using namespace UltraStoreAdmin;
using namespace admin_test;

TEST(the_catalog_is_built_with_the_published_urls) {
    const std::string dir = TempDir("build");
    AdminDatabase db;
    REQUIRE(db.Open(Join(dir, "admin.sqlite")).Ok());
    REQUIRE(db.SetSetting("catalog.base_url", "https://store.example/v1/").Ok());
    REQUIRE(db.PutPublisher({"ultra-os-project", "ULTRA OS Project", ""}).Ok());
    UltraStore::Component hello = HelloApp();
    UltraStore::Component runtime = Runtime();
    UltraStore::Component empty = HelloApp();
    empty.id = "org.ultraos.empty";
    empty.releases.clear();
    REQUIRE(db.PutComponent(hello).Ok());
    REQUIRE(db.PutComponent(runtime).Ok());
    REQUIRE(db.PutComponent(empty).Ok());
    PackageFile f;
    f.sha256 = std::string(64, 'a');
    f.file = Join(dir, "hello.zip");
    f.size = 999;
    f.format = "zip";
    REQUIRE(db.PutPackageFile(f).Ok());
    PublishOptions options;
    options.generatedAt = "2026-10-27T10:00:00Z";
    std::vector<std::string> warnings;
    const auto built = BuildCatalog(db, options, &warnings);
    REQUIRE(built.Ok());
    const UltraStore::Catalog& c = built.Value();
    REQUIRE_EQ(c.sequence, uint64_t(1));
    REQUIRE_EQ(c.generated, std::string("2026-10-27T10:00:00Z"));
    REQUIRE_EQ(c.apps.size(), size_t(1));          // the one without a release is left out
    REQUIRE_EQ(c.components.size(), size_t(0));    // the runtime has no file behind its package: left out, warned
    REQUIRE_EQ(c.apps[0].releases[0].packages[0].url, std::string("https://store.example/v1/packages/") + std::string(64, 'a') + ".zip");
    REQUIRE_EQ(c.apps[0].releases[0].packages[0].size, uint64_t(999));   // measured, not typed
    bool warnedEmpty = false, warnedRuntimeFile = false;
    for (const std::string& w : warnings) {
        if (w.find("org.ultraos.empty") != std::string::npos) warnedEmpty = true;
        if (w.find("org.ultraos.runtime") != std::string::npos && w.find("no file") != std::string::npos) warnedRuntimeFile = true;
    }
    REQUIRE(warnedEmpty);
    REQUIRE(warnedRuntimeFile);
    // A restricted package goes to restricted/.
    f.access = "restricted";
    REQUIRE(db.PutPackageFile(f).Ok());
    REQUIRE(BuildCatalog(db, options).Value().apps[0].releases[0].packages[0].url.find("/restricted/") != std::string::npos);
    REQUIRE_EQ(PublishedPackagePath(f), "restricted/" + f.sha256 + ".zip");
    // A restricted package on an app with a trial: Try would fail, so publish warns.
    hello.pricing.model = UltraStore::PricingModel::OneTime;
    hello.pricing.price = "9.90";
    hello.pricing.currency = "EUR";
    hello.pricing.trialDays = 14;
    REQUIRE(db.PutComponent(hello).Ok());
    warnings.clear();
    REQUIRE(BuildCatalog(db, options, &warnings).Ok());
    bool warnedTrial = false;
    for (const std::string& w : warnings) if (w.find("14-day trial") != std::string::npos) warnedTrial = true;
    REQUIRE(warnedTrial);
    RemoveDir(dir);
}

TEST(publish_writes_what_the_store_reads_and_verifies) {
    if (!UltraCrypt_IsAvailable()) SKIP("no crypto backend");
    const std::string dir = TempDir("publish");
    AdminDatabase db;
    REQUIRE(db.Open(Join(dir, "admin.sqlite")).Ok());
    REQUIRE(db.SetSetting("catalog.base_url", "https://store.example/v1").Ok());
    REQUIRE(db.PutPublisher({"ultra-os-project", "ULTRA OS Project", ""}).Ok());
    // A real package file through the package store, so the hash is measured.
    const std::string zip = Join(dir, "hello-1.0.0.zip");
    REQUIRE(WriteFile(zip, "hello bytes"));
    const auto imported = ImportPackage(zip, Join(dir, "packages"));
    REQUIRE(imported.Ok());
    UltraStore::Component hello = HelloApp();
    hello.releases[0].packages[0].sha256 = imported.Value().sha256;
    hello.releases[0].depends.clear();
    hello.icon = "media/org.ultraos.hello/icon.png";
    hello.screenshots = {"media/org.ultraos.hello/shot.png", "https://cdn.example/far.png"};
    // The web store's sizes: copied beside the original; the one over its
    // budget is listed in the warnings.
    hello.iconVariants = {{"webp", 64, "media/org.ultraos.hello/icon-64.webp"}, {"webp", 256, "media/org.ultraos.hello/icon-256.webp"}};
    REQUIRE(db.PutComponent(hello).Ok());
    PackageFile f;
    f.sha256 = imported.Value().sha256;
    f.file = imported.Value().file;
    f.size = imported.Value().size;
    f.format = imported.Value().format;
    REQUIRE(db.PutPackageFile(f).Ok());
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(Join(dir, "media/org.ultraos.hello")));
    REQUIRE(WriteFile(Join(dir, "media/org.ultraos.hello/icon.png"), "PNG"));
    REQUIRE(WriteFile(Join(dir, "media/org.ultraos.hello/icon-64.webp"), "WEBP"));
    REQUIRE(WriteFile(Join(dir, "media/org.ultraos.hello/icon-256.webp"), std::string(13 * 1024, 'x')));   // over the 12 KB budget
    const auto key = NewSigningKey("pass", KeyCost::Fast());
    REQUIRE(key.Ok());
    const auto added = db.AddKey("test", key.Value().publicKeyHex, key.Value().sealed.Bytes());
    REQUIRE(added.Ok());

    PublishOptions options;
    options.outDirUtf8 = Join(dir, "out");
    options.mediaRootUtf8 = dir;   // the catalog's media/<id>/<file> is relative to the store folder
    options.generatedAt = "2026-10-27T10:00:00Z";
    REQUIRE(!Publish(db, added.Value().id, "wrong", options).Ok());
    REQUIRE_EQ(db.Sequence(), uint64_t(0));   // nothing recorded on failure
    const auto report = Publish(db, added.Value().id, "pass", options);
    REQUIRE(report.Ok());
    const PublishReport& r = report.Value();
    REQUIRE_EQ(r.sequence, uint64_t(1));
    REQUIRE_EQ(r.apps, size_t(1));
    REQUIRE_EQ(r.packagesCopied, size_t(1));
    // The icon's two sizes (the catalog's icon is the larger WebP, copied
    // once; the PNG imported is not published); the screenshot is missing
    // (warned), the far one is a URL.
    REQUIRE_EQ(r.mediaCopied, size_t(2));
    // The variants have no heights (a store from before): made again from the
    // original, which here does not decode - they stay, with a warning.
    REQUIRE_EQ(r.mediaRefreshed, size_t(0));
    bool warnedShot = false, warnedBudget = false, warnedDecode = false;
    for (const std::string& w : r.warnings) {
        if (w.find("icon.png") != std::string::npos && w.find("does not decode") != std::string::npos) warnedDecode = true;
        if (w.find("shot.png") != std::string::npos) warnedShot = true;
        if (w.find("icon-256.webp") != std::string::npos && w.find("over the 12 KB budget") != std::string::npos) warnedBudget = true;
    }
    REQUIRE(warnedShot);
    REQUIRE(warnedBudget);
    REQUIRE(warnedDecode);
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "media/org.ultraos.hello/icon-64.webp")), std::string("WEBP"));
    REQUIRE_EQ(db.Sequence(), uint64_t(1));
    REQUIRE_EQ(db.Setting("catalog.published_at"), std::string("2026-10-27T10:00:00Z"));
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "packages/" + f.sha256 + ".zip")), std::string("hello bytes"));
    REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "media/org.ultraos.hello/icon.png"))));

    // The store's side: parse, verify with the exported public key, resolve.
    const std::string bytes = ReadFile(r.catalogPath);
    const std::string sig = ReadFile(r.signaturePath);
    std::vector<uint8_t> signature, publicKey;
    REQUIRE(UltraStore::ParseSignatureFile(sig, signature));
    REQUIRE(UltraStore::FromHex(r.publicKeyHex, publicKey));
    REQUIRE(UltraStore::VerifyCatalogSignature(bytes, signature, {publicKey}).Ok());
    const auto parsed = UltraStore::ParseCatalog(bytes);
    REQUIRE(parsed.Ok());
    REQUIRE_EQ(parsed.Value().sequence, uint64_t(1));
    REQUIRE_EQ(parsed.Value().apps[0].releases[0].packages[0].url, "https://store.example/v1/packages/" + f.sha256 + ".zip");
    REQUIRE_EQ(parsed.Value().apps[0].icon, std::string("media/org.ultraos.hello/icon-256.webp"));   // the largest WebP
    REQUIRE_EQ(parsed.Value().apps[0].iconVariants.size(), size_t(2));   // the catalog names the sizes
    // Schema 2: the catalog announces every active key, so a store that
    // accepted it trusts the next key before the binary carrying it ships.
    REQUIRE_EQ(parsed.Value().schema, 2);
    REQUIRE_EQ(parsed.Value().trustedKeys.size(), size_t(1));
    REQUIRE_EQ(parsed.Value().trustedKeys[0], r.publicKeyHex);
    // Another key does not verify it.
    const auto other = NewSigningKey("x", KeyCost::Fast());
    std::vector<uint8_t> otherPk;
    REQUIRE(UltraStore::FromHex(other.Value().publicKeyHex, otherPk));
    REQUIRE(!UltraStore::VerifyCatalogSignature(bytes, signature, {otherPk}).Ok());
    // A second key, made for the rotation: the next publish (sequence 2,
    // still signed by the first) announces both; once the first is retired
    // it refuses to sign and drops out of the list, and the second signs.
    const auto next = NewSigningKey("next", KeyCost::Fast());
    const auto nextAdded = db.AddKey("next", next.Value().publicKeyHex, next.Value().sealed.Bytes());
    REQUIRE(nextAdded.Ok());
    const auto second = Publish(db, added.Value().id, "pass", options);
    REQUIRE_EQ(second.Value().sequence, uint64_t(2));
    const auto announced = UltraStore::ParseCatalog(ReadFile(second.Value().catalogPath)).Value().trustedKeys;
    REQUIRE_EQ(announced.size(), size_t(2));
    REQUIRE(std::find(announced.begin(), announced.end(), next.Value().publicKeyHex) != announced.end());
    REQUIRE(db.RetireKey(added.Value().id).Ok());
    REQUIRE(!Publish(db, added.Value().id, "pass", options).Ok());
    const auto third = Publish(db, nextAdded.Value().id, "next", options);
    REQUIRE(third.Ok());
    const auto afterRetire = UltraStore::ParseCatalog(ReadFile(third.Value().catalogPath)).Value().trustedKeys;
    REQUIRE_EQ(afterRetire.size(), size_t(1));
    REQUIRE_EQ(afterRetire[0], next.Value().publicKeyHex);
    RemoveDir(dir);
}

TEST(publish_lays_the_web_store_beside_the_catalog) {
    if (!UltraCrypt_IsAvailable()) SKIP("no crypto backend");
    const std::string dir = TempDir("website");
    AdminDatabase db;
    REQUIRE(db.Open(Join(dir, "admin.sqlite")).Ok());
    REQUIRE(db.SetSetting("catalog.base_url", "https://store.example").Ok());
    REQUIRE(db.SetSetting("store.contact", "https://store.example/contact").Ok());
    REQUIRE(db.SetSetting("web.store_download_url", "https://ultraos.eu/ultrastore").Ok());
    REQUIRE(db.PutPublisher({"ultra-os-project", "ULTRA OS Project", ""}).Ok());
    const std::string zip = Join(dir, "hello-1.0.0.zip");
    REQUIRE(WriteFile(zip, "hello bytes"));
    const auto imported = ImportPackage(zip, Join(dir, "packages"));
    REQUIRE(imported.Ok());
    UltraStore::Component hello = HelloApp();
    hello.releases[0].packages[0].sha256 = imported.Value().sha256;
    hello.releases[0].depends.clear();
    hello.categories = {"utilities"};
    hello.featured = true;
    hello.summary.byLanguage["de"] = "Sagt hallo";
    hello.icon = "media/org.ultraos.hello/icon.png";
    hello.iconVariants = {{"webp", 64, "media/org.ultraos.hello/icon-64.webp"}, {"webp", 128, "media/org.ultraos.hello/icon-128.webp"}, {"avif", 256, "media/org.ultraos.hello/icon-256.avif"}};
    REQUIRE(db.PutComponent(hello).Ok());
    UltraStore::Component hidden = HelloApp();
    hidden.id = "org.ultraos.secret";
    hidden.name = "Secret";
    hidden.visibility = UltraStore::Visibility::Hidden;
    hidden.releases[0].packages[0].sha256 = imported.Value().sha256;
    hidden.releases[0].depends.clear();
    REQUIRE(db.PutComponent(hidden).Ok());
    PackageFile f;
    f.sha256 = imported.Value().sha256;
    f.file = imported.Value().file;
    f.size = imported.Value().size;
    f.format = imported.Value().format;
    REQUIRE(db.PutPackageFile(f).Ok());
    const auto key = NewSigningKey("pass", KeyCost::Fast());
    const auto added = db.AddKey("test", key.Value().publicKeyHex, key.Value().sealed.Bytes());
    REQUIRE(added.Ok());
    PublishOptions options;
    options.outDirUtf8 = Join(dir, "out");
    options.generatedAt = "2026-11-14T10:00:00Z";

    // Without web.output and web.site_dir: the store as HTML + JavaScript,
    // in English at the root and in every language of the apps' texts.
    const auto html = Publish(db, added.Value().id, "pass", options);
    REQUIRE(html.Ok());
    if (HasHtmlWebStore()) {
        REQUIRE_EQ(html.Value().webOutput, std::string("html"));
        REQUIRE(html.Value().webLanguages.size() == 2 && html.Value().webLanguages[1] == "de");
        const std::string home = ReadFile(Join(options.outDirUtf8, "index.html"));
        REQUIRE(home.find("<link rel=\"stylesheet\" href=\"/assets/uc-site.") != std::string::npos);
        REQUIRE(home.find("store-badge blue\">Editor") != std::string::npos && home.find("Says hello") != std::string::npos);
        REQUIRE(home.find("Secret") == std::string::npos);
        REQUIRE(home.find("data-us=\"search\"") != std::string::npos);
        const std::string app = ReadFile(Join(options.outDirUtf8, "app/org.ultraos.hello/index.html"));
        REQUIRE(app.find("<h1>Hello</h1>") != std::string::npos);
        REQUIRE(app.find("href=\"ultrastore://app/org.ultraos.hello\" data-us=\"install\"") != std::string::npos);
        REQUIRE(app.find("<link rel=\"canonical\" href=\"https://store.example/app/org.ultraos.hello/\">") != std::string::npos);
        // The icon: every WebP width for the 160 px slot, the largest there is as the img, never the PNG imported.
        REQUIRE(app.find("type=\"image/webp\" srcset=\"/media/org.ultraos.hello/icon-64.webp 64w, /media/org.ultraos.hello/icon-128.webp 128w\" sizes=\"160px\"") != std::string::npos);
        REQUIRE(app.find("src=\"/media/org.ultraos.hello/icon-128.webp\"") != std::string::npos);
        REQUIRE(app.find("icon.png") == std::string::npos);
        REQUIRE(app.find("\"@type\":\"SoftwareApplication\"") != std::string::npos);
        REQUIRE(app.find("\"applicationCategory\":\"UtilitiesApplication\"") != std::string::npos);   // Google's name for it
        // Nobody reviewed it: no stars on the page, none claimed in the data.
        REQUIRE(app.find("aggregateRating") == std::string::npos && app.find("class=\"store-rating\"") == std::string::npos && app.find("id=\"reviews\"") == std::string::npos);
        REQUIRE(home.find("class=\"store-rating\"") == std::string::npos);
        REQUIRE(app.find("href=\"https://ultraos.eu/ultrastore\"") != std::string::npos);   // the store's download beside Install
        REQUIRE(app.find("hreflang=\"de\" href=\"https://store.example/de/app/org.ultraos.hello/\"") != std::string::npos);
        const std::string german = ReadFile(Join(options.outDirUtf8, "de/app/org.ultraos.hello/index.html"));
        REQUIRE(german.find("<html lang=\"de\">") != std::string::npos && german.find("Sagt hallo") != std::string::npos);
        REQUIRE(german.find("href=\"/de/categories/\"") != std::string::npos);   // the navbar leads into the German pages
        REQUIRE(std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "categories/free/index.html"))));
        REQUIRE(std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "category/utilities/index.html"))));
        REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "app/org.ultraos.secret/index.html"))));
        REQUIRE(std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "catalog.json"))));   // nothing swept
    }
    // With the marketplace's figures (its app object, imported): the stars on
    // the card and the page, a link to the reviews, and the same in the data.
    if (HasHtmlWebStore()) {
        auto rated = db.GetComponent("org.ultraos.hello");
        REQUIRE(rated.Ok());
        rated.Value().rating = {"4.6", 12};
        REQUIRE(db.PutComponent(rated.Value()).Ok());
        REQUIRE(db.SetSetting("market.url", "https://market.example/").Ok());
        REQUIRE(Publish(db, added.Value().id, "pass", options).Ok());
        const std::string app = ReadFile(Join(options.outDirUtf8, "app/org.ultraos.hello/index.html"));
        REQUIRE(app.find("\"aggregateRating\":{\"@type\":\"AggregateRating\",\"ratingValue\":\"4.6\",\"ratingCount\":12,\"bestRating\":5,\"worstRating\":1}") != std::string::npos);
        REQUIRE(app.find("href=\"https://market.example/apps/org.ultraos.hello/reviews/\"") != std::string::npos);
        REQUIRE(app.find("aria-label=\"4.6 / 5\" style=\"--rating:4.6\"") != std::string::npos && app.find("12 ratings") != std::string::npos);
        REQUIRE(ReadFile(Join(options.outDirUtf8, "index.html")).find("class=\"store-rating\"") != std::string::npos);
        REQUIRE(db.SetSetting("market.url", "").Ok());
    }
    REQUIRE(db.SetSetting("web.output", "off").Ok());
    std::filesystem::remove(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "index.html")));
    REQUIRE(Publish(db, added.Value().id, "pass", options).Ok());
    REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "index.html"))));
    REQUIRE(db.SetSetting("web.output", "").Ok());

    // A site folder as the web store's build leaves it (the bytes stand in).
    const std::string site = Join(dir, "site");
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(Join(site, "runtime")));
    REQUIRE(WriteFile(Join(site, "ultrastore-web.wasm"), "module bytes"));
    REQUIRE(WriteFile(Join(site, "ultracanvas-loader.js"), "loader"));
    REQUIRE(WriteFile(Join(site, "ultrastore.png"), "PNG"));
    REQUIRE(WriteFile(Join(site, "site.json"), "{\"runtime_version\": \"0.9.600\"}"));
    REQUIRE(WriteFile(Join(site, "runtime/ultracanvas-runtime.js"), "js"));
    REQUIRE(WriteFile(Join(site, "runtime/ultracanvas-runtime.wasm"), "runtime bytes"));
    REQUIRE(WriteFile(Join(site, "runtime/ultracanvas-runtime.data"), "data"));
    REQUIRE(db.SetSetting("web.site_dir", site).Ok());
    const auto report = Publish(db, added.Value().id, "pass", options);
    REQUIRE(report.Ok());
    const PublishReport& r = report.Value();
    REQUIRE_EQ(r.webPages, size_t(4));   // Discover, the categories, utilities, the hello app; the hidden app gets none
    const std::string hash = UltraStore::Sha256Hex("runtime bytes").substr(0, 12);
    REQUIRE_EQ(r.webRuntime, "runtime/" + hash + "/");
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "runtime/" + hash + "/ultracanvas-runtime.wasm")), std::string("runtime bytes"));
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "ultrastore-web.wasm")), std::string("module bytes"));
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "ultracanvas-loader.js")), std::string("loader"));
    REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(options.outDirUtf8, "app/org.ultraos.secret/index.html"))));

    const std::string index = ReadFile(Join(options.outDirUtf8, "index.html"));
    REQUIRE(index.find("data-page=\"\"") != std::string::npos);
    REQUIRE(index.find("data-root=\"\"") != std::string::npos);
    REQUIRE(index.find("data-store-download=\"https://ultraos.eu/ultrastore\"") != std::string::npos);
    REQUIRE(index.find("<script src=\"ultracanvas-loader.js\" data-app=\"ultrastore-web.wasm\" data-runtime=\"runtime/" + hash + "/\" data-runtime-version=\"0.9.600\"></script>") != std::string::npos);
    REQUIRE(index.find("FEATURED APP") != std::string::npos);
    REQUIRE(index.find("Says hello") != std::string::npos);
    REQUIRE(index.find("Secret") == std::string::npos);

    const std::string app = ReadFile(Join(options.outDirUtf8, "app/org.ultraos.hello/index.html"));
    REQUIRE(app.find("data-page=\"app/org.ultraos.hello\"") != std::string::npos);
    REQUIRE(app.find("data-root=\"../../\"") != std::string::npos);
    REQUIRE(app.find("<h1>Hello</h1>") != std::string::npos);
    REQUIRE(app.find("href=\"ultrastore://app/org.ultraos.hello\"") != std::string::npos);
    REQUIRE(app.find("<link rel=\"canonical\" href=\"https://store.example/app/org.ultraos.hello/\">") != std::string::npos);
    // The icon as a <picture>: the 1x and 2x WebP sources, the AVIF one, the WebP at the slot as the img.
    REQUIRE(app.find("type=\"image/webp\" srcset=\"../../media/org.ultraos.hello/icon-128.webp 1x\"") != std::string::npos);
    REQUIRE(app.find("type=\"image/avif\" srcset=\"../../media/org.ultraos.hello/icon-256.avif 1x\"") != std::string::npos);
    REQUIRE(app.find("src=\"../../media/org.ultraos.hello/icon-128.webp\"") != std::string::npos);
    REQUIRE(app.find("src=\"../../ultracanvas-loader.js\" data-app=\"../../ultrastore-web.wasm\" data-runtime=\"../../runtime/" + hash + "/\"") != std::string::npos);
    const std::string category = ReadFile(Join(options.outDirUtf8, "category/utilities/index.html"));
    REQUIRE(category.find("data-page=\"category/utilities\"") != std::string::npos);
    REQUIRE(category.find("href=\"../../app/org.ultraos.hello/\"") != std::string::npos);

    // A site folder without the module: the pages still, without the script, and a warning.
    std::filesystem::remove(UltraCanvas::PathFromUtf8(Join(site, "ultrastore-web.wasm")));
    const auto again = Publish(db, added.Value().id, "pass", options);
    REQUIRE(again.Ok());
    bool warned = false;
    for (const std::string& w : again.Value().warnings) if (w.find("web store") != std::string::npos && w.find("ultrastore-web.wasm") != std::string::npos) warned = true;
    REQUIRE(warned);
    REQUIRE(ReadFile(Join(options.outDirUtf8, "index.html")).find("ultracanvas-loader.js\" data-app") == std::string::npos);
    RemoveDir(dir);
}

#if ULTRASTOREADMIN_TEST_HTML_STORE
// The web store's fixture - a store the admin backend published, its icons,
// screenshots and their variants - published again as HTML + JavaScript:
// every listed app has a page in every language its texts are in, the
// words in those languages, and Discover's first visit, without its
// pictures, stays within the proposal's 60 KB.
TEST(the_fixture_store_as_html_within_its_budget) {
    if (!HasHtmlWebStore()) SKIP("no UltraSite in this build");
    const std::string fixture = ULTRASTORE_WEB_FIXTURE_DIR;
    const auto parsed = UltraStore::ParseCatalog(ReadFile(Join(fixture, "catalog.json")));
    REQUIRE(parsed.Ok());
    const UltraStore::Catalog& catalog = parsed.Value();
    const std::string dir = TempDir("fixture-html");
    const std::string out = Join(dir, "out");
    std::error_code ec;
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(out), ec);
    std::filesystem::copy(UltraCanvas::PathFromUtf8(Join(fixture, "media")), UltraCanvas::PathFromUtf8(Join(out, "media")),
                          std::filesystem::copy_options::recursive, ec);
    REQUIRE(!ec);
    WebSiteOptions web;
    web.output = "html";
    web.catalogBaseUrl = "https://store.example/v1";
    web.storeDownloadUrl = "https://ultraos.eu/ultrastore";
    web.localeDirUtf8 = ULTRASTORE_LOCALE_DIR;
    const auto written = WriteWebSite(catalog, out, web);
    REQUIRE(written.Ok());
    const WebSiteReport& report = written.Value();
    for (const std::string& w : report.warnings) std::printf("         warning: %s\n", w.c_str());
    REQUIRE(report.warnings.empty());   // every picture there, every link resolved, every page under budget
    REQUIRE(!report.languages.empty() && report.languages.front() == "en");
    for (const UltraStore::Component& app : catalog.apps) {
        if (app.visibility != UltraStore::Visibility::Listed) continue;
        for (const std::string& language : report.languages) {
            const std::string page = language == "en" ? "app/" + app.id + "/index.html" : language + "/app/" + app.id + "/index.html";
            REQUIRE(std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(out, page))));
        }
    }
    // Under the catalog's path: every address carries /v1/.
    const std::string home = ReadFile(Join(out, "index.html"));
    REQUIRE(home.find("href=\"/v1/assets/uc-site.") != std::string::npos);
    REQUIRE(home.find("href=\"/v1/categories/\"") != std::string::npos);
    if (std::find(report.languages.begin(), report.languages.end(), "de") != report.languages.end()) {
        const std::string german = ReadFile(Join(out, "de/index.html"));
        REQUIRE(german.find("Nach Kategorie durchst\xC3\xB6" "bern") != std::string::npos);   // from the store's own German catalogue
        // The detail view's words from the standard set.
        const std::string app = ReadFile(Join(out, "de/app/org.ultraos.ultravideo/index.html"));
        REQUIRE(app.find("data-close=\"Schließen\" data-previous=\"Zurück\" data-next=\"Weiter\"") != std::string::npos);
    }

    // The screenshots (the fixture's UltraVideo has two, 1400 x 900): the
    // strip 340 px high, each picture's width from its shape (529), the WebP
    // closest above it as the img; each a link to its detail view - the
    // largest WebP, the files and the size for the zoom module, which the
    // page loads. Nothing on the page is the PNG imported.
    const std::string video = ReadFile(Join(out, "app/org.ultraos.ultravideo/index.html"));
    REQUIRE(video.find("<div class=\"store-shots\" data-us=\"zoom\"") != std::string::npos);
    REQUIRE(video.find("<a href=\"/v1/media/org.ultraos.ultravideo/shot-timeline-1400.webp\" data-zoom data-zoom-avif=\"") != std::string::npos ||
            video.find("<a href=\"/v1/media/org.ultraos.ultravideo/shot-timeline-1400.webp\" data-zoom data-zoom-webp=\"") != std::string::npos);
    REQUIRE(video.find("/v1/media/org.ultraos.ultravideo/shot-grading-1400.webp\" data-zoom") != std::string::npos);
    REQUIRE(video.find("data-zoom-width=\"1400\" data-zoom-height=\"900\"") != std::string::npos);
    REQUIRE(video.find("/v1/media/org.ultraos.ultravideo/shot-timeline-1280.webp 1280w") != std::string::npos);   // a detail-view size
    REQUIRE(video.find("src=\"/v1/media/org.ultraos.ultravideo/shot-timeline-560.webp\" alt=\"UltraVideo 1\" width=\"529\" height=\"340\"") != std::string::npos);
    REQUIRE(video.find("sizes=\"(max-width: 800px) 342px, 529px\"") != std::string::npos);
    REQUIRE(video.find("/v1/assets/js/uc-zoom.") != std::string::npos);
    REQUIRE(video.find(".png") == std::string::npos);
    REQUIRE(home.find("/v1/media/org.ultraos.ultravideo/UltraVideo-") != std::string::npos && home.find("UltraVideo.png") == std::string::npos);
    for (const char* file : {"shot-timeline-1400.webp", "shot-timeline-560.webp", "UltraVideo-64.webp"}) {
        REQUIRE(std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(Join(out, std::string("media/org.ultraos.ultravideo/") + file))));
    }

    // Discover's first visit without its pictures: the page, the stylesheet
    // and the scripts it loads, compressed as the build measures them.
    size_t total = UltraSite::CompressedSize(home);
    int measured = 0;
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(UltraCanvas::PathFromUtf8(Join(out, "assets")))) {
        const std::string name = UltraCanvas::PathToUtf8(entry.path().filename());
        if (name.rfind("uc-site.", 0) == 0 || name.rfind("uc-core.", 0) == 0 || name.rfind("uc-install.", 0) == 0 || name.rfind("uc-search.", 0) == 0) {
            total += UltraSite::CompressedSize(ReadFile(UltraCanvas::PathToUtf8(entry.path())));
            ++measured;
        }
    }
    REQUIRE(measured == 4);   // the stylesheet and the three modules, under their uc- names
    std::printf("         %zu languages; Discover without its pictures: %zu bytes compressed\n", report.languages.size(), total);
    REQUIRE(total > 0 && total <= 60 * 1024);
    // A store with a Brazilian text: pt-BR's own words where it has them
    // (Next), Portuguese's for the rest (Close, Previous).
    {
        UltraStore::Catalog brazil = catalog;
        for (UltraStore::Component& app : brazil.apps) {
            if (app.id == "org.ultraos.ultravideo") app.summary.byLanguage["pt-BR"] = "Corte e edite vídeo.";
        }
        const std::string outBr = Join(dir, "out-br");
        std::filesystem::create_directories(UltraCanvas::PathFromUtf8(outBr), ec);
        std::filesystem::copy(UltraCanvas::PathFromUtf8(Join(fixture, "media")), UltraCanvas::PathFromUtf8(Join(outBr, "media")),
                              std::filesystem::copy_options::recursive, ec);
        const auto br = WriteWebSite(brazil, outBr, web);
        REQUIRE(br.Ok());
        const std::string page = ReadFile(Join(outBr, "pt-BR/app/org.ultraos.ultravideo/index.html"));
        REQUIRE(page.find("data-close=\"Fechar\" data-previous=\"Anterior\" data-next=\"Próximo\"") != std::string::npos);
    }
    // ULTRASTORE_HTML_FIXTURE_OUT=<folder> keeps the store there, to look at in a browser.
    if (const char* keep = std::getenv("ULTRASTORE_HTML_FIXTURE_OUT")) {
        std::filesystem::copy(UltraCanvas::PathFromUtf8(out), UltraCanvas::PathFromUtf8(keep),
                              std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
    }
    RemoveDir(dir);
}

// The HTML store as a site of its own, from a catalog as the portal writes
// it - every file by its full address - fetched, verified, and built again
// only when it changed; the folder is swept, and somebody else's refused.
TEST(a_published_catalog_as_a_site_of_its_own) {
    if (!HasHtmlWebStore()) SKIP("no UltraSite in this build");
    std::vector<uint8_t> seed, publicKey;
    REQUIRE(UltraStore::GenerateSigningKey(seed, publicKey).Ok());
    const std::string dir = TempDir("catalog-site");
    const std::string source = Join(dir, "v1"), out = Join(dir, "site");
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(source));
    auto write = [&](int sequence, const std::string& secondApp) {
        const std::string media = "https://store.example/media/";
        const std::string app = "{\"id\":\"org.example.hello\",\"publisher\":\"us\",\"name\":\"Hello\",\"summary\":{\"en\":\"Says hello\"},\"categories\":[\"utilities\"],"
            "\"icon\":\"" + media + "hello.webp\",\"icon_variants\":[{\"format\":\"webp\",\"width\":64,\"url\":\"" + media + "hello-64.webp\"}],"
            "\"rating\":{\"average\":\"4.5\",\"count\":2},\"releases\":[{\"version\":\"1.0.0\",\"channel\":\"stable\",\"date\":\"2026-12-01\",\"packages\":["
            "{\"os\":\"linux\",\"arch\":\"x86_64\",\"format\":\"tar.xz\",\"url\":\"https://store.example/v1/packages/a.tar.xz\",\"size\":1048576,\"sha256\":\"" +
            std::string(64, 'a') + "\",\"entry\":\"hello\"}]}]}";
        const std::string catalog = "{\"schema\":2,\"sequence\":" + std::to_string(sequence) + ",\"generated\":\"2026-12-31T00:00:00Z\",\"market_url\":\"https://store.example/\","
            "\"publishers\":[{\"id\":\"us\",\"name\":\"Us & Co\",\"url\":\"https://us.example\"},{\"id\":\"them\",\"name\":\"Them\"}],\"apps\":[" + app + secondApp + "]}";
        const auto signature = UltraStore::SignCatalog(catalog, seed);
        return signature.Ok() && WriteFile(Join(source, "catalog.json"), catalog) && WriteFile(Join(source, "catalog.json.sig"), UltraStore::ToHex(signature.Value()));
    };
    const std::string other = ",{\"id\":\"org.example.other\",\"publisher\":\"them\",\"name\":\"Other\",\"summary\":{\"en\":\"Another\"},\"categories\":[\"utilities\"],\"releases\":[]}";
    REQUIRE(write(7, other));

    CatalogSiteOptions options;
    options.source = source;
    options.outDirUtf8 = out;
    options.cacheDirUtf8 = Join(dir, "cache");
    options.builder = "test 1";
    options.web.catalogBaseUrl = "https://store.example/ultrasite";
    options.web.noindex = true;
    options.web.directDownloads = true;
    options.web.dark = false;
    REQUIRE(!BuildCatalogSite(options).Ok());                        // nobody is trusted
    std::vector<uint8_t> strangerSeed, strangerKey;
    REQUIRE(UltraStore::GenerateSigningKey(strangerSeed, strangerKey).Ok());
    options.keys = {strangerKey};                                    // somebody who did not sign it
    REQUIRE(BuildCatalogSite(options).error.code == UltraStore::ErrorCode::SignatureInvalid);
    REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(out)));
    options.keys = {publicKey};
    const auto built = BuildCatalogSite(options);
    REQUIRE(built.Ok());
    for (const std::string& w : built.Value().site.warnings) std::printf("         warning: %s\n", w.c_str());
    REQUIRE(built.Value().site.warnings.empty() && !built.Value().unchanged);
    REQUIRE_EQ(built.Value().sequence, uint64_t(7));

    // The pictures where the catalog says they are, not under this site.
    const std::string app = ReadFile(Join(out, "app/org.example.hello/index.html"));
    REQUIRE(app.find("src=\"https://store.example/media/hello-64.webp\"") != std::string::npos);
    REQUIRE(app.find("/https://") == std::string::npos);
    REQUIRE(app.find("property=\"og:image\" content=\"https://store.example/media/hello.webp\"") != std::string::npos ||
            app.find("property=\"og:image\" content=\"https://store.example/media/hello-64.webp\"") != std::string::npos);
    REQUIRE(app.find("<meta name=\"robots\" content=\"noindex\">") != std::string::npos);
    // The download with its sum; the publisher's page; the other publisher's app of the category.
    REQUIRE(app.find("href=\"https://store.example/v1/packages/a.tar.xz\"") != std::string::npos && app.find(std::string(64, 'a')) != std::string::npos);
    REQUIRE(app.find("href=\"/ultrasite/publisher/us/\">Us &amp; Co</a>") != std::string::npos);
    REQUIRE(app.find("href=\"/ultrasite/app/org.example.other/\"") != std::string::npos);
    // What needs the server is the marketplace's, without a second slash.
    for (const char* there : {"https://store.example/account/signin/", "https://store.example/basket/", "https://store.example/trade/",
                              "https://store.example/apps/org.example.hello/reviews/", "https://store.example/apps/org.example.hello/report/"}) {
        REQUIRE(app.find("href=\"" + std::string(there) + "\"") != std::string::npos);
    }
    // One look, the light one, when that is asked for; the store's own words for a date.
    REQUIRE(app.find("data-us-theme-toggle") == std::string::npos);
    REQUIRE(app.find("1 December 2026") != std::string::npos && app.find("<dd>1 Dec 2026</dd>") != std::string::npos);
    // What the marketplace has is linked to only when the store is told of it.
    const std::string home = ReadFile(Join(out, "index.html"));
    REQUIRE(home.find("/promote/") == std::string::npos && home.find("/affiliate/") == std::string::npos);
    REQUIRE(home.find("href=\"https://store.example/v1/catalog.json\"") != std::string::npos);
    // A list: how many, in the forms its script needs; each card with what it
    // is sorted by; the price a page of its own for the visitor without one.
    const std::string all = ReadFile(Join(out, "categories/index.html"));
    REQUIRE(all.find("id=\"count\" data-one=\"{n} app\" data-other=\"{n} apps\">2 apps</p>") != std::string::npos);
    REQUIRE(all.find("data-name=\"Hello\" data-price=\"free\" data-updated=\"2026-12-01") != std::string::npos && all.find("data-rating=\"4.5\"") != std::string::npos);
    REQUIRE(all.find("data-us=\"list\" data-grid=\"list\" data-count=\"count\"") != std::string::npos && all.find("uc-list.") != std::string::npos);
    REQUIRE(all.find("data-href=\"/ultrasite/categories/free/\"") != std::string::npos && all.find("value=\"rating\"") != std::string::npos);
    // A category nobody published in: there, empty, and in no search.
    const std::string games = ReadFile(Join(out, "category/games/index.html"));
    REQUIRE(games.find("Nothing here yet.") != std::string::npos && games.find("data-us=\"list\"") == std::string::npos);
    const std::string publisher = ReadFile(Join(out, "publisher/us/index.html"));
    REQUIRE(publisher.find("<h1>Us &amp; Co</h1>") != std::string::npos && publisher.find("Says hello") != std::string::npos && publisher.find("Another") == std::string::npos);
    REQUIRE(std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(out, "index.html.gz"))));

    // The same catalog again: nothing written. Another builder: built again.
    REQUIRE(BuildCatalogSite(options).Value().unchanged);
    options.builder = "test 2";
    REQUIRE(!BuildCatalogSite(options).Value().unchanged);
    // Told what the marketplace has: built again, with the ways to it.
    options.web.market = {"reviews", "ads", "affiliates"};
    REQUIRE(!BuildCatalogSite(options).Value().unchanged);
    const std::string told = ReadFile(Join(out, "index.html"));
    REQUIRE(told.find("href=\"https://store.example/promote/advertise/?shop=store\"") != std::string::npos && told.find("href=\"https://store.example/affiliate/\"") != std::string::npos);
    REQUIRE(ReadFile(Join(out, "category/office/index.html")).find("/promote/advertise/?shop=store&amp;list=office\"") != std::string::npos);
    REQUIRE(ReadFile(Join(out, "app/org.example.other/index.html")).find("href=\"https://store.example/apps/org.example.other/review/?rating=5\"") != std::string::npos);
    // An app gone from the catalog: its page goes too. An older catalog: refused.
    REQUIRE(write(8, ""));
    const auto less = BuildCatalogSite(options);
    REQUIRE(less.Ok() && less.Value().site.removed > 0);
    REQUIRE(!std::filesystem::exists(UltraCanvas::PathFromUtf8(Join(out, "app/org.example.other/index.html"))));
    REQUIRE(write(6, other));
    REQUIRE(BuildCatalogSite(options).error.code == UltraStore::ErrorCode::SequenceRollback);
    // A folder with other files in it is never swept.
    REQUIRE(write(9, other));
    options.outDirUtf8 = Join(dir, "mine");
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(options.outDirUtf8));
    REQUIRE(WriteFile(Join(options.outDirUtf8, "letter.txt"), "mine"));
    REQUIRE(BuildCatalogSite(options).error.code == UltraStore::ErrorCode::InvalidArgument);
    REQUIRE_EQ(ReadFile(Join(options.outDirUtf8, "letter.txt")), std::string("mine"));
    RemoveDir(dir);
}
#endif
