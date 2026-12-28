// Apps/UltraStoreAdmin/ui/AdminWaitingPage.cpp
// What waits for the operator at the UltraStore portal (core/PortalQueue.h):
// the banner above every page and the number in the sidebar that warn of it,
// the page that lists it, the sign-in, the question every five minutes, and
// the desktop notification for what is new. Each entry opens the portal's
// page in the browser; nothing is decided here.
//
// The questions run on threads of their own, not as the window's one job: a
// slow portal keeps nobody from publishing. A thread holds the link below
// and never the window, so the window may close while one is out.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AdminWindow.h"

#include "AdminTheme.h"

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRASTOREADMIN_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"
#endif

#include <algorithm>
#include <chrono>
#include <ctime>

using namespace UltraCanvas;

namespace UltraStoreAdmin::Ui {

namespace {

constexpr const char* kWaiting = "waiting";
constexpr const char* kAppId = "org.ultraos.ultrastoreadmin";   // the notifications' identity; also in scripts/make_msix_layout.py
constexpr unsigned int kAskEveryMs = 5 * 60 * 1000;
constexpr size_t kRowsShown = 20;      // of a group; its page at the portal has them all

std::string GroupLabel(const WaitingGroup& g) {
    if (g.kind == "ads")        return Tr("Ads to confirm");
    if (g.kind == "apps")       return Tr("App releases");
    if (g.kind == "products")   return Tr("New products");
    if (g.kind == "publishers") return Tr("Publishers");
    if (g.kind == "affiliates") return Tr("Affiliates");
    if (g.kind == "reports")    return Tr("Reported problems");
    return g.name;               // a kind this program does not know yet, in the portal's words
}

std::string NoticeText(const WaitingNotice& n) {
    if (n.kind == "policy") return Tr("Advertising is switched on and no advertising policy is in force: advertisers accept nothing.");
    return n.text;
}

std::string WaitedText(int days) {
    return days == 0 ? Tr("since today") : TrN("{n} day", "{n} days", days);
}

std::string ClockNow() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    if (localtime_s(&tm, &now) != 0) return {};
#else
    if (!localtime_r(&now, &tm)) return {};
#endif
    char text[8];
    return std::strftime(text, sizeof text, "%H:%M", &tm) ? text : "";
}

// The amber a warning stands on, and the quiet one of a hint.
Color WarningSoft() { return Theme::Faded(Theme::Warning(), Color(254, 243, 199)); }

} // namespace

// ===========================================================================
// The link: a question on a thread, its answer on the UI thread
// ===========================================================================
template <class T>
void AdminWindow::PortalTask(std::function<T()> work, std::function<void(const T&)> done) {
    auto link = portalLink_;
    {
        std::lock_guard<std::mutex> lock(link->mutex);
        ++link->out;
    }
    std::thread([link, work = std::move(work), done = std::move(done)]() {
        const T answer = work();
        std::lock_guard<std::mutex> lock(link->mutex);
        --link->out;
        if (link->app) {
            link->app->PostToUIThread([link, done, answer]() {
                {
                    std::lock_guard<std::mutex> open(link->mutex);
                    if (!link->app) return;   // the window is gone
                }
                done(answer);
            });
        }
        link->finished.notify_all();
    }).detach();
}

void AdminWindow::StartPortal() {
    portalLink_ = std::make_shared<PortalLink>();
    portalLink_->app = &app_;
    portal_ = PortalSettings::Load(PortalFile());
    // Signed in once and not signed out: the session ended, and that is said, not left silent.
    if (portal_.token.empty() && !portal_.name.empty()) waitingError_ = Tr("The session at the portal is over");
    // A click on a notification after the broker's host has gone (Windows, the
    // Action Center) comes here; elsewhere this does nothing.
    RegisterNotificationActivator(kAppId, [this, link = portalLink_](const NotificationActivation&) {
        {
            std::lock_guard<std::mutex> open(link->mutex);
            if (!link->app) return;
        }
        PresentWaiting();
    });
    portalTimer_ = app_.StartTimer(kAskEveryMs, true, [this](TimerId) { AskPortal(); });
    RefreshWaiting();
    AskPortal();
}

