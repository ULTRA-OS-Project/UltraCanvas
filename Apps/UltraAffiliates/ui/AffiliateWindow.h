// Apps/UltraAffiliates/ui/AffiliateWindow.h
// UltraAffiliates' window: what an affiliate of the ULTRA OS store has to look
// at and to do - the numbers and the money, the links with their QR codes, the
// products and what each pays, the payouts, the affiliates they brought in,
// their own details - and before that, signing in with UltraAccount and
// applying.
//
//   AffiliateWindow.cpp   the frame, the session, which page is shown
//   AffiliateStart.cpp    the start page, for whoever is not signed in
//   AffiliateJoin.cpp     signing in, applying, the review, the details
//   AffiliateNumbers.cpp  the overview, the payouts, the affiliates brought in
//   AffiliateLinks.cpp    the links and QR codes, the products, saving a file
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAAFFILIATES_AFFILIATEWINDOW_H
#define ULTRAAFFILIATES_AFFILIATEWINDOW_H

#include "AffiliateUi.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasColorSwatchBar.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasWindow.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace UltraAffiliates {

class AffiliateWindow {
public:
    // `accountUrl` is where a person signs in; the project's account unless
    // the store is another one's.
    AffiliateWindow(UltraCanvas::UltraCanvasApplication& app, std::string storeUrl, std::string accountUrl);
    ~AffiliateWindow();
    AffiliateWindow(const AffiliateWindow&) = delete;
    AffiliateWindow& operator=(const AffiliateWindow&) = delete;

    bool Create();
    void Show();

private:
    // What stands between the person and the pages, or that nothing does.
    enum class Stage {
        Loading,
        Unreachable,    // the store does not answer
        NoProgramme,    // it does, and runs no affiliate programme
        SignedOut,
        SigningIn,      // the browser has the sign-in page
        OnceMore,       // signed in before the account knew this application's scope
        Applying,       // signed in, not an affiliate
        Member
    };
    enum class Page { Overview, Links, Products, Payouts, Recruits, Details };

    // One browser sign-in under way: what its thread and the window share.
    struct SignInRun {
        std::atomic<bool> cancelled{false};
    };

    // ----- the frame (AffiliateWindow.cpp) -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> BuildNavigation();
    void SetNotice(const std::string& text, bool isError = false);
    void UpdateFrame();                 // the account's button, the navigation
    // Which stage what is known leads to, and its page.
    void Decide();
    void ShowPage(Page page);
    void Rebuild();                     // the page shown, once more
    UltraCanvas::UltraCanvasContainer& NewPane(const std::string& title);
    // The heading of a stage's page, which has no navigation beside it.
    void AddStageTitle(const std::string& title, const std::string& text);

    void LoadProgramme();
    void LoadMe();
    void GotMe(const Me& me);
    // What every refusal of a signed-in call goes through: a session that
    // ended or lacks the scope leads to its page; true when it did.
    bool Handled(const Error& error);
    void Tick();
    void FollowSession();               // the shared session, read again
    void RenewSession();                // the next access token, when this one ran out
    bool SignedIn() const { return session_.SignedIn(); }
    bool Active() const { return me_ && me_->profile && me_->profile->Active(); }

    // ----- signing in, applying, the details (AffiliateJoin.cpp) -----
    void StartSignIn(UltraAccount::SignInStart start);
    void CancelSignIn();
    void FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<UltraAccount::Session>& signedIn);
    void StopSignInThread();
    void BuildLoading();
    void BuildUnreachable();
    void BuildNoProgramme();
    void BuildWelcome();                // AffiliateStart.cpp
    void BuildSigningIn();
    void BuildOnceMore();
    void BuildApply();
    void AddTerms(UltraCanvas::UltraCanvasContainer& pane);
    void SendApplication();
    void AddReview(UltraCanvas::UltraCanvasContainer& pane);   // what an applicant still has to do
    void AddIdentity(UltraCanvas::UltraCanvasContainer& pane);
    void AddSanction(UltraCanvas::UltraCanvasContainer& pane, const Sanction& sanction, bool mayAnswer);
    void BuildDetails();
    void SaveDetails();
    // Runs a call that answers with the profile, and shows it.
    void ChangeProfile(std::function<Result<Me>(const Client& client, const std::string& token)> call, const std::string& done);

    // ----- the numbers (AffiliateNumbers.cpp) -----
    void BuildOverview();
    void LoadNumbers();
    void ShowNumbers(const Numbers& numbers);
    void LoadCommissions();
    void AddChart(UltraCanvas::UltraCanvasContainer& pane, const Series& series);
    void BuildPayouts();
    void AddPayoutWait(UltraCanvas::UltraCanvasCard& section);   // the day payouts are made again, after a change of where the money goes
    void SelectPayout(int row);
    void ShowStatement(const Statement& statement);
    void BuildRecruits();

    // ----- the links (AffiliateLinks.cpp) -----
    void BuildLinks();
    void FillTargets();
    void UpdateLink();
    void LoadPicture();
    void BuildProducts();
    void LoadProducts(const std::string& query);
    void ShowProducts();
    void MakeLinkTo(const std::string& target);
    void CopyText(const std::string& text);
    // A file of the store's, saved where the person says.
    void SaveAs(const std::string& name, const std::string& kind, const std::string& extension, std::function<Result<std::string>()> fetch);

    UltraCanvas::UltraCanvasApplication& app_;
    Client client_;
    UltraAccount::Client accountClient_;
    UltraAccount::Session session_;

    std::optional<Programme> programme_;
    std::optional<Error> programmeError_;
    std::optional<Me> me_;
    std::optional<Error> meError_;
    Stage stage_ = Stage::Loading;
    Page page_ = Page::Overview;
    int meTurn_ = 0;                    // counts the profiles asked for: an answer to an older one is dropped
    std::shared_ptr<bool> pane_alive_;  // switched off when the page is built anew: its answers are dropped
    int ticks_ = 0;
    bool renewing_ = false;             // RenewSession is asking
    UltraCanvas::TimerId timer_ = 0;
    int themeHandler_ = -1;

    std::thread signInThread_;
    std::shared_ptr<SignInRun> signInRun_;
    std::string signInUrl_;             // the account's sign-in address of the run under way
    UltraAccount::SignInStart signInStart_ = UltraAccount::SignInStart::ChooseAccount;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_;
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> navigation_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> body_, pane_;

    // The application and the details
    std::unique_ptr<Ui::Form> form_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> accept_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> submit_;
    // The overview
    int days_ = 30;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> numbersPane_;
    std::shared_ptr<Ui::Table> commissionTable_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> moreCommissions_;
    std::vector<Commission> commissions_;
    // The payouts
    std::vector<Payout> payouts_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> statementPane_;
    // The products and the links
    std::vector<Product> products_;     // every one, for the links' list
    std::vector<Product> found_;        // the ones the products page shows
    std::shared_ptr<Ui::Table> productTable_;
    std::string target_;                // an app's id, "" the shop, kJoinTarget the link that brings affiliates in
    std::string campaign_, caption_, colour_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> targetChoice_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> link_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> earns_, pictureNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> picture_;
    std::shared_ptr<std::atomic<int>> pictureTurn_ = std::make_shared<std::atomic<int>>(0);

    // Last: its destructor waits for the calls still under way, and their
    // answers must find nothing of the window left to touch.
    Async async_;
};

} // namespace UltraAffiliates

#endif // ULTRAAFFILIATES_AFFILIATEWINDOW_H
