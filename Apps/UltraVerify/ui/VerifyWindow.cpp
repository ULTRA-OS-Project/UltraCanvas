// Apps/UltraVerify/ui/VerifyWindow.cpp
// The frame, the session, signing in, and which page is shown.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyWindow.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>
#include <utility>

#ifndef ULTRAVERIFY_VERSION
#error "ULTRAVERIFY_VERSION is set by Apps/UltraVerify/CMakeLists.txt from Docs/UltraVerify/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraVerify {

namespace {
constexpr unsigned kTickMs = 1000;        // the time left of a code
constexpr int kTicksPerLook = 5;          // how often the shared session is looked at again
constexpr int kTicksPerRenewal = 10;      // an access token that ran out is asked for again
constexpr int kTicksPerKeys = 60;         // while there are no keys yet
constexpr int kTicksPerKeysAgain = 3600;  // and after: a key taken out of use is not good here either
constexpr float kNavigationWidth = 190.0f, kNavigationWidest = 270.0f;
constexpr const char* kPageIds[] = {"proofs", "check", "organisation", "get"};
} // namespace

VerifyWindow::VerifyWindow(UltraCanvasApplication& app, std::string serviceUrl, std::string accountUrl)
    : app_(app), client_(std::move(serviceUrl)), accountClient_(std::move(accountUrl)), pane_alive_(std::make_shared<bool>(true)), async_(app) {}

VerifyWindow::~VerifyWindow() {
    CloseCamera();
    StopSignInThread();
    if (timer_) app_.StopTimer(timer_);
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// The frame
// ===========================================================================
bool VerifyWindow::Create() {
    session_ = kept_ = UltraAccount::Session::Load();
    keys_ = UltraVerify::LoadKeys();

    WindowConfig config;
    config.title = "UltraVerify " ULTRAVERIFY_VERSION;
    config.width = 1040;
    config.height = 800;
    config.minWidth = 760;
    config.minHeight = 520;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("uvNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);

    body_ = CreateContainer("uvBody", 0, 0, 0, 0);
    body_->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Ui::Grow(body_);
    navigation_ = BuildNavigation();
    body_->AddChild(navigation_);
    pane_ = Ui::MakeScrollColumn("uvPane", Ui::kGap);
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
    // The pages are built with the theme's sizes and a few of its colours:
    // built again when it changes. Not one somebody is filling in.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        app_.PostToUIThread([this]() {
            if (page_ == Page::Proofs || page_ == Page::Organisation) Rebuild();
        });
    });

    Decide();
    LoadKeys();
    if (SignedIn()) {
        if (session_.Fresh(std::time(nullptr))) LoadMe();
        else RenewSession();   // an access token lasts an hour: the next one first, then FollowSession asks
    }
    return true;
}

void VerifyWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> VerifyWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("uvTop", Ui::kControlHeight + 6);
    bar->AddChild(Ui::Grow(Ui::MakeLine("uvTitle", "UltraVerify", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));

    // There is no settings window: the application's own look - System, Light
    // or Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("uvTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("uvAccount", Tr("Sign in"), 110);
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

std::shared_ptr<UltraCanvasSidebarNavigation> VerifyWindow::BuildNavigation() {
    const std::pair<std::string, std::string> items[] = {{Tr("My proofs"), "list-check.svg"}, {Tr("Check"), "qr-scan.svg"},
                                                         {Tr("Organisation"), "home.svg"}, {Tr("Get verified"), "user-plus.svg"}};
    auto navigation = CreateSidebarNavigation("uvNavigation");
    SidebarStyle style = navigation->GetStyle();
    // As wide as its words are in this language, within reason.
    float widest = 0;
    if (const auto measure = CreateRenderContext(Size2Di(4, 4), nullptr)) {
        measure->SetFontStyle(UltraCanvasTheme::Current().Font(ThemeTextRole::Body));
        for (const auto& item : items) widest = std::max(widest, static_cast<float>(measure->GetTextLineDimensions(item.first).width));
    }
    const float width = std::clamp(widest + 2 * (style.paddingH + style.itemPaddingH) + style.iconSize + style.iconGap + 12.0f, kNavigationWidth, kNavigationWidest);
    style.expandedWidth = width;
    navigation->SetStyle(style);
    navigation->SetFollowTheme(true);
    navigation->SetIconsAsMask(true);
    navigation->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Auto());
    navigation->layoutItem.SetFlexShrink(0);
    const std::string icons = GetResourcesDir() + "media/icons/";
    for (int page = 0; page < 4; ++page) navigation->AddItem(kPageIds[page], items[page].first, NormalizePath(icons + items[page].second));
    navigation->onSelectionChanged = [this](const std::string& id) {
        for (int page = 0; page < 4; ++page) {
            if (id != kPageIds[page] || (static_cast<Page>(page) == page_ && !case_)) continue;
            case_.reset();      // Get verified again is the list of what can be asked for
            ShowPage(static_cast<Page>(page));
            if (me_ && page_ != Page::Check) LoadMe();   // an operator may have gone on meanwhile
        }
    };
    return navigation;
}