void AdminWindow::StopPortal() {
    if (portalTimer_ != InvalidTimerId) app_.StopTimer(portalTimer_);
    portalTimer_ = InvalidTimerId;
#ifdef ULTRASTOREADMIN_HAVE_ULTRAMESSAGE
    if (endpoint_ != 0) UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
    endpoint_ = 0;
#endif
    if (!portalLink_) return;
    // A question on its way may finish; one that hangs is not waited for.
    std::unique_lock<std::mutex> lock(portalLink_->mutex);
    portalLink_->app = nullptr;
    portalLink_->finished.wait_for(lock, std::chrono::seconds(2), [this]() { return portalLink_->out == 0; });
}

std::string AdminWindow::PortalFile() const {
    return store_.dir + "/portal.json";
}

// ===========================================================================
// Asking
// ===========================================================================
void AdminWindow::AskPortal() {
    if (!portalLink_ || portal_.token.empty() || portalAsking_) return;
    portalAsking_ = true;
    if (waitingCheck_) waitingCheck_->SetDisabled(true);
    const PortalClient client(portal_.url, portal_.token);
    const std::string token = portal_.token;
    PortalTask<UltraStore::Result<WaitingList>>([client]() { return client.Waiting(); },
                                                [this, token](const UltraStore::Result<WaitingList>& answer) {
        portalAsking_ = false;
        if (token != portal_.token) { AskPortal(); return; }   // signed out, or in as somebody else, meanwhile
        waitingError_.clear();
        if (answer) {
            waiting_ = answer.Value();
            waitingCheckedAt_ = ClockNow();
            const std::vector<WaitingItem> fresh = NewSince(*waiting_, waitingTold_);
            // What waited when the program started stands in the banner; what came since is told on the desktop too.
            if (waitingToldKnown_ && !fresh.empty()) TellOnDesktop(fresh);
            waitingToldKnown_ = true;
        } else {
            waitingError_ = answer.error.message;
            if (answer.error.detail == "signed_out") {
                portal_.token.clear();
                portal_.Save(PortalFile());
                waiting_.reset();
            }
        }
        RefreshWaiting();
    });
}

