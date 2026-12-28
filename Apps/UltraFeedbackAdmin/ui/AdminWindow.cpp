// Apps/UltraFeedbackAdmin/ui/AdminWindow.cpp
// Version: 0.2.0 - a Theme button in the top bar: System, Light or Dark for this program alone
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AdminWindow.h"

#include "../../UltraFeedback/ui/FeedbackFiles.h"

#include "AdminDialogs.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasFormLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifndef ULTRAFEEDBACKADMIN_VERSION
#error "ULTRAFEEDBACKADMIN_VERSION is set by Apps/UltraFeedbackAdmin/CMakeLists.txt from Docs/UltraFeedbackAdmin/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraFeedback {

namespace {
constexpr unsigned kTickMs = 60000;       // the inbox's count follows the service once a minute
constexpr float kSidebarWidth = 190.0f;
constexpr float kListWidth = 400.0f;
constexpr int kViews = 8;

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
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

std::string ValueOf(const std::shared_ptr<UltraCanvasDropdown>& picker) {
    const DropdownItem* item = picker ? picker->GetSelectedItem() : nullptr;
    return item ? item->value : std::string();
}

DropdownItem GroupHeading(const std::string& text) {
    DropdownItem heading;
    heading.text = text;
    heading.enabled = false;
    return heading;
}

// "Error report · UltraMail · Anna · 12 votes"
std::string CardLine(const std::vector<Product>& products, const Item& item) {
    std::string line = KindLabel(item.kind);
    const std::string product = ProductText(products, item);
    if (!product.empty()) line += "  ·  " + product;
    line += "  ·  " + item.authorName;
    if (item.votes > 0) line += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);
    if (!item.assignee.empty()) line += "  ·  " + TrF("with {0}", item.assignee);
    return line;
}

