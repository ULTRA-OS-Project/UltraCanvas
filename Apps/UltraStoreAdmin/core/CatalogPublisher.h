// Apps/UltraStoreAdmin/core/CatalogPublisher.h
// From the admin database to what the store fetches: the catalog built with
// the next sequence, the packages' URLs pointing at the published files,
// the media copied beside the catalog, the signature over the exact bytes,
// and - before anything is called published - the store's own ParseCatalog
// and VerifyCatalogSignature run over the output, so what the admin backend
// writes is what the store reads.
//
// The publish folder is what the web server serves:
//   <out>/catalog.json, catalog.json.sig    the signed catalog
//   <out>/media/<id>/<file>                 icons and screenshots as AVIF and WebP (relative URLs in
//                                           the catalog); never the PNG or JPEG imported
//   <out>/packages/<sha256>.<format>        the packages everyone may fetch (free apps)
//   <out>/restricted/<sha256>.<format>      the packages of paid apps - the server hands
//                                           these out only through a buyer's short-lived
//                                           signed URL (the access scheme, see the README)
//   <out>/index.html, app/<id>/, ...        the web store, as web.output says: HTML + JavaScript
//                                           (WebStoreHtml.h, the default) or WebAssembly (WebSite.h,
//                                           from web.site_dir; the default where that is set)
// Version: 0.6.0 - the pictures published as WebP and AVIF alone: `icon` and `screenshots` name the largest WebP
//                  variant, the original is not copied; variants from before (no heights) written again
//                  (RefreshMediaVariants)
// Version: 0.5.0 - web.output: the web store as HTML + JavaScript (WebStoreHtml.h) or WebAssembly
// Version: 0.4.0 - the web store's site (WebSite.h) when web.site_dir is set: the pages, the module, the runtime under its hash
// Version: 0.3.2 - a join page per partner, join/<affiliate>/index.html, behind the join QR code; a closed or
//                  no-longer-valid page replaces the page of a partner or code switched off or removed (the database remembers
//                  every page ever published), since the uploader never deletes
// Version: 0.3.1 - a code's landing page is go/<CODE>/index.html, so the QR link <base>/go/<CODE> serves it as it is
// Version: 0.3.0 - the codes in the catalog, their landing pages under go/
// Version: 0.2.0 - trusted_keys from the active keys
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AdminDatabase.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraStoreAdmin {

struct PublishOptions {
    std::string outDirUtf8;          // the publish folder
    std::string catalogBaseUrl;      // "https://store.example/v1"; empty: the setting catalog.base_url
    std::string packagesBaseUrl;     // where packages/ and restricted/ are served; empty: the catalog's
    std::string mediaRootUtf8;       // what the catalog's relative media paths ("media/<id>/<file>") are
                                     // relative to: the admin store folder; empty: media is not copied
    bool copyPackages = true;        // false: the catalog points at the files, nothing is copied (a dry run)
    std::string generatedAt;         // ISO 8601; empty: now
    uint64_t sequence = 0;           // 0: the database's next
};

struct PublishReport {
    uint64_t sequence = 0;
    std::string catalogPath;         // UTF-8
    std::string signaturePath;
    std::string publicKeyHex;
    size_t apps = 0, components = 0, packagesCopied = 0, mediaCopied = 0;
    size_t mediaRefreshed = 0;       // pictures whose variants were written again (RefreshMediaVariants)
    size_t codePages = 0;            // go/<CODE>/index.html written, one per code in the catalog
    size_t joinPages = 0;            // join/<affiliate>/index.html written, one per enabled partner
    size_t retiredPages = 0;         // the pages of codes out of the catalog and of partners switched off or removed, saying so
    std::string webOutput;           // the web store written: "html", "wasm", or "off" (web.output)
    size_t webPages = 0;             // the web store's pages (WebSite.h, WebStoreHtml.h)
    std::vector<std::string> webLanguages;   // the HTML store's page trees, English first
    std::string webRuntime;          // "runtime/<hash>/" when the runtime was laid beside the catalog
    std::vector<std::string> warnings;
};

// The catalog as the database describes it, with the packages' URLs laid out
// for the publish folder (no files touched, nothing signed). Every app and
// component the database holds is included; what has no release yet is
// listed in the warnings and left out, as the store would refuse it. A
// picture with WebP variants is named by its largest WebP (`icon`, each of
// `screenshots`), so the file imported is never what the catalog names.
Result<Catalog> BuildCatalog(const AdminDatabase& db, const PublishOptions& options, std::vector<std::string>* warnings = nullptr);

// The pictures whose variants are not what this version writes (no
// variants, or variants without heights: PackageStore.h,
// MediaVariantsCurrent) made again from their originals in the media
// store (`mediaRootUtf8`) and saved; a picture that is not there or does not
// decode keeps what it had, with a warning. Publish runs it first. Returns
// how many pictures were written again.
size_t RefreshMediaVariants(AdminDatabase& db, const std::string& mediaRootUtf8, std::vector<std::string>& warnings);

// Build, write, copy, sign with the key (its seed opened with the
// passphrase), verify, and only then record the sequence in the database.
Result<PublishReport> Publish(AdminDatabase& db, int64_t keyId, const std::string& passphrase, const PublishOptions& options);

// The published name of a package file: "packages/<sha256>.<format>" or
// "restricted/<sha256>.<format>".
std::string PublishedPackagePath(const PackageFile& file);

} // namespace UltraStoreAdmin
