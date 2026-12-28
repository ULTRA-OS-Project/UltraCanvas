// Apps/UltraStoreAdmin/ui/AdminWindow.h
// The admin backend's window: a sidebar with the store's pages (Overview,
// Publish, Keys, Settings) and one entry per app and per component; on the
// right the page, for an app or component the form with every setting the
// catalog carries, its texts per language, its releases and packages. Every
// operation goes through UltraStoreAdminCore - the same AdminDatabase,
// KeyVault, PackageStore, CatalogPublisher and Translation the commands
// use - so the window and the command line never disagree. The slow ones
// (a new key's Argon2id seal, a publish, a translation) run on a worker
// thread and report through UltraCanvasApplication::PostToUIThread.
// Version: 0.8.0 - what waits for the operator at the portal: the page, the banner, the number in the sidebar
// Version: 0.7.0 - the Apps and components page: the table with its filters and search
// Version: 0.6.0 - the Overview as the design's dashboard: the tiles, revenue by week, top apps, latest sales, the publish, the translations, the keys
// Version: 0.5.0 - the Finance page: the statement, net by month, the apps, the partners and their payouts, the reversals
// Version: 0.5.0 - the Marketplace page and the notices banner removed with the marketplace service (2026-12-04)
// Version: 0.4.0 - the Marketplace page and the notices banner
// Version: 0.3.1 - categories from the store's fixed list only (UltraStore::StoreCategories)
// Version: 0.3.0 - the Affiliates and codes page
// Version: 0.2.0 - the upload to the host on the Publish page
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AdminDatabase.h"
#include "Finance.h"
#include "PackageStore.h"
#include "PortalQueue.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasChipGroup.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "Plugins/Charts/UltraCanvasChartDataStructures.h"
#include "Plugins/Charts/UltraCanvasSpecificChartElements.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraStoreAdmin::Ui {

class AdminWindow {
public:
    AdminWindow(UltraCanvas::UltraCanvasApplication& app, std::string storeDirUtf8);
    ~AdminWindow();
    AdminWindow(const AdminWindow&) = delete;
    AdminWindow& operator=(const AdminWindow&) = delete;

    bool Create();
    void Show();

private:
    using Container = UltraCanvas::UltraCanvasContainer;
    using Label = UltraCanvas::UltraCanvasLabel;
    using Button = UltraCanvas::UltraCanvasButton;
    using TextInput = UltraCanvas::UltraCanvasTextInput;
    using TextArea = UltraCanvas::UltraCanvasTextArea;
    using Dropdown = UltraCanvas::UltraCanvasDropdown;
    using Checkbox = UltraCanvas::UltraCanvasCheckbox;

    // ----- shell (AdminWindow.cpp) -----
    void BuildShell();
    // Every length of the shell is made for the unit it was built at
    // (AdminTheme.h, Unit): when the theme's fonts change it - the desktop's
    // font size, its text scale - FollowUnit posts RebuildShell, which builds
    // the shell and the pages again at the new one and shows the page that
    // was open. An open form goes through its draft (ReadForm, FillForm), so
    // its unsaved edits stay; a text typed into another page's fields does
    // not survive it. While a job runs the rebuild waits for its end.
    void FollowUnit();
    void RebuildShell();
    std::shared_ptr<Container> BuildPage(const std::string& id, const std::string& title,
                                         std::shared_ptr<Container>& header, std::shared_ptr<Container>& body);
    void ShowPage(const std::string& id);
    void LayoutForSize(float width, float height);
    void SetStatus(const std::string& text, bool isError = false);
    void Alert(const std::string& message, bool isError = true);
    bool OnClosing();
    void RebuildSidebar();                 // the apps and components as items
    void ReloadComponents();               // from the database

    // ----- the store pages -----
    void BuildOverviewPage();
    void RefreshOverview();
    // The table of every app and component (the design's AdminApps artboard):
    // the filter chips, the search, one row each with its state against the
    // last publish; Open shows the form.
    void BuildAppsPage();
    void RefreshAppsPage();
    void BuildSettingsPage();
    void LoadSettingsPage();
    void SaveSettingsPage();
    void BuildKeysPage();
    void RefreshKeysPage();
    void BuildPublishPage();
    void CheckCatalog();
    void PublishNow();
    void UploadNow();
    void BuildAffiliatesPage();
    void RefreshAffiliatesPage();
    // The books (Finance.h): the statement for the chosen period, net by
    // month as a bar chart, the apps, the partners with what they are owed
    // and a payout recorded, the reversals; the statement exported as CSV.
    void BuildFinancePage();
    void RefreshFinancePage();
    std::string FinancePeriod() const;          // the period the dropdown names
    std::string AppName(const std::string& id) const;