// A number with what it counts under it.
std::shared_ptr<UltraCanvasContainer> MakeTile(const std::string& id, int number, const std::string& caption) {
    auto tile = Ui::MakeColumn(id, 2);
    tile->SetPadding(12, 14, 12, 14);
    tile->SetBorders(1, Ui::Roles().line, 8);
    tile->SetBackgroundColor(Ui::Roles().raised);
    tile->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    tile->AddChild(Ui::MakeLine(id + "Number", std::to_string(number), Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    tile->AddChild(Ui::MakeWrapped(id + "Caption", caption, Ui::SizeSmall(), LabelVariant::Muted));
    return tile;
}

// "Planned ............ 4"
std::shared_ptr<UltraCanvasContainer> MakeCountRow(const std::string& id, const std::string& text, int count) {
    auto row = Ui::MakeRow(id, 24);
    auto name = Ui::MakeLine(id + "Name", text, Ui::SizeBody());
    name->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    row->AddChild(name);
    auto number = Ui::MakeLine(id + "Count", std::to_string(count), Ui::SizeBody(), LabelVariant::Muted);
    number->SetElementSize(Size2Df(60, 24));
    number->SetAlignment(TextAlignment::Right);
    number->layoutItem.SetFlexShrink(0);
    row->AddChild(number);
    return row;
}

std::shared_ptr<UltraCanvasContainer> MakeSection(const std::string& id, const std::string& heading) {
    auto section = Ui::MakeColumn(id, 2);
    section->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    section->AddChild(Ui::MakeWrapped(id + "Head", heading, Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    return section;
}
} // namespace

AdminWindow::AdminWindow(UltraCanvasApplication& app, AdminSettings settings)
    : app_(app), settings_(std::move(settings)), async_(app) {
    filter_.sort = "new";
}

AdminWindow::~AdminWindow() {
    if (timer_) app_.StopTimer(timer_);
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// Building
// ===========================================================================
bool AdminWindow::Create() {
    products_ = BuiltInProducts();

    WindowConfig config;
    config.title = "UltraFeedback Admin " ULTRAFEEDBACKADMIN_VERSION;
    config.width = 1240;
    config.height = 800;
    config.minWidth = 900;
    config.minHeight = 560;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("faNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);

    auto body = CreateContainer("faBody", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    body->AddChild(BuildSidebar());
    itemsPane_ = BuildItemsPane();
    body->AddChild(itemsPane_);
    widePane_ = Ui::MakeScrollColumn("faWide", Ui::kGap);   // the dashboard, the products
    widePane_->SetVisible(false);
    body->AddChild(widePane_);
    window->AddChild(body);

    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { RefreshInboxCount(); });
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        app_.PostToUIThread([this]() {
            Reload();
            if (selected_ > 0) SelectItem(selected_);
        });
    });

    UpdateAccount();
    UpdateNav();
    if (SignedIn()) Connect();
    else app_.PostToUIThread([this]() { OpenSignIn(); });
    return true;
}

void AdminWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> AdminWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("faTop", Ui::kControlHeight + 6);
    auto title = Ui::MakeLine("faTitle", "UltraFeedback Admin", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    // As wide as its text, and at least the side bar's width so the search starts where the lists do.
    title->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = title->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(kSidebarWidth);
    title->boxConstraints = limits;
    title->layoutItem.SetFlexShrink(0);
    bar->AddChild(title);

    search_ = CreateTextInput("faSearch", 0, 0, 0, Ui::kControlHeight);
    search_->SetPlaceholder(Tr("Search every item, the private ones too"));
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    search_->onEnterPressed = [this](const std::string& text) {
        filter_.query = Trimmed(text);
        if (view_ != View::All) ShowView(View::All);
        else Reload();
        return true;
    };
    search_->onCleared = [this]() {
        filter_.query.clear();
        if (view_ == View::All) Reload();
    };
    bar->AddChild(search_);

    auto refresh = Ui::MakePill("faRefresh", Tr("Refresh"), 90);
    refresh->onClick = [this]() {
        Reload();
        RefreshInboxCount();
        if (selected_ > 0) SelectItem(selected_);
    };
    bar->AddChild(refresh);

    // No settings window here: the program's own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button.
    auto look = Ui::MakePill("faTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("faAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() {
        if (SignedIn()) SignOut();
        else OpenSignIn();
    };
    bar->AddChild(account_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> AdminWindow::BuildSidebar() {
    auto side = CreateContainer("faSide", 0, 0, kSidebarWidth, 0);
    side->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    side->layoutItem.SetFlexShrink(0);
    const std::pair<View, std::string> entries[kViews] = {
        {View::Inbox, Tr("Inbox")},       {View::Open, TrC("feedback items", "Open")},           {View::Mine, Tr("Assigned to me")},
        {View::Inquiries, Tr("Inquiries")}, {View::All, Tr("Everything")},    {View::Dashboard, Tr("Numbers")},
        {View::Replies, Tr("Standard replies")}, {View::Products, Tr("Apps and libraries")}};
    for (int i = 0; i < kViews; ++i) {
        navs_[i] = MakeNav("faNav" + std::to_string(i), entries[i].second);
        navs_[i]->onClick = [this, view = entries[i].first]() { ShowView(view); };
        side->AddChild(navs_[i]);
    }
    navs_[0]->SetTooltip(Tr("What is new and nobody has answered or taken"));
    navs_[3]->SetTooltip(Tr("The programming inquiries that are still open - always between the sender and the team"));
    side->AddStretchSpacer(1);
    side->AddChild(Ui::MakeWrapped("faSideHint",
                                   Tr("An answer is read by the sender, and by everyone when the item is on the board. A note is read by the team alone."),
                                   Ui::SizeSmall(), LabelVariant::Faint));
    return side;
}

std::shared_ptr<UltraCanvasContainer> AdminWindow::BuildItemsPane() {
    auto pane = CreateContainer("faItems", 0, 0, 0, 0);
    pane->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto left = CreateContainer("faListSide", 0, 0, kListWidth, 0);
    left->layout.SetFlexColumn().SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    left->layoutItem.SetFlexShrink(0);

    filters_ = Ui::MakeColumn("faFilters", 6);
    kindFilter_ = MakeFilter("faKind");
    kindFilter_->AddItem(Tr("Every kind"), "");
    for (const std::string& kind : Kinds()) kindFilter_->AddItem(KindPlural(kind), kind);
    kindFilter_->SetSelectedIndex(0, false);
    productFilter_ = MakeFilter("faProduct");
    statusFilter_ = MakeFilter("faStatus");
    statusFilter_->AddItem(Tr("Every status"), "");
    statusFilter_->AddItem(TrC("feedback items", "Open"), "open");
    for (const std::string& status : AllStatuses()) statusFilter_->AddItem(StatusLabel(status), status);
    statusFilter_->SetSelectedIndex(0, false);
    sortFilter_ = MakeFilter("faSort");
    sortFilter_->AddItem(Tr("Newest first"), "new");
    sortFilter_->AddItem(Tr("Oldest first"), "old");
    sortFilter_->AddItem(Tr("Latest activity first"), "active");
    sortFilter_->AddItem(Tr("Most votes first"), "top");
    sortFilter_->SetSelectedIndex(0, false);
    FillProductFilter();
    auto reload = [this](int, const DropdownItem&) {
        filter_.kind = ValueOf(kindFilter_);
        filter_.product = ValueOf(productFilter_);
        filter_.status = ValueOf(statusFilter_);
        filter_.sort = ValueOf(sortFilter_);
        Reload();
    };
    for (const auto& filter : {kindFilter_, productFilter_, statusFilter_, sortFilter_}) filter->onSelectionChanged = reload;
    auto first = Ui::MakeRow("faFilterRow1");
    first->AddChild(kindFilter_);
    first->AddChild(productFilter_);
    auto second = Ui::MakeRow("faFilterRow2");
    second->AddChild(statusFilter_);
    second->AddChild(sortFilter_);
    filters_->AddChild(first);
    filters_->AddChild(second);
    filters_->SetVisible(false);   // "Everything" shows them
    left->AddChild(filters_);

    listInfo_ = Ui::MakeWrapped("faListInfo", "", Ui::SizeSmall(), LabelVariant::Muted);
    left->AddChild(listInfo_);
    list_ = Ui::MakeScrollColumn("faList");
    left->AddChild(list_);
    pane->AddChild(left);

    detailPane_ = Ui::MakeScrollColumn("faDetail", Ui::kGap);
    pane->AddChild(detailPane_);
    return pane;
}

void AdminWindow::FillProductFilter() {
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

// The triage's picker: every product, the internal tools too - the team may
// file an item under one.
void AdminWindow::FillProductPicker(const std::shared_ptr<UltraCanvasDropdown>& picker, const std::string& chosen) const {
    picker->ClearItems();
    int index = 0;
    picker->AddItem(Tr("Nothing in particular"), "");
    auto addGroup = [&](const std::string& heading, const std::string& kind) {
        bool first = true;
        for (const Product& p : products_) {
            if (p.kind != kind) continue;
            if (first) picker->AddItem(GroupHeading(heading));
            first = false;
            if (p.id == chosen) index = picker->GetItemCount();
            picker->AddItem(p.internal ? TrF("{0} (internal)", p.name) : p.retired ? TrF("{0} (retired)", p.name) : p.name, p.id);
        }
    };
    addGroup(Tr("Apps"), "app");
    addGroup(Tr("Framework and libraries"), "library");
    picker->AddSeparator();
    if (chosen == kOtherProduct) index = picker->GetItemCount();
    picker->AddItem(Tr("Other"), kOtherProduct);
    picker->SetSelectedIndex(index, false);
}

void AdminWindow::FillComponentPicker() {
    if (!component_ || !product_) return;
    const std::string chosen = ValueOf(product_);
    const Product* product = FindProduct(products_, chosen);
    component_->ClearItems();
    component_->AddItem(Tr("No part named"), "");
    int index = 0;
    if (product)
        for (const std::string& c : product->components) {
            if (chosen == detail_.product && c == detail_.component) index = component_->GetItemCount();
            component_->AddItem(c, c);
        }
    component_->SetSelectedIndex(index, false);
    component_->SetDisabled(!MayWrite() || !product || product->components.empty());
    if (productOther_) productOther_->SetDisabled(!MayWrite() || chosen != kOtherProduct);
}

// ===========================================================================
// Showing
// ===========================================================================
void AdminWindow::SetNotice(const std::string& text) {
    notice_->SetText(text);
    notice_->SetVisible(!text.empty());
}

void AdminWindow::UpdateAccount() {
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your operator account"));
        return;
    }
    account_->SetText(staff_.name.empty() ? Tr("Sign out") : TrF("{0} · sign out", staff_.name));
    account_->SetTooltip(staff_.role.empty() ? Tr("Signed in")
                                             : TrF("Signed in as {0}, {1}. Click to sign out: the session ends everywhere.", staff_.name,
                                                   RoleLabel(staff_.role)));
}

void AdminWindow::UpdateNav() {
    navs_[0]->SetText(inbox_ > 0 ? TrF("Inbox ({0})", inbox_) : Tr("Inbox"));
    const View views[kViews] = {View::Inbox, View::Open, View::Mine, View::Inquiries, View::All, View::Dashboard, View::Replies, View::Products};
    for (int i = 0; i < kViews; ++i) navs_[i]->SetThemeVariant(views[i] == view_ ? ButtonVariant::Selected : ButtonVariant::Ghost);
}

AdminListing AdminWindow::ListingOf(View view) const {
    AdminListing asked;
    asked.listing.limit = 100;
    switch (view) {
        case View::Inbox:
            // What came in and nobody has touched: the oldest waits longest.
            asked.listing.status = "new";
            asked.listing.sort = "old";
            break;
        case View::Open:
            asked.listing.status = "open";
            asked.listing.sort = "active";
            break;
        case View::Mine:
            asked.listing.status = "open";
            asked.listing.sort = "active";
            asked.byAssignee = true;
            asked.assignee = staff_.name;
            break;
        case View::Inquiries:
            asked.listing.kind = "inquiry";
            asked.listing.status = "open";
            asked.listing.sort = "old";
            break;
        default:
            asked.listing = filter_;
            asked.listing.limit = 100;
            break;
    }
    return asked;
}

void AdminWindow::ShowView(View view) {
    if (!SignedIn()) {
        OpenSignIn();
        return;
    }
    view_ = view;
    SetNotice("");
    const bool wide = view == View::Dashboard || view == View::Products || view == View::Replies;
    itemsPane_->SetVisible(!wide);
    widePane_->SetVisible(wide);
    filters_->SetVisible(view == View::All);
    UpdateNav();
    Reload();
}

void AdminWindow::Reload() {
    if (!SignedIn()) return;
    const int turn = ++listTurn_;
    if (view_ == View::Dashboard) {
        async_.Run([service = Service()]() { return service.GetStats(); },
                   [this, turn](const Result<Stats>& stats) {
                       if (turn != listTurn_) return;
                       if (!stats) Failed(stats.error);
                       else ShowDashboard(stats.Value());
                   });
        return;
    }
    if (view_ == View::Replies) {
        async_.Run([service = Service()]() { return service.Replies(); },
                   [this, turn](const Result<std::vector<StandardReply>>& replies) {
                       if (turn != listTurn_) return;
                       if (!replies) {
                           Failed(replies.error);
                           return;
                       }
                       replies_ = replies.Value();
                       ShowReplies();
                   });
        return;
    }
    if (view_ == View::Products) {
        async_.Run([service = Service()]() { return service.Products(); },
                   [this, turn](const Result<std::vector<Product>>& products) {
                       if (turn != listTurn_) return;
                       if (!products) {
                           Failed(products.error);
                           return;
                       }
                       products_ = products.Value();
                       FillProductFilter();
                       ShowProducts();
                   });
        return;
    }
    listInfo_->SetText(Tr("Loading…"));
    async_.Run([service = Service(), asked = ListingOf(view_)]() { return service.Items(asked); },
               [this, turn](const Result<ItemPage>& page) {
                   if (turn != listTurn_) return;
                   if (!page) {
                       listInfo_->SetText("");
                       Failed(page.error);
                       return;
                   }
                   ShowItems(page.Value());
               });
}

void AdminWindow::ShowItems(const ItemPage& page) {
    items_ = page.items;
    if (view_ == View::Inbox) {
        inbox_ = page.total;
        UpdateNav();
    }
    list_->ClearChildren();
    cards_.clear();
    bool stillThere = false;
    for (const Item& item : items_) {
        const std::string id = "faItem" + std::to_string(item.id);
        auto card = CreateCard(id, item.title, CardLine(products_, item));
        card->layoutItem.SetFlexShrink(0);
        Ui::QuietCard(card);
        // What the list is not already about: the priority when it is pressing, else the status.
        if (item.priority == "urgent" || item.priority == "high")
            Ui::SetCardBadge(card, CreateBadge(id + ".priority", 0, 0, PriorityLabel(item.priority), PriorityVariant(item.priority)));
        else if (view_ != View::Inbox)
            Ui::SetCardBadge(card, CreateBadge(id + ".status", 0, 0, StatusLabel(item.status), StatusVariant(item.status)));
        else if (item.isPrivate)
            Ui::SetCardBadge(card, CreateBadge(id + ".private", 0, 0, Tr("Private"), BadgeVariant::Warning));
        card->onClick = [this, number = item.id]() { SelectItem(number); };
        card->SetSelected(item.id == selected_);
        stillThere = stillThere || item.id == selected_;
        cards_.emplace_back(item.id, card.get());
        list_->AddChild(card);
    }
    if (items_.empty()) {
        listInfo_->SetText(view_ == View::Inbox ? Tr("Nothing new. Everything that came in has been looked at.")
                           : view_ == View::Mine ? Tr("No open item is assigned to you.")
                           : view_ == View::Inquiries ? Tr("No inquiry is open.")
                           : Tr("Nothing matches."));
    } else if (page.total > static_cast<int>(items_.size())) {
        listInfo_->SetText(TrF("The first {0} of {1}.", items_.size(), page.total));
    } else {
        listInfo_->SetText(TrN("{n} item", "{n} items", static_cast<long long>(items_.size())));
    }
    if (!stillThere) {
        selected_ = 0;
        if (!items_.empty()) SelectItem(items_.front().id);
        else ShowEmptyDetail("");
    }
}

void AdminWindow::SelectItem(int64_t id) {
    selected_ = id;
    for (const auto& card : cards_) card.second->SetSelected(card.first == id);
    const int turn = ++detailTurn_;
    async_.Run([service = Service(), id]() { return service.GetItem(id); },
               [this, turn](const Result<Item>& item) {
                   if (turn != detailTurn_) return;
                   if (!item) ShowEmptyDetail(item.error.message);
                   else ShowDetail(item.Value());
               });
}

void AdminWindow::ShowEmptyDetail(const std::string& text) {
    detail_ = Item{};
    status_.reset(); priority_.reset(); kind_.reset(); product_.reset(); component_.reset(); reply_.reset(); thenStatus_.reset();
    assignee_.reset(); release_.reset(); productOther_.reset(); private_.reset(); internal_.reset(); answer_.reset();
    detailPane_->ClearChildren();
    if (!text.empty()) detailPane_->AddChild(Ui::MakeWrapped("faDetailEmpty", text, Ui::SizeBody(), LabelVariant::Muted));
}

void AdminWindow::ShowDetail(const Item& item) {
    ShowEmptyDetail("");
    detail_ = item;
    auto& pane = *detailPane_;
    const bool write = MayWrite();

    pane.AddChild(Ui::MakeWrapped("fadTitle", item.title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));

    auto marks = Ui::MakeRow("fadMarks", 24);
    marks->AddChild(CreateBadge("fadNumber", 0, 0, TrF("Number {0}", item.id), BadgeVariant::Neutral));
    marks->AddChild(CreateBadge("fadKind", 0, 0, KindLabel(item.kind), BadgeVariant::Neutral));
    marks->AddChild(CreateBadge("fadStatus", 0, 0, StatusLabel(item.status), StatusVariant(item.status)));
    if (!item.priority.empty())
        marks->AddChild(CreateBadge("fadPriority", 0, 0, PriorityLabel(item.priority), PriorityVariant(item.priority)));
    marks->AddChild(CreateBadge("fadPrivate", 0, 0, item.isPrivate ? Tr("Private") : Tr("On the board"),
                                item.isPrivate ? BadgeVariant::Warning : BadgeVariant::Successful));
    marks->AddStretchSpacer(1);
    pane.AddChild(marks);

    std::string origin = TrF("{0}, {1}", item.authorName, DayText(item.createdAt));
    const std::string product = ProductText(products_, item);
    if (!product.empty()) origin = product + "  ·  " + origin;
    origin += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);
    // The language the sender's app spoke: the one a standard reply is filled in.
    if (!item.language.empty()) origin += "  ·  " + TrF("Writes in {0}", LanguageName(item.language));
    pane.AddChild(Ui::MakeWrapped("fadOrigin", origin, Ui::SizeSmall(), LabelVariant::Muted));

    // ----- the triage -----
    auto triage = Ui::MakeColumn("fadTriage", Ui::kInnerGap);
    triage->SetPadding(10, 12, 10, 12);
    triage->SetBorders(1, Ui::Roles().line, 8);
    triage->SetBackgroundColor(Ui::Roles().panel);
    auto grid = CreateFormGrid("fadGrid");

    status_ = CreateDropdown("fadStatusPick", 0, 0, 0, Ui::kControlHeight);
    {
        int index = 0;
        for (const std::string& status : StatusesOf(item.kind)) {
            if (status == "duplicate" && item.status != "duplicate") continue;   // that is what "Merge" is for
            if (status == item.status) index = status_->GetItemCount();
            status_->AddItem(StatusLabel(status), status);
        }
        status_->SetSelectedIndex(index, false);
    }
    AddFormRow(grid, "fadStatusRow", Tr("Status"), status_);

    priority_ = CreateDropdown("fadPriorityPick", 0, 0, 0, Ui::kControlHeight);
    {
        int index = 0;
        for (const std::string& priority : Priorities()) {
            if (priority == item.priority) index = priority_->GetItemCount();
            priority_->AddItem(PriorityLabel(priority), priority);
        }
        priority_->SetSelectedIndex(index, false);
    }
    AddFormRow(grid, "fadPriorityRow", Tr("Priority"), priority_);

    auto whose = Ui::MakeRow("fadWhose");
    assignee_ = CreateTextInput("fadAssignee", 0, 0, 0, Ui::kControlHeight);
    assignee_->SetText(item.assignee);
    assignee_->SetPlaceholder(Tr("Nobody yet"));
    assignee_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    whose->AddChild(assignee_);
    auto take = Ui::MakePill("fadTake", Tr("Take it"), 80);
    take->SetTooltip(Tr("Put your name in; \"Save\" makes it yours"));
    take->SetDisabled(!write);
    take->onClick = [this]() {
        if (assignee_) assignee_->SetText(staff_.name);
    };
    whose->AddChild(take);
    AddFormRow(grid, "fadAssigneeRow", Tr("Assigned to"), whose);

    release_ = CreateTextInput("fadRelease", 0, 0, 0, Ui::kControlHeight);
    release_->SetText(item.releaseTarget);
    release_->SetPlaceholder(Tr("The release it is meant for - the roadmap shows it"));
    AddFormRow(grid, "fadReleaseRow", Tr("Release"), release_);

    kind_ = CreateDropdown("fadKindPick", 0, 0, 0, Ui::kControlHeight);
    for (size_t i = 0; i < Kinds().size(); ++i) {
        kind_->AddItem(KindLabel(Kinds()[i]), Kinds()[i]);
        if (Kinds()[i] == item.kind) kind_->SetSelectedIndex(static_cast<int>(i), false);
    }
    AddFormRow(grid, "fadKindRow", Tr("Kind"), kind_);

    product_ = CreateDropdown("fadProductPick", 0, 0, 0, Ui::kControlHeight);
    FillProductPicker(product_, item.product);
    AddFormRow(grid, "fadProductRow", TrC("feedback", "About"), product_);
    component_ = CreateDropdown("fadComponentPick", 0, 0, 0, Ui::kControlHeight);
    AddFormRow(grid, "fadComponentRow", Tr("Part"), component_);
    productOther_ = CreateTextInput("fadProductOther", 0, 0, 0, Ui::kControlHeight);
    productOther_->SetText(item.productOther);
    productOther_->SetPlaceholder(Tr("What \"Other\" is"));
    AddFormRow(grid, "fadProductOtherRow", Tr("Other"), productOther_);
    FillComponentPicker();
    product_->onSelectionChanged = [this](int, const DropdownItem&) { FillComponentPicker(); };

    private_ = UltraCanvasCheckbox::CreateCheckbox("fadPrivatePick", 0, 0, 0, Ui::kControlHeight,
                                                   Tr("Private: only the sender and the team read it"), item.isPrivate);
    AddFormWideRow(grid, private_);
    triage->AddChild(grid);

    for (UltraCanvasUIElement* control : {static_cast<UltraCanvasUIElement*>(status_.get()), static_cast<UltraCanvasUIElement*>(priority_.get()),
                                          static_cast<UltraCanvasUIElement*>(assignee_.get()), static_cast<UltraCanvasUIElement*>(release_.get()),
                                          static_cast<UltraCanvasUIElement*>(kind_.get()), static_cast<UltraCanvasUIElement*>(product_.get()),
                                          static_cast<UltraCanvasUIElement*>(private_.get())})
        control->SetDisabled(!write);
    // An inquiry is never on the board, and a merged item is closed where it went.
    if (item.kind == "inquiry") private_->SetDisabled(true);

    auto acts = Ui::MakeRow("fadActs");
    if (!write) {
        auto reads = Ui::MakeWrapped("fadReadOnly", Tr("Your role reads the feedback and changes nothing."), Ui::SizeSmall(), LabelVariant::Muted);
        reads->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        acts->AddChild(reads);
    } else {
        if (item.kind != "inquiry" && item.status != "duplicate") {
            auto merge = Ui::MakePill("fadMerge", Tr("Merge into another"), 150);
            merge->SetTooltip(Tr("This repeats another item: its votes move there and it is closed as a duplicate"));
            merge->onClick = [this]() { OpenMerge(); };
            acts->AddChild(merge);
        }
        auto forward = Ui::MakePill("fadForward", Tr("Forward by email"), 140);
        forward->SetTooltip(Tr("Mail this item to a colleague, who answers its sender by email"));
        forward->onClick = [this]() { OpenForward(); };
        acts->AddChild(forward);
        acts->AddStretchSpacer(1);
        auto save = Ui::MakePill("fadSave", Tr("Save"), 100, ButtonVariant::Primary);
        save->onClick = [this]() { SaveTriage(); };
        acts->AddChild(save);
    }
    triage->AddChild(acts);
    pane.AddChild(triage);

    // ----- the form as it was filled in, the private answers too -----
    if (!item.body.empty()) pane.AddChild(Ui::MakeWrapped("fadBody", item.body, Ui::SizeBody()));
    int n = 0;
    for (const auto& field : item.fields) {
        const std::string id = "fadField" + std::to_string(n++);
        pane.AddChild(Ui::MakeWrapped(id + "Caption", FieldLabel(field.first), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        auto value = Ui::MakeWrapped(id, FieldValueText(field.first, field.second), Ui::SizeBody());
        if (field.first == "code" || field.first == "output" || field.first == "api") {
            const FontStyle mono = UltraCanvasTheme::Current().Font(ThemeTextRole::Mono);
            value->SetFont(mono.fontFamily, mono.fontSize);
        }
        pane.AddChild(value);
    }
    if (!item.attachments.empty()) {
        pane.AddChild(Ui::MakeWrapped("fadFilesCaption", Tr("Files"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        pane.AddChild(Files::MakeList(
            "fadFile", window_.get(), async_, item.attachments,
            [service = Service(), id = item.id](const Attachment& a) { return service.GetAttachment(id, a.id); },
            [this](const std::string& text) { SetNotice(text); }));
    }
    if (item.duplicateOf > 0)
        pane.AddChild(Ui::MakeWrapped("fadDuplicate", TrF("Merged into item {0}.", item.duplicateOf), Ui::SizeSmall(), LabelVariant::Muted));

    // ----- the thread, the team's notes in it -----
    pane.AddChild(Ui::MakeWrapped("fadThread", Tr("Conversation"), Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    if (item.entries.empty())
        pane.AddChild(Ui::MakeWrapped("fadNoEntries", Tr("Nobody has answered yet."), Ui::SizeBody(), LabelVariant::Faint));
    for (const Entry& entry : item.entries) {
        const std::string id = "fadEntry" + std::to_string(entry.id);
        if (entry.kind == "status") {
            pane.AddChild(Ui::MakeWrapped(id, TrF("{0}, {1}: the status is now \"{2}\"", entry.authorName, DayText(entry.createdAt),
                                                  StatusLabel(entry.body)),
                                          Ui::SizeSmall(), LabelVariant::Muted));
            continue;
        }
        const bool note = entry.kind == "note";
        auto box = Ui::MakeColumn(id, 2);
        box->SetPadding(8, 10, 8, 10);
        box->SetBorders(note ? 2 : 1, note ? Ui::Roles().lineStrong : Ui::Roles().line, 8);
        if (entry.staff) box->SetBackgroundColor(note ? Ui::Roles().well : Ui::Roles().panel);
        const std::string who = note ? TrF("{0} - a note for the team", entry.authorName)
                                : entry.staff ? TrF("{0} (the team)", entry.authorName)
                                              : entry.authorName;
        box->AddChild(Ui::MakeWrapped(id + "Who", TrF("{0}, {1}", who, DayText(entry.createdAt)), Ui::SizeSmall(), LabelVariant::Muted,
                                      FontWeight::Bold));
        box->AddChild(Ui::MakeWrapped(id + "Body", entry.body, Ui::SizeBody()));
        pane.AddChild(box);
    }

    if (!write) return;
    // ----- a standard reply, and the status that goes with the answer -----
    auto quick = Ui::MakeRow("fadQuick");
    reply_ = CreateDropdown("fadReply", 0, 0, 0, Ui::kControlHeight);
    reply_->layoutItem.SetFlexGrow(3).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    reply_->SetTooltip(Tr("A standard reply fills the answer in and sets the status that goes with it; change either before sending"));
    FillReplyPicker();
    reply_->onSelectionChanged = [this](int, const DropdownItem&) { UseReply(); };
    quick->AddChild(reply_);
    thenStatus_ = CreateDropdown("fadThenStatus", 0, 0, 0, Ui::kControlHeight);
    thenStatus_->layoutItem.SetFlexGrow(2).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    thenStatus_->AddItem(Tr("Leave the status"), "");
    for (const std::string& status : StatusesOf(item.kind))
        if (status != "duplicate" && status != item.status) thenStatus_->AddItem(TrF("Set: {0}", StatusLabel(status)), status);
    thenStatus_->SetSelectedIndex(0, false);
    quick->AddChild(thenStatus_);
    pane.AddChild(quick);

    answer_ = std::make_shared<UltraCanvasTextArea>("fadAnswer", 0, 0, 0, 96);
    answer_->SetWordWrap(true);
    answer_->SetShowLineNumbers(false);
    answer_->SetHighlightSyntax(false);
    answer_->SetPlaceholder(item.isPrivate ? Tr("Answer the sender") : Tr("Answer - the sender is told, and the board shows it"));
    answer_->layoutItem.SetFlexShrink(0);
    pane.AddChild(answer_);
    auto foot = Ui::MakeRow("fadFoot");
    internal_ = UltraCanvasCheckbox::CreateCheckbox("fadInternal", 0, 0, 0, Ui::kControlHeight,
                                                    Tr("A note for the team - the sender does not see it"), false);
    internal_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    foot->AddChild(internal_);
    auto send = Ui::MakePill("fadSend", Tr("Send"), 100, ButtonVariant::Primary);
    send->onClick = [this]() { SendAnswer(); };
    foot->AddChild(send);
    pane.AddChild(foot);
}

void AdminWindow::ShowDashboard(const Stats& stats) {
    auto& pane = *widePane_;
    pane.ClearChildren();
    auto tiles = Ui::MakeRow("fanTiles", 0);
    tiles->size.height = CSSLayout::Dimension::Auto();
    tiles->layout.SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tiles->AddChild(MakeTile("fanOpen", stats.open, Tr("open items")));
    tiles->AddChild(MakeTile("fanUnassigned", stats.unassigned, Tr("open and assigned to nobody")));
    tiles->AddChild(MakeTile("fanWeek", stats.newThisWeek, Tr("came in the last seven days")));
    tiles->AddChild(MakeTile("fanAll", stats.items, Tr("items in all")));
    pane.AddChild(tiles);

    auto columns = Ui::MakeRow("fanColumns", 0);
    columns->size.height = CSSLayout::Dimension::Auto();
    columns->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start).SetFlexGap(28);

    auto kinds = MakeSection("fanKinds", Tr("Open, by kind"));
    for (size_t i = 0; i < stats.openByKind.size(); ++i)
        kinds->AddChild(MakeCountRow("fanKind" + std::to_string(i), KindPlural(stats.openByKind[i].first), stats.openByKind[i].second));
    columns->AddChild(kinds);

    auto statuses = MakeSection("fanStatuses", Tr("Everything, by status"));
    for (size_t i = 0; i < stats.byStatus.size(); ++i)
        if (stats.byStatus[i].second > 0)
            statuses->AddChild(MakeCountRow("fanStatus" + std::to_string(i), StatusLabel(stats.byStatus[i].first), stats.byStatus[i].second));
    columns->AddChild(statuses);

    auto products = MakeSection("fanProducts", Tr("Most open items"));
    for (size_t i = 0; i < stats.byProduct.size(); ++i) {
        const std::string& id = stats.byProduct[i].product;
        const Product* product = FindProduct(products_, id);
        const std::string name = product ? product->name : id == kOtherProduct ? Tr("Other") : id.empty() ? Tr("Nothing in particular") : id;
        products->AddChild(MakeCountRow("fanProduct" + std::to_string(i), name, stats.byProduct[i].open));
    }
    if (stats.byProduct.empty())
        products->AddChild(Ui::MakeWrapped("fanNoProducts", Tr("Nothing is open."), Ui::SizeBody(), LabelVariant::Faint));
    columns->AddChild(products);
    pane.AddChild(columns);
}

void AdminWindow::ShowProducts() {
    auto& pane = *widePane_;
    pane.ClearChildren();
    auto head = Ui::MakeRow("fapHead");
    auto intro = Ui::MakeWrapped("fapIntro",
                                 Tr("What the form's \"About\" list offers. An internal tool and a retired product stay here and are not offered."),
                                 Ui::SizeBody(), LabelVariant::Muted);
    intro->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    head->size.height = CSSLayout::Dimension::Auto();
    head->AddChild(intro);
    if (MayWrite()) {
        auto add = Ui::MakePill("fapAdd", Tr("Add"), 90, ButtonVariant::Primary);
        add->onClick = [this]() { OpenProduct(Product{}, true); };
        head->AddChild(add);
    }
    pane.AddChild(head);

    for (const char* kind : {"app", "library"}) {
        pane.AddChild(Ui::MakeWrapped(std::string("fapGroup") + kind, std::string(kind) == "app" ? Tr("Apps") : Tr("Framework and libraries"),
                                   Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
        for (const Product& p : products_) {
            if (p.kind != kind) continue;
            std::string line = p.id;
            if (!p.description.empty()) line += "  ·  " + p.description;
            if (!p.components.empty()) line += "  ·  " + TrN("{n} part", "{n} parts", static_cast<long long>(p.components.size()));
            if (!p.assignee.empty()) line += "  ·  " + TrF("with {0}", p.assignee);
            auto card = CreateCard("fapProduct." + p.id, p.name, line);
            card->layoutItem.SetFlexShrink(0);
            Ui::QuietCard(card);
            if (p.retired) Ui::SetCardBadge(card, CreateBadge("fapRetired." + p.id, 0, 0, Tr("Retired"), BadgeVariant::Neutral));
            else if (p.internal) Ui::SetCardBadge(card, CreateBadge("fapInternal." + p.id, 0, 0, Tr("Internal"), BadgeVariant::Warning));
            if (MayWrite()) card->onClick = [this, product = p]() { OpenProduct(product, false); };
            pane.AddChild(card);
        }
    }
}

// ===========================================================================
// Acting
// ===========================================================================
void AdminWindow::Failed(const Error& error) {
    SetNotice(error.message);
    if (error.status == 401 && SignedIn()) {
        // The session is over (an operator's lasts some hours): sign in again.
        settings_.token.clear();
        staff_ = Staff{};
        UpdateAccount();
        app_.PostToUIThread([this]() { OpenSignIn(); });
    }
}

void AdminWindow::OpenSignIn() {
    AdminDialogs::SignIn(window_.get(), settings_, [this](const AdminSettings& signedIn) {
        settings_ = signedIn;
        settings_.Save();
        SetNotice("");
        Connect();
    });
}

// The session is ended at the portal, so the token is good on no machine
// afterwards, and forgotten here at once whatever the portal answers: a
// portal that cannot be reached does not keep the window signed in.
void AdminWindow::SignOut() {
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
    settings_.Save();
    staff_ = Staff{};
    inbox_ = 0;
    items_.clear();
    cards_.clear();
    selected_ = 0;
    ++listTurn_;
    ++detailTurn_;
    list_->ClearChildren();
    widePane_->ClearChildren();
    listInfo_->SetText("");
    ShowEmptyDetail("");
    UpdateAccount();
    UpdateNav();
    SetNotice(Tr("Signed out on this machine."));
}

void AdminWindow::Connect() {
    async_.Run([service = Service()]() { return service.Me(); },
               [this](const Result<Staff>& me) {
                   if (!me) {
                       Failed(me.error);
                       return;
                   }
                   staff_ = me.Value();
                   UpdateAccount();
                   ShowView(view_);
               });
    async_.Run([service = Service()]() { return service.Products(); },
               [this](const Result<std::vector<Product>>& products) {
                   if (!products || products.Value().empty()) return;
                   products_ = products.Value();
                   FillProductFilter();
               });
    LoadReplies();
    RefreshInboxCount();
}

void AdminWindow::RefreshInboxCount() {
    if (!SignedIn()) return;
    AdminListing asked = ListingOf(View::Inbox);
    asked.listing.limit = 1;
    async_.Run([service = Service(), asked]() { return service.Items(asked); },
               [this](const Result<ItemPage>& page) {
                   if (!page) return;
                   inbox_ = page.Value().total;
                   UpdateNav();
               });
}

void AdminWindow::SaveTriage() {
    if (!status_ || detail_.id == 0) return;
    ItemChange change;
    auto differs = [](const std::string& now, const std::string& before, std::optional<std::string>& into) {
        if (now != before) into = now;
    };
    differs(ValueOf(kind_), detail_.kind, change.kind);
    // A kind that changed has statuses of its own: the service starts it at "new".
    if (!change.kind) differs(ValueOf(status_), detail_.status, change.status);
    differs(ValueOf(priority_), detail_.priority, change.priority);
    differs(Trimmed(assignee_->GetText()), detail_.assignee, change.assignee);
    differs(Trimmed(release_->GetText()), detail_.releaseTarget, change.releaseTarget);
    const std::string product = ValueOf(product_);
    const std::string other = product == kOtherProduct ? Trimmed(productOther_->GetText()) : std::string();
    const std::string component = ValueOf(component_);
    if (product != detail_.product || other != detail_.productOther || component != detail_.component) {
        change.product = product;
        change.productOther = other;
        change.component = component;
    }
    if (private_->IsChecked() != detail_.isPrivate && ValueOf(kind_) != "inquiry") change.isPrivate = private_->IsChecked();
    if (change.Empty()) {
        SetNotice(Tr("Nothing was changed."));
        return;
    }
    const int64_t id = detail_.id;
    async_.Run([service = Service(), id, change]() { return service.Update(id, change); },
               [this, id](const Result<Item>& item) {
                   if (!item) {
                       Failed(item.error);
                       return;
                   }
                   SetNotice("");
                   if (selected_ == id) ShowDetail(item.Value());
                   Reload();
                   RefreshInboxCount();
               });
}

void AdminWindow::SendAnswer() {
    if (!answer_ || detail_.id == 0) return;
    const std::string text = Trimmed(answer_->GetText());
    if (text.empty()) return;
    const int64_t id = detail_.id;
    const bool internal = internal_ && internal_->IsChecked();
    const std::string status = ValueOf(thenStatus_);
    async_.Run([service = Service(), id, text, internal, status]() { return service.AddComment(id, text, internal, status); },
               [this, id, changed = !status.empty()](const Result<Entry>& entry) {
                   if (!entry) {
                       Failed(entry.error);
                       return;
                   }
                   SetNotice("");
                   if (selected_ == id) SelectItem(id);
                   if (changed) {
                       // The lists are by status: the item may have left this one.
                       Reload();
                       RefreshInboxCount();
                   }
               });
}

void AdminWindow::LoadReplies() {
    async_.Run([service = Service()]() { return service.Replies(); },
               [this](const Result<std::vector<StandardReply>>& replies) {
                   if (!replies) return;
                   replies_ = replies.Value();
                   FillReplyPicker();
               });
}

void AdminWindow::FillReplyPicker() {
    if (!reply_) return;
    reply_->ClearItems();
    reply_->AddItem(Tr("Standard reply"), "");
    for (const StandardReply& reply : replies_)
        if (reply.For(detail_.kind)) reply_->AddItem(reply.title, reply.id);
    reply_->SetSelectedIndex(0, false);
}

void AdminWindow::UseReply() {
    if (!reply_ || !answer_ || !thenStatus_) return;
    const std::string id = ValueOf(reply_);
    for (const StandardReply& reply : replies_) {
        if (reply.id != id) continue;
        answer_->SetText(reply.Filled(detail_.language, detail_.authorName, detail_.title, ProductText(products_, detail_)), false);
        // The sender's language, when the reply is written in it; else English, and said so.
        const std::string base = detail_.language.substr(0, detail_.language.find('-'));
        const bool english = reply.LanguageFor(detail_.language) == "en";
        SetNotice(english && !base.empty() && base != "en"
                      ? TrF("This reply has no text in {0} yet: the English one is filled in.", LanguageName(detail_.language))
                      : std::string());
        if (internal_) internal_->SetChecked(false);   // a standard reply is for the sender
        // The status it sets - unless the item has it already, or its kind has none such.
        int index = 0;
        for (int i = 0; i < thenStatus_->GetItemCount(); ++i) {
            const DropdownItem* choice = thenStatus_->GetItem(i);
            if (choice && !reply.status.empty() && choice->value == reply.status) index = i;
        }
        thenStatus_->SetSelectedIndex(index, false);
        return;
    }
}

void AdminWindow::ShowReplies() {
    auto& pane = *widePane_;
    pane.ClearChildren();
    auto head = Ui::MakeRow("farHead");
    auto intro = Ui::MakeWrapped("farIntro",
                                 Tr("Texts sent with one click from an item's answer box, each with the status the item takes. In a text "
                                    "{name} becomes the sender's name, {title} the item's title and {product} what it is about."),
                                 Ui::SizeBody(), LabelVariant::Muted);
    intro->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    head->size.height = CSSLayout::Dimension::Auto();
    head->AddChild(intro);
    if (MayWrite()) {
        auto add = Ui::MakePill("farAdd", Tr("Add"), 90, ButtonVariant::Primary);
        add->onClick = [this]() { OpenReply(StandardReply{}, true); };
        head->AddChild(add);
    }
    pane.AddChild(head);
    for (const StandardReply& reply : replies_) {
        std::string kinds;
        for (const std::string& kind : reply.kinds) kinds += (kinds.empty() ? "" : ", ") + KindPlural(kind);
        if (kinds.empty()) kinds = Tr("Every kind");
        std::string languages = LanguageName("en");
        for (const auto& text : reply.texts) languages += ", " + LanguageName(text.first);
        kinds += "  ·  " + languages;
        auto card = CreateCard("farReply." + reply.id, reply.title, kinds);
        card->layoutItem.SetFlexShrink(0);
        Ui::QuietCard(card);
        if (!reply.status.empty())
            Ui::SetCardBadge(card, CreateBadge("farStatus." + reply.id, 0, 0, StatusLabel(reply.status), StatusVariant(reply.status)));
        card->AddContent(Ui::MakeWrapped("farBody." + reply.id, reply.body, Ui::SizeBody()));
        if (MayWrite()) card->onClick = [this, reply]() { OpenReply(reply, false); };
        pane.AddChild(card);
    }
    if (replies_.empty())
        pane.AddChild(Ui::MakeWrapped("farNone", Tr("No standard reply yet."), Ui::SizeBody(), LabelVariant::Faint));
}

void AdminWindow::OpenReply(const StandardReply& reply, bool isNew) {
    std::vector<std::string> taken;
    for (const StandardReply& r : replies_) taken.push_back(r.id);
    AdminDialogs::EditReply(window_.get(), Service(), reply, isNew, taken, [this]() {
        if (view_ == View::Replies) Reload();
        else LoadReplies();
    });
}

void AdminWindow::OpenForward() {
    if (detail_.id == 0) return;
    AdminDialogs::Forward(window_.get(), Service(), detail_, [this](const Item& item) {
        SetNotice(TrF("Item {0} was forwarded by email.", item.id));
        Reload();
        SelectItem(item.id);
        RefreshInboxCount();
    });
}

void AdminWindow::OpenMerge() {
    if (detail_.id == 0) return;
    AdminDialogs::Merge(window_.get(), async_, Service(), detail_, products_, [this](const Item& into) {
        SetNotice(TrF("Merged into item {0}, \"{1}\".", into.id, into.title));
        selected_ = into.id;
        Reload();
        SelectItem(into.id);
        RefreshInboxCount();
    });
}

void AdminWindow::OpenProduct(const Product& product, bool isNew) {
    AdminDialogs::EditProduct(window_.get(), Service(), product, isNew, [this](const Product&) {
        if (view_ == View::Products) Reload();
    });
}

} // namespace UltraFeedback
