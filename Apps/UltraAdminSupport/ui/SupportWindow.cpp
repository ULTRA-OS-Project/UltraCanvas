// Apps/UltraAdminSupport/ui/SupportWindow.cpp
// The frame: the bar with the search, the parts at the left, the session,
// and what is told on the desktop.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "../../UltraAdminShared/ui/AdminSignIn.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifndef ULTRAADMINSUPPORT_VERSION
#error "ULTRAADMINSUPPORT_VERSION is set by Apps/UltraAdminSupport/CMakeLists.txt from Docs/UltraAdminSupport/CHANGELOG.md"
#endif

using namespace UltraCanvas;
using UltraFeedback::AdminClient;
using UltraFeedback::AdminListing;
using UltraFeedback::AdminSettings;
using UltraFeedback::ItemPage;
using UltraFeedback::Product;

namespace UltraAdminSupport {

namespace {
constexpr unsigned kTickMs = 60000;       // what waits follows the portal once a minute
constexpr float kSidebarWidth = 204.0f;
constexpr float kListWidth = 350.0f;
constexpr float kAboutWidth = 300.0f;
constexpr float kDetailWidth = 380.0f;     // at least, before the two columns beside it give way
// The identity the desktop knows this application's notifications by.
const char* const kAppId = "org.ultraos.ultraadminsupport";
} // namespace

SupportWindow::SupportWindow(UltraCanvasApplication& app, AdminSettings settings)
    : app_(app), settings_(std::move(settings)),
      notices_(app, {kAppId, "UltraAdminSupport", "UltraAdminSupport", "x-ultraos.support"},
               [this](const std::string&) {
                   if (!window_) return;
                   if (window_->IsMinimized()) window_->Restore();
                   window_->RaiseAndFocus();
                   ShowView(View::Waiting);
               }),
      async_(app) {
    everything_.sort = "new";
}

SupportWindow::~SupportWindow() {
    if (timer_) app_.StopTimer(timer_);
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// Building
// ===========================================================================
bool SupportWindow::Create() {
    products_ = UltraFeedback::BuiltInProducts();

    WindowConfig config;
    config.title = "UltraAdminSupport " ULTRAADMINSUPPORT_VERSION;
    config.width = 1380;
    config.height = 860;
    config.minWidth = 1120;
    config.minHeight = 600;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("suNotice", "", Ui::SizeBody());
    SetNotice("");
    window->AddChild(notice_);

    auto body = CreateContainer("suBody", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    side_ = BuildSidebar();
    body->AddChild(side_);

    listSide_ = CreateContainer("suListSide", 0, 0, kListWidth, 0);
    listSide_->layout.SetFlexColumn().SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    listSide_->layoutItem.SetFlexGrow(0).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(kListWidth));
    listHead_ = Ui::MakeColumn("suListHead", 6);
    listHead_->SetVisible(false);
    listSide_->AddChild(listHead_);
    listInfo_ = Ui::MakeWrapped("suListInfo", "", Ui::SizeSmall(), LabelVariant::Muted);
    listSide_->AddChild(listInfo_);
    list_ = Ui::MakeScrollColumn("suList");
    listSide_->AddChild(list_);
    body->AddChild(listSide_);

    detailPane_ = Ui::MakeScrollColumn("suDetail", Ui::kGap);
    detailPane_->layoutItem.SetFlexGrow(1).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(kDetailWidth));
    body->AddChild(detailPane_);
    aboutPane_ = Ui::MakeScrollColumn("suAbout", Ui::kGap);
    aboutPane_->layoutItem.SetFlexGrow(0).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(kAboutWidth));
    aboutPane_->SetVisible(false);
    body->AddChild(aboutPane_);
    page_ = Ui::MakeScrollColumn("suPage", Ui::kGap);
    page_->SetVisible(false);
    body->AddChild(page_);
    window->AddChild(body);

    window->onWindowClosing = [this]() {
        // A dialog has its say first: a letter that was not printed, a refund under way.
        if (UltraCanvasWindowBase* dialog = app_.GetCurrentModalWindow()) {
            dialog->RaiseAndFocus();
            return false;
        }
        app_.RequestExit();
        return true;
    };
    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { RefreshWaiting(); });
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { app_.PostToUIThread([this]() {
        waitingShown_.clear();   // drawn anew: a theme gives the entries its own sizes
        Refresh();
    }); });

    UpdateAccount();
    UpdateNav();
    if (SignedIn()) Connect();
    else app_.PostToUIThread([this]() { OpenSignIn(); });
    return true;
}

