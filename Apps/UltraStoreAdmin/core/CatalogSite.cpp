// Apps/UltraStoreAdmin/core/CatalogSite.cpp
// The HTML store built from a published catalog (CatalogSite.h).
// Version: 0.1.1 - the mark names what the marketplace has, and the dark look
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CatalogSite.h"

#include "UltraCanvasPathUtf8.h"
#include "WebStoreHtml.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace UltraStoreAdmin {

namespace fs = std::filesystem;
using UltraStore::ErrorCode;
using UltraStore::Result;

namespace {

bool IsUrl(const std::string& source) { return source.rfind("https://", 0) == 0 || source.rfind("http://", 0) == 0; }

bool ReadWhole(const fs::path& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

// A folder's catalog.json and catalog.json.sig, answered as a server would.
UltraStore::FetchResponse FetchFile(const std::string& pathUtf8, const std::string&) {
    UltraStore::FetchResponse response;
    response.status = ReadWhole(UltraCanvas::PathFromUtf8(pathUtf8), response.body) ? 200 : 404;
    return response;
}

} // namespace

Result<CatalogSiteReport> BuildCatalogSite(const CatalogSiteOptions& options) {
    using R = Result<CatalogSiteReport>;
    if (!HasHtmlWebStore()) return R::Failure(ErrorCode::InvalidArgument, "This build has no HTML + JavaScript store (UltraSite)");
    if (options.web.catalogBaseUrl.find("://") == std::string::npos) {
        return R::Failure(ErrorCode::InvalidArgument, "The site needs its own address, such as https://store.example/ultrasite", options.web.catalogBaseUrl);
    }
    std::string source = options.source;
    while (source.size() > 1 && source.back() == '/') source.pop_back();

    UltraStore::CatalogClientConfig config;
    config.baseUrls = {source};
    config.trustedKeys = options.keys;
    const fs::path cache = UltraCanvas::PathFromUtf8(options.cacheDirUtf8) / UltraStore::Sha256Hex(source).substr(0, 12);
    std::error_code ec;
    fs::create_directories(cache, ec);
    config.cacheDir = UltraCanvas::PathToUtf8(cache);
    const UltraStore::Fetcher fetcher = options.fetcher ? options.fetcher : IsUrl(source) ? UltraStore::UltraNetFetcher() : UltraStore::Fetcher(FetchFile);
    const auto catalog = UltraStore::CatalogClient(config, fetcher).Refresh();
    if (!catalog) return R::Failure(catalog.error.code, catalog.error.message, catalog.error.detail);

    CatalogSiteReport report;
    report.sequence = catalog.Value().sequence;
    report.apps = catalog.Value().apps.size();
    WebSiteOptions web = options.web;
    web.output = "html";
    web.ownFolder = true;
    // Everything the pages depend on: the same words, the same site.
    web.mark = "catalog " + std::to_string(report.sequence) + " of " + source + "\naddress " + web.catalogBaseUrl + "\nbuilder " + options.builder +
               "\ndownload " + web.storeDownloadUrl + "\nsettings " + web.navigation + (web.noindex ? " noindex" : "") + (web.directDownloads ? " downloads" : "") + (web.dark ? " dark" : "");
    for (const std::string& has : web.market) web.mark += " " + has;
    web.mark += "\n";
    std::string had;
    if (!options.always && ReadWhole(UltraCanvas::PathFromUtf8(options.outDirUtf8) / kWebSiteMark, had) && had == web.mark) {
        report.unchanged = true;
        return R::Succeed(std::move(report));
    }
    auto site = WriteHtmlWebSite(catalog.Value(), options.outDirUtf8, web);
    if (!site) return R::Failure(site.error.code, site.error.message, site.error.detail);
    report.site = std::move(site.Value());
    return R::Succeed(std::move(report));
}

} // namespace UltraStoreAdmin