    // ----- what waits at the portal (AdminWaitingPage.cpp) -----
    // Asked every five minutes while an operator is signed in: the number in
    // the sidebar, the banner above every page, the page with the entries,
    // and a desktop notification for what came since the program started.
    void StartPortal();                               // the session kept, the timer, the first question
    void StopPortal();
    std::string PortalFile() const;
    void AskPortal();
    void SignInAtPortal();                            // the dialog
    void SignOutAtPortal();
    void OpenPortalPage(const std::string& url);      // in the browser, the portal's own pages only
    void BuildWaitingBanner();
    void BuildWaitingPage();
    void RefreshWaiting();
    void RefreshWaitingBanner();
    void TellOnDesktop(const std::vector<WaitingItem>& fresh);
    void PresentWaiting();   // the window in front, on that page: a notification was clicked
    // Shared with the threads that ask: they reach the application through
    // it and find `app` null once the window is gone.
    struct PortalLink {
        std::mutex mutex;
        std::condition_variable finished;
        UltraCanvas::UltraCanvasApplication* app = nullptr;
        int out = 0;                                  // questions on their way
    };
    template <class T> void PortalTask(std::function<T()> work, std::function<void(const T&)> done);

    // ----- the component form (AdminComponentPage.cpp) -----
    void BuildComponentPage();
    void ShowComponent(const std::string& id);      // loads the draft and fills the form
    void NewComponent(UltraStore::ComponentKind kind);
    void FillForm();                                  // draft -> controls
    bool ReadForm(std::string& error);                // controls -> draft
    void SaveComponent();
    void RevertComponent();
    void DeleteComponent();
    void RebuildTextsSection();
    void RebuildReleasesSection();
    void PickIcon();
    void PickScreenshot();
    void AddRelease();
    void RemoveRelease(const std::string& version);
    void AddPackage(const std::string& version);
    void RemovePackage(const std::string& version, size_t index);
    void TranslateDraft();
    bool EnsureDraftSaved(std::function<void()> then);   // asks when the draft has unsaved edits

    // ----- jobs -----
    struct JobOutcome {
        bool ok = true;
        std::string message;
        std::vector<std::string> lines;   // warnings, a report
    };
    void RunJob(const std::string& title, std::function<JobOutcome()> work, std::function<void(const JobOutcome&)> done);
    bool Busy() const { return busy_; }

    // ----- members -----
    UltraCanvas::UltraCanvasApplication& app_;
    AdminStore store_;
    AdminDatabase db_;
    std::string storeError_;
    std::vector<UltraStore::Component> components_;
    std::vector<UltraStore::Publisher> publishers_;
    std::vector<KeyRecord> keys_;
    std::shared_ptr<int> alive_ = std::make_shared<int>(1);
    std::thread worker_;
    std::atomic<bool> busy_{false};

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<Container> root_;
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> sidebar_;
    std::shared_ptr<Container> pageHost_;
    std::shared_ptr<Label> statusLabel_;
    std::string statusText_;                // the status line's, for a rebuilt shell
    bool statusIsError_ = false;
    float shellUnit_ = 0.0f;                // the unit the shell was built at
    bool shellRebuildPosted_ = false;
    bool shellRebuildPending_ = false;      // asked for while a job ran
    std::map<std::string, std::shared_ptr<Container>> pages_;
    // what waits at the portal
    std::shared_ptr<PortalLink> portalLink_;
    PortalSettings portal_;
    UltraCanvas::TimerId portalTimer_ = UltraCanvas::InvalidTimerId;
    bool portalAsking_ = false;
    std::optional<WaitingList> waiting_;              // what was last heard; nothing before the first answer
    std::string waitingCheckedAt_, waitingError_;     // when that was, "14:32"; why the last question got no answer
    std::set<std::string> waitingTold_;               // the entries known (NewSince)
    bool waitingToldKnown_ = false;                   // false until the first answer: what it holds is not news
    std::shared_ptr<Container> waitingBanner_, waitingBody_;
    std::shared_ptr<Label> waitingBannerTitle_, waitingBannerText_;
    std::shared_ptr<Button> waitingBannerGo_, waitingBannerHide_, waitingCheck_, waitingSign_;
    uint64_t endpoint_ = 0;                           // on the UltraMessage bus, for the notifications
    bool busFailed_ = false;
    std::shared_ptr<std::set<std::string>> postedNotifications_ = std::make_shared<std::set<std::string>>();   // under the link's mutex
    std::string currentPage_;
    int appsSection_ = -1, componentsSection_ = -1;