void SupportWindow::Show() {
    if (window_) window_->Show();
}

Container SupportWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("suTop", Ui::kControlHeight + 6);
    auto title = Ui::MakeLine("suTitle", "UltraAdminSupport", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    title->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = title->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(kSidebarWidth);
    title->boxConstraints = limits;
    title->layoutItem.SetFlexShrink(0);
    bar->AddChild(title);

    search_ = CreateTextInput("suSearch", 0, 0, 0, Ui::kControlHeight);
    search_->SetPlaceholder(Tr("An order, an email address, a receipt's or a conversation's number - exactly as it is"));
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    search_->onEnterPressed = [this](const std::string& text) {
        Search(Trimmed(text));
        return true;
    };
    bar->AddChild(search_);

    auto refresh = Ui::MakePill("suRefresh", Tr("Refresh"), 90);
    refresh->onClick = [this]() { Refresh(); };
    bar->AddChild(refresh);

    // No settings window here: the program's own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("suTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("suAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() {
        if (SignedIn()) SignOut();
        else OpenSignIn();
    };
    bar->AddChild(account_);
    return bar;
}

Container SupportWindow::BuildSidebar() {
    auto side = Ui::MakeScrollColumn("suSide", 4);   // an admin has more parts than a low window has room for
    side->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(kSidebarWidth));
    return side;
}

// `inside`: one of the lists of the part over it.
void SupportWindow::AddNav(View view, const std::string& text, const std::string& desk, bool inside) {
    const std::string id = "suNav" + std::to_string(static_cast<int>(view)) + desk;
    auto button = CreateButton(id, 0, 0, 0, Ui::kControlHeight + (inside ? 0 : 4), text);
    button->layoutItem.SetFlexShrink(0);
    button->SetTextAlign(TextAlignment::Left);
    button->SetTooltip(text);   // a long name in a long language is cut off at the side's width
    button->SetFollowTheme(true);
    button->SetThemeVariant(view == view_ && desk == desk_ ? ButtonVariant::Selected : ButtonVariant::Ghost);
    button->onClick = [this, view, desk]() { app_.PostToUIThread([this, view, desk]() { ShowView(view, desk); }); };
    navs_.push_back({view, desk, button});
    if (!inside) {
        side_->AddChild(button);
        return;
    }
    auto row = Ui::MakeRow(id + "Row", Ui::kControlHeight);
    auto before = CreateContainer(id + "Before", 0, 0, 10, 0);
    before->layoutItem.SetFlexShrink(0);
    row->AddChild(before);
    button->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(0);   // no wider than the side, whatever its name
    button->boxConstraints = limits;
    row->AddChild(button);
    side_->AddChild(row);
}

// The parts of the desk; the one that is worked in stands unfolded, with its
// lists under it. What waits is counted at the list and at its part.
void SupportWindow::AddDeskNavs(const std::map<std::string, int>& waiting) {
    static const std::map<std::string, std::string> waitsAs = {{"ad", "ads"}, {"release", "apps"}, {"product", "products"}, {"publisher", "publishers"},
                                                               {"affiliate", "affiliates"}, {"verify", "verify"}};
    const auto count = [&waiting](const DeskKind& kind) {
        const auto as = waitsAs.find(kind.kind);
        const auto at = as == waitsAs.end() ? waiting.end() : waiting.find(as->second);
        return at == waiting.end() ? 0 : at->second;
    };
    const auto counted = [](const std::string& text, int n) { return n > 0 ? TrF("{0} ({1})", text, n) : text; };
    const std::pair<const char*, std::string> parts[] = {{"store", Tr("Store")}, {"programmes", Tr("Ads and affiliates")}, {"money", Tr("Money")},
                                                         {"verify", Tr("Verification")}, {"audit", Tr("Audit log")}};
    navArea_ = view_ == View::Desk ? AreaOf(desk_) : std::string();
    for (const auto& part : parts) {
        std::vector<const DeskKind*> lists;
        int all = 0;
        const DeskKind* first = nullptr;   // where something waits, else the first
        for (const DeskKind& kind : kinds_) {
            if (kind.area != part.first || !kind.lists) continue;
            lists.push_back(&kind);
            if (!first || (count(*first) == 0 && count(kind) > 0)) first = &kind;
            all += count(kind);
        }
        if (!first) continue;
        if (lists.size() == 1) {
            AddNav(View::Desk, counted(part.second, all), first->kind);
            continue;
        }
        const bool unfolded = navArea_ == part.first;
        auto button = CreateButton("suNavPart" + std::string(part.first), 0, 0, 0, Ui::kControlHeight + 4, counted(part.second, all));
        button->layoutItem.SetFlexShrink(0);
        button->SetTextAlign(TextAlignment::Left);
        button->SetFollowTheme(true);
        button->SetThemeVariant(ButtonVariant::Ghost);
        button->onClick = [this, kind = first->kind, unfolded]() {
            if (!unfolded) app_.PostToUIThread([this, kind]() { ShowView(View::Desk, kind); });
        };
        side_->AddChild(button);
        navParts_.push_back(button);
        if (!unfolded) continue;
        for (const DeskKind* kind : lists) AddNav(View::Desk, counted(DeskText(kind->name), count(*kind)), kind->kind, true);
    }
}

