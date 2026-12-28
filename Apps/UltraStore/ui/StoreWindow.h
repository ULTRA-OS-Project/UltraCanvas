// Apps/UltraStore/ui/StoreWindow.h
// The store's window after the UltraStore shop design: a header with the
// wordmark, the sections as pills (Discover, Categories, Installed,
// Updates), the search pill and Settings; the page it selects; the download
// queue in a collapsible panel along the bottom; a status line. Every
// operation goes through the core (StoreEngine, CatalogClient), run on one
// worker thread at a time, so the window and the command line never
// disagree; the window only shows what the core reports and asks it for
// the next thing.
//
// Pages (StoreWindow.cpp):
//  - Discover: the featured app (the newest release in the catalog) as a
//    hero, the categories as pills, "New and updated" as a numbered list,
//    "Free essentials" as cards, the four reasons for the store, and the
//    partner / discount code. A search in the header turns the page into
//    the results, as cards.
//  - Categories: the filters on the left (the catalog's categories with
//    their counts, free or paid, open source only, hide installed), the
//    heading with the count and the sort order, and the cards in a grid.
//  - Installed: the installed apps as cards, the runtimes and libraries
//    under them, and the clean-up (garbage collection).
//  - Updates: the installed apps a newer release exists for, one by one or
//    all at once; the header pill carries the count.
//  - Details: one app, the shop's app page - the breadcrumb, the icon, the
//    name, the facts, the actions, what this machine downloads, the
//    screenshots, the description, what is new and the version history,
//    what it installs, the information column with the links, more from
//    the same publisher. A screenshot clicked opens it at full size.
//  - Screenshot: one screenshot of the app page at the window's size, to
//    zoom and pan, with the previous and the next one (the arrow keys).
//
// The way back: every page shown goes on a history, and the arrow at the
// left of the header (Alt+Left, the mouse's back button, Escape on a
// screenshot) shows the one before it.
//  - Settings (StoreSettingsPage.cpp): channel, language, servers, the keys
//    the user trusts beside the compiled-in ones, the machine the store
//    detected, the catalog's state, the store folder.
//  - Sign in and Account (StoreAccountPage.cpp): the account service the
//    catalog names (Account.h) - sign in, create an account with the
//    mailed code, the second factor; the account page with its rail:
//    profile, security and sign-in, devices, purchases and licences,
//    notifications, privacy and data. The licences of this machine go up
//    to the account and the account's come down (the AccountSync job).
//
// Jobs (StoreJobs.cpp): Refresh (the catalog from the servers), Reload
// (what is installed), Install, Update, UpdateAll, Remove, Collect; queued,
// one running, each a row of the Downloads panel with its progress bar and
// Pause / Resume / Cancel. The worker posts to the UI thread
// (UltraCanvasApplication::PostToUIThread) and never touches an element.
//
// Advertisements (StoreAds.cpp): the Sponsored tiles of Discover, of a
// search's results, of a category's list and of an app page, asked of the
// service the catalog names (Promote.h) without saying who asks.
//
// Pictures (icons, screenshots) come through AssetCache on a second thread
// and are set on the cards when they arrive.
// Version: 0.11.0 - the account's parcels: how far each is, and the news beside the name (StoreParcels.cpp)
// Version: 0.10.0 - advertisements (StoreAds.cpp)
// Version: 0.9.0 - the way back (the header's arrow, the history of the pages shown); a screenshot at full size
// Version: 0.8.0 - Sign in with the ULTRA OS account (the portal's, UltraAccountCore): the pill always there, the
//                  browser sign-in on a thread, the account page for it
// Version: 0.7.0 - the design's unit: RebuildShell when it changes, a fifth header level, the least and first window sizes at the unit
// Version: 0.6.0 - the account: Sign in, the account page, the licences kept in step with it
// Version: 0.5.0 - the shop design: the header, the Discover sections, the Categories filters, the app page
// Version: 0.4.0 - the open order resumed, the update terms
// Version: 0.3.0 - Buy through the payment service; the licences
// Version: 0.2.0 - codes and ultrastore:// links
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Account.h"
#include "AssetCache.h"
#include "Catalog.h"
#include "CatalogClient.h"
#include "PackageResolver.h"
#include "Parcels.h"
#include "PlatformInfo.h"
#include "Promote.h"
#include "Purchase.h"
#include "Report.h"
#include "StoreEngine.h"
#include "StoreQuery.h"
#include "StoreSettings.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasChipGroup.h"
#include "UltraCanvasCollapsiblePanel.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasWindow.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraStore::Ui {

