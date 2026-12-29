// Apps/UltraStore/ui/StoreAccountPage.cpp
// The account in the store's window: the Sign in page and the account's
// page. The account is the ULTRA OS account, the UltraStore portal's: the
// person signs in in the browser, on the account's own page, and the
// session is the machine's, shared with the other ULTRA OS applications
// (UltraAccountCore). The page has their parcels (StoreParcels.cpp) and
// their purchases (StorePurchases.cpp); the rest of the account - the name,
// the password, two-factor sign-in, closing it - is managed on its own page
// in the browser. The header's pill is "Sign in", then the person's
// initials and name. A build without UltraAccountCore has no Sign in.
// Version: 0.4.0 - the client of the earlier account service is gone, with its sign-in and account pages; the
//                  account's purchases on its page
// Version: 0.3.0 - the account's parcels on its page (StoreParcels.cpp), the number of news beside the name
// Version: 0.2.0 - Sign in with the ULTRA OS account: the header's pill is always there and signs in through the
//                  browser at the UltraStore portal's account (UltraAccountCore), the session shared with the
//                  other ULTRA OS applications; its sign-in and account pages. The pages of the earlier account
//                  service stay for a store whose settings or catalog name one
// Version: 0.1.2 - the fields' sizes in the design's unit (StoreTheme.h 0.5.0, Px)
// Version: 0.1.1 - a dark look: the colours are the theme header's functions, the About field follows the look
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreWindow.h"

#include "StoreTheme.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRASTORE_ULTRAACCOUNT
#include "UltraAccountClient.h"
#endif

#include <thread>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraStore::Ui {

namespace {

constexpr const char* kDiscover = "discover";
constexpr const char* kSignIn   = "signin";
constexpr const char* kAccount  = "account";

std::shared_ptr<UltraCanvasContainer> FieldRow(const std::string& id, const std::string& label, const std::shared_ptr<UltraCanvasUIElement>& control) {
    auto row = Theme::Row(id, Theme::kGap);
    auto text = Theme::Text(id + ".label", label, 12.0f);
    text->SetElementSize(CSSLayout::Dimension::Px(Theme::Px(180)), CSSLayout::Dimension::Auto());
    row->AddChild(text);
    row->AddChild(Theme::Pin(control));
    return row;
}

} // namespace

// ===========================================================================
// The pill
// ===========================================================================
bool StoreWindow::PillPerson(AccountPerson& p) const {
    if (!ultraSignedIn_) return false;
    p.displayName = ultraName_;
    p.email = ultraEmail_;
    return true;
}

std::string StoreWindow::PillText(const AccountPerson& p) const {
    const int unread = ParcelNews();
    return (headerLevel_ >= 3 ? p.Initials() : p.Initials() + "  " + p.Name()) + (unread > 0 ? " · " + std::to_string(unread) : std::string());
}

void StoreWindow::UpdateAccountPill() {
    if (!accountButton_) return;
    AccountPerson p;
    if (!PillPerson(p)) {
        accountButton_->SetText(Tr("Sign in"));
        accountButton_->SetTooltip(Tr("Sign in with your UltraAccount, or create one"));
        Theme::Style(accountButton_, Theme::ButtonKind::Secondary);
    } else {
        accountButton_->SetText(PillText(p));
        accountButton_->SetTooltip(TrF("Your account: {0}", p.email));
        Theme::Style(accountButton_, Theme::ButtonKind::Soft);
    }
    accountButton_->SetVisible(HasAccounts());
    header_->InvalidateLayout();
    header_->RequestRedraw();
}

void StoreWindow::OpenAccount() {
    detailsAppId_.clear();
    // Another application may have signed the machine in or out since.
    LoadUltraAccount();
    UpdateAccountPill();
    if (!ultraSignedIn_) { ShowSignIn(); return; }
    OpenParcels();
    RebuildAccount();
    ShowPage(kAccount);
    ParcelsShown();
    RefreshParcels(true);
}