void AdminWindow::SignInAtPortal() {
    DialogConfig config;
    config.title = Tr("Sign in at the portal");
    config.width = static_cast<int>(Theme::Px(560));
    config.height = static_cast<int>(Theme::Px(380));
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Theme::Px(Theme::kGap)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(Theme::Px(20));
    dialog->SetFollowTheme(true);
    dialog->AddChild(Theme::Caption("uaW.in.intro",
        Tr("Use your operator account at the UltraStore portal. This program then warns when something waits for you there.")));
    auto field = [&dialog](const std::string& id, const std::string& label, const std::string& text, bool secret = false) {
        auto input = Theme::Pin(secret ? CreatePasswordInput(id, 0, 0, Theme::Px(300), Theme::Px(Theme::kControlHeight))
                                       : CreateTextInput(id, 0, 0, Theme::Px(300), Theme::Px(Theme::kControlHeight)));
        if (!text.empty()) input->SetText(text);
        dialog->AddChild(Theme::Field(id + ".row", label, input, true));
        return input;
    };
    auto email = field("uaW.in.email", Tr("Email"), portal_.email);
    auto password = field("uaW.in.password", Tr("Password"), "", true);
    auto code = field("uaW.in.code", Tr("Code"), "");
    code->SetPlaceholder(Tr("Only with two-factor sign-in"));
    auto address = field("uaW.in.url", Tr("Portal"), portal_.url);
    auto error = Theme::Text("uaW.in.error", "", 12.0f, FontWeight::Normal, Theme::Danger);
    dialog->AddChild(error);
    auto space = Theme::Column("uaW.in.space", 0);
    space->layoutItem.SetFlexGrow(1);
    dialog->AddChild(space);
    auto buttons = Theme::Row("uaW.in.buttons", Theme::kInnerGap);
    buttons->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd);
    auto cancel = Theme::Button("uaW.in.cancel", Tr("Cancel"), 100);
    auto go = Theme::Button("uaW.in.go", Tr("Sign in"), 120, Theme::ButtonKind::Primary);
    buttons->AddChild(cancel);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    std::weak_ptr<UltraCanvasModalDialog> open = dialog;
    cancel->onClick = [open]() { if (auto d = open.lock()) d->CloseDialog(DialogResult::Cancel); };
    auto* emailIn = email.get();
    auto* passwordIn = password.get();
    auto* codeIn = code.get();
    auto* addressIn = address.get();
    auto* errorOut = error.get();
    auto* goButton = go.get();
    auto attempt = [this, open, emailIn, passwordIn, codeIn, addressIn, errorOut, goButton]() {
        if (goButton->IsDisabled()) return;
        const std::string mail = emailIn->GetText(), secret = passwordIn->GetText();
        const std::string url = PortalAddress(addressIn->GetText());
        if (url.empty()) { errorOut->SetText(Tr("The portal's address starts with https://")); return; }
        if (mail.empty() || secret.empty()) { (mail.empty() ? emailIn : passwordIn)->SetFocus(true); return; }
        errorOut->SetText("");
        goButton->SetDisabled(true);
        const PortalClient client(url);
        const std::string second = codeIn->GetText();
        PortalTask<UltraStore::Result<PortalSession>>([client, mail, secret, second]() { return client.SignIn(mail, secret, second); },
            [this, open, url, mail, errorOut, goButton](const UltraStore::Result<PortalSession>& session) {
                auto d = open.lock();
                if (!d) {   // cancelled meanwhile: the session is not kept anywhere, so it is ended
                    if (session) PortalTask<bool>([url, token = session.Value().token]() { return PortalClient(url, token).SignOut().Ok(); }, [](const bool&) {});
                    return;
                }
                if (!session) {
                    goButton->SetDisabled(false);
                    errorOut->SetText(session.error.detail == "two_factor_required"
                                          ? Tr("This account has two-factor sign-in: enter the code from your authenticator.")
                                          : session.error.message);
                    return;
                }
                portal_.url = url;
                portal_.email = mail;
                portal_.token = session.Value().token;
                portal_.name = session.Value().name;
                portal_.role = session.Value().role;
                portal_.offer = true;
                if (!portal_.Save(PortalFile())) SetStatus(TrF("{0} could not be written", PortalFile()), true);
                waiting_.reset();
                waitingTold_.clear();
                waitingToldKnown_ = false;
                waitingError_.clear();
                d->CloseDialog(DialogResult::OK);
                RefreshWaiting();
                AskPortal();
            });
    };
    go->onClick = attempt;
    for (const auto& input : {email, password, code, address})
        input->onEnterPressed = [attempt](const std::string&) { attempt(); return true; };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
    dialog->SetFocusedElement(portal_.email.empty() ? email.get() : password.get());
}

void AdminWindow::SignOutAtPortal() {
    const PortalClient client(portal_.url, portal_.token);
    PortalTask<UltraStore::Result<void>>([client]() { return client.SignOut(); }, [this](const UltraStore::Result<void>& r) {
        if (!r) SetStatus(TrF("Signed out here. The portal could not be told: {0}", r.error.message), true);
    });
    portal_.token.clear();
    portal_.name.clear();
    portal_.role.clear();
    portal_.Save(PortalFile());
    waiting_.reset();
    waitingTold_.clear();
    waitingToldKnown_ = false;
    waitingError_.clear();
    RefreshWaiting();
}

void AdminWindow::OpenPortalPage(const std::string& url) {
    // Only the portal's own pages go to the browser, whatever the answer named.
    if (IsPortalPage(portal_.url, url)) OpenURL(url);
    else SetStatus(TrF("This is not a page of the portal: {0}", url), true);
}

