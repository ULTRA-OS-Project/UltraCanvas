// Apps/UltraCloudAdmin/ui/CloudAdminWindow.cpp
// The frame, the sign-in and which page is shown.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudAdminWindow.h"

#include "FeedbackClient.h"   // an operator's sign-in, the one of the team's other applications

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"   // OpenURL
#include "UltraLocalisation/UltraLocalisation.h"

#include <iterator>
#include <utility>

#ifndef ULTRACLOUDADMIN_VERSION
#error "ULTRACLOUDADMIN_VERSION is set by Apps/UltraCloudAdmin/CMakeLists.txt from Docs/UltraCloudAdmin/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraCloudAdmin {

using UltraAffiliates::Async;
using UltraAffiliates::Trimmed;

namespace {
// Where the sign-in dialog's help leads: the app's guide, *Signing in*.
constexpr const char* kSignInHelpUrl =
    "https://github.com/ULTRA-OS-Project/UltraCanvas/blob/main/Docs/UltraCloudAdmin/README.md#signing-in";

// ----- the sign-in -----
// An operator's email, password and second factor at the portal. `async` is
// the window's worker: the dialog stays alive while the portal is asked.
// `onSignedIn` gets the settings with the session in them, not saved yet.
void SignInDialog(UltraCanvasWindowBase* parent, const CloudAdminSettings& settings, Async& async,
                  std::function<void(const CloudAdminSettings&)> onSignedIn) {
    DialogConfig config;
    config.title = Tr("Sign in to UltraCloud Admin");
    config.width = 560;
    config.height = 390;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    dialog->SetFollowTheme(true);
    auto* dlg = dialog.get();

    dialog->AddChild(Ui::MakeWrapped("csIntro",
                                     Tr("Sign in with your operator account at the UltraStore portal. Every role there reads the figures; "
                                        "an administrator also changes the plans and the prices."),
                                     Ui::SizeBody(), LabelVariant::Muted));
    Ui::Form form("cs");
    auto email = form.AddLine("email", Tr("Email"), {}, settings.email);
    email->SetInputType(TextInputType::Email);
    auto password = form.AddLine("password", Tr("Password"));
    password->SetInputType(TextInputType::Password);
    auto code = form.AddLine("code", Tr("Code"));
    code->SetPlaceholder(Tr("Only when the account has two-factor sign-in"));
    auto url = form.AddLine("url", Tr("Store"), {}, settings.url);
    dialog->AddChild(form.Element());

    auto error = Ui::MakeWrapped("csError", "", Ui::SizeBody());
    error->SetTextColor(Ui::Roles().danger);
    dialog->AddChild(error);
    auto spacer = CreateContainer("csSpace", 0, 0, 0, 0);
    dialog->AddChild(Ui::Grow(spacer));

    auto buttons = Ui::MakeRow("csButtons", Ui::kControlHeight + 4);
    auto help = Ui::MakePill("csHelp", Tr("Help with signing in"), 170, ButtonVariant::Ghost);
    help->SetTextColors(Ui::Roles().accent, Ui::Roles().accentHover);   // the accent: it reads as a link
    help->SetTooltip(Tr("Opens the guide in your web browser: who may sign in and what to do when it is refused."));
    help->onClick = []() { OpenURL(kSignInHelpUrl); };
    buttons->AddChild(help);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("csCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill("csGo", Tr("Sign in"), 110, ButtonVariant::Primary);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto result = std::make_shared<CloudAdminSettings>(settings);
    auto open = std::make_shared<bool>(true);   // off when the dialog is gone: an answer still on its way is dropped
    UltraCanvasTextInput* emailIn = email.get();
    UltraCanvasTextInput* passwordIn = password.get();
    UltraCanvasTextInput* codeIn = code.get();
    UltraCanvasTextInput* urlIn = url.get();
    UltraCanvasLabel* errorOut = error.get();
    UltraCanvasButton* goIn = go.get();
    auto attempt = [dlg, result, open, &async, emailIn, passwordIn, codeIn, urlIn, errorOut, goIn]() {
        if (goIn->IsDisabled()) return;   // asked already
        CloudAdminSettings next = *result;
        next.url = Trimmed(urlIn->GetText());
        next.email = Trimmed(emailIn->GetText());
        if (next.url.empty()) {
            errorOut->SetText(Tr("Name the address of the store."));
            return;
        }
        if (next.email.empty() || passwordIn->GetText().empty()) {
            errorOut->SetText(Tr("Enter the email and the password of your operator account."));
            return;
        }
        errorOut->SetText("");
        goIn->SetDisabled(true);
        async.Run(
            [next, password = passwordIn->GetText(), code = Trimmed(codeIn->GetText())]() mutable {
                using R = Result<CloudAdminSettings>;
                const auto session = UltraFeedback::AdminClient::SignIn(next.url, next.email, password, code);
                if (!session) return R::Fail(session.error);
                next.token = session.Value().token;
                return R::Succeed(next);
            },
            [dlg, result, errorOut, goIn](const Result<CloudAdminSettings>& signedIn) {
                goIn->SetDisabled(false);
                if (!signedIn) {
                    errorOut->SetText(signedIn.error.code == "two_factor_required"
                                          ? Tr("This account has two-factor sign-in: enter the code from your authenticator.")
                                          : signedIn.error.message);
                    return;
                }
                *result = signedIn.Value();
                dlg->CloseDialog(DialogResult::OK);
            },
            open);
    };
    go->onClick = attempt;
    for (UltraCanvasTextInput* field : {passwordIn, codeIn})
        field->onEnterPressed = [attempt](const std::string&) {
            attempt();
            return true;
        };
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [result, open, onSignedIn](DialogResult answer) {
            *open = false;
            if (answer == DialogResult::OK && onSignedIn) onSignedIn(*result);
        },
        parent);
    dlg->SetFocusedElement(settings.email.empty() ? email.get() : password.get());
}
} // namespace

