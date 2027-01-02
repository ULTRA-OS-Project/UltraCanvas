// Apps/UltraAccount/ui/AccountWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "AccountWindow.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifndef ULTRAACCOUNT_VERSION
#error "ULTRAACCOUNT_VERSION is set by Apps/UltraAccount/CMakeLists.txt from Docs/UltraAccount/CHANGELOG.md"
#endif

namespace UltraAccount {

using namespace UltraCanvas;

AccountWindow::AccountWindow(UltraCanvasApplication& app, std::string serviceUrl)
    : app_(app), client_(std::move(serviceUrl)) {}

AccountWindow::~AccountWindow() {
    StopSignInThread();
}

// ===========================================================================
// Building
// ===========================================================================
std::shared_ptr<UltraCanvasContainer> AccountWindow::NewPage(const std::string& id) {
    auto page = std::make_shared<UltraCanvasContainer>(id, 0, 0, kWidth, kHeight - 40);
    window_->AddChild(page);
    page->SetVisible(false);
    return page;
}

std::shared_ptr<UltraCanvasLabel> AccountWindow::AddLabel(UltraCanvasContainer& page, const std::string& id, long x, long& y, long w,
                                                          long h, const std::string& text, float size, bool bold, bool muted) {
    auto label = std::make_shared<UltraCanvasLabel>(id, x, y, w, h, text);
    label->SetFont("Sans", size, bold ? FontWeight::Bold : FontWeight::Normal);
    label->SetWrap(TextWrap::WrapWord);
    if (muted) label->SetTextColor(Color(104, 112, 125));
    page.AddChild(label);
    y += h + 6;
    return label;
}

std::shared_ptr<UltraCanvasButton> AccountWindow::AddButton(UltraCanvasContainer& page, const std::string& id, long x, long y, long w,
                                                            const std::string& text, bool primary) {
    auto button = std::make_shared<UltraCanvasButton>(id, x, y, w, 32);
    button->SetText(text);
    if (primary) {
        ButtonStyle style = button->GetStyle();
        style.fontWeight = FontWeight::Bold;
        button->SetStyle(style);
    }
    page.AddChild(button);
    return button;
}

bool AccountWindow::Create() {
    WindowConfig cfg;
    cfg.title = "UltraAccount " ULTRAACCOUNT_VERSION;
    cfg.width = kWidth;
    cfg.height = kHeight;
    cfg.x = 160;
    cfg.y = 100;
    cfg.resizable = false;
    cfg.type = WindowType::Standard;
    window_ = CreateWindow(cfg);
    if (!window_) return false;
    window_->onWindowClosing = [this]() {
        // A sign-in still waiting for the browser is called off: its thread
        // ends within a moment, and the destructor waits for it.
        if (signInRun_) signInRun_->cancelled = true;
        app_.RequestExit();
        return true;
    };

    status_ = std::make_shared<UltraCanvasLabel>("status", kMargin, kHeight - 44, kWidth - 2 * kMargin - 102, 36, "");
    status_->SetFont("Sans", 12.0f);
    status_->SetWrap(TextWrap::WrapWord);
    window_->AddChild(status_);

    // No settings window here: the program's own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button, on every page.
    auto look = std::make_shared<UltraCanvasButton>("theme", kWidth - kMargin - 90, kHeight - 44, 90, 30);
    look->SetText(AppLookCaption());
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    window_->AddChild(look);

    BuildSignIn();
    BuildWaiting();
    BuildAccount();

    session_ = Session::Load();
    if (session_.SignedIn()) {
        client_ = Client(session_.url);
        Refresh();
    } else {
        ShowPage(Page::SignIn);
    }
    return true;
}

void AccountWindow::Show() {
    if (window_) window_->Show();
}

void AccountWindow::BuildSignIn() {
    signInPage_ = NewPage("signin-page");
    auto& page = *signInPage_;
    const long w = kWidth - 2 * kMargin;
    long y = kMargin;
    AddLabel(page, "signin-title", kMargin, y, w, 30, Tr("Sign in to UltraAccount"), 19.0f, true);
    AddLabel(page, "signin-intro", kMargin, y, w, 54,
             Tr("One account for every ULTRA OS application: the store, recovering UltraAuthenticator, cloud storage and the AI "
                "services."),
             12.0f, false, true);
    AddLabel(page, "signin-how", kMargin, y, w, 54,
             Tr("You sign in on the account's own page, in your browser. The password is typed there, never into an application."),
             12.0f, false, true);
    y += 6;
    AddButton(page, "signin-go", kMargin, y, 240, Tr("Sign in with the browser"), true)->onClick = [this]() { StartSignIn(); };
    y += 56;
    AddLabel(page, "signin-new", kMargin, y, w, 20, Tr("No account yet?"), 13.0f, true);
    AddButton(page, "signin-create", kMargin, y, 240, Tr("Create an account"), false)->onClick = [this]() {
        StartSignIn(SignInStart::CreateAccount);
    };
    y += 56;
    AddLabel(page, "signin-help-title", kMargin, y, w, 20, Tr("You cannot sign in?"), 13.0f, true);
    AddButton(page, "signin-help", kMargin, y, 240, Tr("Get help"), false)->onClick = [this]() { GetHelp(); };
    y += 56;
    signInService_ = AddLabel(page, "signin-service", kMargin, y, w, 20, TrF("Account: {0}", client_.Url()), 12.0f, false, true);
}

void AccountWindow::BuildWaiting() {
    waitingPage_ = NewPage("waiting-page");
    auto& page = *waitingPage_;
    const long w = kWidth - 2 * kMargin;
    long y = kMargin;
    AddLabel(page, "waiting-title", kMargin, y, w, 30, Tr("Continue in your browser"), 19.0f, true);
    // The text is the run's (StartSignIn): signing in, or a new account.
    waitingIntro_ = AddLabel(page, "waiting-intro", kMargin, y, w, 96, "", 12.0f, false, true);
    y += 6;
    AddButton(page, "waiting-again", kMargin, y, 240, Tr("Open the page again"), false)->onClick = [this]() {
        if (!signInUrl_.empty()) OpenURL(signInUrl_);
    };
    AddButton(page, "waiting-cancel", kMargin + 252, y, 120, Tr("Cancel"), false)->onClick = [this]() { CancelSignIn(); };
    y += 48;
    // Only while an account is being created: what to do when the browser
    // does not come back by itself.
    waitingHint_ = AddLabel(page, "waiting-hint", kMargin, y, w, 72, "", 12.0f, false, true);
}

void AccountWindow::BuildAccount() {
    accountPage_ = NewPage("account-page");
    auto& page = *accountPage_;
    const long w = kWidth - 2 * kMargin;
    long y = kMargin;
    AddLabel(page, "account-title", kMargin, y, w - 140, 30, Tr("Your UltraAccount"), 19.0f, true);
    AddButton(page, "account-signout", kWidth - kMargin - 120, kMargin, 120, Tr("Sign out"), false)->onClick = [this]() { SignOut(); };
    accountName_ = AddLabel(page, "account-name", kMargin, y, w, 20, "", 13.0f, true);
    accountEmail_ = AddLabel(page, "account-email", kMargin, y, w, 20, "", 13.0f);
    AddLabel(page, "account-manage-hint", kMargin, y, w, 36,
             Tr("The name, the password and closing the account are on the account's own page."), 12.0f, false, true);
    AddButton(page, "account-manage", kMargin, y, 240, Tr("Open the account's page"), false)->onClick = [this]() { OpenAccountPage(); };
    AddButton(page, "account-refresh", kMargin + 252, y, 120, Tr("Refresh"), false)->onClick = [this]() { Refresh(); };
    AddButton(page, "account-help", kMargin + 384, y, 120, Tr("Get help"), false)->onClick = [this]() { GetHelp(); };
    y += 52;

    // The recovery keys
    AddLabel(page, "recovery-heading", kMargin, y, w, 22, Tr("Recovery keys"), 15.0f, true);
    recoveryList_ = AddLabel(page, "recovery-list", kMargin, y, w, 36, "", 12.0f, false, true);
    recoveryPicker_ = std::make_shared<UltraCanvasDropdown>("recovery-picker", kMargin, y, w - 150, 30);
    page.AddChild(recoveryPicker_);
    AddButton(page, "recovery-remove", kWidth - kMargin - 140, y, 140, Tr("Remove"), false)->onClick = [this]() { RemoveRecoveryKey(); };
}

// ===========================================================================
// Acting
// ===========================================================================
void AccountWindow::ShowPage(Page page) {
    signInPage_->SetVisible(page == Page::SignIn);
    waitingPage_->SetVisible(page == Page::Waiting);
    accountPage_->SetVisible(page == Page::Account);
    if (window_) window_->RequestRedraw();
}

void AccountWindow::SetStatus(const std::string& text, bool isError) {
    if (!status_) return;
    status_->SetText(text);
    status_->SetTextColor(isError ? Color(197, 48, 48) : Color(104, 112, 125));
}

void AccountWindow::StopSignInThread() {
    if (signInRun_) signInRun_->cancelled = true;
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
}

std::string AccountWindow::CreatedHint() {
    return Tr("Created the account, but this window did not go on? Choose Sign in with the browser.");
}

void AccountWindow::StartSignIn(SignInStart start) {
    StopSignInThread();   // one that was called off a moment ago: it has ended, or does now
    auto run = std::make_shared<SignInRun>();
    signInRun_ = run;
    signInStart_ = start;
    signInUrl_.clear();
    waitingHint_->SetText(start == SignInStart::CreateAccount ? CreatedHint() : std::string());
    waitingIntro_->SetText(start == SignInStart::CreateAccount
        ? Tr("The account's sign-up page is open in your browser. Create the account there, confirm your address with the link in the "
             "mail - opened in the same browser - and allow UltraAccount; this window goes on by itself once you have.")
        : Tr("The account's sign-in page is open in your browser. Sign in there and allow UltraAccount; this window goes on by "
             "itself once you have."));
    SetStatus(Tr("Waiting for the sign-in in your browser…"));
    ShowPage(Page::Waiting);
    // The thread has its own copy of the client and reaches the window only
    // through the application's queue, which the window outlives.
    signInThread_ = std::thread([this, run, start, client = client_]() {
        const auto open = [this, run](const std::string& url) {
            app_.PostToUIThread([this, run, url]() {
                if (run != signInRun_) return;
                signInUrl_ = url;
                OpenURL(url);
            });
        };
        const Result<Session> signedIn = client.SignIn(open, [run]() { return run->cancelled.load(); }, start);
        app_.PostToUIThread([this, run, signedIn]() { FinishSignIn(run, signedIn); });
    });
}

void AccountWindow::CancelSignIn() {
    if (signInRun_) signInRun_->cancelled = true;   // FinishSignIn shows the sign-in page once the wait has ended
    SetStatus(Tr("Cancelling…"));
}

void AccountWindow::FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<Session>& signedIn) {
    if (run != signInRun_) return;   // an earlier run's answer
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
    signInUrl_.clear();
    if (!signedIn) {
        ShowPage(Page::SignIn);
        const bool calledOff = signedIn.error.code == "cancelled";
        const bool waitOver = calledOff || signedIn.error.code == "timeout";
        // The account may exist all the same - registered, the address
        // confirmed where the browser could not come back here: the way in
        // is the other button.
        if (waitOver && signInStart_ == SignInStart::CreateAccount) SetStatus(CreatedHint());
        else SetStatus(calledOff ? std::string() : Describe(signedIn.error), !calledOff);
        return;
    }
    session_ = signedIn.Value();
    const bool kept = session_.Save();
    Refresh();
    if (!kept) SetStatus(Tr("Signed in, but the session could not be kept on this machine"), true);
    if (window_) window_->Show();   // back to the front, from the browser
}