// ===========================================================================
// The banner and the page
// ===========================================================================
void AdminWindow::BuildWaitingBanner() {
    waitingBanner_ = Theme::Row("uaW.banner", Theme::kGap);
    waitingBanner_->SetPadding(Theme::Px(10), Theme::Px(16));
    waitingBanner_->SetMargin(Theme::Px(16), Theme::Px(Theme::kPagePadding), 0, Theme::Px(Theme::kPagePadding));
    auto words = Theme::Column("uaW.banner.words", 2);
    words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    waitingBannerTitle_ = Theme::Text("uaW.banner.title", "", 14.0f, FontWeight::Bold);
    waitingBannerText_ = Theme::Text("uaW.banner.text", "", 12.0f, FontWeight::Normal, Theme::TextBody);
    words->AddChild(waitingBannerTitle_);
    words->AddChild(waitingBannerText_);
    waitingBanner_->AddChild(words);
    waitingBannerHide_ = Theme::Button("uaW.banner.hide", Tr("Hide"), 80);
    waitingBannerHide_->onClick = [this]() {
        portal_.offer = false;
        portal_.Save(PortalFile());
        RefreshWaiting();
    };
    waitingBanner_->AddChild(waitingBannerHide_);
    waitingBannerGo_ = Theme::Button("uaW.banner.go", Tr("Show"), 110, Theme::ButtonKind::Primary);
    waitingBanner_->AddChild(waitingBannerGo_);
    waitingBanner_->SetVisible(false);
    pageHost_->AddChild(waitingBanner_);
}

void AdminWindow::BuildWaitingPage() {
    std::shared_ptr<Container> header;
    BuildPage(kWaiting, Tr("Waiting for you"), header, waitingBody_);
    waitingCheck_ = Theme::Button("uaW.check", Tr("Check now"), 110);
    waitingCheck_->onClick = [this]() { AskPortal(); };
    header->AddChild(waitingCheck_);
    waitingSign_ = Theme::Button("uaW.sign", Tr("Sign in"), 110);
    waitingSign_->onClick = [this]() { if (portal_.token.empty()) SignInAtPortal(); else SignOutAtPortal(); };
    header->AddChild(waitingSign_);
}

