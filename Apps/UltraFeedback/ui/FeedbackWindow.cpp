// Apps/UltraFeedback/ui/FeedbackWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "FeedbackWindow.h"

#include "FeedbackFiles.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasNotificationActivation.h"

#include <cstdlib>
#include <ctime>

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifndef ULTRAFEEDBACK_VERSION
#error "ULTRAFEEDBACK_VERSION is set by Apps/UltraFeedback/CMakeLists.txt from Docs/UltraFeedback/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraFeedback {

namespace {
// The identity the desktop knows this application's notifications by.
const char* const kAppId = "org.ultraos.ultrafeedback";

constexpr unsigned kTickMs = 5000;        // how often the shared session is looked at again
constexpr int kTicksPerUnread = 12;       // the unread count follows the service once a minute
constexpr int kTicksPerRenewal = 2;       // an access token that ran out is asked for again every ten seconds
constexpr float kSidebarWidth = 190.0f;
constexpr float kListWidth = 400.0f;

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// "Feature wish · UltraMail · 12 votes · 3 comments"
std::string CardLine(const std::vector<Product>& products, const Item& item) {
    std::string line = KindLabel(item.kind);
    const std::string product = ProductText(products, item);
    if (!product.empty()) line += "  ·  " + product;
    if (!item.isPrivate) line += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);
    if (item.comments > 0) line += "  ·  " + TrN("{n} comment", "{n} comments", item.comments);
    return line;
}

std::shared_ptr<UltraCanvasButton> MakeNav(const std::string& id, const std::string& text) {
    auto button = CreateButton(id, 0, 0, 0, Ui::kControlHeight + 4, text);
    button->layoutItem.SetFlexShrink(0);
    button->SetThemeVariant(ButtonVariant::Ghost);
    button->SetFollowTheme(true);
    return button;
}

std::shared_ptr<UltraCanvasDropdown> MakeFilter(const std::string& id) {
    auto filter = CreateDropdown(id, 0, 0, 0, Ui::kControlHeight);
    filter->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    return filter;
}

std::string ValueOf(const std::shared_ptr<UltraCanvasDropdown>& filter) {
    const DropdownItem* item = filter ? filter->GetSelectedItem() : nullptr;
    return item ? item->value : std::string();
}
} // namespace

FeedbackWindow::FeedbackWindow(UltraCanvasApplication& app, std::string serviceUrl)
    : app_(app), client_(std::move(serviceUrl)),
      notices_(app, {kAppId, "UltraFeedback", "UltraFeedback", "x-ultraos.feedback"},
               [this](const std::string& item) { PresentItem(std::atoll(item.c_str())); }),
      async_(app) {}

FeedbackWindow::~FeedbackWindow() {
    if (timer_) app_.StopTimer(timer_);
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// Building
// ===========================================================================
bool FeedbackWindow::Create() {
    // The form's list: what the service last sent, or what this build was made with.
    products_ = CachedProducts();
    if (products_.empty()) products_ = BuiltInProducts();
    session_ = UltraAccount::Session::Load();

    WindowConfig config;
    config.title = "UltraFeedback " ULTRAFEEDBACK_VERSION;
    config.width = 1180;
    config.height = 760;
    config.minWidth = 860;
    config.minHeight = 520;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());

    notice_ = Ui::MakeWrapped("fbNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);

    auto body = CreateContainer("fbBody", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    body->AddChild(BuildSidebar());
    boardPane_ = BuildBoardPane();
    body->AddChild(boardPane_);
    roadmapPane_ = BuildRoadmapPane();
    roadmapPane_->SetVisible(false);
    body->AddChild(roadmapPane_);
    window->AddChild(body);

    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    // Signing in happens in UltraAccount's window: coming back from it, this
    // one reads the session the two share.
    window->onWindowFocus = [this]() { FollowSession(); };
    // A click on a notification after the broker's host has gone (Windows,
    // the Action Center) comes here; elsewhere this does nothing.
    RegisterNotificationActivator(kAppId, [this](const NotificationActivation& click) {
        const auto fields = DecodeNotificationQuery(click.launch);
        const auto item = fields.find("item");
        PresentItem(item == fields.end() ? 0 : std::atoll(item->second.c_str()));
    });

    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { Tick(); });
    // The lists and the item are built with the theme's sizes and a few of
    // its colours (a card's title, the team's answers): built again when the
    // desktop changes its look.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        app_.PostToUIThread([this]() {
            Reload();
            if (selected_ > 0) SelectItem(selected_);
        });
    });

    UpdateAccount();
    ShowView(View::Board);

    // The picker's list as the service has it now: a new app is on it
    // without a new build of this one.
    async_.Run([client = client_]() { return client.Products(); },
               [this](const Result<std::vector<Product>>& fresh) {
                   if (!fresh || fresh.Value().empty()) return;
                   products_ = fresh.Value();
                   SaveProductCache(products_);
                   FillProductFilter();
               });
    if (SignedIn() && !session_.Fresh(std::time(nullptr))) {
        RenewSession();   // an access token lasts an hour: the next one first, then FollowSession asks
    } else if (SignedIn()) {
        async_.Run([client = client_, token = session_.token]() { return client.Me(token); },
                   [this](const Result<Person>& me) { GotPerson(me); });
        RefreshUnread();
    }
    return true;
}

void FeedbackWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> FeedbackWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("fbTop", Ui::kControlHeight + 6);
    auto title = Ui::MakeLine("fbTitle", "UltraFeedback", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    title->SetElementSize(Size2Df(kSidebarWidth, Ui::kControlHeight + 6));
    title->layoutItem.SetFlexShrink(0);
    bar->AddChild(title);

    search_ = CreateTextInput("fbSearch", 0, 0, 0, Ui::kControlHeight);
    search_->SetPlaceholder(Tr("Search the board"));
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    search_->onEnterPressed = [this](const std::string& text) {
        listing_.query = Trimmed(text);
        if (view_ != View::Board) ShowView(View::Board);
        else Reload();
        return true;
    };
    search_->onCleared = [this]() {
        listing_.query.clear();
        if (view_ == View::Board) Reload();
    };
    bar->AddChild(search_);

    auto add = Ui::MakePill("fbNew", Tr("New feedback"), 130, ButtonVariant::Primary);
    add->SetTooltip(Tr("Report an error, wish for a feature, propose an app or a service, or ask about programming work"));
    add->onClick = [this]() { OpenForm(NewItemPreset{}); };
    bar->AddChild(add);

    auto help = Ui::MakePill("fbHelp", Tr("Get help"), 90);
    help->SetTooltip(Tr("Ask the team something about your account, a purchase or your storage: only you and the team read it"));
    help->onClick = [this]() {
        NewItemPreset preset;
        preset.kind = kHelp;
        OpenForm(preset);
    };
    bar->AddChild(help);

    // UltraFeedback has no settings window: its own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("fbTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("fbAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() { OpenAccount(); };
    bar->AddChild(account_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> FeedbackWindow::BuildSidebar() {
    auto side = CreateContainer("fbSide", 0, 0, kSidebarWidth, 0);
    side->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    side->layoutItem.SetFlexShrink(0);
    navBoard_ = MakeNav("fbNavBoard", Tr("Board"));
    navBoard_->onClick = [this]() { ShowView(View::Board); };
    navRoadmap_ = MakeNav("fbNavRoadmap", Tr("Roadmap"));
    navRoadmap_->onClick = [this]() { ShowView(View::Roadmap); };
    navMine_ = MakeNav("fbNavMine", Tr("My items"));
    navMine_->onClick = [this]() { ShowView(View::Mine); };
    // Its own entry: the list of what you follow, where the item's button says the state
    // ("Following" - you follow it). One word in English, two in most languages.
    navFollowing_ = MakeNav("fbNavFollowing", TrC("list", "Following"));
    navFollowing_->onClick = [this]() { ShowView(View::Following); };
    for (const auto& nav : {navBoard_, navRoadmap_, navMine_, navFollowing_}) side->AddChild(nav);
    side->AddStretchSpacer(1);
    mail_ = UltraCanvasCheckbox::CreateCheckbox("fbMail", 0, 0, 0, Ui::kControlHeight, Tr("Email me answers"), true);
    mail_->SetTooltip(Tr("The team's answers also go to your UltraAccount's email address"));
    mail_->SetVisible(false);
    mail_->onStateChanged = [this](CheckedState, CheckedState now) { SetMail(now == CheckedState::Checked); };
    side->AddChild(mail_);
    side->AddChild(Ui::MakeWrapped("fbSideHint", Tr("Everyone reads the board. Voting, commenting and sending feedback take an UltraAccount."),
                                   Ui::SizeSmall(), LabelVariant::Faint));
    return side;
}

std::shared_ptr<UltraCanvasContainer> FeedbackWindow::BuildBoardPane() {
    auto pane = CreateContainer("fbBoard", 0, 0, 0, 0);
    pane->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto left = CreateContainer("fbListSide", 0, 0, kListWidth, 0);
    left->layout.SetFlexColumn().SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    left->layoutItem.SetFlexShrink(0);

    // ----- the filters: kind and product, then status and order -----
    filters_ = Ui::MakeColumn("fbFilters", 6);
    kindFilter_ = MakeFilter("fbKind");
    kindFilter_->AddItem(Tr("Every kind"), "");
    for (const std::string& kind : Kinds())
        if (kind != "inquiry") kindFilter_->AddItem(KindPlural(kind), kind);   // an inquiry is never on the board
    kindFilter_->SetSelectedIndex(0, false);
    productFilter_ = MakeFilter("fbProduct");
    statusFilter_ = MakeFilter("fbStatus");
    statusFilter_->AddItem(Tr("Every status"), "");
    statusFilter_->AddItem(TrC("feedback items", "Open"), "open");
    for (const std::string& status : BoardStatuses()) statusFilter_->AddItem(StatusLabel(status), status);
    statusFilter_->SetSelectedIndex(0, false);
    sortFilter_ = MakeFilter("fbSort");
    sortFilter_->AddItem(Tr("Most votes first"), "top");
    sortFilter_->AddItem(Tr("Newest first"), "new");
    sortFilter_->AddItem(Tr("Latest activity first"), "active");
    sortFilter_->SetSelectedIndex(0, false);
    FillProductFilter();
    auto reload = [this](int, const DropdownItem&) {
        listing_.kind = ValueOf(kindFilter_);
        listing_.product = ValueOf(productFilter_);
        listing_.status = ValueOf(statusFilter_);
        listing_.sort = ValueOf(sortFilter_);
        Reload();
    };
    for (const auto& filter : {kindFilter_, productFilter_, statusFilter_, sortFilter_}) filter->onSelectionChanged = reload;
    auto first = Ui::MakeRow("fbFilterRow1");
    first->AddChild(kindFilter_);
    first->AddChild(productFilter_);
    auto second = Ui::MakeRow("fbFilterRow2");
    second->AddChild(statusFilter_);
    second->AddChild(sortFilter_);
    filters_->AddChild(first);
    filters_->AddChild(second);
    left->AddChild(filters_);

    listInfo_ = Ui::MakeWrapped("fbListInfo", "", Ui::SizeSmall(), LabelVariant::Muted);
    left->AddChild(listInfo_);
    list_ = Ui::MakeScrollColumn("fbList");
    left->AddChild(list_);
    pane->AddChild(left);

    detailPane_ = Ui::MakeScrollColumn("fbDetail", Ui::kGap);
    pane->AddChild(detailPane_);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> FeedbackWindow::BuildRoadmapPane() {
    auto pane = CreateContainer("fbRoadmap", 0, 0, 0, 0);
    pane->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    const std::string statuses[3] = {"planned", "in_progress", "shipped"};
    for (int i = 0; i < 3; ++i) {
        auto column = CreateContainer("fbRoad" + std::to_string(i), 0, 0, 0, 0);
        column->layout.SetFlexColumn().SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        column->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        column->AddChild(Ui::MakeWrapped("fbRoadHead" + std::to_string(i), StatusLabel(statuses[i]), Ui::SizeBody(),
                                      LabelVariant::Heading, FontWeight::Bold));
        roadmapColumns_[i] = Ui::MakeScrollColumn("fbRoadList" + std::to_string(i));
        column->AddChild(roadmapColumns_[i]);
        pane->AddChild(column);
    }
    return pane;
}

void FeedbackWindow::FillProductFilter() {
    if (!productFilter_) return;
    const std::string chosen = ValueOf(productFilter_);
    productFilter_->ClearItems();
    productFilter_->AddItem(Tr("Every app and library"), "");
    int index = 0;
    for (const char* kind : {"app", "library"}) {
        productFilter_->AddSeparator();
        for (const Product& p : products_) {
            if (p.kind != kind) continue;
            if (p.id == chosen) index = productFilter_->GetItemCount();
            productFilter_->AddItem(p.name, p.id);
        }
    }
    productFilter_->AddSeparator();
    if (chosen == kOtherProduct) index = productFilter_->GetItemCount();
    productFilter_->AddItem(Tr("Other"), kOtherProduct);
    productFilter_->SetSelectedIndex(index, false);
}

std::shared_ptr<UltraCanvasCard> FeedbackWindow::MakeItemCard(const std::string& id, const Item& item, bool withStatus) {
    auto card = CreateCard(id, item.title, CardLine(products_, item));
    card->layoutItem.SetFlexShrink(0);
    Ui::QuietCard(card);
    if (item.unread > 0) {
        auto news = CreateBadge(id + ".unread", 0, 0, TrN("{n} new", "{n} new", item.unread), BadgeVariant::Primary);
        Ui::SetCardBadge(card, news);
    } else if (withStatus) {
        Ui::SetCardBadge(card, CreateBadge(id + ".status", 0, 0, StatusLabel(item), StatusVariant(item.status)));
    }
    return card;
}

// ===========================================================================
// Showing
// ===========================================================================
void FeedbackWindow::SetNotice(const std::string& text) {
    notice_->SetText(text);
    notice_->SetVisible(!text.empty());
}

void FeedbackWindow::UpdateAccount() {
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your UltraAccount, or create one, in the UltraAccount window"));
    } else {
        account_->SetText(personName_.empty() ? Tr("Signed in") : personName_);
        account_->SetTooltip(TrF("Signed in as {0}. Your account is managed in UltraAccount.", session_.email));
    }
    UpdateNav();
}

void FeedbackWindow::UpdateNav() {
    navMine_->SetText(unread_ > 0 ? TrF("My items ({0})", unread_) : Tr("My items"));
    const std::pair<View, UltraCanvasButton*> navs[] = {{View::Board, navBoard_.get()}, {View::Roadmap, navRoadmap_.get()},
                                                        {View::Mine, navMine_.get()}, {View::Following, navFollowing_.get()}};
    for (const auto& nav : navs) nav.second->SetThemeVariant(nav.first == view_ ? ButtonVariant::Selected : ButtonVariant::Ghost);
}

void FeedbackWindow::ShowView(View view) {
    if ((view == View::Mine || view == View::Following) && !SignedIn()) {
        AskToSignIn();
        return;
    }
    view_ = view;
    SetNotice("");
    boardPane_->SetVisible(view != View::Roadmap);
    roadmapPane_->SetVisible(view == View::Roadmap);
    filters_->SetVisible(view == View::Board);
    UpdateNav();
    Reload();
}

void FeedbackWindow::Reload() {
    const int turn = ++listTurn_;
    if (view_ == View::Roadmap) {
        async_.Run([client = client_]() { return client.GetRoadmap(); },
                   [this, turn](const Result<Roadmap>& roadmap) {
                       if (turn != listTurn_) return;
                       if (!roadmap) SetNotice(roadmap.error.message);
                       else ShowRoadmap(roadmap.Value());
                   });
        return;
    }
    listInfo_->SetText(Tr("Loading…"));
    async_.Run(
        [client = client_, view = view_, listing = listing_, token = session_.token]() {
            if (view == View::Mine) return client.MyItems(token);
            if (view == View::Following) return client.Following(token);
            return client.Items(listing, token);
        },
        [this, turn](const Result<ItemPage>& page) {
            if (turn != listTurn_) return;
            if (!page) {
                listInfo_->SetText("");
                SetNotice(page.error.message);
                // A session the account no longer knows: this machine was signed out elsewhere.
                if (page.error.status == 401 && SignedIn()) FollowSession();
                return;
            }
            ShowItems(page.Value());
        });
}

void FeedbackWindow::ShowItems(const ItemPage& page) {
    items_ = page.items;
    if (view_ == View::Mine) {
        unread_ = page.unread;
        UpdateNav();
    }
    list_->ClearChildren();
    cards_.clear();
    bool stillThere = false;
    for (const Item& item : items_) {
        auto card = MakeItemCard("fbItem" + std::to_string(item.id), item, true);
        card->onClick = [this, id = item.id]() { SelectItem(id); };
        card->SetSelected(item.id == selected_);
        stillThere = stillThere || item.id == selected_;
        cards_.emplace_back(item.id, card.get());
        list_->AddChild(card);
    }
    if (items_.empty()) {
        listInfo_->SetText(view_ == View::Mine ? Tr("You have sent nothing yet. \"New feedback\" starts a report, a wish, a proposal or an inquiry.")
                           : view_ == View::Following ? Tr("You follow no item of someone else's yet.")
                           : Tr("Nothing on the board matches."));
    } else if (view_ == View::Board && page.total > static_cast<int>(items_.size())) {
        listInfo_->SetText(TrF("The first {0} of {1}. Narrow the list with the filters or the search.", items_.size(), page.total));
    } else {
        listInfo_->SetText(TrN("{n} item", "{n} items", static_cast<long long>(items_.size())));
    }
    if (!stillThere) {
        selected_ = 0;
        if (!items_.empty()) SelectItem(items_.front().id);
        else ShowEmptyDetail("");
    }
}

void FeedbackWindow::ShowRoadmap(const Roadmap& roadmap) {
    const std::vector<Item>* columns[3] = {&roadmap.planned, &roadmap.inProgress, &roadmap.shipped};
    for (int i = 0; i < 3; ++i) {
        roadmapColumns_[i]->ClearChildren();
        for (const Item& item : *columns[i]) {
            auto card = MakeItemCard("fbRoadItem" + std::to_string(item.id), item, false);
            if (!item.releaseTarget.empty())
                Ui::SetCardBadge(card, CreateBadge("fbRoadTarget" + std::to_string(item.id), 0, 0, item.releaseTarget, BadgeVariant::Neutral));
            // The item opens on the board, where its thread is.
            card->onClick = [this, id = item.id]() {
                app_.PostToUIThread([this, id]() {
                    selected_ = id;
                    ShowView(View::Board);
                    SelectItem(id);
                });
            };
            roadmapColumns_[i]->AddChild(card);
        }
        if (columns[i]->empty())
            roadmapColumns_[i]->AddChild(Ui::MakeWrapped("fbRoadEmpty" + std::to_string(i), Tr("Nothing here yet."), Ui::SizeBody(),
                                                         LabelVariant::Faint));
    }
}

void FeedbackWindow::SelectItem(int64_t id) {
    selected_ = id;
    for (const auto& card : cards_) card.second->SetSelected(card.first == id);
    const int turn = ++detailTurn_;
    async_.Run([client = client_, id, token = session_.token]() { return client.GetItem(id, token); },
               [this, turn, id](const Result<Item>& item) {
                   if (turn != detailTurn_) return;
                   if (!item) {
                       ShowEmptyDetail(item.error.message);
                       return;
                   }
                   ShowDetail(item.Value());
                   // Read now: what was unread on it is not any more.
                   if (SignedIn() && item.Value().unread > 0) {
                       async_.Run([client = client_, id, token = session_.token]() { return client.MarkSeen(token, id); },
                                  [this](const Result<Done>&) { RefreshUnread(); });
                   }
               });
}

void FeedbackWindow::ShowEmptyDetail(const std::string& text) {
    detail_ = Item{};
    comment_.reset();
    commentSend_.reset();
    detailPane_->ClearChildren();
    if (!text.empty()) detailPane_->AddChild(Ui::MakeWrapped("fbDetailEmpty", text, Ui::SizeBody(), LabelVariant::Muted));
}

void FeedbackWindow::ShowDetail(const Item& item) {
    detail_ = item;
    comment_.reset();
    commentSend_.reset();
    detailPane_->ClearChildren();
    auto& pane = *detailPane_;

    pane.AddChild(Ui::MakeWrapped("fbdTitle", item.title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));

    // ----- what it is, where it stands -----
    auto marks = Ui::MakeRow("fbdMarks", 24);
    marks->AddChild(CreateBadge("fbdKind", 0, 0, KindLabel(item.kind), BadgeVariant::Neutral));
    marks->AddChild(CreateBadge("fbdStatus", 0, 0, StatusLabel(item), StatusVariant(item.status)));
    if (!item.releaseTarget.empty()) marks->AddChild(CreateBadge("fbdTarget", 0, 0, item.releaseTarget, BadgeVariant::Neutral));
    if (item.isPrivate) marks->AddChild(CreateBadge("fbdPrivate", 0, 0, Tr("Only you and the team"), BadgeVariant::Warning));
    marks->AddStretchSpacer(1);
    pane.AddChild(marks);

    std::string origin = TrF("{0}, {1}", item.authorName, DayText(item.createdAt));
    const std::string product = ProductText(products_, item);
    if (!product.empty()) origin = product + "  ·  " + origin;
    if (const std::string about = item.help ? AboutText(*item.help) : std::string(); !about.empty()) origin = about + "  ·  " + origin;
    pane.AddChild(Ui::MakeWrapped("fbdOrigin", origin, Ui::SizeSmall(), LabelVariant::Muted));

    // ----- vote, follow -----
    if (!item.isPrivate) {
        auto actions = Ui::MakeRow("fbdActions");
        auto vote = Ui::MakePill("fbdVote", item.voted ? TrN("Voted · {n} vote", "Voted · {n} votes", item.votes)
                                                       : TrN("Vote · {n} vote", "Vote · {n} votes", item.votes),
                                 120, item.voted ? ButtonVariant::Selected : ButtonVariant::Standard);
        vote->SetTooltip(item.voted ? Tr("Take your vote back") : Tr("Say that you want this too"));
        vote->onClick = [this]() { Vote(); };
        actions->AddChild(vote);
        auto follow = Ui::MakePill("fbdFollow", item.following ? Tr("Following") : Tr("Follow"), 100,
                                   item.following ? ButtonVariant::Selected : ButtonVariant::Standard);
        follow->SetTooltip(Tr("Items you follow are listed under Following"));
        follow->onClick = [this]() { Follow(); };
        actions->AddChild(follow);
        actions->AddStretchSpacer(1);
        pane.AddChild(actions);
    }

    // ----- the form as it was filled in -----
    if (!item.body.empty()) pane.AddChild(Ui::MakeWrapped("fbdBody", item.body, Ui::SizeBody()));
    int n = 0;
    for (const auto& field : item.fields) {
        const std::string id = "fbdField" + std::to_string(n++);
        pane.AddChild(Ui::MakeWrapped(id + "Caption", FieldLabel(field.first), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        auto value = Ui::MakeWrapped(id, FieldValueText(field.first, field.second), Ui::SizeBody());
        if (field.first == "code" || field.first == "output" || field.first == "api") {
            const FontStyle mono = UltraCanvasTheme::Current().Font(ThemeTextRole::Mono);
            value->SetFont(mono.fontFamily, mono.fontSize);
        }
        pane.AddChild(value);
    }
    // ----- its files: opened and saved by whoever sent them, and added to -----
    const bool mayAttach = item.own && SignedIn() && static_cast<int>(item.attachments.size()) < kMaxAttachments;
    if (!item.attachments.empty() || mayAttach)
        pane.AddChild(Ui::MakeWrapped("fbdFilesCaption", Tr("Files"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    if (!item.attachments.empty())
        pane.AddChild(Files::MakeList(
            "fbdFile", window_.get(), async_, item.attachments,
            [client = client_, token = session_.token, id = item.id](const Attachment& a) { return client.GetAttachment(token, id, a.id); },
            [this](const std::string& text) { SetNotice(text); }));
    if (mayAttach) {
        auto row = Ui::MakeRow("fbdAttachRow");
        auto attach = Ui::MakePill("fbdAttach", Tr("Attach files"), 110);
        attach->SetTooltip(Tr("A screenshot, a log, a file that shows the problem"));
        attach->onClick = [this]() { AttachFiles(); };
        row->AddChild(attach);
        row->AddStretchSpacer(1);
        pane.AddChild(row);
    }
    if (item.duplicateOf > 0)
        pane.AddChild(Ui::MakeWrapped("fbdDuplicate", TrF("This repeats item {0}; its votes were counted there.", item.duplicateOf),
                                      Ui::SizeSmall(), LabelVariant::Muted));

    // ----- the thread -----
    pane.AddChild(Ui::MakeWrapped("fbdThread", Tr("Conversation"), Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    if (item.entries.empty())
        pane.AddChild(Ui::MakeWrapped("fbdNoEntries", Tr("Nobody has answered yet."), Ui::SizeBody(), LabelVariant::Faint));
    for (const Entry& entry : item.entries) {
        const std::string id = "fbdEntry" + std::to_string(entry.id);
        if (entry.kind == "status") {
            pane.AddChild(Ui::MakeWrapped(id, TrF("{0}: the status is now \"{1}\"", DayText(entry.createdAt),
                                                   item.kind == kHelp ? HelpStatusLabel(entry.body, false) : StatusLabel(entry.body)),
                                          Ui::SizeSmall(), LabelVariant::Muted));
            continue;
        }
        auto box = Ui::MakeColumn(id, 2);
        box->SetPadding(8, 10, 8, 10);
        box->SetBorders(1, Ui::Roles().line, 8);
        if (entry.staff) box->SetBackgroundColor(Ui::Roles().panel);
        const std::string who = entry.staff ? TrF("{0} (the team)", entry.authorName) : entry.own ? Tr("You") : entry.authorName;
        box->AddChild(Ui::MakeWrapped(id + "Who", TrF("{0}, {1}", who, DayText(entry.createdAt)), Ui::SizeSmall(), LabelVariant::Muted,
                                      FontWeight::Bold));
        box->AddChild(Ui::MakeWrapped(id + "Body", entry.body, Ui::SizeBody()));
        pane.AddChild(box);
    }

    // ----- an answer -----
    if (!SignedIn()) {
        auto row = Ui::MakeRow("fbdSignIn");
        auto hint = Ui::MakeWrapped("fbdSignInHint", Tr("Sign in with your UltraAccount to vote and to comment."), Ui::SizeBody(),
                                    LabelVariant::Muted);
        hint->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->size.height = CSSLayout::Dimension::Auto();
        row->AddChild(hint);
        pane.AddChild(row);
        return;
    }
    comment_ = std::make_shared<UltraCanvasTextArea>("fbdComment", 0, 0, 0, 96);
    comment_->SetWordWrap(true);
    comment_->SetShowLineNumbers(false);
    comment_->SetHighlightSyntax(false);
    comment_->SetPlaceholder(item.own ? Tr("Answer the team, or add what you have learnt since") : Tr("Add what you know about this"));
    comment_->layoutItem.SetFlexShrink(0);
    pane.AddChild(comment_);
    auto foot = Ui::MakeRow("fbdFoot");
    foot->AddStretchSpacer(1);
    commentSend_ = Ui::MakePill("fbdSend", Tr("Send"), 100, ButtonVariant::Primary);
    commentSend_->onClick = [this]() { SendComment(); };
    foot->AddChild(commentSend_);
    pane.AddChild(foot);
}

// ===========================================================================
// Acting
// ===========================================================================
void FeedbackWindow::AskToSignIn() {
    SetNotice(Tr("This takes an UltraAccount. \"Sign in\" at the top right opens UltraAccount, where you sign in or create an "
                 "account; this window follows."));
}

void FeedbackWindow::AskHowToGetHelp(const std::string& about) {
    DialogConfig config;
    config.title = Tr("Get help");
    config.width = 480;
    config.height = 230;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    auto text = Ui::MakeWrapped("fbhText", Tr("Sign in with your UltraAccount, and the answer comes here. If you cannot sign in, or have no account, ask "
                                              "in your browser: your email address is enough there."), Ui::SizeBody());
    text->layoutItem.SetFlexGrow(1);
    dialog->AddChild(text);
    auto buttons = Ui::MakeRow("fbhButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("fbhCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    auto browser = Ui::MakePill("fbhBrowser", Tr("Ask in the browser"), 130);
    browser->onClick = [dlg]() { dlg->CloseDialog(DialogResult::No); };
    auto signIn = Ui::MakePill("fbhSignIn", Tr("Sign in"), 100, ButtonVariant::Primary);
    signIn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Yes); };
    for (const auto& button : {cancel, browser, signIn}) buttons->AddChild(button);
    dialog->AddChild(buttons);
    dialog->SetFollowTheme(true);
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [this, page = HelpPageUrl(client_.Url(), about)](DialogResult result) {
            if (result == DialogResult::No) OpenURL(page);
            else if (result == DialogResult::Yes) OpenAccount();
        },
        window_.get());
}

void FeedbackWindow::OpenAccount() {
    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraAccount", {}, &error))
        SetNotice(Tr("UltraAccount could not be started: sign in there, then come back here."));
}

void FeedbackWindow::FollowSession() {
    const UltraAccount::Session now = UltraAccount::Session::Load();
    if (now.token == session_.token && now.refreshToken == session_.refreshToken) return;
    // The same person with the next access token (this application or
    // another renewed it): nothing on screen changes, unless the old token
    // had run out and what was asked with it was refused.
    const bool samePerson = now.SignedIn() && SignedIn() && now.userId == session_.userId;
    const bool wasFresh = session_.Fresh(std::time(nullptr));
    session_ = now;
    if (samePerson && wasFresh) return;
    if (!samePerson) {
        personName_.clear();
        mail_->SetVisible(false);
        told_.clear();
        toldKnown_ = false;
        unread_ = 0;
    }
    SetNotice("");
    UpdateAccount();
    if (SignedIn()) {
        async_.Run([client = client_, token = session_.token]() { return client.Me(token); },
                   [this](const Result<Person>& me) { GotPerson(me); });
        RefreshUnread();
    } else if (view_ == View::Mine || view_ == View::Following) {
        view_ = View::Board;
        boardPane_->SetVisible(true);
        filters_->SetVisible(true);
        UpdateNav();
    }
    // The lists and the item say who is reading them: voted, own, unread.
    Reload();
    if (selected_ > 0) SelectItem(selected_);
}

void FeedbackWindow::RenewSession() {
    if (renewing_ || !SignedIn()) return;
    renewing_ = true;
    // The machine's session with an access token that is good: renewed by
    // one application at a time, and written back for the others.
    async_.Run([]() { return UltraAccount::CurrentSession(); },
               [this](const Result<UltraAccount::Session>&) {
                   renewing_ = false;
                   // Renewed: the session file has the next token. Signed
                   // out: the file is gone. Not reached: nothing changed,
                   // and the next tick but one asks again.
                   FollowSession();
               });
}

void FeedbackWindow::RefreshUnread() {
    if (!SignedIn()) return;
    async_.Run([client = client_, token = session_.token]() { return client.MyItems(token); },
               [this](const Result<ItemPage>& mine) {
                   if (!mine) return;
                   unread_ = mine.Value().unread;
                   UpdateNav();
                   NotifyAnswers(mine.Value().items);
               });
}

void FeedbackWindow::GotPerson(const Result<Person>& me) {
    if (me) {
        personName_ = me.Value().name;
        mailWanted_ = me.Value().mail;
        mail_->SetChecked(mailWanted_);
    }
    mail_->SetVisible(SignedIn());
    UpdateAccount();
}

void FeedbackWindow::SetMail(bool on) {
    if (!SignedIn() || on == mailWanted_) return;   // set from the service's answer, not by the person
    mailWanted_ = on;
    async_.Run([client = client_, token = session_.token, on]() { return client.SetMail(token, on); },
               [this, on](const Result<Person>& me) {
                   if (me) {
                       SetNotice(on ? Tr("The team's answers are also sent to your email address.")
                                    : Tr("The team's answers are no longer sent by email."));
                       return;
                   }
                   mailWanted_ = !on;
                   mail_->SetChecked(!on);
                   SetNotice(me.error.message);
               });
}

// ----- an answer, told on the desktop -----
// What the person's items hold unread is compared with what was told
// before: more on an item is an answer or a new status since.
void FeedbackWindow::NotifyAnswers(const std::vector<Item>& mine) {
    for (const Item& item : mine) {
        const auto before = told_.find(item.id);
        const int known = before == told_.end() ? 0 : before->second;
        if (toldKnown_ && item.unread > known) PostDesktopNotification(item);
        told_[item.id] = item.unread;
    }
    toldKnown_ = true;
}

void FeedbackWindow::PostDesktopNotification(const Item& item) {
    const std::string id = std::to_string(item.id);
    notices_.Post(id, Tr("The ULTRA OS team answered your feedback"), TrF("{0} - now \"{1}\"", item.title, StatusLabel(item)),
                  EncodeNotificationQuery({{"item", id}}));
}

void FeedbackWindow::PresentItem(int64_t id) {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
    if (id <= 0 || !SignedIn()) return;
    selected_ = id;
    ShowView(View::Mine);
    SelectItem(id);
}

void FeedbackWindow::Tick() {
    FollowSession();
    ++ticks_;
    if (SignedIn() && !session_.Fresh(std::time(nullptr))) {
        if (ticks_ % kTicksPerRenewal == 0) RenewSession();
        return;   // nothing is asked with a token that has run out
    }
    if (ticks_ % kTicksPerUnread == 0) RefreshUnread();
}

void FeedbackWindow::OpenForm(const NewItemPreset& preset) {
    if (!SignedIn()) {
        if (preset.kind == kHelp) AskHowToGetHelp(preset.about);
        else AskToSignIn();
        return;
    }
    SetNotice("");
    NewItemDialog::Show(window_.get(), async_, client_, session_.token, products_, preset, [this](const Item& sent, const std::string& problem) {
        selected_ = sent.id;
        ShowView(View::Mine);
        SelectItem(sent.id);
        SetNotice(problem);
    });
}

void FeedbackWindow::Vote() {
    if (!SignedIn()) {
        AskToSignIn();
        return;
    }
    const int64_t id = detail_.id;
    const bool on = !detail_.voted;
    async_.Run([client = client_, token = session_.token, id, on]() { return client.SetVote(token, id, on); },
               [this, id](const Result<int>& votes) {
                   if (!votes) {
                       SetNotice(votes.error.message);
                       return;
                   }
                   Reload();
                   if (selected_ == id) SelectItem(id);
               });
}

void FeedbackWindow::Follow() {
    if (!SignedIn()) {
        AskToSignIn();
        return;
    }
    const int64_t id = detail_.id;
    const bool on = !detail_.following;
    async_.Run([client = client_, token = session_.token, id, on]() { return client.SetFollow(token, id, on); },
               [this, id](const Result<Done>& done) {
                   if (!done) {
                       SetNotice(done.error.message);
                       return;
                   }
                   if (view_ == View::Following) Reload();
                   if (selected_ == id) SelectItem(id);
               });
}

void FeedbackWindow::AttachFiles() {
    const int64_t id = detail_.id;
    const int room = kMaxAttachments - static_cast<int>(detail_.attachments.size());
    Files::Pick(nullptr, [this, id, room](std::vector<PickedFile> picked, const std::string& problem) {
        std::string refused = problem;
        if (static_cast<int>(picked.size()) > room) {
            picked.resize(static_cast<size_t>(room > 0 ? room : 0));
            refused += (refused.empty() ? "" : "\n") + TrF("An item carries at most {0} files.", kMaxAttachments);
        }
        if (picked.empty()) {
            SetNotice(refused);
            return;
        }
        SetNotice(Tr("Sending the files"));
        async_.Run(
            [client = client_, token = session_.token, id, picked, refused]() {
                std::string failed = refused;
                for (const PickedFile& file : picked) {
                    const auto added = client.AddAttachment(token, id, file.name, file.bytes);
                    if (!added) failed += (failed.empty() ? "" : "\n") + TrF("{0} was not attached: {1}", file.name, added.error.message);
                }
                return failed;
            },
            [this, id](const std::string& failed) {
                if (selected_ == id) SelectItem(id);
                SetNotice(failed);
            });
    });
}

void FeedbackWindow::SendComment() {
    if (!comment_ || commentSend_->IsDisabled()) return;
    const std::string text = Trimmed(comment_->GetText());
    if (text.empty()) return;
    const int64_t id = detail_.id;
    // On its way it is neither sent twice nor changed.
    comment_->SetReadOnly(true);
    commentSend_->SetDisabled(true);
    async_.Run([client = client_, token = session_.token, id, text]() { return client.AddComment(token, id, text); },
               [this, id, text, item = detail_, area = comment_, send = commentSend_](const Result<Entry>& entry) {
                   area->SetReadOnly(static_cast<bool>(entry));   // it stays closed once it is sent: the thread is read anew
                   send->SetDisabled(static_cast<bool>(entry));
                   if (!entry && entry.error.code == "solved_long_ago") {
                       // Solved a while ago: what was typed becomes a new question that names this one.
                       NewItemPreset preset;
                       preset.kind = kHelp;
                       preset.about = item.help ? item.help->About() : std::string();
                       preset.continues = id;
                       preset.title = item.title;
                       preset.body = text;
                       OpenForm(preset);
                       return;
                   }
                   if (!entry) {
                       SetNotice(entry.error.message);
                       return;
                   }
                   SetNotice("");
                   if (selected_ == id) SelectItem(id);
               });
}

} // namespace UltraFeedback