std::string RoleLabel(const std::string& role) {
    if (role == "admin") return Tr("Administrator");
    if (role == "support") return Tr("Support");
    if (role == "reviewer") return Tr("Reviewer");
    if (role == "auditor") return Tr("Auditor");
    return role;
}

CloudAdminWindow::CloudAdminWindow(UltraCanvasApplication& app, CloudAdminSettings settings)
    : app_(app), settings_(std::move(settings)), async_(app) {
    // This month is what a dashboard opens with.
    for (size_t i = 0; i < std::size(kPresets); ++i)
        if (kPresets[i] == Preset::ThisMonth) preset_ = static_cast<int>(i);
    range_ = RangeOf(Preset::ThisMonth, TodayUtc());
}

CloudAdminWindow::~CloudAdminWindow() {
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// The frame
// ===========================================================================
bool CloudAdminWindow::Create() {
    WindowConfig config;
    config.title = "UltraCloud Admin " ULTRACLOUDADMIN_VERSION;
    config.width = 1240;
    config.height = 860;
    config.minWidth = 960;
    config.minHeight = 540;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("caNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);
    pane_ = Ui::MakeScrollColumn("caPane", Ui::kGap);
    pane_->SetPadding(2, 12, 2, 2);   // room for the scrollbar beside the cards
    window->AddChild(pane_);

    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    // The pages are built with the theme's sizes and a few of its colours
    // (the charts): built again when it changes, from what is known already.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { app_.PostToUIThread([this]() { Rebuild(); }); });

    Rebuild();
    if (SignedIn()) Connect();
    else app_.PostToUIThread([this]() { OpenSignIn(); });
    return true;
}

void CloudAdminWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> CloudAdminWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("caTop", Ui::kControlHeight + 6);
    auto title = Ui::MakeLine("caTitle", "UltraCloud Admin", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    title->size.width = CSSLayout::Dimension::Auto();
    title->SetPadding(0, 16, 0, 0);
    title->layoutItem.SetFlexShrink(0);
    bar->AddChild(title);

    dashboardTab_ = Ui::MakePill("caDashboard", Tr("Dashboard"), 110);
    dashboardTab_->onClick = [this]() { ShowPage(Page::Dashboard); };
    bar->AddChild(dashboardTab_);
    plansTab_ = Ui::MakePill("caPlans", TrC("subscriptions for sale", "Plans"), 90);
    plansTab_->onClick = [this]() { ShowPage(Page::Plans); };
    bar->AddChild(plansTab_);
    pricesTab_ = Ui::MakePill("caPrices", Tr("Hosters and prices"), 150);
    pricesTab_->onClick = [this]() { ShowPage(Page::Prices); };
    bar->AddChild(pricesTab_);
    bar->AddStretchSpacer(1);

    refresh_ = Ui::MakePill("caRefresh", Tr("Refresh"), 90);
    refresh_->onClick = [this]() { Reload(); };
    bar->AddChild(refresh_);

    // There is no settings window: the application's own look - System, Light
    // or Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("caTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("caAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() {
        if (SignedIn()) SignOut();
        else OpenSignIn();
    };
    bar->AddChild(account_);
    return bar;
}

void CloudAdminWindow::ShowPage(Page page) {
    if (page_ == page) return;
    page_ = page;
    SetNotice("");
    Rebuild();
    Reload();
}

void CloudAdminWindow::Rebuild() {
    UpdateFrame();
    if (!SignedIn()) {
        ShowText(Tr("Sign in to see what the cloud storage earns and what it costs."));
        return;
    }
    switch (page_) {
        case Page::Dashboard: BuildDashboard(); break;
        case Page::Plans: BuildPlans(); break;
        case Page::Prices: BuildPrices(); break;
    }
}

void CloudAdminWindow::Reload() {
    if (!SignedIn()) return;
    switch (page_) {
        case Page::Dashboard: LoadFigures(); break;
        case Page::Plans: LoadPlans(); break;
        case Page::Prices: LoadPrices(); break;
    }
}

UltraCanvasContainer& CloudAdminWindow::NewPane() {
    nowPane_.reset();
    rangePane_.reset();
    presetChoice_.reset();
    fromPicker_.reset();
    toPicker_.reset();
    pane_->ClearChildren();
    return *pane_;
}

void CloudAdminWindow::ShowText(const std::string& text) {
    NewPane().AddChild(Ui::MakeWrapped("caText", text, Ui::SizeBody(), LabelVariant::Muted));
}

void CloudAdminWindow::SetNotice(const std::string& text, bool isError) {
    notice_->SetText(text);
    if (isError) {
        notice_->SetTextColor(Ui::Roles().danger);
    } else {
        notice_->SetThemeVariant(LabelVariant::Body);
        notice_->SetFollowTheme(true);
    }
    notice_->SetVisible(!text.empty());
}

void CloudAdminWindow::UpdateFrame() {
    dashboardTab_->SetThemeVariant(page_ == Page::Dashboard ? ButtonVariant::Selected : ButtonVariant::Standard);
    plansTab_->SetThemeVariant(page_ == Page::Plans ? ButtonVariant::Selected : ButtonVariant::Standard);
    pricesTab_->SetThemeVariant(page_ == Page::Prices ? ButtonVariant::Selected : ButtonVariant::Standard);
    for (const auto& button : {dashboardTab_, plansTab_, pricesTab_, refresh_}) button->SetDisabled(!SignedIn());
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your operator account"));
        return;
    }
    account_->SetText(me_ && !me_->name.empty() ? TrF("{0} · sign out", me_->name) : Tr("Sign out"));
    account_->SetTooltip(me_ ? TrF("Signed in as {0}, {1}. Click to sign out: the session ends everywhere.", me_->name, RoleLabel(me_->role))
                             : Tr("Signed in"));
}

