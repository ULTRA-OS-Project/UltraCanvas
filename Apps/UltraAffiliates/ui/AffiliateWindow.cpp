// Apps/UltraAffiliates/ui/AffiliateWindow.cpp
// The frame, the session and which page is shown. The pages are in
// AffiliateJoin.cpp, AffiliateNumbers.cpp and AffiliateLinks.cpp.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateWindow.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>

#ifndef ULTRAAFFILIATES_VERSION
#error "ULTRAAFFILIATES_VERSION is set by Apps/UltraAffiliates/CMakeLists.txt from Docs/UltraAffiliates/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraAffiliates {

namespace {
constexpr unsigned kTickMs = 5000;        // how often the shared session is looked at again
constexpr int kTicksPerRenewal = 2;       // an access token that ran out is asked for again every ten seconds
constexpr float kNavigationWidth = 190.0f;

} // namespace

AffiliateWindow::AffiliateWindow(UltraCanvasApplication& app, std::string storeUrl, std::string accountUrl)
    : app_(app), client_(std::move(storeUrl)), accountClient_(std::move(accountUrl)), pane_alive_(std::make_shared<bool>(true)), async_(app) {}

AffiliateWindow::~AffiliateWindow() {
    StopSignInThread();
    ++*pictureTurn_;   // a picture still waiting for the typing to end is not fetched
    if (timer_) app_.StopTimer(timer_);
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// The frame
// ===========================================================================
bool AffiliateWindow::Create() {
    session_ = UltraAccount::Session::Load();

    WindowConfig config;
    config.title = "UltraAffiliates " ULTRAAFFILIATES_VERSION;
    config.width = 1120;
    config.height = 780;
    config.minWidth = 820;
    config.minHeight = 520;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("uaNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);

    body_ = CreateContainer("uaBody", 0, 0, 0, 0);
    body_->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Ui::Grow(body_);
    navigation_ = BuildNavigation();
    body_->AddChild(navigation_);
    pane_ = Ui::MakeScrollColumn("uaPane", Ui::kGap);
    pane_->SetPadding(2, 10, 2, 2);   // room for the scrollbar beside the cards
    body_->AddChild(pane_);
    window->AddChild(body_);

    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    // Another application may have signed in or out meanwhile.
    window->onWindowFocus = [this]() { FollowSession(); };

    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { Tick(); });
    // The pages are built with the theme's sizes and a few of its colours
    // (the chart, what is wrong with a field): built again when it changes.
    // Not a form somebody is filling in: its elements follow by themselves.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        app_.PostToUIThread([this]() {
            if (!form_) Rebuild();
        });
    });

    Decide();
    LoadProgramme();
    if (SignedIn()) {
        if (session_.Fresh(std::time(nullptr))) LoadMe();
        else RenewSession();   // an access token lasts an hour: the next one first, then FollowSession asks
    }
    return true;
}

void AffiliateWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> AffiliateWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("uaTop", Ui::kControlHeight + 6);
    bar->AddChild(Ui::Grow(Ui::MakeLine("uaTitle", "UltraAffiliates", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));

    // There is no settings window: the application's own look - System, Light
    // or Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("uaTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("uaAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() {
        if (!SignedIn()) {
            if (stage_ != Stage::SigningIn) StartSignIn(UltraAccount::SignInStart::ChooseAccount);
            return;
        }
        std::string error;
        if (!UltraCanvasDesktopShell::LaunchProgram("UltraAccount", {}, &error)) SetNotice(Tr("UltraAccount could not be started."), true);
    };
    bar->AddChild(account_);
    return bar;
}