void VerifyWindow::SetNotice(const std::string& text, bool isError) {
    notice_->SetText(text);
    if (isError) {
        notice_->SetTextColor(Ui::Roles().danger);
    } else {
        notice_->SetThemeVariant(LabelVariant::Body);
        notice_->SetFollowTheme(true);
    }
    notice_->SetVisible(!text.empty());
}

void VerifyWindow::UpdateFrame() {
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your UltraAccount"));
    } else {
        const std::string name = me_ && !me_->name.empty() ? me_->name : session_.displayName;
        account_->SetText(name.empty() ? Tr("Signed in") : name);
        account_->SetTooltip(TrF("Signed in as {0}. Your account is managed in UltraAccount.", session_.email));
    }
    navigation_->Select(kPageIds[static_cast<int>(page_)], false);
}

void VerifyWindow::Decide() {
    Stage next = Stage::Loading;
    if (signInRun_) next = Stage::SigningIn;
    else if (!SignedIn()) next = Stage::SignedOut;
    // A token the service does not take although it is not over: signed out elsewhere.
    else if (meError_) next = meError_->code == "insufficient_scope" || meError_->status == 401 ? Stage::OnceMore
                              : meError_->code == "not_found" ? Stage::Off : Stage::Unreachable;
    else if (me_) next = Stage::Ready;
    const bool same = next == stage_ && pane_ && pane_->GetChildren().size() > 0;
    stage_ = next;
    // Check is the same in every stage, and a page somebody is typing in is left alone.
    if (page_ == Page::Check && pane_ && pane_->GetChildren().size() > 0) UpdateFrame();
    else if (same && next == Stage::Ready && page_ == Page::Get) UpdateFrame();
    else if (same && next == Stage::Ready && shownPane_ && shownUntil_ > std::time(nullptr)) UpdateFrame();
    else if (!same || next == Stage::Ready) Rebuild();
}

void VerifyWindow::Rebuild() { ShowPage(page_); }

void VerifyWindow::ShowPage(Page page) {
    page_ = page;
    SetNotice("");
    if (page == Page::Check) BuildCheck();
    else if (stage_ != Stage::Ready) BuildStage();
    else if (page == Page::Proofs) BuildProofs();
    else if (page == Page::Organisation) BuildOrganisation();
    else if (case_) BuildCase();
    else BuildGet();
    UpdateFrame();
}