// ===========================================================================
// The ULTRA OS account
// ===========================================================================
bool StoreWindow::HasAccounts() const {
#ifdef ULTRASTORE_ULTRAACCOUNT
    return true;
#else
    return false;
#endif
}

#ifdef ULTRASTORE_ULTRAACCOUNT

void StoreWindow::LoadUltraAccount() {
    const ::UltraAccount::Session session = ::UltraAccount::Session::Load();
    if (session.email != ultraEmail_ || !session.SignedIn()) ForgetParcels();   // another person's, or nobody's
    ultraSignedIn_ = session.SignedIn();
    ultraUrl_ = session.url;
    ultraEmail_ = session.email;
    ultraName_ = session.displayName;
}

void StoreWindow::StopUltraSignIn() {
    if (ultraRun_) ultraRun_->cancelled = true;
    if (ultraThread_.joinable()) ultraThread_.join();
    ultraRun_.reset();
}

void StoreWindow::StartUltraSignIn(bool create) {
    StopUltraSignIn();   // one that was called off a moment ago: it has ended, or does now
    auto run = std::make_shared<UltraSignInRun>();
    ultraRun_ = run;
    ultraCreating_ = create;
    ultraSignInUrl_.clear();
    SetStatus(Tr("Waiting for the sign-in in your browser…"));
    RebuildSignIn();
    // The thread reaches the window only through the application's queue,
    // and the window joins it before it goes.
    std::weak_ptr<int> token = alive_;
    // Signing in once more is at the account the person has, which may be
    // another than the built-in one.
    const ::UltraAccount::Session current = ::UltraAccount::Session::Load();
    const std::string account = current.SignedIn() && !current.url.empty() ? current.url : std::string(::UltraAccount::kDefaultServiceUrl);
    ultraThread_ = std::thread([this, token, run, create, account]() {
        const ::UltraAccount::Client client(account);
        const auto open = [this, token, run](const std::string& url) {
            app_.PostToUIThread([this, token, run, url]() {
                if (token.expired() || run != ultraRun_) return;
                ultraSignInUrl_ = url;
                OpenURL(url);
            });
        };
        const ::UltraAccount::Result<::UltraAccount::Session> signedIn = client.SignIn(
            open, [run]() { return run->cancelled.load(); },
            create ? ::UltraAccount::SignInStart::CreateAccount : ::UltraAccount::SignInStart::ChooseAccount);
        app_.PostToUIThread([this, token, run, signedIn]() {
            if (token.expired() || run != ultraRun_) return;   // an earlier run's answer
            if (ultraThread_.joinable()) ultraThread_.join();
            ultraRun_.reset();
            ultraSignInUrl_.clear();
            if (!signedIn) {
                const bool calledOff = signedIn.error.code == "cancelled";
                const bool waitOver = calledOff || signedIn.error.code == "timeout";
                // The account may exist all the same - registered, the
                // address confirmed where the browser could not come back
                // here: the way in is the other button.
                if (waitOver && ultraCreating_) SetStatus(Tr("Created the account, but the store did not go on? Choose Sign in with the browser."));
                else SetStatus(calledOff ? std::string() : ::UltraAccount::Describe(signedIn.error), !calledOff);
                if (currentPage_ == kSignIn) RebuildSignIn();
                return;
            }
            const bool kept = signedIn.Value().Save();
            LoadUltraAccount();
            if (!kept) {   // signed in for this run of the store all the same
                ultraSignedIn_ = true;
                ultraUrl_ = signedIn.Value().url;
                ultraEmail_ = signedIn.Value().email;
                ultraName_ = signedIn.Value().displayName;
            }
            ForgetParcels();   // asked for anew, with what this sign-in may see
            UpdateAccountPill();
            RebuildAccount();
            ShowPage(kAccount);
            RefreshParcels(true);
            SetStatus(kept ? TrF("Signed in as {0}", ultraEmail_) : Tr("Signed in, but the session could not be kept on this machine"), !kept);
            if (window_) window_->Show();   // back to the front, from the browser
        });
    });
}