std::shared_ptr<UltraCanvasSidebarNavigation> AffiliateWindow::BuildNavigation() {
    auto navigation = CreateSidebarNavigation("uaNavigation");
    SidebarStyle style = navigation->GetStyle();
    style.expandedWidth = kNavigationWidth;
    navigation->SetStyle(style);
    navigation->SetFollowTheme(true);
    navigation->SetIconsAsMask(true);
    navigation->SetElementSize(CSSLayout::Dimension::Px(kNavigationWidth), CSSLayout::Dimension::Auto());
    navigation->layoutItem.SetFlexShrink(0);
    const std::string icons = GetResourcesDir() + "media/icons/";
    navigation->AddItem("overview", Tr("Overview"), NormalizePath(icons + "chart.svg"));
    navigation->AddItem("links", Tr("Links"), NormalizePath(icons + "link_modern.svg"));
    navigation->AddItem("products", Tr("Products"), NormalizePath(icons + "list.svg"));
    navigation->AddItem("payouts", Tr("Payouts"), NormalizePath(icons + "document.svg"));
    navigation->AddItem("recruits", Tr("Affiliates"), NormalizePath(icons + "user-plus.svg"));
    navigation->AddItem("details", Tr("Your details"), NormalizePath(icons + "settings.svg"));
    navigation->onSelectionChanged = [this](const std::string& id) {
        const std::pair<const char*, Page> pages[] = {{"overview", Page::Overview}, {"links", Page::Links},       {"products", Page::Products},
                                                      {"payouts", Page::Payouts},   {"recruits", Page::Recruits}, {"details", Page::Details}};
        for (const auto& page : pages)
            if (id == page.first && page.second != page_) ShowPage(page.second);
    };
    navigation->SetVisible(false);
    return navigation;
}

void AffiliateWindow::SetNotice(const std::string& text, bool isError) {
    notice_->SetText(text);
    if (isError) {
        notice_->SetTextColor(Ui::Roles().danger);
    } else {
        notice_->SetThemeVariant(LabelVariant::Body);
        notice_->SetFollowTheme(true);
    }
    notice_->SetVisible(!text.empty());
}

void AffiliateWindow::UpdateFrame() {
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your UltraAccount"));
    } else {
        const std::string name = me_ && !me_->name.empty() ? me_->name : session_.displayName;
        account_->SetText(name.empty() ? Tr("Signed in") : name);
        account_->SetTooltip(TrF("Signed in as {0}. Your account is managed in UltraAccount.", session_.email));
    }
    const bool member = stage_ == Stage::Member;
    navigation_->SetVisible(member);
    if (member) {
        // Before the review there is nothing to link to and nothing to pay.
        for (const char* id : {"links", "products", "payouts", "recruits"}) navigation_->SetItemEnabled(id, !me_->profile->Waiting());
        const char* ids[] = {"overview", "links", "products", "payouts", "recruits", "details"};
        navigation_->Select(ids[static_cast<int>(page_)], false);
    }
}

void AffiliateWindow::Decide() {
    Stage next = Stage::Loading;
    if (signInRun_) next = Stage::SigningIn;
    else if (programmeError_) next = programmeError_->code == "not_found" ? Stage::NoProgramme : Stage::Unreachable;
    else if (!SignedIn()) next = programme_ ? Stage::SignedOut : Stage::Loading;
    // A token the store does not take although it is not over: signed out elsewhere.
    else if (meError_) next = meError_->code == "insufficient_scope" || meError_->status == 401 ? Stage::OnceMore : Stage::Unreachable;
    else if (me_ && programme_) next = me_->profile ? Stage::Member : Stage::Applying;
    // The page of a stage that lasts is left alone: somebody may be typing in it.
    if (next == stage_ && (next == Stage::Applying || next == Stage::SigningIn) && form_) return;
    stage_ = next;
    Rebuild();
}

void AffiliateWindow::Rebuild() {
    switch (stage_) {
        case Stage::Loading: BuildLoading(); break;
        case Stage::Unreachable: BuildUnreachable(); break;
        case Stage::NoProgramme: BuildNoProgramme(); break;
        case Stage::SignedOut: BuildWelcome(); break;
        case Stage::SigningIn: BuildSigningIn(); break;
        case Stage::OnceMore: BuildOnceMore(); break;
        case Stage::Applying: BuildApply(); break;
        case Stage::Member: ShowPage(me_->profile->Waiting() && page_ != Page::Details ? Page::Overview : page_); return;
    }
    UpdateFrame();
}

void AffiliateWindow::ShowPage(Page page) {
    page_ = page;
    SetNotice("");
    switch (page) {
        case Page::Overview: BuildOverview(); break;
        case Page::Links: BuildLinks(); break;
        case Page::Products: BuildProducts(); break;
        case Page::Payouts: BuildPayouts(); break;
        case Page::Recruits: BuildRecruits(); break;
        case Page::Details: BuildDetails(); break;
    }
    UpdateFrame();
}