UltraCanvasContainer& VerifyWindow::NewPane(const std::string& title, const std::string& text) {
    CloseCamera();
    *pane_alive_ = false;
    pane_alive_ = std::make_shared<bool>(true);
    shownPane_.reset();
    shownLeft_.reset();
    shownUntil_ = checkedUntil_ = 0;
    checkedPane_.reset();
    cameraButton_.reset();
    camera_.reset();
    managedPane_.reset();
    form_.reset();
    kind_.reset();
    how_.reset();
    picture_.reset();
    pictureRoom_.reset();
    noNumber_.reset();
    choosePicture_.reset();
    sendPicture_.reset();
    pane_->ClearChildren();
    pane_->ScrollToVertical(0);
    if (!title.empty()) pane_->AddChild(Ui::MakeWrapped("uvPageTitle", title, Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    if (!text.empty()) pane_->AddChild(Ui::MakeWrapped("uvPageText", text, Ui::SizeBody()));
    return *pane_;
}

// ===========================================================================
// What stands in place of a page
// ===========================================================================
void VerifyWindow::BuildStage() {
    auto row = Ui::MakeRow("uvStageRow", Ui::kControlHeight + 4);
    const auto add = [&row, this](const std::string& id, const std::string& text, float width, std::function<void()> press, bool primary = false) {
        auto button = Ui::MakePill(id, text, width, primary ? ButtonVariant::Primary : ButtonVariant::Standard);
        button->onClick = [this, press = std::move(press)]() { app_.PostToUIThread(press); };   // the button is on the page that goes
        row->AddChild(button);
    };
    switch (stage_) {
        case Stage::Ready:
        case Stage::Loading: NewPane("", Tr("Loading…")); return;
        case Stage::Off: NewPane(Tr("UltraVerify is switched off"), TrF("{0} checks nobody at the moment.", client_.Url())); return;
        case Stage::Unreachable:
            NewPane(Tr("UltraVerify does not answer"), ErrorText(*meError_));
            add("uvRetry", Tr("Try again"), 110, [this]() {
                meError_.reset();
                Decide();
                LoadMe();
            }, true);
            break;
        case Stage::SignedOut: {
            NewPane(Tr("Prove who you are, once"),
                    Tr("UltraVerify checks who you are, how old you are, and whom you may act for - one of us does, not a program. Services then ask you before they are "
                       "told anything, and learn no more than they have to."));
            add("uvSignIn", Tr("Sign in with UltraAccount"), 200, [this]() { StartSignIn(UltraAccount::SignInStart::ChooseAccount); }, true);
            add("uvCreate", Tr("Create an account"), 150, [this]() { StartSignIn(UltraAccount::SignInStart::CreateAccount); });
            break;
        }
        case Stage::SigningIn:
            NewPane(Tr("Go on in your browser"),
                    signInStart_ == UltraAccount::SignInStart::CreateAccount
                        ? Tr("Create the account there, confirm your address with the link in the mail - opened in the same browser - and allow "
                             "UltraAccount. This window goes on by itself.")
                        : Tr("Sign in there and allow UltraAccount. This window goes on by itself."));
            add("uvOpenAgain", Tr("Open the page again"), 150, [this]() {
                if (!signInUrl_.empty()) OpenURL(signInUrl_);
            });
            add("uvCancelSignIn", Tr("Cancel"), 100, [this]() { CancelSignIn(); });
            break;
        case Stage::OnceMore:
            NewPane(Tr("Sign in once more"), meError_ && meError_->status == 401
                                                 ? ErrorText(*meError_)
                                                 : Tr("You are signed in from before UltraVerify was here. Sign in once more to let it show what is proven of you."));
            add("uvOnceMore", Tr("Sign in with UltraAccount"), 200, [this]() { StartSignIn(UltraAccount::SignInStart::ChooseAccount); }, true);
            break;
    }
    row->AddStretchSpacer(1);
    pane_->AddChild(row);
    if (stage_ == Stage::SignedOut)
        pane_->AddChild(Ui::MakeWrapped("uvNoAccount", Tr("To check a code somebody shows you, you need no account: it is under Check."), Ui::SizeBody(), LabelVariant::Muted));
}

// ===========================================================================
// What the service says, and the session
// ===========================================================================
void VerifyWindow::LoadKeys() {
    async_.Run([client = client_]() { return client.Keys(); },
               [this](const Result<std::vector<SigningKey>>& keys) {
                   if (!keys || keys.Value().empty()) return;   // the ones from before stay
                   keys_ = keys.Value();
                   SaveKeys(keys_);
               });
}

void VerifyWindow::LoadMe() {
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
                   if (me_ && me.error.code == "network") {   // what was known stays on the page
                       Refused(me.error);
                       return;
                   }
                   meError_ = me.error;
                   Decide();
               });
}

void VerifyWindow::GotMe(const Me& me) {
    me_ = me;
    meError_.reset();
    Decide();
}

bool VerifyWindow::Handled(const Error& error) {
    if (error.status != 401 && error.code != "insufficient_scope") return false;
    me_.reset();
    LoadMe();
    Decide();
    return true;
}