void CloudAdminWindow::OpenInBrowser(const std::string& path) { OpenURL(CloudAdminClient(settings_.url, {}).Url() + path); }

// ===========================================================================
// The session
// ===========================================================================
void CloudAdminWindow::Connect() {
    async_.Run([service = Service()]() { return service.Me(); },
               [this](const Result<Operator>& me) {
                   if (!me) {
                       Failed(me.error);
                       return;
                   }
                   me_ = me.Value();
                   Rebuild();
                   Reload();
               });
}

void CloudAdminWindow::Failed(const Error& error) {
    SetNotice(error.message, true);
    if (error.status == 401 && SignedIn()) {
        // The session is over (an operator's lasts some hours): sign in again.
        settings_.token.clear();
        me_.reset();
        Rebuild();
        app_.PostToUIThread([this]() { OpenSignIn(); });
    }
}

void CloudAdminWindow::OpenSignIn() {
    SignInDialog(window_.get(), settings_, async_, [this](const CloudAdminSettings& signedIn) {
        settings_ = signedIn;
        settings_.Save();
        SetNotice("");
        Rebuild();
        Connect();
    });
}

void CloudAdminWindow::SignOut() {
    async_.Run([url = settings_.url, token = settings_.token]() { return UltraFeedback::AdminClient::SignOut(url, token); },
               [this](const Result<bool>& ended) {
                   if (SignedIn()) return;
                   if (!ended)
                       SetNotice(TrF("Signed out on this machine. The session could not be ended at the store ({0}); it ends there with its hours.",
                                     ended.error.message));
               });
    settings_.token.clear();
    settings_.Save();
    me_.reset();
    figures_.reset();
    plans_.reset();
    prices_.reset();
    ++figuresTurn_;   // what is still on its way is nobody's any more
    ++plansTurn_;
    ++pricesTurn_;
    Rebuild();
    SetNotice(Tr("Signed out."));
}

} // namespace UltraCloudAdmin