void StoreWindow::CancelUltraSignIn() {
    if (ultraRun_) ultraRun_->cancelled = true;   // the thread's answer shows the sign-in page again
    SetStatus(Tr("Cancelling…"));
}

void StoreWindow::SignOutUltraAccount() {
    const ::UltraAccount::Session session = ::UltraAccount::Session::Load();
    // This machine forgets the session at once; the account is told on a
    // thread, and ends the access whatever becomes of that call.
    ::UltraAccount::Session::Clear();
    LoadUltraAccount();
    UpdateAccountPill();
    ShowPage(kDiscover);
    SetStatus(Tr("Signed out on this machine"));
    if (session.SignedIn()) std::thread([session]() { ::UltraAccount::Client(session.url).SignOut(session); }).detach();
}

void StoreWindow::OpenUltraAccountPage() {
    const std::string url = ultraUrl_;
    std::weak_ptr<int> token = alive_;
    SetStatus(Tr("Asking the account for its page"));
    std::thread([this, token, url]() {
        const auto service = ::UltraAccount::Client(url.empty() ? std::string(::UltraAccount::kDefaultServiceUrl) : url).Discover();
        app_.PostToUIThread([this, token, service]() {
            if (token.expired()) return;
            if (!service) { SetStatus(::UltraAccount::Describe(service.error), true); return; }
            SetStatus("");
            OpenURL(service.Value().accountPage.empty() ? service.Value().issuer : service.Value().accountPage);
        });
    }).detach();
}

std::string StoreWindow::CheckoutToken(const std::string& paymentUrl) {
    if (!::UltraAccount::Session::Load().SignedIn()) return {};
    const auto current = ::UltraAccount::CurrentSession();
    if (!current || !PaymentServiceIsTheAccounts(paymentUrl, current.Value().url)) return {};
    return current.Value().token;
}

void StoreWindow::BuildUltraSignIn(const std::shared_ptr<UltraCanvasContainer>& form) {
    if (ultraRun_) {
        form->AddChild(Theme::Heading("usSI.wait.title", Tr("Go on in your browser")));
        form->AddChild(Theme::Text("usSI.wait.text", ultraCreating_
            ? Tr("The account's sign-up page is open in your browser. Create the account there, confirm your address with the link in the mail - opened in the same browser - and allow UltraStore; the store goes on by itself once you have.")
            : Tr("The account's sign-in page is open in your browser. Sign in there and allow UltraStore; the store goes on by itself once you have.")));
        auto actions = Theme::Row("usSI.wait.actions", Theme::kInnerGap, true);
        auto again = Theme::Button("usSI.wait.again", Tr("Open the page again"), 190, Theme::ButtonKind::Secondary);
        again->onClick = [this]() { if (!ultraSignInUrl_.empty()) OpenURL(ultraSignInUrl_); };
        actions->AddChild(again);
        auto cancel = Theme::Button("usSI.wait.cancel", Tr("Cancel"), 110, Theme::ButtonKind::Ghost);
        cancel->onClick = [this]() { CancelUltraSignIn(); };
        actions->AddChild(cancel);
        form->AddChild(actions);
        return;
    }
    form->AddChild(Theme::Heading("usSI.ultra.title", Tr("Sign in with your UltraAccount")));
    form->AddChild(Theme::Text("usSI.ultra.text", Tr("UltraStore uses the ULTRA OS account. Signing in happens in your browser, on the account's own page: the store never sees your password.")));
    auto actions = Theme::Row("usSI.ultra.actions", Theme::kInnerGap, true);
    auto go = Theme::Button("usSI.ultra.go", Tr("Sign in with the browser"), 220, Theme::ButtonKind::Primary);
    go->onClick = [this]() { StartUltraSignIn(false); };
    actions->AddChild(go);
    auto create = Theme::Button("usSI.ultra.create", Tr("Create an account"), 180, Theme::ButtonKind::Secondary);
    create->onClick = [this]() { StartUltraSignIn(true); };
    actions->AddChild(create);
    form->AddChild(actions);
    form->AddChild(Theme::Caption("usSI.ultra.hint", Tr("Already signed in with UltraAccount on this machine? Then the store is signed in too: one sign-in serves every ULTRA OS application here.")));
}