void AccountWindow::OpenAccountPage() {
    const Result<Service> service = client_.Discover();
    if (!service) {
        SetStatus(Describe(service.error), true);
        return;
    }
    OpenURL(service.Value().accountPage.empty() ? service.Value().issuer : service.Value().accountPage);
}

// UltraFeedback asks the team; without a session it also leads to the page
// in the browser, where an email address is enough.
void AccountWindow::GetHelp() {
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraFeedback", {"--about", "account"})) SetStatus(Tr("UltraFeedback could not be started."), true);
}

void AccountWindow::SignedOut(const std::string& why, bool isError) {
    Session::Clear();
    session_ = Session{};
    recoveryKeys_.clear();
    ShowPage(Page::SignIn);
    SetStatus(why, isError);
}

bool AccountWindow::Current() {
    const Result<Session> current = CurrentSession();
    if (!current) {
        if (current.error.code == "signed_out") SignedOut(Describe(current.error), true);
        else SetStatus(Describe(current.error), true);
        return false;
    }
    if (current.Value().url != session_.url) client_ = Client(current.Value().url);
    session_ = current.Value();
    return true;
}

void AccountWindow::Refresh() {
    ShowPage(Page::Account);
    accountEmail_->SetText(session_.email);
    accountName_->SetText(session_.displayName);
    if (!Current()) return;

    const Result<Profile> profile = client_.GetProfile(session_.token);
    if (!profile) {
        if (profile.error.status == 401) SignedOut(Tr("You are signed out of your UltraAccount: sign in again"), true);
        else SetStatus(Describe(profile.error), true);
        return;
    }
    const Profile& p = profile.Value();
    if (p.email != session_.email || p.displayName != session_.displayName) {
        session_.email = p.email;
        session_.displayName = p.displayName;
        session_.Save();
    }
    accountName_->SetText(p.displayName);
    accountEmail_->SetText(p.email + "  -  " + (p.emailVerified ? Tr("verified") : Tr("not verified")));

    recoveryPicker_->ClearItems();
    recoveryKeys_.clear();
    const auto keys = client_.RecoveryKeys(session_.token);
    std::string listing;
    if (keys) {
        recoveryKeys_ = keys.Value();
        for (const RecoveryKey& k : recoveryKeys_) {
            const std::string name = k.app + (k.label.empty() ? std::string() : " - " + k.label);
            recoveryPicker_->AddItem(name + " (" + k.createdAt.substr(0, 10) + ")", k.id);
        }
        listing = recoveryKeys_.empty()
                      ? Tr("No application has left a recovery key with this account.")
                      : TrN("One application can be recovered with a code to your email.",
                            "{n} applications can be recovered with a code to your email.",
                            static_cast<int>(recoveryKeys_.size()));
    } else {
        listing = Describe(keys.error);
    }
    recoveryList_->SetText(listing);
    if (!recoveryKeys_.empty()) recoveryPicker_->SetSelectedIndex(0, false);

    SetStatus(TrF("Signed in on {0}", session_.url));
}

void AccountWindow::SignOut() {
    client_.SignOut(session_);   // the account ends the access; this machine forgets it either way
    SignedOut(Tr("Signed out on this machine"), false);
}

void AccountWindow::RemoveRecoveryKey() {
    const int index = recoveryPicker_->GetSelectedIndex();
    if (index < 0 || index >= static_cast<int>(recoveryKeys_.size())) {
        SetStatus(Tr("Choose a recovery key first"), true);
        return;
    }
    const std::string id = recoveryKeys_[static_cast<size_t>(index)].id;
    if (!Current()) return;
    const auto removed = client_.DeleteRecoveryKey(session_.token, id);
    if (!removed) {
        SetStatus(Describe(removed.error), true);
        return;
    }
    Refresh();
    SetStatus(Tr("The recovery key is removed: that application can no longer be recovered by a code"));
}

} // namespace UltraAccount