// ===========================================================================
// Showing
// ===========================================================================
void SupportWindow::SetNotice(const std::string& text) {
    // The line keeps its place when it says nothing: what is clicked next does not move.
    notice_->SetText(text.empty() ? "\xC2\xA0" : text);
}

void SupportWindow::UpdateAccount() {
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your operator account"));
        return;
    }
    account_->SetText(me_.name.empty() ? Tr("Sign out") : TrF("{0} · sign out", me_.name));
    account_->SetTooltip(me_.roles.empty() ? Tr("Signed in")
                                           : TrF("Signed in as {0}, {1}. Click to sign out: the session ends everywhere.", me_.name, RolesText(me_.roles)));
}

// The parts the roles open, with what waits in them.
void SupportWindow::UpdateNav() {
    const int place = side_->GetVerticalScrollPosition();
    // The keyboard stays on the entry it was on.
    std::optional<std::pair<View, std::string>> focused;
    for (const Nav& nav : navs_)
        if (nav.button->IsFocused()) focused.emplace(nav.view, nav.desk);
    for (const auto& part : navParts_)   // one that unfolds: on to what it opened
        if (part->IsFocused()) focused.emplace(view_, desk_);
    navParts_.clear();
    side_->ClearChildren();
    navs_.clear();
    if (!SignedIn() || me_.id.empty()) return;
    std::map<std::string, int> counts;   // of what this operator decides
    int all = 0;
    for (const WaitingGroup& group : waiting_.groups) {
        if (!group.yours) continue;
        counts[group.kind] = group.count;
        all += group.count;
    }
    auto counted = [&counts](const std::string& text, const char* kind) {
        const auto at = counts.find(kind);
        return at == counts.end() || at->second == 0 ? text : TrF("{0} ({1})", text, at->second);
    };
    auto heading = [this](const std::string& id, const std::string& text) {
        auto head = Ui::MakeWrapped(id, text, Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold);
        head->SetPadding(8, 0, 0, 0);   // it belongs to what is under it
        side_->AddChild(head);
    };
    AddNav(View::Waiting, all > 0 ? TrF("{0} ({1})", Tr("Waiting"), all) : Tr("Waiting"));
    if (me_.Opens("feedback")) {
        AddNav(View::Mine, Tr("Assigned to me"));
        heading("suTalkHead", Tr("Conversations"));
        AddNav(View::New, new_ > 0 ? TrF("{0} ({1})", TrC("conversations nobody has looked at", "New"), new_) : TrC("conversations nobody has looked at", "New"));
        AddNav(View::Help, counted(UltraFeedback::KindPlural(UltraFeedback::kHelp), "help"));
        AddNav(View::Errors, UltraFeedback::KindPlural("error"));
        AddNav(View::Wishes, Tr("Wishes and proposals"));
        AddNav(View::Inquiries, UltraFeedback::KindPlural("inquiry"));
        AddNav(View::Everything, Tr("Everything"));
    }
    if (me_.Opens("reports") || me_.Opens("people") || me_.Opens("orders") || !kinds_.empty()) heading("suAreaHead", Tr("Look up and decide"));
    if (me_.Opens("reports")) AddNav(View::Reports, counted(Tr("Reports"), "reports"));
    if (me_.Opens("people")) AddNav(View::People, counted(Tr("People"), "factors"));
    if (me_.Opens("orders")) AddNav(View::Orders, counted(Tr("Orders"), "refunds"));
    AddDeskNavs(counts);
    if (me_.Opens("feedback")) {
        heading("suServiceHead", Tr("The feedback service"));
        AddNav(View::Replies, Tr("Standard replies"));
        AddNav(View::Products, Tr("Apps and libraries"));
        AddNav(View::Numbers, Tr("Numbers"));
    }
    side_->AddStretchSpacer(1);
    auto portal = CreateButton("suPortal", 0, 0, 0, Ui::kControlHeight + 4, Tr("Operator pages..."));
    portal->SetTextAlign(TextAlignment::Left);
    portal->layoutItem.SetFlexShrink(0);
    portal->SetFollowTheme(true);
    portal->SetThemeVariant(ButtonVariant::Ghost);
    portal->SetTooltip(Tr("The store's own pages for the team, in the browser: who has which role, the news, the figures"));
    portal->onClick = [this]() { OpenURL(waiting_.url.empty() ? settings_.signInUrl : waiting_.url); };
    side_->AddChild(portal);
    if (place > 0) side_->ScrollToVertical(place);
    if (focused)
        for (const Nav& nav : navs_)
            if (nav.view == focused->first && nav.desk == focused->second) window_->SetFocusedElement(nav.button.get());
}