void StoreWindow::BuildUltraAccount() {
    if (!ultraSignedIn_) {
        accountBody_->AddChild(Theme::Text("usA.none", Tr("Not signed in.")));
        auto go = Theme::Button("usA.signin", Tr("Sign in"), 120, Theme::ButtonKind::Primary);
        go->onClick = [this]() { ShowSignIn(); };
        accountBody_->AddChild(go);
        return;
    }
    AccountPerson p;
    p.displayName = ultraName_;
    p.email = ultraEmail_;
    // The rail: the person, the account's own page, sign out.
    auto head = Theme::Row("usA.head", Theme::kInnerGap);
    head->AddChild(Theme::Button("usA.avatar", p.Initials(), 44, Theme::ButtonKind::Soft, 44));
    auto who = Theme::Column("usA.who", 0);
    who->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    who->AddChild(Theme::Text("usA.name", p.Name(), 14.0f, FontWeight::Bold));
    who->AddChild(Theme::Caption("usA.handle", p.email));
    head->AddChild(who);
    accountRail_->AddChild(head);
    accountRail_->AddChild(Theme::Rule("usA.headRule"));
    auto manage = Theme::Button("usA.manage", Tr("Manage your account"), 220, Theme::ButtonKind::Secondary);
    manage->SetTooltip(Tr("The account's own page, in your browser: the name, the password, two-factor sign-in, closing the account"));
    manage->onClick = [this]() { OpenUltraAccountPage(); };
    accountRail_->AddChild(manage);
    auto out = Theme::Button("usA.signout", Tr("Sign out"), 220, Theme::ButtonKind::Ghost);
    out->SetTooltip(Tr("Signs this machine out: the store and every ULTRA OS application that shares the sign-in"));
    out->onClick = [this]() { SignOutUltraAccount(); };
    accountRail_->AddChild(out);

    BuildParcels();
    BuildPurchases();

    auto card = Theme::Surface("usA.ultra", Theme::kGap);
    card->AddChild(Theme::Heading("usA.ultra.title", Tr("Your UltraAccount")));
    card->AddChild(FieldRow("usA.ultra.nameRow", Tr("Name"), Theme::Text("usA.ultra.name", p.Name(), 13.0f)));
    card->AddChild(FieldRow("usA.ultra.emailRow", Tr("Email"), Theme::Text("usA.ultra.email", p.email, 13.0f)));
    card->AddChild(FieldRow("usA.ultra.urlRow", Tr("Account"), Theme::Text("usA.ultra.url", ultraUrl_, 13.0f)));
    card->AddChild(Theme::Caption("usA.ultra.shared", Tr("One sign-in serves every ULTRA OS application on this machine: UltraAccount, UltraFeedback and the others take it from here, and signing out here signs them out too.")));
    accountBody_->AddChild(card);

    auto what = Theme::Surface("usA.what", Theme::kInnerGap);
    what->AddChild(Theme::Text("usA.what.title", Tr("What the account does in the store"), 14.0f, FontWeight::Bold));
    what->AddChild(Theme::Text("usA.what.buy", Tr("An app you buy while signed in is recorded on your account, when the store you buy from is the account's own.")));
    what->AddChild(Theme::Text("usA.what.licence", Tr("Its licence comes with the account: sign in on another machine, and the store there has it too. It stays on a machine you sign out of.")));
    what->AddChild(Theme::Text("usA.what.free", Tr("Free apps install without an account.")));
    accountBody_->AddChild(what);
}

#else   // no UltraAccountCore in this build