// The badge, the banner and the page from what was last heard.
void AdminWindow::RefreshWaiting() {
    if (!sidebar_ || !waitingBanner_ || !waitingBody_) return;
    const bool signedIn = !portal_.token.empty();
    const int yours = waiting_ ? waiting_->Yours() : 0;
    const std::string today = DaysAgoIso(0);
    sidebar_->SetBadge(kWaiting, yours);
    RefreshWaitingBanner();

    waitingCheck_->SetVisible(signedIn);
    waitingCheck_->SetDisabled(portalAsking_);
    waitingSign_->SetText(signedIn ? Tr("Sign out") : Tr("Sign in"));
    Theme::Style(waitingSign_, signedIn ? Theme::ButtonKind::Secondary : Theme::ButtonKind::Primary);

    waitingBody_->ClearChildren();
    std::string state;
    if (!signedIn) state = waitingError_.empty() ? Tr("Use your operator account at the UltraStore portal. This program then warns when something waits for you there.") : waitingError_;
    else if (!waiting_) state = waitingError_.empty() ? Tr("Asking the portal") : waitingError_;
    else {
        state = TrF("{0} at {1}, checked at {2}", portal_.name, portal_.url, waitingCheckedAt_);
        if (!waitingError_.empty()) state += "  ·  " + waitingError_;
    }
    waitingBody_->AddChild(Theme::Text("uaW.state", state, 12.0f, FontWeight::Normal, waitingError_.empty() ? Theme::TextSecondary : Theme::Danger));

    int n = 0;
    if (signedIn && waiting_) {
        for (const WaitingNotice& notice : waiting_->notices) {
            const std::string id = "uaW.notice" + std::to_string(n++);
            auto row = Theme::Row(id, Theme::kGap);
            row->SetPadding(Theme::Px(10), Theme::Px(16));
            Theme::Fill(row, WarningSoft);
            Theme::Frame(row, 1.0f, Theme::Warning, Theme::kSurfaceRadius);
            auto text = Theme::Text(id + ".text", NoticeText(notice), 13.0f, FontWeight::Bold);
            text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(text);
            auto open = Theme::Button(id + ".open", Tr("Open"), 80);
            open->onClick = [this, url = notice.url]() { OpenPortalPage(url); };
            row->AddChild(open);
            waitingBody_->AddChild(row);
        }
        std::string none;
        for (const WaitingGroup& g : waiting_->groups) {
            if (g.count == 0) { none += (none.empty() ? "" : ", ") + GroupLabel(g); continue; }
            const std::string id = "uaW.group" + std::to_string(n++);
            auto surface = Theme::Surface(id, Theme::kInnerGap);
            auto head = Theme::Row(id + ".head", Theme::kInnerGap);
            auto title = Theme::Text(id + ".title", GroupLabel(g) + "  ·  " + std::to_string(g.count), 14.0f, FontWeight::Bold);
            title->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            head->AddChild(title);
            auto all = Theme::Button(id + ".all", Tr("Open"), 80, g.yours ? Theme::ButtonKind::Primary : Theme::ButtonKind::Secondary);
            all->onClick = [this, url = g.url]() { OpenPortalPage(url); };
            head->AddChild(all);
            surface->AddChild(head);
            if (!g.yours) surface->AddChild(Theme::Caption(id + ".role", Tr("Your role reads these; somebody else decides.")));
            for (size_t i = 0; i < std::min(g.items.size(), kRowsShown); ++i) {
                const WaitingItem& item = g.items[i];
                const std::string rowId = id + ".row" + std::to_string(i);
                auto row = Theme::Row(rowId, Theme::kInnerGap);
                row->SetPadding(Theme::Px(6.0f), Theme::Px(8.0f));
                if (i % 2 == 0) Theme::Fill(row, Theme::PanelSoft);
                auto name = Theme::Text(rowId + ".title", item.title, 13.0f, FontWeight::Bold);
                name->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(Theme::Px(260)));
                row->AddChild(name);
                auto by = Theme::Text(rowId + ".by", item.by, 12.0f, FontWeight::Normal, Theme::TextSecondary);
                by->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(Theme::Px(200)));
                row->AddChild(by);
                const int days = DaysWaiting(item.since, today);
                auto waited = Theme::Text(rowId + ".since", WaitedText(days), 12.0f, days >= 3 ? FontWeight::Bold : FontWeight::Normal,
                                          days >= 3 ? Theme::Warning : Theme::TextSecondary);
                waited->SetElementSize(CSSLayout::Dimension::Px(Theme::Px(110)), CSSLayout::Dimension::Auto());
                row->AddChild(waited);
                auto open = Theme::Button(rowId + ".open", Tr("Open"), 80);
                open->onClick = [this, url = item.url]() { OpenPortalPage(url); };
                row->AddChild(open);
                surface->AddChild(row);
            }
            const size_t shown = std::min(g.items.size(), kRowsShown);
            if (static_cast<size_t>(g.count) > shown) surface->AddChild(Theme::Caption(id + ".more", TrF("{0} of {1} shown", shown, g.count)));
            waitingBody_->AddChild(surface);
        }
        if (!none.empty()) waitingBody_->AddChild(Theme::Caption("uaW.none", TrF("Nothing waits: {0}", none)));
        waitingBody_->AddChild(Theme::Caption("uaW.hint", Tr("Open shows the portal's page in your browser: you decide there. This list is asked for every five minutes.")));
    }
    waitingBody_->InvalidateLayout();
    pageHost_->InvalidateLayout();
    pageHost_->RequestRedraw();
}

void AdminWindow::RefreshWaitingBanner() {
    const bool signedIn = !portal_.token.empty();
    const int yours = waiting_ ? waiting_->Yours() : 0;
    std::string title, text;
    bool warns = false, signIn = false;
    if (signedIn && yours > 0) {
        warns = true;
        title = TrF("Waiting for you: {0}", yours);
        int days = 0;
        for (const WaitingGroup& g : waiting_->groups) {
            if (!g.yours || g.count == 0) continue;
            text += (text.empty() ? "" : "  ·  ") + GroupLabel(g) + ": " + std::to_string(g.count);
            days = std::max(days, DaysWaiting(g.oldest, DaysAgoIso(0)));
        }
        if (days > 0) text += "  ·  " + TrF("the longest: {0}", WaitedText(days));
    } else if (signedIn && waiting_ && !waiting_->notices.empty()) {
        warns = true;
        title = NoticeText(waiting_->notices.front());
    } else if (signedIn && !waiting_ && !waitingError_.empty()) {
        warns = true;
        title = Tr("The portal could not say what waits");
        if (waitingError_ != title) text = waitingError_;
    } else if (!signedIn && !waitingError_.empty()) {
        warns = signIn = true;
        title = waitingError_;
        text = Tr("Use your operator account at the UltraStore portal. This program then warns when something waits for you there.");
    } else if (!signedIn && portal_.offer) {
        signIn = true;
        title = Tr("This program can warn you when ads, apps or products wait");
        text = Tr("Use your operator account at the UltraStore portal. This program then warns when something waits for you there.");
    }
    waitingBannerTitle_->SetText(title);
    waitingBannerText_->SetText(text);
    waitingBannerText_->SetVisible(!text.empty());
    Theme::Fill(waitingBanner_, warns ? WarningSoft : Theme::PanelSoft);
    Theme::Frame(waitingBanner_, 1.0f, warns ? Theme::Warning : Theme::Border, Theme::kSurfaceRadius);
    waitingBannerHide_->SetVisible(signIn && !warns);
    waitingBannerGo_->SetText(signIn ? Tr("Sign in") : Tr("Show"));
    waitingBannerGo_->onClick = [this, signIn]() {
        if (signIn) SignInAtPortal();
        else EnsureDraftSaved([this]() { ShowPage(kWaiting); });
    };
    waitingBanner_->SetVisible(!title.empty() && currentPage_ != kWaiting);   // its page says it all itself
}

