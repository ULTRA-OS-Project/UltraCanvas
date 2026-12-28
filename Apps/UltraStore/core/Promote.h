// Apps/UltraStore/core/Promote.h
// The advertisements the store's pages show (UltraAds; the portal's README,
// *Advertising*, "For a store's client that draws its own pages"): what goes
// into a place of a page, asked of the service the catalog names
// (`promote_url`), and what became of it - shown, clicked, installed.
//
// **Asked without saying who asks**: the question carries the page - the
// words searched, the list, the app looked at, the system - and the campaigns
// this run of the store has shown often enough; no account, no token, nothing
// kept from an earlier visit. The service refuses a request that is signed
// in. What a person has hidden stays on the machine (StoreSettings::hiddenAds)
// and is left out by the window (ui/StoreAds.cpp).
//
// The HTTP call is a function the caller hands in, as for the checkout; hand
// it UltraNetHttpCall() without a token.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Purchase.h"
#include "UltraStoreTypes.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace UltraStore {

// The places of the app store's pages.
inline constexpr const char* kAdsHome = "store-home";          // Discover
inline constexpr const char* kAdsSearch = "store-search";      // above a search's results
inline constexpr const char* kAdsCategory = "store-category";  // the top of a category's list
inline constexpr const char* kAdsDetail = "store-detail";      // beside an app of the same category

// The page an advertisement is asked for.
struct AdQuestion {
    std::string place;                 // one of the above
    std::string search;                // the words searched
    std::string category;              // the category's id
    std::string listing;               // the app the page is about
    std::string os;                    // "linux": an app that does not run here is of no use here
    int results = -1;                  // how many results the page has; -1 for a page that is no list
    std::vector<std::string> listed;   // the apps a short list on the page shows already: not to be advertised above it
    std::vector<int64_t> seen;         // campaigns this run has shown often enough
    // Two pages with the same answer; `seen`, `listed` and `results` do not make a page another.
    std::string Key() const { return place + "\n" + search + "\n" + category + "\n" + listing; }
};

struct Advertisement {
    std::string token;                 // this one showing: what an event names it by
    int64_t campaign = 0;              // what "Hide this ad" remembers
    std::string app;                   // the app advertised, an id of the catalog; "" for a direct ad
    std::string payer;                 // who pays for it
    std::string whyUrl;                // the page that says who pays and why it is shown
    // A direct ad's own card: it promotes no app, and leads to a website.
    std::string headline, text;
    std::string domain;                // where it leads, for the reader
    std::string pictureUrl;
    std::string openUrl;               // opened in the browser; the service counts the click and leads on
    bool Direct() const { return app.empty(); }
};

// POST <promoteUrl>/decide. An advertisement this client cannot draw or whose
// links do not lead to the service is left out. No answer is no
// advertisement: an error is for a log, not for the person.
Result<std::vector<Advertisement>> AskForAds(const std::string& promoteUrl, const AdQuestion& question, const HttpCall& http);

// What became of an advertisement.
enum class AdEvent { Shown, Clicked, Installed };
// POST <promoteUrl>/events; how many of them counted.
Result<int> ReportAdEvents(const std::string& promoteUrl, const std::vector<std::pair<std::string, AdEvent>>& events, const HttpCall& http);

} // namespace UltraStore
