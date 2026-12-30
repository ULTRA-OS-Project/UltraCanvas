// Apps/UltraCloudAdmin/ui/CloudAdminWindow.h
// UltraCloud Admin's window - what ULTRA OS Cloud earns and what it costs.
//
// The dashboard (CloudDashboard.cpp): what there is now - storage used and
// sold, the accounts, what comes in and goes out a month -, and below it the
// figures of a range of days, chosen from presets or from two dates, beside
// the range before it: income, the hosters' cost, the payment provider's
// part, the result, new accounts, their course, the cost by storage hoster
// and the packages.
//
// The plans (CloudPlans.cpp): what people can buy - each with its size, its
// prices and the days it is sold - and what holds for everybody, such as the
// free storage.
//
// The prices (CloudPrices.cpp): the storage hosters, what each takes from
// which day on, and what the payment provider keeps of a payment - what the
// dashboard's costs are reckoned from.
//
// An operator signs in with their account at the UltraStore portal; every
// role reads, and who manages the money there changes plans and prices here.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRACLOUDADMIN_CLOUDADMINWINDOW_H
#define ULTRACLOUDADMIN_CLOUDADMINWINDOW_H

#include "../../UltraAffiliates/ui/AffiliateUi.h"   // the elements, the table, the form and the worker (Ui::, Async)
#include "../core/CloudAdminClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace UltraCloudAdmin {

namespace Ui = UltraAffiliates::Ui;

class CloudAdminWindow {
public:
    CloudAdminWindow(UltraCanvas::UltraCanvasApplication& app, CloudAdminSettings settings);
    ~CloudAdminWindow();

    bool Create();
    void Show();

private:
    enum class Page { Dashboard, Plans, Prices };

    // ----- the frame (CloudAdminWindow.cpp) -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    void ShowPage(Page page);
    void Rebuild();                 // the page again: signed in or out, a new theme
    void Reload();                  // what it shows, asked for again
    void ShowText(const std::string& text);   // instead of a page
    UltraCanvas::UltraCanvasContainer& NewPane();
    void SetNotice(const std::string& text, bool isError = false);
    void UpdateFrame();
    void OpenInBrowser(const std::string& path);

    // ----- the session -----
    bool SignedIn() const { return !settings_.token.empty(); }
    CloudAdminClient Service() const { return CloudAdminClient(settings_.url, settings_.token); }
    void Connect();
    void OpenSignIn();
    void SignOut();
    void Failed(const Error& error);

    // ----- the dashboard (CloudDashboard.cpp) -----
    void BuildDashboard();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildRangeRow();
    void SetRange(const Range& range, int preset);   // -1: two days of the person's own
    void LoadFigures();
    void ShowFigures();
    void AddNow(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);
    void AddHints(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);
    void AddRange(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);
    void AddCharts(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);
    void AddHosterCosts(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);
    void AddPackages(UltraCanvas::UltraCanvasContainer& pane, const Economics& figures);

    // ----- the plans (CloudPlans.cpp) -----
    void BuildPlans();
    void LoadPlans();
    void ShowPlans();
    void AddPlansSection(UltraCanvas::UltraCanvasContainer& pane);
    void AddSettingsSection(UltraCanvas::UltraCanvasContainer& pane);
    void EditPlan(const Plan& plan);                             // id 0: a new one
    void RemovePlan(const Plan& plan);

    // ----- the prices (CloudPrices.cpp) -----
    void BuildPrices();
    void LoadPrices();
    void ShowPrices();
    void AddHosterSection(UltraCanvas::UltraCanvasContainer& pane, const Hoster& hoster);
    void AddPaymentsSection(UltraCanvas::UltraCanvasContainer& pane);
    void EditHoster(const Hoster& hoster);                       // id 0: a new one
    void EditPrice(const Hoster& hoster, const Price& price);
    void RemoveHoster(const Hoster& hoster);
    void RemovePrice(const Hoster& hoster, const Price& price);
    // Any page's change on its way; `done` runs when it is made, `refused` (when
    // given) gets why it is not.
    void Change(std::function<Result<Done>()> change, const std::string& notice, std::function<void()> done = nullptr,
                std::function<void(const std::string&)> refused = nullptr);

    UltraCanvas::UltraCanvasApplication& app_;
    CloudAdminSettings settings_;
    std::optional<Operator> me_;
    Page page_ = Page::Dashboard;

    Range range_;
    int preset_ = 0;                // which of kPresets, -1 for two days of the person's own
    std::optional<Economics> figures_;
    std::optional<Plans> plans_;
    std::optional<Prices> prices_;
    int figuresTurn_ = 0, plansTurn_ = 0, pricesTurn_ = 0;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> dashboardTab_, plansTab_, pricesTab_, refresh_, account_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pane_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> nowPane_, rangePane_;   // the dashboard's parts that figures fill
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> presetChoice_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> rangeText_;
    std::shared_ptr<UltraCanvas::UltraCanvasDatePicker> fromPicker_, toPicker_;
    bool settingRange_ = false;     // the controls are being set, not used
    int themeHandler_ = -1;

    UltraAffiliates::Async async_;   // the last member: gone first, so that no answer finds a window half gone
};

// "Administrator", for the role the portal calls admin.
std::string RoleLabel(const std::string& role);

} // namespace UltraCloudAdmin

#endif // ULTRACLOUDADMIN_CLOUDADMINWINDOW_H
