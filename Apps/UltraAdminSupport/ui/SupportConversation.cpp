// Apps/UltraAdminSupport/ui/SupportConversation.cpp
// A conversation: what was asked and written, the answer, and beside it who
// is talking and what it is about.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportDialogs.h"
#include "SupportWindow.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;
using UltraFeedback::Attachment;
using UltraFeedback::Entry;
using UltraFeedback::Help;
using UltraFeedback::Item;
using UltraFeedback::ItemChange;
using UltraFeedback::kHelp;
using UltraFeedback::StandardReply;

namespace UltraAdminSupport {

void SupportWindow::LoadConversation(int64_t id) {
    const int turn = openTurn_;
    struct Got {
        Result<Item> item;
        std::string alsoOpen;
    };
    async_.Run(
        [talk = Talk(), id, answers = MayAnswer()]() {
            Got got{talk.GetItem(id), {}};
            // Whoever may answer says so to the others, and learns who was there first.
            if (got.item && got.item.Value().kind == kHelp) {
                if (answers) {
                    if (const Result<std::string> who = talk.Open(id)) got.alsoOpen = who.Value();
                } else if (got.item.Value().help) {
                    got.alsoOpen = got.item.Value().help->openedBy;
                }
            }
            return got;
        },
        [this, turn](const Got& got) {
            if (turn != openTurn_) return;
            if (got.item) {
                ShowConversation(got.item.Value(), got.alsoOpen);
                return;
            }
            ShowNothing(got.item.error.message);
            if (got.item.error.status == 401) Failed(got.item.error);
        });
}

void SupportWindow::ShowConversation(const Item& item, const std::string& alsoOpen) {
    auto& pane = StartDetail(item.kind == kHelp);
    item_ = item;
    const bool write = MayAnswer();
    AddHeading(pane, item, products_);
    if (!alsoOpen.empty()) {
        auto other = MakeBox("suAlsoOpen", TrF("{0} has this open now", alsoOpen));
        AddText(other, "suAlsoOpenText", TrF("If you answer as well, the person gets two answers. Write a note, or ask {0} first.", alsoOpen), LabelVariant::Muted);
        pane.AddChild(other);
    }
    triage_.Build(pane, item, products_, me_.AssigneeName(), write,
                  {[this]() { SaveTriage(); },
                   [this]() {
                       Dialogs::Merge(window_.get(), async_, Talk(), item_, products_, [this](const Item& into) {
                           Reload();
                           RefreshWaiting();
                           Open({Opened::Kind::Conversation, std::to_string(into.id), {}});
                           SetNotice(TrF("Merged into item {0}, \"{1}\".", into.id, into.title));
                       });
                   },
                   [this]() {
                       Dialogs::Forward(window_.get(), async_, Talk(), item_, [this](const Item& forwarded) {
                           SetNotice(TrF("Item {0} was forwarded by email.", forwarded.id));
                           Reload();
                           RefreshWaiting();
                           Open(open_, true);
                       });
                   }});
    AddQuestion(pane, window_.get(), async_, item, [talk = Talk(), id = item.id](const Attachment& file) { return talk.GetAttachment(id, file.id); },
                [this](const std::string& text) { SetNotice(text); });
    AddThread(pane, item);
    if (write) {
        answer_.Build(pane, item, UltraFeedback::ProductText(products_, item), replies_, [this](const std::string& text) { SetNotice(text); },
                      [this]() { SendAnswer(); });
        drafts_.Show(item.id, answer_);
    }
    if (item.kind == kHelp) ShowAbout(item);
}

// Who is talking, and what it is about, with what the roles open there.
void SupportWindow::ShowAbout(const Item& item) {
    const Help help = item.help.value_or(Help{});
    auto& pane = *aboutPane_;
    const Source here = Source::Conversation(item.id);
    std::string box = help.mailbox;
    for (const UltraFeedback::Mailbox& known : mailboxes_)
        if (known.name == help.mailbox) box = known.address;

    auto who = MakeBox("suWho", Tr("Who is writing"));
    AddText(who, "suTrust", TrustText(help.trust), help.trust == "nothing" ? LabelVariant::Body : LabelVariant::Muted);
    auto facts = MakeFacts("suWhoFacts");
    AddFact(facts, "suWhoEmail", Tr("Address"), help.email);
    AddFact(facts, "suWhoSince", Tr("Waits since"), help.waitingSince.empty() ? std::string() : MomentText(help.waitingSince));
    AddFact(facts, "suWhoWay", Tr("Came from"),
            help.channel == "page" ? Tr("The help page")
            : help.channel == "mail" ? (box.empty() ? Tr("A mail") : TrF("A mail to {0}", box))
            : help.channel == "team" ? Tr("The team wrote first")
                                     : std::string("UltraFeedback"));
    who->AddChild(facts);
    if (help.channel == "mail") AddText(who, "suWhoMail", Tr("Your answer goes to them as a mail from that address."), LabelVariant::Muted);
    if (me_.Opens("people") && help.trust != "nothing" && !help.trust.empty())
        AddActs(who, "suWhoActs", {{"suWhoOpen", Tr("Open the account"), [this, here]() { OpenFrom({Opened::Kind::Person, {}, here}); }}});
    pane.AddChild(who);

    auto about = MakeBox("suAboutBox", TrC("feedback", "About"));
    AddText(about, "suAboutKind", AboutKindText(help.aboutKind), LabelVariant::Muted);
    if (help.closed) AddText(about, "suAboutClosed", Tr("Which one it is belongs to a part your roles do not open."), LabelVariant::Muted);
    AddText(about, "suAboutTitle", help.aboutTitle);
    if (help.continues > 0) {
        const std::string before = std::to_string(help.continues);
        AddText(about, "suContinues", TrF("It goes on with conversation {0}, which was solved.", help.continues), LabelVariant::Muted);
        AddActs(about, "suContinuesActs", {{"suContinuesOpen", TrF("Open {0}", help.continues), [this, before]() { OpenFrom({Opened::Kind::Conversation, before, {}}); }}});
    }
    pane.AddChild(about);

    if (help.aboutKind == "order" && !help.aboutId.empty() && me_.Opens("orders"))
        async_.Run([store = Store(), id = help.aboutId]() { return store.GetOrder(id); },
                   [this, turn = openTurn_](const Result<Order>& order) {
                       if (turn == openTurn_ && order) ShowAboutOrder(order.Value());
                   });
}

void SupportWindow::ShowAboutOrder(const Order& order) {
    auto box = MakeBox("suAboutOrder", Tr("Order"));
    AddText(box, "suAoNumber", order.id, LabelVariant::Muted);
    auto facts = MakeFacts("suAboutOrderFacts");
    AddFact(facts, "suAoAmount", Tr("Price"), MoneyText(order.amount, order.currency));
    AddFact(facts, "suAoState", Tr("Status"), OrderStatusText(order.status, order.statusName));
    AddFact(facts, "suAoAt", TrC("an order", "Paid"), MomentText(order.at));
    if (!order.cycle.empty()) AddFact(facts, "suAoUntil", Tr("Paid until"), DayText(order.paidUntil));
    if (order.refunded != "0.00") AddFact(facts, "suAoRefunded", Tr("Given back"), MoneyText(order.refunded, order.currency));
    box->AddChild(facts);
    if (order.request) AddText(box, "suAoRequest", TrF("A refund of {0} was asked for and waits for a decision.", MoneyText(order.request->amount, order.request->currency)));
    std::vector<Act> acts = OrderActs(order, Source::Conversation(item_.id));
    acts.push_back({"suAoOpen", Tr("Open"), [this, id = order.id]() { OpenFrom({Opened::Kind::Order, id, {}}); }});
    AddActs(box, "suAoActs", acts);
    aboutPane_->AddChild(box);
}

// ===========================================================================
// Acting
// ===========================================================================
void SupportWindow::LoadReplies() {
    async_.Run([talk = Talk()]() { return talk.Replies(true); },
               [this, token = settings_.token](const Result<std::vector<StandardReply>>& replies) {
                   if (!replies || token != settings_.token) return;
                   replies_ = replies.Value();
                   answer_.SetReplies(replies_);
               });
}

void SupportWindow::SaveTriage() {
    if (item_.id == 0) return;
    const ItemChange change = triage_.Change();
    if (change.Empty()) {
        SetNotice(Tr("Nothing was changed."));
        return;
    }
    // Among the new ones a status takes it off the list: the one after it is opened then.
    std::optional<Opened> next;
    if (view_ == View::New && change.status && *change.status != "new") {
        next.emplace();
        for (size_t i = 0; i < cards_.size(); ++i)
            if (cards_[i].first == open_ && cards_.size() > 1) next = cards_[i + 1 < cards_.size() ? i + 1 : i - 1].first;
    }
    async_.Run([talk = Talk(), id = item_.id, change]() { return talk.Update(id, change); },
               [this, id = item_.id, next](const Result<Item>& item) {
                   if (!item) {
                       if (item.error.code == "assigned_meanwhile" && item_.id == id) {
                           Open(open_, true);
                           Reload();
                           SetNotice(Tr("A colleague took this meanwhile: nothing was changed. Who has it now stands here."));
                           return;
                       }
                       Failed(item.error);
                       return;
                   }
                   SetNotice("");
                   if (item_.id == id) Open(next && view_ == View::New ? *next : open_, true);
                   Reload();
                   RefreshWaiting();
               });
}

void SupportWindow::SendAnswer() {
    const UltraAdmin::AnswerBox::Draft draft = answer_.Written();
    if (draft.text.empty() || item_.id == 0) return;
    const int64_t id = item_.id;
    int64_t last = 0;   // the last entry that was read
    for (const Entry& entry : item_.entries) last = std::max(last, entry.id);
    answer_.SetBusy(true);
    drafts_.Sending(id);
    async_.Run([talk = Talk(), id, draft, last]() { return talk.AddComment(id, draft.text, draft.note, draft.status, last); },
               [this, id](const Result<Entry>& entry) {
                   const bool open = item_.id == id;
                   drafts_.Ended(id, static_cast<bool>(entry));
                   if (open) answer_.SetBusy(false);
                   if (!entry) {
                       if (entry.error.code == "answered_meanwhile" && open) {
                           // Two people do not answer at once: theirs is read first, this one stays in the box.
                           Open(open_, true);
                           SetNotice(Tr("A colleague answered while you were writing. Read it; yours is still here and was not sent. \"Send\" sends it all the same."));
                           return;
                       }
                       Failed(entry.error);
                       return;
                   }
                   SetNotice("");
                   if (open) {
                       answer_.Write({});
                       Open(open_, true);
                   }
                   if (view_ != View::Waiting) Reload();
                   RefreshWaiting();
               });
}

void SupportWindow::WriteTo(const Person& person) {
    Action action;
    action.id = "wr";
    action.title = Tr("Write to this person");
    action.intro = TrF("It becomes a conversation with {0}: they find it in UltraFeedback and get it by mail.", person.shownName.empty() ? person.email : person.shownName);
    action.button = Tr("Send");
    action.fields = {{"title", Tr("Title"), FieldKind::Line, {}, {}, Tr("Give it a title."), {}}, {"text", Tr("Text"), FieldKind::Area, {}, {}, Tr("Write something."), {}}};
    AskFor<Item>(
        window_.get(), async_, action,
        [talk = Talk(), account = person.id](const Values& values) { return talk.Begin(account, values.at("title"), values.at("text"), "account"); },
        [this](const Item& item) {
            OpenFrom({Opened::Kind::Conversation, std::to_string(item.id), {}});
            SetNotice(Tr("Sent."));
        });
}

} // namespace UltraAdminSupport