UltraCanvasContainer& AffiliateWindow::NewPane(const std::string& title) {
    *pane_alive_ = false;
    pane_alive_ = std::make_shared<bool>(true);
    ++*pictureTurn_;
    form_.reset();
    accept_.reset();
    submit_.reset();
    numbersPane_.reset();
    commissionTable_.reset();
    moreCommissions_.reset();
    statementPane_.reset();
    productTable_.reset();
    targetChoice_.reset();
    link_.reset();
    earns_.reset();
    pictureNote_.reset();
    picture_.reset();
    pane_->ClearChildren();
    pane_->ScrollToVertical(0);
    if (!title.empty()) pane_->AddChild(Ui::MakeWrapped("uaPageTitle", title, Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    return *pane_;
}

void AffiliateWindow::AddStageTitle(const std::string& title, const std::string& text) {
    UltraCanvasContainer& pane = NewPane(title);
    if (!text.empty()) pane.AddChild(Ui::MakeWrapped("uaStageText", text, Ui::SizeBody()));
}

// ===========================================================================
// What the store says, and the session
// ===========================================================================
void AffiliateWindow::LoadProgramme() {
    programmeError_.reset();
    async_.Run([client = client_]() { return client.GetProgramme(); },
               [this](const Result<Programme>& programme) {
                   if (programme) programme_ = programme.Value();
                   else programmeError_ = programme.error;
                   Decide();
               });
}

void AffiliateWindow::LoadMe() {
    const int turn = ++meTurn_;
    meError_.reset();
    async_.Run([client = client_, token = session_.token]() { return client.GetMe(token); },
               [this, turn](const Result<Me>& me) {
                   if (turn != meTurn_) return;
                   if (me) {
                       GotMe(me.Value());
                       return;
                   }
                   if (me.error.status == 401 && !session_.Fresh(std::time(nullptr))) {
                       RenewSession();
                       return;
                   }
                   meError_ = me.error;
                   Decide();
               });
}

void AffiliateWindow::GotMe(const Me& me) {
    me_ = me;
    meError_.reset();
    Decide();
}

bool AffiliateWindow::Handled(const Error& error) {
    // The profile asked for again says which of the stages it is.
    if (error.status == 401 || error.code == "insufficient_scope" || error.code == "no_profile") {
        me_.reset();
        LoadMe();
        Decide();
        return true;
    }
    return false;
}

void AffiliateWindow::FollowSession() {
    const UltraAccount::Session now = UltraAccount::Session::Load();
    if (now.token == session_.token && now.refreshToken == session_.refreshToken) return;
    // The same person with the next access token (this application or another
    // renewed it): nothing on screen changes, unless the old token had run
    // out and what was asked with it was refused - or the person has just
    // allowed what this application was missing.
    const bool samePerson = now.SignedIn() && SignedIn() && now.userId == session_.userId;
    session_ = now;
    if (samePerson && me_) return;
    if (!samePerson) {
        me_.reset();
        page_ = Page::Overview;
        payouts_.clear();
        products_.clear();
    }
    meError_.reset();
    SetNotice("");
    Decide();
    UpdateFrame();
    if (SignedIn()) LoadMe();
}

void AffiliateWindow::RenewSession() {
    if (renewing_ || !SignedIn()) return;
    renewing_ = true;
    // The machine's session with an access token that is good: renewed by one
    // application at a time, and written back for the others.
    async_.Run([]() { return UltraAccount::CurrentSession(); },
               [this](const Result<UltraAccount::Session>& current) {
                   renewing_ = false;
                   // Renewed: the session file has the next token. Signed out:
                   // the file is gone. Not reached: nothing changed, and the
                   // next tick but one asks again.
                   FollowSession();
                   if (!current && current.error.code != "signed_out" && !me_) {
                       meError_ = current.error;
                       Decide();
                   }
               });
}

void AffiliateWindow::Tick() {
    FollowSession();
    ++ticks_;
    if (SignedIn() && !session_.Fresh(std::time(nullptr)) && ticks_ % kTicksPerRenewal == 0) RenewSession();
}

} // namespace UltraAffiliates