// ===========================================================================
// The session
// ===========================================================================
void SupportWindow::Failed(const Error& error) {
    SetNotice(error.message);
    if (error.status == 401 && SignedIn()) {
        // The session is over (an operator's lasts some hours), or a role
        // was taken away: sign in again.
        settings_.token.clear();
        afterSignIn_ = open_;
        UpdateAccount();
        app_.PostToUIThread([this]() { OpenSignIn(); });
    }
}

void SupportWindow::OpenSignIn() {
    SignInFor here;
    here.application = "UltraAdminSupport";
    here.intro = Tr("Sign in with your operator account at the store. The roles it has there decide which parts open here and what you may do in them.");
    SignIn(window_.get(), async_, here, settings_, [this](const AdminSettings& signedIn) {
        settings_ = signedIn;
        settings_.url = Portal::FeedbackUrl(settings_.signInUrl);
        settings_.Save(AdminSettings::DefaultPath("UltraAdminSupport"));
        Forget();
        SetNotice("");
        Connect();
    });
}

void SupportWindow::Forget() {
    me_ = Operator{};
    waiting_ = Waiting{};
    told_.clear();
    toldKnown_ = false;
    factors_.clear();
    found_.clear();
    everything_ = UltraFeedback::Listing{};
    everything_.sort = "new";
    new_ = 0;
    replies_.clear();
    mailboxes_.clear();
    mailbox_.clear();
    kinds_.clear();
    desk_.clear();
    deskList_ = DeskList{};
    deskHead_.clear();
    deskFilter_.clear();
    deskWords_.clear();
    trail_.clear();
    pages_ = 1;
    ++listTurn_;
    ++openTurn_;
    listHead_->ClearChildren();
    listHead_->SetVisible(false);
    filter_.reset();
    ClearList("");
    ShowNothing("");
    open_ = Opened{};
    page_->ClearChildren();
    page_->SetVisible(false);
    listSide_->SetVisible(true);
    detailPane_->SetVisible(true);
    view_ = View::Waiting;
    search_->SetText("");
    UpdateAccount();
    UpdateNav();
}

// The session is ended at the portal, so the token is good on no machine
// afterwards, and forgotten here at once whatever the portal answers: a
// portal that cannot be reached does not keep the window signed in.
void SupportWindow::SignOut() {
    async_.Run([signInUrl = settings_.signInUrl, token = settings_.token]() { return AdminClient::SignOut(signInUrl, token); },
               [this](const Result<bool>& ended) {
                   if (SignedIn()) return;   // signed in again in the meantime: that notice is not this one's to replace
                   if (!ended)
                       SetNotice(TrF("Signed out on this machine. The session could not be ended at the sign-in service ({0}); "
                                     "it ends there with its hours.", ended.error.message));
                   else if (ended.Value())
                       SetNotice(Tr("Signed out. The session is ended at the sign-in service too."));
               });
    settings_.token.clear();
    settings_.Save(AdminSettings::DefaultPath("UltraAdminSupport"));
    Forget();
    drafts_.Forget();
    afterSignIn_ = Opened{};
    SetNotice(Tr("Signed out on this machine."));
}

void SupportWindow::ReadMe(std::function<void()> then) {
    async_.Run([store = Store()]() {
                   Result<Operator> me = store.Me();
                   return std::make_pair(me, me ? store.DeskKinds() : Result<std::vector<DeskKind>>::Fail(me.error));
               },
               [this, token = settings_.token, then = std::move(then)](const std::pair<Result<Operator>, Result<std::vector<DeskKind>>>& got) {
                   const Result<Operator>& me = got.first;
                   if (token != settings_.token) return;   // somebody else's answer by now
                   if (!me) {
                       Failed(me.error);
                       return;
                   }
                   me_ = me.Value();
                   if (got.second) kinds_ = got.second.Value();
                   UpdateAccount();
                   UpdateNav();
                   if (then) then();
               });
}