void StoreWindow::LoadUltraAccount() {}
void StoreWindow::StopUltraSignIn() {}
void StoreWindow::StartUltraSignIn(bool) {}
void StoreWindow::CancelUltraSignIn() {}
void StoreWindow::SignOutUltraAccount() {}
void StoreWindow::OpenUltraAccountPage() {}
std::string StoreWindow::CheckoutToken(const std::string&) { return {}; }
void StoreWindow::BuildUltraSignIn(const std::shared_ptr<UltraCanvasContainer>&) {}
void StoreWindow::BuildUltraAccount() {}

#endif

// ===========================================================================
// Sign in
// ===========================================================================
void StoreWindow::BuildSignInPage() {
    BuildScrollPage(kSignIn, signInBody_);
}

void StoreWindow::ShowSignIn() {
    RebuildSignIn();
    ShowPage(kSignIn);
}

void StoreWindow::RebuildSignIn() {
    if (!signInBody_) return;
    signInBody_->ClearChildren();

    auto split = Theme::Row("usSI.split", Theme::kSectionGap);
    split->layout.SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The brand panel: what the account is for.
    auto brand = Theme::Surface("usSI.brand", Theme::kGap, Theme::AccentFaint);
    brand->SetElementSize(CSSLayout::Dimension::Px(Theme::Px(380)), CSSLayout::Dimension::Auto());
    brand->layoutItem.SetFlexShrink(0);
    brand->AddChild(Theme::Eyebrow("usSI.brand.eyebrow", Tr("UltraStore")));
    brand->AddChild(Theme::Display("usSI.brand.title", Tr("One account for every shop of UltraStore")));
    brand->AddChild(Theme::Text("usSI.brand.text", Tr("The ULTRA OS account, for the store and the applications around it: one sign-in, and what you buy here is recorded on it.")));
    const std::vector<std::pair<std::string, std::string>> points = {
        {Tr("No account needed to install"), Tr("Free apps install without signing in, as today. An account is for what follows you: the purchases you make are recorded on it.")},
        {Tr("One sign-in on this machine"), Tr("The store shares it with UltraAccount, UltraFeedback and the other ULTRA OS applications: sign in once.")},
        {Tr("Your password stays with the account"), Tr("You sign in on the account's own page in your browser, with two-factor sign-in if you turned it on. No application is given the password.")}};
    for (const auto& [title, text] : points) {
        auto point = Theme::Column("usSI.brand." + title, 2.0f);
        point->AddChild(Theme::Text("usSI.brand.t." + title, title, 13.0f, FontWeight::Bold));
        point->AddChild(Theme::Caption("usSI.brand.c." + title, text));
        brand->AddChild(point);
    }
    split->AddChild(brand);

    auto form = Theme::Surface("usSI.form", Theme::kGap);
    form->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    BuildUltraSignIn(form);
    split->AddChild(form);
    signInBody_->AddChild(split);
    signInBody_->InvalidateLayout();
    signInBody_->RequestRedraw();
}

// ===========================================================================
// The account page
// ===========================================================================
void StoreWindow::BuildAccountPage() {
    std::shared_ptr<UltraCanvasContainer> body;
    BuildScrollPage(kAccount, body);
    auto split = Theme::Row("usA.split", Theme::kSectionGap);
    split->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
    accountRail_ = Theme::Column("usA.rail", 2.0f);
    accountRail_->SetElementSize(CSSLayout::Dimension::Px(Theme::Px(240)), CSSLayout::Dimension::Auto());
    accountRail_->layoutItem.SetFlexShrink(0);
    split->AddChild(accountRail_);
    accountBody_ = Theme::Column("usA.body", Theme::kGap);
    accountBody_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    split->AddChild(accountBody_);
    body->AddChild(split);
}

void StoreWindow::RebuildAccount() {
    if (!accountRail_ || !accountBody_) return;
    accountRail_->ClearChildren();
    accountBody_->ClearChildren();
    BuildUltraAccount();
    accountRail_->InvalidateLayout();
    accountBody_->InvalidateLayout();
    accountBody_->RequestRedraw();
    pageHost_->InvalidateLayout();
    pageHost_->RequestRedraw();
}

} // namespace UltraStore::Ui
