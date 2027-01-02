// Apps/UltraAdminSupport/ui/SupportLists.cpp
// The list in the middle: what waits, the conversations by kind and all of
// them, the reports, the orders, the lost second factors, and what was found.
// The lists of the desk are in SupportDesk.cpp.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

using namespace UltraCanvas;
using UltraFeedback::AdminListing;
using UltraFeedback::Item;
using UltraFeedback::ItemPage;
using UltraFeedback::kHelp;

namespace UltraAdminSupport {

namespace {

constexpr int kPage = 50;   // entries a list is read by

std::shared_ptr<UltraCanvasDropdown> MakeFilter(const std::string& id) {
    auto filter = CreateDropdown(id, 0, 0, 0, Ui::kControlHeight);
    filter->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    return filter;
}

// The first `pages` pages of a list as one.
template <typename P, typename Ask>
Result<P> Pages(int pages, int size, Ask ask) {
    Result<P> all = ask(0);
    for (int n = 1; n < pages && all && static_cast<int>(all.value->rows.size()) < all.value->total; ++n) {
        Result<P> next = ask(n * size);
        if (!next) return next;
        all.value->rows.insert(all.value->rows.end(), next.value->rows.begin(), next.value->rows.end());
    }
    return all;
}

} // namespace

// ===========================================================================
// Which list
// ===========================================================================
void SupportWindow::ShowView(View view, const std::string& desk) {
    if (!SignedIn()) {
        OpenSignIn();
        return;
    }
    if (view == View::Desk && !HasDesk(desk)) view = View::Waiting;   // the roles do not open it any more
    view_ = view;
    desk_ = view_ == View::Desk ? desk : std::string();
    deskWords_.clear();
    deskEntered_ = view_ == View::Desk;
    newList_ = true;
    pages_ = 1;
    SetNotice("");
    if (navArea_ != AreaOf(desk_)) UpdateNav();   // another part of the desk unfolds
    else
        for (const Nav& nav : navs_) nav.button->SetThemeVariant(nav.view == view_ && nav.desk == desk_ ? ButtonVariant::Selected : ButtonVariant::Ghost);
    // What is open stays open behind a page.
    const bool page = IsPage(view_);
    listSide_->SetVisible(!page);
    detailPane_->SetVisible(!page);
    aboutPane_->SetVisible(!page && about_);
    page_->SetVisible(page);
    FillFilter();
    Reload();
}

// What stands over the list: its filter, or what there is to do in it.
void SupportWindow::FillFilter() {
    listHead_->ClearChildren();
    filter_.reset();
    deskHead_.clear();   // filled when the list is there: the portal says what belongs over it
    std::vector<std::pair<std::string, std::string>> choices;
    switch (view_) {
        case View::Help:
        case View::Errors:
        case View::Wishes:
        case View::Inquiries:
            if (!chosen_.count(view_)) chosen_[view_] = "ours";
            choices = {{"ours", Tr("Open: yours and nobody's")}, {"new", Tr("New")}, {"open", Tr("Everything open")}, {"", Tr("Everything")}};
            break;
        case View::Reports:
            if (!chosen_.count(view_)) chosen_[view_] = "open";
            choices = {{"open", ReportStateText("open")}, {"resolved", ReportStateText("resolved")}, {"dismissed", ReportStateText("dismissed")}, {"", Tr("Everything")}};
            break;
        case View::Orders:
            choices = {{"", Tr("Every order that was paid")}};
            for (const auto& state : orderStates_) choices.emplace_back(state.first, OrderStatusText(state.first, state.second));
            break;
        case View::People: {
            AddText(listHead_, "suPeopleIntro", Tr("There is no list of all people. Open an account from a conversation, an order or a report - or by its exact address, and say why."),
                    LabelVariant::Muted);
            auto open = Ui::MakePill("suOpenAccount", Tr("Open an account..."), 160);
            open->onClick = [this]() { AskForAccount(); };
            listHead_->AddChild(open);
            break;
        }
        case View::Everything: FillEverythingFilter(); break;
        default: break;
    }
    if (!choices.empty()) {
        filter_ = MakeFilter("suFilter");
        int index = 0;
        for (const auto& choice : choices) {
            if (choice.first == chosen_[view_]) index = filter_->GetItemCount();
            filter_->AddItem(choice.second, choice.first);
        }
        filter_->SetSelectedIndex(index, false);
        filter_->onSelectionChanged = [this](int, const DropdownItem& item) {
            chosen_[view_] = item.value;
            newList_ = true;
            pages_ = 1;
            Reload();
        };
        auto row = Ui::MakeRow("suFilterRow");
        row->AddChild(filter_);
        listHead_->AddChild(row);
    }
    // Questions come in by mail too: those of one mailbox alone.
    if (view_ == View::Help && !mailboxes_.empty()) {
        auto boxes = MakeFilter("suMailbox");
        boxes->AddItem(Tr("However they came in"), "");
        int index = 0;
        for (const UltraFeedback::Mailbox& box : mailboxes_) {
            if (box.name == mailbox_) index = boxes->GetItemCount();
            boxes->AddItem(TrF("Mails to {0}", box.address), box.name);
        }
        boxes->SetSelectedIndex(index, false);
        boxes->onSelectionChanged = [this](int, const DropdownItem& item) {
            mailbox_ = item.value;
            newList_ = true;
            pages_ = 1;
            Reload();
        };
        auto row = Ui::MakeRow("suMailboxRow");
        row->AddChild(boxes);
        listHead_->AddChild(row);
    }
    // A file somebody shared is reported by its link: it has no page here.
    if (view_ == View::Reports && me_.May("reports.handle")) {
        auto shared = Ui::MakePill("suSharedFile", Tr("Stop a shared file..."), 160);
        shared->onClick = [this]() { StopShared(); };
        listHead_->AddChild(shared);
    }
    listHead_->SetVisible(view_ == View::People || view_ == View::Everything || !choices.empty());
}

void SupportWindow::FillEverythingFilter() {
    auto words = CreateTextInput("suWords", 0, 0, 0, Ui::kControlHeight);
    words->SetPlaceholder(Tr("Words in a conversation, the private ones too"));
    words->SetText(everything_.query);
    words->onEnterPressed = [this](const std::string& text) {
        app_.PostToUIThread([this, text]() { LookForWords(Trimmed(text)); });
        return true;
    };
    listHead_->AddChild(words);

    using Choices = std::vector<std::pair<std::string, std::string>>;   // the value and the text; no text: a line between two groups
    auto add = [this](const Container& row, const std::string& id, std::string UltraFeedback::Listing::* field, const Choices& choices) {
        auto filter = MakeFilter(id);
        int index = 0;
        for (const auto& choice : choices) {
            if (choice.second.empty()) {
                filter->AddSeparator();
                continue;
            }
            if (choice.first == everything_.*field) index = filter->GetItemCount();
            filter->AddItem(choice.second, choice.first);
        }
        filter->SetSelectedIndex(index, false);
        filter->onSelectionChanged = [this, field](int, const DropdownItem& item) {
            everything_.*field = item.value;
            newList_ = true;
            pages_ = 1;
            Reload();
        };
        row->AddChild(filter);
    };
    Choices kinds = {{"", Tr("Every kind")}, {kHelp, UltraFeedback::KindPlural(kHelp)}};
    for (const std::string& kind : UltraFeedback::Kinds()) kinds.emplace_back(kind, UltraFeedback::KindPlural(kind));
    Choices products = {{"", Tr("Every app and library")}};
    for (const char* kind : {"app", "library"}) {
        products.emplace_back();
        for (const UltraFeedback::Product& product : products_)
            if (product.kind == kind) products.emplace_back(product.id, product.name);
    }
    products.emplace_back();
    products.emplace_back(UltraFeedback::kOtherProduct, Tr("Other"));
    Choices states = {{"", Tr("Every status")}, {"open", TrC("feedback items", "Open")}};
    for (const std::string& status : UltraFeedback::AllStatuses()) states.emplace_back(status, UltraFeedback::StatusLabel(status));
    auto first = Ui::MakeRow("suFilterRow1");
    add(first, "suKind", &UltraFeedback::Listing::kind, kinds);
    add(first, "suProduct", &UltraFeedback::Listing::product, products);
    auto second = Ui::MakeRow("suFilterRow2");
    add(second, "suStatus", &UltraFeedback::Listing::status, states);
    add(second, "suSort", &UltraFeedback::Listing::sort,
        {{"new", Tr("Newest first")}, {"old", Tr("Oldest first")}, {"active", Tr("Latest activity first")}, {"top", Tr("Most votes first")}});
    listHead_->AddChild(first);
    listHead_->AddChild(second);
}

// The conversations with those words in them, whatever was chosen over the list before.
void SupportWindow::LookForWords(const std::string& words) {
    if (view_ != View::Everything) {
        everything_ = UltraFeedback::Listing{};
        everything_.sort = "new";
    }
    everything_.query = words;
    ShowView(View::Everything);
}

void SupportWindow::Reload() {
    if (!SignedIn()) return;
    const int turn = ++listTurn_;
    switch (view_) {
        case View::Waiting:
            ShowWaiting();
            RefreshWaiting();
            return;
        case View::New:
        case View::Mine:
        case View::Help:
        case View::Errors:
        case View::Wishes:
        case View::Inquiries:
        case View::Everything: LoadConversations(); return;
        case View::Replies:
        case View::Products:
        case View::Numbers: LoadPage(); return;
        case View::Reports:
            listInfo_->SetText(Tr("Loading…"));
            async_.Run([store = Store(), state = chosen_[view_], pages = pages_]() {
                           return Pages<Page<ReportRow>>(pages, kPage, [&](int offset) { return store.Reports(state, offset, kPage); });
                       },
                       [this, turn](const Result<Page<ReportRow>>& page) {
                           if (turn != listTurn_) return;
                           if (page) ShowReports(page.Value());
                           else ListFailed(page.error);
                       });
            return;
        case View::Orders:
            listInfo_->SetText(Tr("Loading…"));
            async_.Run(
                [store = Store(), state = chosen_[view_], pages = pages_]() {
                    // The refunds that wait stand over the orders; a refusal of either is the list's.
                    return std::make_pair(store.RefundRequests(), Pages<OrderPage>(pages, kPage, [&](int offset) { return store.Orders(state, offset, kPage); }));
                },
                [this, turn](const std::pair<Result<std::vector<RefundRequest>>, Result<OrderPage>>& got) {
                    if (turn != listTurn_) return;
                    if (!got.first) ListFailed(got.first.error);
                    else if (!got.second) ListFailed(got.second.error);
                    else ShowOrders(got.first.Value(), got.second.Value());
                });
            return;
        case View::People:
            listInfo_->SetText(Tr("Loading…"));
            async_.Run([store = Store()]() { return store.Factors(); },
                       [this, turn](const Result<std::vector<FactorRemoval>>& factors) {
                           if (turn != listTurn_) return;
                           if (factors) ShowPeople(factors.Value());
                           else ListFailed(factors.error);
                       });
            return;
        case View::Desk: {
            listInfo_->SetText(Tr("Loading…"));
            std::optional<std::string> filter;
            if (const auto chosen = deskFilter_.find(desk_); chosen != deskFilter_.end()) filter = chosen->second;
            async_.Run([store = Store(), kind = desk_, filter, words = deskWords_, pages = pages_]() {
                           return Pages<DeskList>(pages, kPage, [&](int offset) { return store.GetDeskList(kind, filter, words, offset, kPage); });
                       },
                       [this, turn](const Result<DeskList>& list) {
                           if (turn != listTurn_) return;
                           if (list) ShowDeskList(list.Value());
                           else ListFailed(list.error);
                       });
            return;
        }
        case View::Found:
            listInfo_->SetText(Tr("Looking…"));
            async_.Run([store = Store(), text = found_]() { return store.Search(text); },
                       [this, turn](const Result<Found>& found) {
                           if (turn != listTurn_) return;
                           if (found) ShowFound(found.Value());
                           else ListFailed(found.error);
                       });
            return;
    }
}

// ===========================================================================
// The entries
// ===========================================================================
void SupportWindow::ClearList(const std::string& info) {
    listPlace_ = std::exchange(newList_, false) ? 0 : list_->GetVerticalScrollPosition();
    list_->ClearChildren();
    cards_.clear();
    waitingShown_.clear();
    listInfo_->SetText(info);
}

void SupportWindow::ListFailed(const Error& error) {
    if (newList_) ClearList("");   // what stands there is another one's
    else listInfo_->SetText("");
    Failed(error);
}

void SupportWindow::ListFilled(int shown, int total) {
    if (total > shown && shown > 0) {
        auto row = Ui::MakeRow("suMoreRow");
        auto more = Ui::MakePill("suMore", Tr("Show more"), 120);
        more->onClick = [this]() {
            ++pages_;
            app_.PostToUIThread([this]() { Reload(); });
        };
        row->AddChild(more);
        row->AddStretchSpacer(1);
        list_->AddChild(row);
    }
    if (listPlace_ > 0) list_->ScrollToVertical(listPlace_);
}

void SupportWindow::AddGroup(const std::string& id, const std::string& text) {
    list_->AddChild(Ui::MakeWrapped(id, text, Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
}

void SupportWindow::AddRow(const Opened& what, const std::string& title, const std::string& line, const std::string& badge, BadgeVariant variant) {
    const std::string id = "suRow" + std::to_string(cards_.size());
    auto card = MakeEntry(id, title, line, [this, what]() {
        trail_.clear();
        Open(what);
    });
    if (!badge.empty()) Ui::SetCardBadge(card, CreateBadge(id + ".badge", 0, 0, badge, variant));
    card->SetSelected(what == open_);
    cards_.emplace_back(what, card.get());
    list_->AddChild(card);
}

void SupportWindow::MarkOpen() {
    for (const auto& card : cards_) card.second->SetSelected(card.first == open_);
}

void SupportWindow::AddOrderRow(const OrderRow& order) {
    AddRow({Opened::Kind::Order, order.id, {}}, order.name.empty() ? order.app : order.name,
           MoneyText(order.amount, order.currency) + "  ·  " + DayText(order.at) + (order.email.empty() ? "" : "  ·  " + order.email), OrderStatusText(order.status, order.statusName),
           order.status == "chargeback" ? BadgeVariant::Danger : order.status == "paid" ? BadgeVariant::Neutral : BadgeVariant::Warning);
}

void SupportWindow::AddConversationRow(const ConversationRow& row) {
    Item item;
    item.kind = row.kind;
    item.status = row.status;
    AddRow({Opened::Kind::Conversation, std::to_string(row.id), {}}, row.title, UltraFeedback::KindLabel(row.kind) + "  ·  " + AgeText(row.updatedAt),
           UltraFeedback::StatusLabel(item, true), UltraFeedback::StatusVariant(row.status));
}

void SupportWindow::AddReportRow(const ReportRow& row) {
    AddRow({Opened::Kind::Report, std::to_string(row.id), {}}, TrF("{0}: {1}", ReportAboutText(row.about, row.aboutName), row.targetName), row.kind + "  ·  " + AgeText(row.at),
           row.state == "open" ? std::string() : ReportStateText(row.state, row.stateName));
}

// Everything this operator decides, the longest waiting first, whatever it is.
void SupportWindow::ShowWaiting() {
    struct Row {
        const WaitingGroup* group;
        const WaitingEntry* entry;
    };
    std::vector<Row> rows;
    int total = 0;
    for (const WaitingGroup& group : waiting_.groups) {
        if (!group.yours) continue;
        total += group.count;
        for (const WaitingEntry& entry : group.entries) rows.push_back({&group, &entry});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.entry->since < b.entry->since; });
    const auto lineOf = [](const Row& row) {
        std::string line = WaitingKindText(*row.group);
        std::string by = row.entry->by;
        if (row.group->kind == "verify") {   // what there is to do, in words the desk knows
            std::string said;
            for (size_t from = 0; from < by.size();) {
                const size_t to = std::min(by.find(", ", from), by.size());
                said += (said.empty() ? "" : ", ") + DeskText(by.substr(from, to - from));
                from = to + 2;
            }
            by = said;
        }
        if (!by.empty()) line += "  ·  " + by;
        return line + "  ·  " + AgeText(row.entry->since);
    };
    // It is read every minute. What is the same stays as it is, under the
    // mouse and with the keyboard on it; only how long it waits goes on.
    std::string now = me_.id;
    for (const Row& row : rows)
        for (const std::string& part : {row.entry->id, row.entry->title, row.entry->by, row.entry->target.kind, row.entry->target.id}) now += part + '\n';
    for (const std::string& notice : waiting_.notices) now += notice + '\n';
    for (const DeskKind& kind : kinds_) now += kind.kind + '\n';   // what opens here
    now += std::to_string(total);
    if (now == waitingShown_ && cards_.size() == rows.size()) {
        for (size_t i = 0; i < rows.size(); ++i) cards_[i].second->SetSubtitle(lineOf(rows[i]));
        return;
    }
    ClearList("");
    waitingShown_ = now;
    for (const Row& row : rows) {
        AddRow(Here(row.entry->target).value_or(Opened{Opened::Kind::Elsewhere, row.entry->id, {}, {}}), row.entry->title, lineOf(row));
    }
    for (size_t i = 0; i < waiting_.notices.size(); ++i)
        list_->AddChild(Ui::MakeWrapped("suWaitNote" + std::to_string(i), waiting_.notices[i], Ui::SizeSmall(), LabelVariant::Muted));
    ListFilled();
    if (me_.id.empty()) return;
    listInfo_->SetText(rows.empty() ? Tr("Nothing waits for you.")
                       : total > static_cast<int>(rows.size())
                           ? TrF("The longest waiting {0} of {1}.", rows.size(), total)
                           : TrN("{n} entry, the longest waiting first", "{n} entries, the longest waiting first", static_cast<long long>(rows.size())));
}

void SupportWindow::LoadConversations() {
    const int turn = ++listTurn_;
    listInfo_->SetText(Tr("Loading…"));
    const std::string chosen = view_ == View::Mine ? "open" : view_ == View::New ? "new" : chosen_[view_];
    std::vector<std::string> kinds;
    switch (view_) {
        case View::Help: kinds = {kHelp}; break;
        case View::Errors: kinds = {"error"}; break;
        case View::Wishes: kinds = {"feature", "proposal"}; break;
        case View::Inquiries: kinds = {"inquiry"}; break;
        default: kinds = {""}; break;
    }
    AdminListing asked;
    asked.help = true;
    asked.listing.status = chosen == "ours" ? "open" : chosen;
    asked.listing.sort = chosen.empty() ? "new" : "old";   // what is open: the longest first
    asked.listing.limit = kPage;
    // What a colleague has taken is theirs.
    asked.byAssignee = view_ == View::Mine || chosen == "ours";
    asked.assignee = asked.byAssignee ? me_.AssigneeName() : std::string();
    asked.orNobody = chosen == "ours";
    if (view_ == View::Help) asked.mailbox = mailbox_;
    if (view_ == View::Everything) {
        asked.listing = everything_;
        asked.listing.limit = kPage;
        kinds = {everything_.kind};
    }
    async_.Run(
        [talk = Talk(), asked, kinds, pages = pages_]() mutable {
            ItemPage all;
            for (const std::string& kind : kinds) {
                asked.listing.kind = kind;
                int total = 0;
                for (int n = 0; n < pages && (n == 0 || n * kPage < total); ++n) {
                    asked.listing.offset = n * kPage;
                    Result<ItemPage> page = talk.Items(asked);
                    if (!page) return page;
                    total = page.Value().total;
                    all.items.insert(all.items.end(), page.Value().items.begin(), page.Value().items.end());
                }
                all.total += total;
            }
            if (kinds.size() == 1) return Result<ItemPage>::Succeed(std::move(all));   // in the service's order
            const bool old = asked.listing.sort == "old";
            std::stable_sort(all.items.begin(), all.items.end(),
                             [old](const Item& a, const Item& b) { return old ? a.createdAt < b.createdAt : a.createdAt > b.createdAt; });
            // Of two kinds only so many as each was read: after them one that was not read yet may come first.
            if (all.items.size() > static_cast<size_t>(pages * kPage)) all.items.resize(static_cast<size_t>(pages * kPage));
            return Result<ItemPage>::Succeed(std::move(all));
        },
        [this, turn](const Result<ItemPage>& page) {
            if (turn != listTurn_) return;
            if (page) ShowConversations(page.Value().items, page.Value().total);
            else ListFailed(page.error);
        });
}

void SupportWindow::ShowConversations(const std::vector<Item>& items, int total) {
    if (view_ == View::New && std::exchange(new_, total) != total) UpdateNav();
    ClearList("");
    for (const Item& item : items) {
        std::string line = item.kind == kHelp ? item.authorName : UltraFeedback::KindLabel(item.kind) + "  ·  " + item.authorName;
        const std::string product = UltraFeedback::ProductText(products_, item);
        if (!product.empty()) line += "  ·  " + product;
        if (item.help && !item.help->aboutTitle.empty()) line += "  ·  " + item.help->aboutTitle;
        if (item.votes > 1) line += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);   // the first is the sender's own
        line += "  ·  " + AgeText(item.help && !item.help->waitingSince.empty() ? item.help->waitingSince : item.createdAt);
        if (!item.assignee.empty()) line += "  ·  " + TrF("with {0}", item.assignee);
        if (item.isPrivate && item.kind != kHelp && item.kind != "inquiry") line += "  ·  " + Tr("Private");   // those two always are
        if (item.help && !item.help->openedBy.empty()) line += "  ·  " + TrF("{0} has it open", item.help->openedBy);
        // What the list is not already about: the priority when it is pressing, else the status.
        const bool pressing = item.priority == "urgent" || item.priority == "high";
        AddRow({Opened::Kind::Conversation, std::to_string(item.id), {}}, item.title, line,
               pressing ? PriorityLabel(item.priority) : view_ == View::New ? std::string() : UltraFeedback::StatusLabel(item, true),
               pressing ? PriorityVariant(item.priority) : UltraFeedback::StatusVariant(item.status));
    }
    ListFilled(static_cast<int>(items.size()), total);
    if (items.empty())
        listInfo_->SetText(view_ == View::Mine ? Tr("No open conversation is assigned to you.")
                           : view_ == View::New ? Tr("Nothing new. Everything that came in has been looked at.")
                           : view_ == View::Everything ? Tr("Nothing matches.")
                                                       : Tr("Nothing here."));
    else if (total > static_cast<int>(items.size())) listInfo_->SetText(TrF("The first {0} of {1}.", items.size(), total));
    else listInfo_->SetText(TrN("{n} conversation", "{n} conversations", static_cast<long long>(items.size())));
}

void SupportWindow::ShowReports(const Page<ReportRow>& page) {
    ClearList("");
    for (const ReportRow& row : page.rows) AddReportRow(row);
    ListFilled(static_cast<int>(page.rows.size()), page.total);
    if (page.rows.empty()) listInfo_->SetText(Tr("Nothing here."));
    else if (page.total > static_cast<int>(page.rows.size())) listInfo_->SetText(TrF("The first {0} of {1}.", page.rows.size(), page.total));
    else listInfo_->SetText(TrN("{n} report", "{n} reports", static_cast<long long>(page.rows.size())));
}

void SupportWindow::ShowOrders(const std::vector<RefundRequest>& requests, const OrderPage& page) {
    if (orderStates_.empty() && !page.states.empty()) {
        orderStates_ = page.states;
        FillFilter();
    }
    ClearList("");
    if (!requests.empty()) AddGroup("suRefundsHead", Tr("Refunds that were asked for"));
    for (const RefundRequest& request : requests)
        AddRow({Opened::Kind::Order, request.order, {}}, TrF("{0}: {1}", request.name, MoneyText(request.amount, request.currency)),
               request.yours ? TrF("You asked for it  ·  {0}", AgeText(request.askedAt)) : TrF("{0} asked for it  ·  {1}", request.askedBy, AgeText(request.askedAt)));
    if (!requests.empty()) AddGroup("suOrdersHead", Tr("Orders"));
    for (const OrderRow& order : page.rows) AddOrderRow(order);
    ListFilled(static_cast<int>(page.rows.size()), page.total);
    if (page.rows.empty() && requests.empty()) listInfo_->SetText(Tr("Nothing here."));
    else if (page.total > static_cast<int>(page.rows.size())) listInfo_->SetText(TrF("The latest {0} of {1}.", page.rows.size(), page.total));
    else listInfo_->SetText(TrN("{n} order", "{n} orders", static_cast<long long>(page.rows.size())));
}

void SupportWindow::ShowPeople(const std::vector<FactorRemoval>& factors) {
    factors_ = factors;
    ClearList(factors.empty() ? Tr("No lost second factor waits.") : std::string());
    if (!factors.empty()) AddGroup("suFactorsHead", Tr("Lost second factors"));
    for (const FactorRemoval& removal : factors)
        AddRow({Opened::Kind::Factor, std::to_string(removal.id), {}}, removal.email,
               removal.waitsFor == "person" ? TrF("Off on {0}, unless they stop it", MomentText(removal.dueAt))
                                            : TrF("{0} asked for it  ·  {1}", removal.askedBy, AgeText(removal.askedAt)),
               removal.waitsFor == "person" ? TrC("a lost second factor", "Confirmed") : Tr("To confirm"), removal.waitsFor == "person" ? BadgeVariant::Neutral : BadgeVariant::Warning);
}

void SupportWindow::ShowFound(const Found& found) {
    ClearList(found.Empty() ? TrF("Nothing is exactly \"{0}\". Names and parts of an address are not searched.", found_) : TrF("Found for \"{0}\"", found_));
    if (!found.people.empty()) AddGroup("suFoundPeople", Tr("People"));
    for (const FoundPerson& person : found.people) {
        // Somebody's page is opened with a reason, which the audit log keeps.
        auto card = MakeEntry("suFoundPerson" + person.id, person.name.empty() ? person.email : person.name, person.email,
                              [this, person]() { AskForAccount(person.id, person.email); });
        list_->AddChild(card);
    }
    if (!found.orders.empty()) AddGroup("suFoundOrders", Tr("Orders"));
    for (const OrderRow& order : found.orders) AddOrderRow(order);
    if (!found.conversations.empty()) AddGroup("suFoundTalks", Tr("Conversations"));
    for (const ConversationRow& row : found.conversations) AddConversationRow(row);
    if (!found.reports.empty()) AddGroup("suFoundReports", Tr("Reports"));
    for (const ReportRow& row : found.reports) AddReportRow(row);
    if (me_.Opens("feedback")) {
        auto row = Ui::MakeRow("suWordsRow");
        auto words = Ui::MakePill("suLookForWords", Tr("Look for these words in the conversations"), 160);
        words->onClick = [this]() { app_.PostToUIThread([this]() { LookForWords(found_); }); };
        row->AddChild(words);
        row->AddStretchSpacer(1);
        list_->AddChild(row);
    }
}

// ===========================================================================
// What is open
// ===========================================================================
void SupportWindow::Open(const Opened& what, bool again) {
    const bool another = !(what == open_);
    if (!again && another) SetNotice("");   // it was about what was open before
    open_ = what;
    if (another) StartDetail(about_);       // and so were the buttons there: what is marked and what they act on is one thing
    ++openTurn_;
    MarkOpen();
    switch (what.kind) {
        case Opened::Kind::Nothing: ShowNothing(""); return;
        case Opened::Kind::Conversation: LoadConversation(std::atoll(what.id.c_str())); return;
        case Opened::Kind::Person: LoadPerson(what.id, what.from); return;
        case Opened::Kind::Order: LoadOrder(what.id); return;
        case Opened::Kind::Report: LoadReport(std::atoll(what.id.c_str())); return;
        case Opened::Kind::Factor:
            async_.Run([store = Store()]() { return store.Factors(); },
                       [this, turn = openTurn_, id = std::atoll(what.id.c_str())](const Result<std::vector<FactorRemoval>>& factors) {
                           if (turn != openTurn_) return;
                           if (!factors) {
                               Failed(factors.error);
                               return;
                           }
                           for (const FactorRemoval& removal : factors.Value())
                               if (removal.id == id) {
                                   ShowFactor(removal);
                                   return;
                               }
                           ShowNothing(Tr("This was decided meanwhile."));
                       });
            return;
        case Opened::Kind::Desk: LoadDeskSheet(what); return;
        case Opened::Kind::Elsewhere: break;
    }
    // Something of a newer portal's, or of one that has no desk yet: decided on its own page.
    for (const WaitingGroup& group : waiting_.groups)
        for (const WaitingEntry& entry : group.entries) {
            if (entry.id != what.id) continue;
            auto& pane = StartDetail();
            pane.AddChild(Ui::MakeWrapped("suElseTitle", entry.title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
            pane.AddChild(Ui::MakeWrapped("suElseLine", WaitingKindText(group) + (entry.by.empty() ? "" : "  ·  " + entry.by) + "  ·  " + AgeText(entry.since),
                                          Ui::SizeSmall(), LabelVariant::Muted));
            auto box = MakeBox("suElseBox", Tr("Decided in the browser"));
            AddText(box, "suElseText", Tr("This is done on the store's operator pages. Sign in there with the same account."), LabelVariant::Muted);
            AddActs(box, "suElseActs", {{"suElseOpen", Tr("Open in the browser"), [url = entry.url]() { OpenURL(url); }, ButtonVariant::Primary}});
            pane.AddChild(box);
            return;
        }
    ShowNothing(Tr("This was decided meanwhile."));
}

void SupportWindow::OpenFrom(const Opened& what) {
    trail_.push_back(open_);
    Open(what);
}

std::optional<SupportWindow::Opened> SupportWindow::Here(const Target& target) const {
    if (target.kind == "conversation" && me_.Opens("feedback")) return Opened{Opened::Kind::Conversation, target.id, {}, {}};
    if ((target.kind == "refund" || target.kind == "order") && me_.Opens("orders")) return Opened{Opened::Kind::Order, target.id, {}, {}};
    if (target.kind == "report" && me_.Opens("reports")) return Opened{Opened::Kind::Report, target.id, {}, {}};
    if (target.kind == "factor" && me_.Opens("people")) return Opened{Opened::Kind::Factor, target.id, {}, {}};
    if (HasDesk(target.kind)) return Opened{Opened::Kind::Desk, target.id, {}, target.kind};
    return std::nullopt;
}

std::string SupportWindow::NameOf(const Opened& what) const {
    switch (what.kind) {
        case Opened::Kind::Conversation: return Tr("Back to the conversation");
        case Opened::Kind::Person: return Tr("Back to the person");
        case Opened::Kind::Order: return Tr("Back to the order");
        case Opened::Kind::Report: return Tr("Back to the report");
        default: return Tr("Back");
    }
}

// The pane emptied for what opens in it, with the way back.
UltraCanvasContainer& SupportWindow::StartDetail(bool withAbout) {
    drafts_.Keep(item_.id, answer_);
    triage_.Clear();
    answer_.Clear();
    item_ = Item{};
    shownSheet_ = Opened{};
    detailPane_->ClearChildren();
    aboutPane_->ClearChildren();
    about_ = withAbout;
    aboutPane_->SetVisible(about_ && !IsPage(view_));
    if (!trail_.empty()) {
        auto row = Ui::MakeRow("suBackRow");
        auto back = Ui::MakePill("suBack", "‹ " + NameOf(trail_.back()), 120, ButtonVariant::Ghost);
        back->onClick = [this]() {
            app_.PostToUIThread([this]() {
                if (trail_.empty()) return;
                const Opened before = trail_.back();
                trail_.pop_back();
                Open(before);
            });
        };
        row->AddChild(back);
        row->AddStretchSpacer(1);
        detailPane_->AddChild(row);
    }
    return *detailPane_;
}

void SupportWindow::ShowNothing(const std::string& text) {
    auto& pane = StartDetail();
    if (!text.empty()) pane.AddChild(Ui::MakeWrapped("suNothing", text, Ui::SizeBody(), LabelVariant::Muted));
}

} // namespace UltraAdminSupport