void VerifyWindow::FollowSession() {
    const UltraAccount::Session now = UltraAccount::Session::Load();
    if (now.token == kept_.token && now.refreshToken == kept_.refreshToken) return;
    kept_ = now;
    // The same person with the next access token (this application or another
    // renewed it): nothing on screen changes, unless the old token had run
    // out and what was asked with it was refused - or the person has just
    // allowed what this application was missing.
    const bool samePerson = now.SignedIn() && SignedIn() && now.userId == session_.userId;
    session_ = now;
    if (samePerson && me_) return;
    if (!samePerson) {
        me_.reset();
        case_.reset();
        organisation_.clear();
    }
    meError_.reset();
    Decide();
    if (SignedIn()) LoadMe();
}

void VerifyWindow::RenewSession() {
    if (renewing_ || !SignedIn()) return;
    renewing_ = true;
    // The machine's session with an access token that is good: renewed by one
    // application at a time, and written back for the others.
    async_.Run([]() { return UltraAccount::CurrentSession(); },
               [this](const Result<UltraAccount::Session>& current) {
                   renewing_ = false;
                   // Renewed: the session file has the next token. Signed out:
                   // the file is gone. Not reached: nothing changed, and it is
                   // asked again a little later.
                   FollowSession();
                   if (!current && current.error.code != "signed_out" && !me_) {
                       meError_ = current.error;
                       Decide();
                   }
               });
}

std::function<void(bool)> VerifyWindow::WhenYes(std::function<void()> then) {
    return [this, then = std::move(then), who = session_.userId](bool yes) {
        if (!yes) return;
        FollowSession();
        if (who == session_.userId) then();
    };
}

void VerifyWindow::Tick() {
    ++ticks_;
    UpdateShown();
    if (checkedUntil_ > 0 && std::time(nullptr) > checkedUntil_) {
        checkedUntil_ = 0;
        Say(Tr("This code has run out"), VerdictText(Verdict::TooOld), false);
    }
    if (ticks_ % kTicksPerLook == 0) FollowSession();
    if (ticks_ % kTicksPerRenewal == 0 && SignedIn() && !session_.Fresh(std::time(nullptr))) RenewSession();
    if (ticks_ % (keys_.empty() ? kTicksPerKeys : kTicksPerKeysAgain) == 0) LoadKeys();
}

// ===========================================================================
// Signing in
// ===========================================================================
void VerifyWindow::StopSignInThread() {
    if (signInRun_) signInRun_->cancelled = true;
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
}

void VerifyWindow::StartSignIn(UltraAccount::SignInStart start) {
    StopSignInThread();   // one that was called off a moment ago: it has ended, or does now
    auto run = std::make_shared<SignInRun>();
    signInRun_ = run;
    signInStart_ = start;
    signInUrl_.clear();
    SetNotice("");
    // The thread has its own copy of the client and reaches the window only
    // through the application's queue, which the window outlives.
    signInThread_ = std::thread([this, run, start, client = accountClient_]() {
        const auto open = [this, run](const std::string& url) {
            app_.PostToUIThread([this, run, url]() {
                if (run != signInRun_) return;
                signInUrl_ = url;
                OpenURL(url);
            });
        };
        const Result<UltraAccount::Session> signedIn = client.SignIn(open, [run]() { return run->cancelled.load(); }, start);
        app_.PostToUIThread([this, run, signedIn]() { FinishSignIn(run, signedIn); });
    });
    if (page_ == Page::Check) page_ = Page::Proofs;      // where it says what to do meanwhile
    app_.PostToUIThread([this]() { Decide(); });         // the button is on the page that goes
}

void VerifyWindow::CancelSignIn() {
    if (signInRun_) signInRun_->cancelled = true;   // FinishSignIn goes back once the wait has ended
}

void VerifyWindow::FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<UltraAccount::Session>& signedIn) {
    if (run != signInRun_) return;   // an earlier run's answer
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
    signInUrl_.clear();
    if (!signedIn) {
        Decide();
        if (signedIn.error.code != "cancelled") SetNotice(UltraAccount::Describe(signedIn.error), true);
        return;
    }
    const bool kept = signedIn.Value().Save();
    if (kept) {
        FollowSession();   // reads it back, as every other application does
    } else {
        session_ = signedIn.Value();   // until this window closes, or the machine's session changes
        me_.reset();
        case_.reset();
        organisation_.clear();
        LoadMe();
    }
    Decide();
    if (!kept) SetNotice(Tr("Signed in, but the session could not be kept on this machine"), true);
    if (window_) window_->Show();   // back to the front, from the browser
}

} // namespace UltraVerify
