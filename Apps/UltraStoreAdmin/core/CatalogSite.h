// Apps/UltraStoreAdmin/core/CatalogSite.h
// The HTML + JavaScript store (WebStoreHtml.h) as a site of its own, built
// from a catalog that is already published - the UltraStore portal's - and
// not by the publish that wrote it: a second store beside the portal's
// pages, the same apps in the other technology. The catalog is fetched and
// verified the way the store does it (CatalogClient.h): a signature by a
// trusted key, never an older one than before. A folder that already shows
// that catalog, built with the same settings, is left as it is, so a job
// that runs every few minutes writes only when something is new.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "CatalogClient.h"
#include "WebSite.h"

#include <cstdint>
#include <string>

namespace UltraStoreAdmin {

struct CatalogSiteOptions {
    // Where catalog.json and catalog.json.sig are: "https://store.ultraos.eu/v1",
    // or a folder on this machine.
    std::string source;
    std::string outDirUtf8;           // the site's own folder: new, empty, or written by this before
    std::string cacheDirUtf8;         // where the catalog last seen is kept, a folder per source
    UltraStore::PublicKeys keys;      // who may have signed it
    UltraStore::Fetcher fetcher;      // empty: UltraNet's for a URL, the files of a folder
    std::string builder;              // the program and its version: another one builds the site again
    bool always = false;              // build although the folder is up to date
    // The site: catalogBaseUrl is its own address, "https://store.ultraos.eu/ultrasite".
    WebSiteOptions web;
};

struct CatalogSiteReport {
    uint64_t sequence = 0;            // the catalog shown
    size_t apps = 0;
    bool unchanged = false;           // the folder showed it already; nothing was written
    WebSiteReport site;
};

UltraStore::Result<CatalogSiteReport> BuildCatalogSite(const CatalogSiteOptions& options);

} // namespace UltraStoreAdmin