    // overview: the dashboard
    std::shared_ptr<Label> overviewText_;
    std::shared_ptr<Label> tileRevenue_, tileRevenueSub_, tileOrders_, tileOrdersSub_, tileApps_, tileAppsSub_, tileOwed_, tileOwedSub_;
    std::shared_ptr<Label> overviewChartCaption_, overviewPublish_, overviewPublishWarnings_, overviewTranslationsText_;
    std::shared_ptr<UltraCanvas::UltraCanvasBarChartElement> overviewChart_;
    std::shared_ptr<UltraCanvas::ChartDataVector> overviewChartData_;
    std::shared_ptr<Container> overviewTopApps_, overviewSales_, overviewTranslations_, overviewKeys_;
    std::shared_ptr<Button> overviewTranslate_;
    std::string overviewTranslateId_;      // the app with the most languages missing, which the button opens
    std::shared_ptr<TextInput> newId_, newName_;
    std::shared_ptr<Dropdown> newKind_;
    // apps and components
    std::shared_ptr<UltraCanvas::UltraCanvasChipGroup> appsFilter_;
    std::shared_ptr<TextInput> appsSearch_;
    std::shared_ptr<Container> appsList_;
    std::shared_ptr<Label> appsCount_;
    // settings
    std::map<std::string, std::shared_ptr<TextInput>> settingInputs_;
    std::shared_ptr<Label> settingsInfo_;
    // keys
    std::shared_ptr<Container> keysList_;
    std::shared_ptr<TextInput> keyName_, keyPass_, keyPassAgain_;
    // publish
    std::shared_ptr<TextInput> publishDir_, publishPass_;
    std::shared_ptr<Dropdown> publishKey_;
    std::shared_ptr<Checkbox> publishCopy_;
    std::shared_ptr<Label> publishReport_;
    std::shared_ptr<TextInput> uploadUrl_, uploadUser_, uploadPass_, uploadKeyFile_;
    std::shared_ptr<Checkbox> uploadAll_;
    // affiliates and codes
    std::shared_ptr<Container> affiliatesList_, codesList_;
    std::shared_ptr<Label> salesText_;
    std::shared_ptr<TextInput> aId_, aName_, aContact_, aShare_, aRecruitShare_;
    std::shared_ptr<Dropdown> aRecruitedBy_;
    std::shared_ptr<TextInput> cCode_, cPercent_, cAmount_, cCurrency_, cApps_, cFrom_, cUntil_;
    std::shared_ptr<Dropdown> cAffiliate_;
    std::shared_ptr<TextInput> sCode_, sApp_, sAmount_, sCurrency_;
    // finance
    std::shared_ptr<Dropdown> financePeriod_, payoutPartner_;
    std::shared_ptr<Label> financeStatement_, financeChartCaption_, financeReversals_;
    std::shared_ptr<Container> financeApps_, financePartners_;
    std::shared_ptr<UltraCanvas::UltraCanvasBarChartElement> financeChart_;
    std::shared_ptr<UltraCanvas::ChartDataVector> financeChartData_;
    std::shared_ptr<TextInput> payoutAmount_, payoutCurrency_, payoutNote_;
    std::vector<std::string> financePeriods_;
    FinanceReport finance_;
    // the component form
    std::shared_ptr<Container> formBody_;
    std::shared_ptr<Label> formTitle_;
    UltraStore::Component draft_;
    bool draftIsNew_ = false;
    bool draftDirty_ = false;
    std::string formLanguage_ = "en";
    std::shared_ptr<TextInput> fId_, fName_, fLicense_, fHomepage_, fSupport_, fPrivacy_, fSource_, fSuccessor_,
                               fTags_, fSourceLanguage_, fPrice_, fCurrency_, fTrialDays_, fUntil_, fIcon_,
                               fSummary_, fNewLanguage_;
    std::shared_ptr<TextArea> fDescription_;
    std::shared_ptr<Dropdown> fKind_, fPublisher_, fVisibility_, fLifecycle_, fAgeRating_, fPricingModel_, fUpdatePeriod_, fLanguage_;
    std::shared_ptr<Checkbox> fOpenSource_, fRequiresAccount_, fFeatured_;
    // The store's fixed categories (UltraStore::StoreCategories), any number.
    std::shared_ptr<UltraCanvas::UltraCanvasChipGroup> fCategories_;
    std::shared_ptr<Container> fScreenshots_, fTexts_, fReleases_;
    std::shared_ptr<Label> fMachineNote_;
    // the add-release and add-package editors
    std::shared_ptr<Container> releaseEditor_;
    std::shared_ptr<TextInput> rVersion_, rDate_, rDepends_, rNotes_;
    std::shared_ptr<Dropdown> rChannel_;
    std::shared_ptr<Container> packageEditor_;
    std::string packageEditorVersion_;
    std::string packageFile_;
    std::shared_ptr<Label> pFile_;
    std::shared_ptr<Dropdown> pOs_, pArch_, pAccess_;
    std::shared_ptr<TextInput> pVariants_, pMinOs_, pEntry_;

    static constexpr int kMinWidth = 900;    // the design's pixels
    static constexpr int kMinHeight = 560;
    int minWidth_ = kMinWidth;               // the window's, set when it is made (the window keeps them)
    int minHeight_ = kMinHeight;
};

} // namespace UltraStoreAdmin::Ui