void SupportWindow::WithFactor(std::function<void()> then) {
    if (me_.twoFactor) then();
    else ReadMe(std::move(then));
}

void SupportWindow::Connect() {
    ReadMe([this]() {
        // After a session that was over the same person goes on where they were; to another one nothing of it is shown.
        drafts_.Of(me_.id);
        const Opened before = std::exchange(afterSignIn_, Opened{});
        if (me_.Opens("feedback")) {
            LoadReplies();
            LoadMailboxes();
        }
        ShowView(view_, desk_);
        if (!me_.twoFactor && !me_.twoFactorDue.empty())
            SetNotice(TrF("Every operator needs two-factor sign-in. Set it up on your account's page in the browser until {0}: after that day your roles are closed.",
                          DayText(me_.twoFactorDue)));
        if (before.kind != Opened::Kind::Nothing && before.kind != Opened::Kind::Elsewhere) Open(before, true);
    });
    async_.Run([talk = Talk()]() { return talk.Products(); },
               [this, token = settings_.token](const Result<std::vector<Product>>& products) {
                   if (token != settings_.token || !products || products.Value().empty()) return;
                   products_ = products.Value();
                   if (view_ == View::Everything) FillFilter();
               });
}

// Where mail comes in and becomes a conversation: what the questions can be narrowed to.
void SupportWindow::LoadMailboxes() {
    async_.Run([talk = Talk()]() { return talk.Mailboxes(); },
               [this, token = settings_.token](const Result<std::vector<UltraFeedback::Mailbox>>& mailboxes) {
                   if (token != settings_.token || !mailboxes) return;
                   mailboxes_ = mailboxes.Value();
                   if (view_ == View::Help) FillFilter();
               });
}

void SupportWindow::Refresh() {
    if (!SignedIn()) return;
    SetNotice("");
    ReadMe(nullptr);
    RefreshWaiting();
    if (view_ != View::Waiting) Reload();
    if (open_.kind != Opened::Kind::Nothing) Open(open_, true);
}

void SupportWindow::RefreshWaiting() {
    if (!SignedIn()) return;
    if (me_.Opens("feedback")) {
        AdminListing asked;
        asked.help = true;
        asked.listing.status = "new";
        asked.listing.limit = 1;
        async_.Run([talk = Talk(), asked]() { return talk.Items(asked); },
                   [this, token = settings_.token](const Result<ItemPage>& page) {
                       if (token != settings_.token || !page || std::exchange(new_, page.Value().total) == page.Value().total) return;
                       UpdateNav();
                   });
    }
    async_.Run([store = Store()]() { return store.GetWaiting(); },
               [this, token = settings_.token](const Result<Waiting>& waiting) {
                   if (token != settings_.token) return;   // somebody else's list by now
                   if (!waiting) {
                       // Asked for by the clock: a machine that was asleep says nothing about it.
                       if (waiting.error.status == 401) Failed(waiting.error);
                       return;
                   }
                   waiting_ = waiting.Value();
                   UpdateNav();
                   if (view_ == View::Waiting) ShowWaiting();
                   NotifyNew(waiting_);
               });
}

// What waits is compared with what was told before; only what this operator
// decides is told.
void SupportWindow::NotifyNew(const Waiting& waiting) {
    std::set<std::string> now;
    std::vector<std::string> titles;
    for (const WaitingGroup& group : waiting.groups) {
        if (!group.yours) continue;
        for (const WaitingEntry& entry : group.entries) {
            now.insert(entry.id);
            if (toldKnown_ && !told_.count(entry.id)) titles.push_back(TrF("{0}: {1}", WaitingKindText(group), entry.title));
        }
    }
    told_ = std::move(now);
    if (toldKnown_ && !titles.empty() && !window_->IsWindowFocused()) {
        std::string body;
        for (size_t i = 0; i < titles.size() && i < 3; ++i) body += (i ? "\n" : "") + titles[i];
        const long long count = static_cast<long long>(titles.size());
        notices_.Post("waiting", TrN("{n} new entry waits for you", "{n} new entries wait for you", count), body, EncodeNotificationQuery({{"view", "waiting"}}));
    }
    toldKnown_ = true;
}

void SupportWindow::Search(const std::string& text) {
    if (!SignedIn()) {
        OpenSignIn();
        return;
    }
    if (text.empty()) return;
    found_ = text;
    ShowView(View::Found);
}

} // namespace UltraAdminSupport
