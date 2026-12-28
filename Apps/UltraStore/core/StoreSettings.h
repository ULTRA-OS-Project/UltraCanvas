// Apps/UltraStore/core/StoreSettings.h
// The store's own preferences - the channel, the language of the texts, the
// servers the catalog comes from, the keys the user trusts beside the
// compiled-in ones, the window's size - in the framework's one place for an
// application's settings (UltraCanvasAppSettings: <settings folder>/UltraStore/
// settings.json, UltraCanvasSettingsFolder.h names the folder per platform).
// The window and the command line read the same file, so `UltraStore fetch`
// without arguments and the window's Refresh ask the same servers.
//
// The compiled-in servers and keys come from the build: every
// Apps/UltraStore/keys/*.pub (hex, one key per file) and the CMake variable
// ULTRASTORE_SERVERS, through the generated UltraStoreBuiltin.h. Until the
// admin backend publishes the first catalog both are empty, and the window
// says so on its Discover page.
// Version: 0.7.0 - the advertisements hidden, and the one clicked last per app, for the checkout
// Version: 0.6.0 - the affiliate links followed (ultrastore://r/), for the checkout
// Version: 0.5.0 - the account service of one's own
// Version: 0.4.0 - the reports sent to the marketplace service
// Version: 0.3.0 - the open order
// Version: 0.2.0 - the code in force
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Verifier.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas { class UltraCanvasAppSettings; }

namespace UltraStore {

struct StoreSettings {
    std::string channel = "stable";       // "stable" or "beta"
    std::string language;                 // "de"; empty: the system's (SystemLanguage())
    // Where the buyer is, for the tax in a price: "AT"; empty: the account's
    // country, else the region of the system's language (Purchase.h, BuyerCountry).
    std::string country;
    std::vector<std::string> servers;     // base URLs, tried in order; empty: the built-in ones
    std::vector<std::string> extraKeys;   // hex public keys the user added
    std::string accountUrl;               // the account service to sign in to; empty: the catalog's (account_url)
    bool refreshOnStart = true;
    int windowWidth = 1180;
    int windowHeight = 760;
    bool downloadsExpanded = false;
    int downloadsHeight = 200;
    // The discount or affiliate code the person entered or arrived with
    // (ultrastore://code/<CODE>), and the day it was entered: it stays in
    // force for kCodeDays, so a partner whose link brought the person is
    // credited by a purchase made within that time, and the price shows the
    // discount until then. 90 days: the one window a link and a code share in
    // the affiliate programme (Docs/Research/UltraAffiliatesDesignProposal.md,
    // decided 2026-11-26); it was 30.
    std::string code;
    std::string codeEnteredAt;   // "YYYY-MM-DD"
    static constexpr int kCodeDays = 90;
    // The code when it was entered within kCodeDays of today, else "".
    std::string CodeInForce(const std::string& today) const;

    // The affiliate links the person arrived through (ultrastore://r/<handle>
    // [/<app>][?s=<campaign>]): the token the portal gave for each when the
    // store reported the click (Purchase.h, RecordAffiliateLink), one per
    // app - "" is a link to the shop - the newest kept, for kCodeDays like a
    // code. A checkout sends the app's token as `ref` (the link to the
    // product wins the sale for its affiliate) and the last link followed as
    // `via` (a new customer is bound by it), as the portal's web buy page
    // does (Server/UltraStorePortal/README.md, *Affiliates*).
    struct Referral {
        std::string token, handle, app, at;   // at "YYYY-MM-DD"
    };
    std::vector<Referral> referrals;
    std::string lastReferral;   // the token of the last link followed, whatever it led to
    void RememberReferral(const Referral& referral);
    // The token of the link to this app followed within kCodeDays of today, else "".
    std::string ReferralFor(const std::string& app, const std::string& today) const;
    // The token of the last link followed within kCodeDays of today, else "".
    std::string LastReferral(const std::string& today) const;

    // The advertisements (Promote.h). What the person hid - *Hide this ad* -
    // by its campaign, the newest last: it stays on this machine, the
    // service is not told, and the page leaves them out.
    std::vector<int64_t> hiddenAds;
    static constexpr size_t kMaxHiddenAds = 200;
    void HideAd(int64_t campaign);
    bool IsHiddenAd(int64_t campaign) const;
    // The advertisement last clicked for an app, one per app, kept for
    // kAdDays (as long as the portal counts an order back): a checkout sends
    // its token as `promote`, so the order counts for the advertisement.
    struct AdClick {
        std::string token, app, at;   // at "YYYY-MM-DD"
    };
    std::vector<AdClick> adClicks;
    static constexpr int kAdDays = 7;
    void RememberAdClick(const AdClick& click, const std::string& today);   // the ones out of time dropped with it
    std::string AdClickFor(const std::string& app, const std::string& today) const;

    // The purchase the store is waiting on: an order the payment service
    // made that is neither paid nor over - kept so a store closed during the
    // payment picks it up again at the next start (within kOrderDays).
    struct OpenOrder {
        std::string orderId, secret, app, amount, currency, checkoutUrl;
        std::string startedAt;   // "YYYY-MM-DD"
        bool Empty() const { return orderId.empty(); }
    };
    OpenOrder openOrder;
    static constexpr int kOrderDays = 2;
    // The open order when it was started within kOrderDays of today, else an empty one.
    OpenOrder OrderToResume(const std::string& today) const;

    // The problems reported from the app page (Report.h): the service's id
    // and the secret that fetches the outcome, kept so the page can show
    // what became of them; the last kMaxReports are kept.
    struct SentReport {
        std::string id, secret, app, kind, sentAt;   // sentAt "YYYY-MM-DD"
        std::string state, outcome;                  // as last fetched; empty until then
        bool Closed() const { return state == "resolved" || state == "dismissed"; }
    };
    std::vector<SentReport> reports;
    static constexpr size_t kMaxReports = 20;
    void RememberReport(const SentReport& report);   // adds, the oldest dropped past kMaxReports

    // The texts' language: the setting, else the system's.
    std::string Language() const;
    // The servers to ask: the setting, else the built-in list.
    std::vector<std::string> Servers() const;
    // Every key the store trusts: the compiled-in ones and the valid hex keys
    // of extraKeys (32 bytes); a malformed entry is skipped.
    PublicKeys TrustedKeys() const;

    static StoreSettings From(const UltraCanvas::UltraCanvasAppSettings& file);
    void WriteTo(UltraCanvas::UltraCanvasAppSettings& file) const;

    // The store's settings file (UltraCanvasAppSettings("UltraStore")).
    static StoreSettings Load();
    bool Save() const;
};

// What the build compiled in (UltraStoreBuiltin.h).
std::vector<std::string> BuiltinServers();
std::vector<std::string> BuiltinKeysHex();

// The lines of a text, trimmed, empty ones and `#` comments dropped: how the
// settings page takes a list.
std::vector<std::string> Lines(const std::string& text);

// Whether a string is a 64-digit hex public key.
bool IsPublicKeyHex(const std::string& hex);

} // namespace UltraStore