struct WindowOptions {
    std::string catalogFile;   // show this catalog.json instead of the servers' (no signature check)
    std::string root;          // the store folder; empty: the platform's
    std::string channel;       // "stable" or "beta"; empty: the setting
};

class StoreWindow {
public:
    StoreWindow(UltraCanvas::UltraCanvasApplication& app, WindowOptions options);
    ~StoreWindow();

    StoreWindow(const StoreWindow&) = delete;
    StoreWindow& operator=(const StoreWindow&) = delete;

    bool Create();
    void Show();

    // A link from a QR code or a page: ultrastore://code/<CODE> enters the
    // code; ultrastore://app/<id>[?code=<CODE>] opens the app's details,
    // with the code when it carries one; ultrastore://r/<handle>[/<app>]
    // [?s=<campaign>] is an affiliate's link, reported to the payment
    // service and kept for the checkout (Purchase.h, RecordAffiliateLink),
    // then the app's details or Discover. Anything else is said in the
    // status line.
    void OpenLink(const std::string& url);
    // The code the person typed or arrived with: checked against the
    // catalog, kept in force for StoreSettings::kCodeDays, shown in the
    // prices. An empty text forgets the code.
    void ApplyCode(const std::string& text);

private:
    // ===== shell (StoreWindow.cpp) =====
    void BuildShell();
    // Every length of the shell is made for the unit it was built at
    // (StoreTheme.h, Unit): when the theme's fonts change it - the desktop's
    // font size, its text scale - FollowUnit posts RebuildShell, which builds
    // the shell and the pages again at the new one and shows the page that
    // was open. A form's typed, unsaved text does not survive it.
    void FollowUnit();
    void RebuildShell();
    void BuildHeader();
    // The header in less room: 0 everything with its text; 1 Refresh as its
    // icon; 2 the wordmark as the app icon too; 3 Settings as its icon too;
    // 4 the section pills as wide as their texts and the search field at a
    // smaller least - the last room there is at a large text scale, where
    // every length of the header has grown with the text.
    // After a frame that laid out, FitHeader measures what the header needs
    // at the level it is at (its buttons as wide as their texts, the search
    // field at its least) and moves a level when that does not fit, or back
    // when the fuller level measured earlier fits again - in any language,
    // with no width guessed per language.
    void FitHeader();
    void ApplyHeaderLevel(int level);
    float HeaderNeed() const;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeNavButton(const std::string& id, const std::string& text, float width);
    // A page: a column with the gutter, scrolled as one; the body is where
    // the sections go.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildScrollPage(const std::string& id,
                                                                       std::shared_ptr<UltraCanvas::UltraCanvasContainer>& body);
    void ShowPage(const std::string& id);
    // The history: what a page shown looked like, so Back shows it again.
    struct NavState {
        std::string page;
        std::string details;   // the app of an app page or a screenshot
        std::string before;    // the section the app page was opened from
        int shot = -1;         // the screenshot shown
        bool operator==(const NavState& o) const { return page == o.page && details == o.details && shot == o.shot; }
    };
    void GoBack();
    void UpdateBackButton();
    bool OnWindowEvent(const UltraCanvas::UCEvent& event);   // Alt+Left, the mouse's back button, the screenshot's keys
    void LayoutForSize(float width, float height);
    void SetStatus(const std::string& text, bool isError = false);
    void Alert(const std::string& message, bool isError = true);
    bool OnClosing();

    // ===== data =====
    void OpenStore();                       // the engine, the client, the cached or local catalog
    void SetCatalog(std::shared_ptr<const Catalog> catalog, const std::string& note);
    void SetInstalled(std::vector<InstalledRecord> records);
    ListingFilter BaseFilter() const;
    std::string Lang() const { return lang_; }
    std::string ServerNote() const;         // why nothing can be fetched, or empty
    std::string Today() const;              // "YYYY-MM-DD", UTC
    // Where the buyer is, for the checkout: `setting` (the settings'
    // country; "" asks what an empty setting gives), else the signed-in
    // account's, else the region of the system's language. UI thread.
    std::string BuyerCountryNow(const std::string& setting) const;
    const PromoCode* CodeInForce() const;   // the settings' code when the catalog knows it and it is valid today
    const PromoCode* CodeFor(const Component& app) const;   // CodeInForce() when it applies to the app
    // The apps of the catalog this machine lists, with the filter.
    std::vector<AppListing> Listings(const ListingFilter& filter) const;
    // Sorted: 0 newest release first, 1 by name, 2 price low to high.
    static void SortListings(std::vector<AppListing>& apps, int mode);
    // The admin's picks (the catalog's `featured`), newest release first.
    std::vector<AppListing> EditorsPicks() const;
    // The app the Discover hero shows: the admin's newest pick this machine
    // can install, else the newest release in the catalog.
    std::optional<AppListing> FeaturedApp() const;
    // What this machine would download for the app's release, with what it
    // already has; nothing when there is no package for it.
    std::optional<InstallPlan> PlanFor(const AppListing& l) const;
    std::string CategoryOf(const Component& app) const;    // the first category, or ""
    std::string PublisherName(const Component& app) const; // the catalog's name for the publisher id, else the id
    const Publisher* PublisherOf(const Component& app) const;
    std::string LanguagesOf(const Component& app) const;   // "English, Deutsch, +6"
    std::string PriceText(const Component& app) const;     // "Free", "29.90 EUR", with the code in force; no trial note

    // ===== pages =====
    void RebuildAllPages();
    void RebuildDiscover();
    void RebuildCategories();
    void RebuildInstalled();
    void RebuildUpdates();
    // The cards of the apps into a wrapping grid, or the empty text.
    void FillGrid(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& grid, const std::vector<AppListing>& apps,
                  const std::string& idPrefix, const std::string& emptyText);
    // `touched`, when given, is asked before the card or its button does what it does; false: it does not (an advertisement's click).
    std::shared_ptr<UltraCanvas::UltraCanvasCard> MakeAppCard(const AppListing& l, const std::string& id,
                                                              const std::function<bool()>& touched = {});
    // A numbered row of "New and updated": the icon, the name, the version
    // line, the action.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeAppRow(const AppListing& l, const std::string& id, int number);
    // A compact row of "More from the publisher".
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeAppLink(const AppListing& l, const std::string& id);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeHero(const AppListing& l);
    // The hero's description: between the text and the screenshot when the
    // window holds three columns, else under them.
    void PlaceHeroAbout(float width);
    std::weak_ptr<UltraCanvas::UltraCanvasContainer> heroAbout_;
    int heroAboutOrder_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeCategoryPills();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeWhyStrip();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeCodeRow();
    // A picture element that loads from the cache, or asks for the URL.
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> MakePicture(const std::string& id, const std::string& url, float w, float h);
    // Install / Try / Buy, Open, Update, Remove - what fits the app's state.
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasButton>> PrimaryActions(const AppListing& l, const std::string& id);
    void ShowDetails(const std::string& appId);
    // The report form on the app page (Report.h): opened by Report a
    // problem, sent on a thread, the receipt kept in the settings; the
    // outcomes of the reports about the app are shown above it.
    void SendReportNow(const std::string& appId);
    void HideDetails();
    // A screenshot of the app page at full size, the index into the app's
    // screenshots; StepShot shows the previous (-1) or the next (+1).
    void BuildShotPage();
    void ShowShot(int index);
    void StepShot(int delta);
    void RebuildShot();
    std::vector<std::string> ShotUrls() const;   // the app page's screenshots, resolved
    void RebuildDetails();
    std::string StateLine(const AppListing& l) const;
    // The facts under an app's name: the trial, the licence, the age, the
    // account, the update period.
    std::vector<std::string> FactsOf(const AppListing& l) const;

    // ===== actions =====
    void InstallApp(const std::string& appId);
    void BuyApp(const std::string& appId);     // through the catalog's payment service; else the publisher's page
    void UpdateApp(const std::string& appId);
    void UpdateAll();
    void RemoveApp(const std::string& appId);
    void LaunchApp(const std::string& appId);   // its current version, on its runtime layer
    void Collect();
    void RefreshCatalog();
    void ReloadInstalled();

    // ===== pictures =====
    void RequestPicture(const std::string& url, const std::weak_ptr<UltraCanvas::UltraCanvasUIElement>& target);
    void PictureReady(const std::string& url, const std::string& path);
    void StopPictureThread();

    // ===== jobs (StoreJobs.cpp) =====
    enum class JobKind { Refresh, Reload, Install, Update, UpdateAll, Remove, Collect, Buy, AccountSync, Referral };
    struct Job {
        uint64_t id = 0;
        JobKind kind = JobKind::Reload;
        std::string appId;
        std::string title;
        bool showInQueue = true;
        bool resume = false;   // Buy: the settings' open order, not a new one
        std::string country;   // Buy: where the buyer is (BuyerCountryNow), set when the job is queued
        std::string ref, via;  // Buy: the affiliate links followed (StoreSettings::ReferralFor, LastReferral), set when the job is queued
        std::string promote;   // Buy: the advertisement for the app clicked last (StoreSettings::AdClickFor), as well
        AffiliateLink link;    // Referral: the ultrastore://r/ link to report to the payment service
    };
    struct JobResult {
        bool ok = true;
        std::string message;                       // for the status line
        bool haveInstalled = false;
        std::vector<InstalledRecord> installed;
        bool haveLicences = false;
        std::vector<LicenceRecord> licences;
        std::shared_ptr<const Catalog> catalog;    // Refresh: the new catalog
        CatalogState state;
    };
    enum class QueueState { Waiting, Running, Done, Failed, Cancelled };
    struct QueueEntry {
        uint64_t jobId = 0;
        std::string title;
        std::string status;
        QueueState state = QueueState::Waiting;
        double fraction = -1.0;                    // < 0: unknown
        bool paused = false;
        std::weak_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> gauge;
        std::weak_ptr<UltraCanvas::UltraCanvasLabel> statusLabel;
        std::weak_ptr<UltraCanvas::UltraCanvasButton> pauseButton;
    };
    void Enqueue(Job job);
    void RunNextJob();
    JobResult RunJob(const Job& job, const std::shared_ptr<const Catalog>& catalog, const std::string& channel,
                     const std::function<void(const std::string&, double)>& progress);
    void JobProgress(uint64_t jobId, const std::string& status, double fraction);
    void JobFinished(uint64_t jobId, JobResult result);
    void CancelJob(uint64_t jobId);
    void TogglePause(uint64_t jobId);
    void DismissFinished();
    void RebuildQueuePanel();
    void UpdateQueueSummary();
    QueueEntry* FindEntry(uint64_t jobId);
    bool Busy() const { return running_.has_value(); }
    bool HasJobFor(const std::string& appId) const;
    void StopJobThread();

    // ===== advertisements (StoreAds.cpp) =====
    // A page that has room for advertisements says so while it is built;
    // they are asked for once the page is shown and stands still for a
    // moment, so that no word is asked for on the way to the next, and the
    // tiles go to the front of `grid` when the answer comes. `around` (a
    // section of their own) shows itself with the first one. An answer is
    // used again for some minutes, so a page built again keeps its tiles.
    // `listed`: the apps a short list shows already, which are not shown
    // again above it.
    void OfferAdSlot(const std::string& page, AdQuestion question, const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& grid,
                     const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& around = nullptr, std::set<std::string> listed = {});
    void ClearAdSlots(const std::string& page);   // the page is about to be built again
    void ServeAds();                         // soon: the slots of the page shown
    void ServeAdsNow();
    void StopAds();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeAdTile(const Advertisement& ad, const std::string& id);   // null for one not to be shown here
    void AdClicked(const Advertisement& ad);
    void AdInstalled(const std::string& appId);
    void HideAd(int64_t campaign);
    void TellAds(std::vector<std::pair<std::string, AdEvent>> events);   // on a thread, nothing waits for it
    struct AdSlot {
        std::string page;
        AdQuestion question;
        std::set<std::string> listed;
        std::weak_ptr<UltraCanvas::UltraCanvasContainer> grid, around;
        std::vector<std::pair<int64_t, std::weak_ptr<UltraCanvas::UltraCanvasContainer>>> tiles;   // by campaign
        bool filled = false;
    };
    struct AdAnswer {
        std::vector<Advertisement> ads;
        std::chrono::steady_clock::time_point at{};
        bool asking = false;
    };
    void FillAdSlot(AdSlot& slot, const AdAnswer& answer);
    std::vector<AdSlot> adSlots_;
    std::map<std::string, AdAnswer> adAnswers_;   // by AdQuestion::Key
    std::set<std::string> adsTold_;               // the tokens reported as shown
    std::map<int64_t, int> adsShown_;             // how often this run showed a campaign
    UltraCanvas::TimerId adTimer_ = UltraCanvas::InvalidTimerId;
    int adTiles_ = 0;                             // for the tiles' names

    // ===== the account (StoreAccountPage.cpp) =====
    std::string AccountUrl() const;          // the setting, else the catalog's account_url
    AccountClient AccountClientNow() const;
    DeviceInfo ThisDevice() const;
    void BuildSignInPage();
    void BuildAccountPage();
    void OpenAccount();                      // the header pill: the account page, or Sign in
    void ShowSignIn(const std::string& mode);   // "signin", "signup", "verify", "twofactor", "reset", "done"
    void RebuildSignIn();
    void RebuildAccount();
    void ShowAccountSection(const std::string& section);
    void RefreshMe();                        // GET /v1/me on a thread, then the page
    void FinishSignIn(const SignedIn& signedIn);
    void SignOutAccount(bool everywhere);
    void ForgetAccount(const std::string& why);   // the session is gone: the file removed, the pill reset
    void UpdateAccountPill();
    // Who the pill names: the signed-in person of either account, or false.
    bool PillProfile(AccountProfile& profile) const;

    // ----- the ULTRA OS account (StoreAccountPage.cpp) -----
    // The account every ULTRA OS application signs in with: the UltraStore
    // portal's (Server/UltraStorePortal, *One sign-in for every service*),
    // through UltraAccountCore. Signing in is the browser's - the password
    // is typed into the account's own page - and the session is the
    // machine's, shared with UltraAccount, UltraFeedback and the rest
    // (UltraAccount::Session). It is the store's account unless the
    // settings or the catalog name an account service of the earlier kind
    // (AccountUrl), which then keeps the pages above.
    bool UltraAccountInUse() const;          // built with the client, and no such service named
    void LoadUltraAccount();                 // the shared session as it is on disk: no network
    void StartUltraSignIn(bool create);      // the browser sign-in, on a thread
    void CancelUltraSignIn();
    void StopUltraSignIn();                  // ends and joins the thread
    void SignOutUltraAccount();
    void OpenUltraAccountPage();             // the account's own page, in the browser
    void BuildUltraSignIn(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& form);
    void BuildUltraAccount();                // the account page for it
    // The account's access token for a checkout at `paymentUrl`, renewed if
    // it has run out - or "" when nobody is signed in, or the payment
    // service is not the account's own (PaymentServiceIsTheAccounts). Asks
    // the account: a job thread's call.
    static std::string CheckoutToken(const std::string& paymentUrl);

    // ----- the parcels of what the account bought (StoreParcels.cpp) -----
    void StartParcels();                     // with a catalog: asked for now, and every quarter of an hour
    void RefreshParcels(bool opened);        // on a thread; `opened`: the person has the page in front of them
    void OpenParcels();                      // the page is opened: what is new now is marked on it
    void ParcelsShown();                     // and was seen: the number beside the name goes, the portal is told
    void ForgetParcels();                    // signed out
    void BuildParcels();                     // the card on the account's page
    int ParcelNews() const;
    std::string PillText(const AccountProfile& profile) const;   // the name, and how much is new

    void SyncAccountLicences();              // the AccountSync job
    // One request on a thread, its value handled on the UI thread; a
    // failure goes to the status line, a "signed_out" answer forgets the session.
    template <class T>
    void AccountTask(const std::string& status, std::function<Result<T>()> work, std::function<void(const T&)> done) {
        SetStatus(status);
        std::weak_ptr<int> token = alive_;
        std::thread([this, token, work, done]() {
            const Result<T> r = work();
            app_.PostToUIThread([this, token, r, done]() {
                if (!token.lock()) return;
                if (!r) {
                    if (r.error.detail == "signed_out") { ForgetAccount(r.error.message); return; }
                    SetStatus(r.error.message, true);
                    return;
                }
                if (done) done(r.Value());
            });
        }).detach();
    }

    // ===== settings page (StoreSettingsPage.cpp) =====
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSettingsPage();
    void LoadSettingsIntoPage();
    void SaveSettingsFromPage();
    void RefreshSettingsInfo();
    void ApplySettings();                   // the client follows the settings

    // ===== members =====
    UltraCanvas::UltraCanvasApplication& app_;
    WindowOptions options_;
    StoreSettings settings_;
    std::string lang_ = "en";
    std::string channel_ = "stable";
    PlatformInfo platform_;

    std::unique_ptr<StoreEngine> engine_;
    std::unique_ptr<CatalogClient> client_;
    std::unique_ptr<AssetCache> assets_;
    std::string storeError_;                // the engine could not open
    std::shared_ptr<const Catalog> catalog_;
    std::string catalogNote_;               // where the catalog came from, or why there is none
    CatalogState catalogState_;
    std::vector<InstalledRecord> installed_;
    std::vector<LicenceRecord> licences_;      // the apps bought here
    const LicenceRecord* Bought(const std::string& appId) const;
    // The licence's terms for an app bought here, else an empty Licence.
    Licence PurchaseOf(const std::string& appId) const;
    bool resumedOrder_ = false;                // the settings' open order was looked at once
    bool localCatalog_ = false;
    bool autoExpanding_ = false;            // the panel opening for a job, not the user's fold

    std::shared_ptr<int> alive_ = std::make_shared<int>(1);   // posted tasks check it

    // the shell
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> root_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> header_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> backButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> logoButton_;
    std::map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasButton>> navButtons_;   // page id -> pill
    std::shared_ptr<UltraCanvas::UltraCanvasBadge> updatesBadge_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> searchInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> refreshButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> accountButton_;
    static constexpr int kHeaderLevels = 5;
    static constexpr float kSearchMinWidth = 120.0f;        // the design's pixels
    static constexpr float kSearchTightMinWidth = 64.0f;    // at the last level
    float SearchMinWidth() const;                           // the window's pixels, at the level in force
    std::map<std::string, float> navWidths_;                // page id -> the pill's width, the design's pixels
    int headerLevel_ = 0;
    float headerNeed_[kHeaderLevels] = {0, 0, 0, 0, 0};   // measured per level, 0 not yet
    bool headerLevelPosted_ = false;
    float shellUnit_ = 0.0f;                // the unit the shell was built at
    bool shellRebuildPosted_ = false;
    std::string statusText_;                // the status line's, for a rebuilt shell
    bool statusIsError_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pageHost_;
    std::shared_ptr<UltraCanvas::UltraCanvasCollapsiblePanel> downloads_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> queueList_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> statusLabel_;
    std::map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasContainer>> pages_;
    std::string currentPage_ = "discover";
    std::string pageBeforeDetails_ = "discover";
    std::vector<NavState> history_;          // the pages shown before this one, the last on top
    NavState shown_;                         // the page shown now, as the history keeps it
    bool goingBack_ = false;                 // ShowPage from GoBack: nothing goes on the history
    static constexpr size_t kHistoryLength = 50;

    // Discover
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> discoverBody_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> codeInput_;
    std::string search_;
    // Categories
    std::shared_ptr<UltraCanvas::UltraCanvasChipGroup> categoryChips_;
    std::vector<std::string> categories_;
    std::string category_;
    std::string priceFilter_ = "all";       // "all", "free", "paid"
    std::map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasButton>> priceButtons_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> openSourceBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> hideInstalledBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> sortDropdown_;
    int sortMode_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> categoryHeading_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> categoryGrid_;
    // Installed
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> installedBody_;
    // Updates
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> updatesBody_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> updateAllButton_;
    // Details
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> detailsPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> detailsBody_;
    std::string detailsAppId_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> reportForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> reportKind_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> reportText_;
    bool reportOpen_ = false;
    // Screenshot
    std::shared_ptr<UltraCanvas::UltraCanvasZoomPanImage> shotImage_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> shotTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> shotPrev_, shotNext_;
    int shotIndex_ = 0;
    // The account
    AccountSession account_;                 // this machine's session, from <root>/account.json
    std::optional<Me> me_;                   // as last fetched
    std::vector<AccountNotice> notices_;
    std::string signInMode_ = "signin";
    std::string signInEmail_;                // carried between the steps
    std::string signInHint_;                 // what the last step said
    std::vector<std::string> recoveryCodes_; // shown once after two-factor went on
    TwoFactorSetup twoFactorSetup_;          // while the app is being set up
    std::string accountSection_ = "profile";
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> signInBody_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> accountRail_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> accountBody_;
    std::map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasButton>> railButtons_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> siEmail_, siPassword_, siCode_, siYear_, siTotp_, siNewPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> siCountry_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> siConsent_, siMarketing_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> apName_, apHandle_, apLanguage_, apCountry_, apYear_, apEmail_, apEmailPassword_, apEmailCode_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> apAbout_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> apCurrentPassword_, apNewPassword_, apTotpCode_, apDeletePassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> accountUrlInput_;
    // The ULTRA OS account: the shared session as last read, and a browser
    // sign-in under way.
    struct UltraSignInRun { std::atomic<bool> cancelled{false}; };
    bool ultraSignedIn_ = false;
    std::string ultraUrl_, ultraEmail_, ultraName_;
    std::shared_ptr<UltraSignInRun> ultraRun_;
    std::thread ultraThread_;
    std::string ultraSignInUrl_;             // the page the browser was sent to, to open again
    bool ultraCreating_ = false;
    // The parcels, as last answered; which are marked new on the page.
    std::optional<ParcelList> parcels_;
    std::set<std::string> parcelBadges_;
    bool parcelsNeedSignIn_ = false;         // signed in from before the app asked for the purchases
    uint64_t parcelAsk_ = 0;                 // the last question: an earlier one's answer is not taken
    UltraCanvas::TimerId parcelTimer_ = UltraCanvas::InvalidTimerId;
    // Settings
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> channelDropdown_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> languageInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> countryInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> serversArea_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> keysArea_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> refreshOnStartBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> settingsInfo_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> builtinInfo_;

    // jobs
    std::deque<Job> pending_;
    std::optional<Job> running_;
    std::vector<QueueEntry> queue_;
    std::thread jobThread_;
    std::atomic<bool> cancelRunning_{false};
    uint64_t nextJobId_ = 1;

    // pictures
    std::thread pictureThread_;
    std::mutex pictureMutex_;
    std::condition_variable pictureWake_;
    std::deque<std::string> pictureQueue_;
    bool pictureStop_ = false;
    std::map<std::string, std::string> picturePaths_;                                            // url -> file
    std::map<std::string, std::vector<std::weak_ptr<UltraCanvas::UltraCanvasUIElement>>> pictureWaiters_;

    static constexpr int kMinWidth = 900;    // the design's pixels
    static constexpr int kMinHeight = 560;
    int minWidth_ = kMinWidth;               // the window's, set when it is made (the window keeps them)
    int minHeight_ = kMinHeight;
    int MinWidth() const;
    int MinHeight() const;
};

} // namespace UltraStore::Ui