// ===========================================================================
// Told on the desktop
// ===========================================================================
void AdminWindow::PresentWaiting() {
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
    EnsureDraftSaved([this]() { ShowPage(kWaiting); });
}

void AdminWindow::TellOnDesktop(const std::vector<WaitingItem>& fresh) {
#ifdef ULTRASTOREADMIN_HAVE_ULTRAMESSAGE
    if (busFailed_) return;
    if (endpoint_ == 0 || !UltraMsg_IsConnected(static_cast<UltraMsgHandle>(endpoint_))) {
        endpoint_ = 0;
        UltraMsgConnectOptions options;
        options.appId = kAppId;
        options.displayName = "UltraStoreAdmin";
        options.deliverOnUIThread = false;   // its one subscription runs on the bus thread
        UltraMsgResult error;
        const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
        if (handle == UltraMsgInvalidHandle) { busFailed_ = true; return; }   // no bus in this session: the banner has to do
        endpoint_ = static_cast<uint64_t>(handle);
        UltraMsgSubscribeOptions subscribe;
        subscribe.onWorkerThread = true;
        auto link = portalLink_;
        auto posted = postedNotifications_;
        UltraMsg_Subscribe(handle, UltraMsgTopics::SystemNotificationAction, [this, link, posted](const UltraMsgMessage& m) {
            const JSONValue* id = m.body.Find("notificationId");
            if (!id || !id->IsString()) return;
            std::lock_guard<std::mutex> lock(link->mutex);
            if (!link->app || !posted->count(id->GetString())) return;
            link->app->PostToUIThread([this, link]() {
                {
                    std::lock_guard<std::mutex> open(link->mutex);
                    if (!link->app) return;
                }
                PresentWaiting();
            });
        }, subscribe);
    }
    UltraMessage::SystemNotification n;
    n.appId = kAppId;
    n.appName = "UltraStoreAdmin";
    n.category = "x-ultraos.store-waiting";
    n.summary = TrF("Waiting for you: {0}", waiting_ ? waiting_->Yours() : static_cast<int>(fresh.size()));   // the new ones by name below
    for (size_t i = 0; i < std::min<size_t>(fresh.size(), 3); ++i)
        n.body += (i ? "\n" : "") + fresh[i].title + (fresh[i].by.empty() ? "" : " - " + fresh[i].by);
    n.icon = NormalizePath(GetResourcesDir() + "media/appicon/UltraStoreAdmin.png");
    n.actions = {{"default", Tr("Show")}};
    JSONValue body = UltraMessage::MakeSystemNotification(n);
    body.Set("desktopEntry", "UltraStoreAdmin");
    std::string messageId;
    if (!UltraMsg_Post(static_cast<UltraMsgHandle>(endpoint_), UltraMsgTopics::SystemNotification, body, {}, &messageId)) {
        UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
        endpoint_ = 0;
        return;
    }
    std::lock_guard<std::mutex> lock(portalLink_->mutex);
    postedNotifications_->insert(messageId);
#else
    (void)fresh;
#endif
}

} // namespace UltraStoreAdmin::Ui
