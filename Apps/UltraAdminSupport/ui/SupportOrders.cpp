// Apps/UltraAdminSupport/ui/SupportOrders.cpp
// An order: its payments, the money given back - by whoever may, up to what
// they give back alone, and asked for above that -, a recurring payment
// ended, and the decision on a refund that was asked for.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <random>

using namespace UltraCanvas;

namespace UltraAdminSupport {

namespace {

// What becomes of the licence, as it was asked for.
std::string LicenceText(const std::optional<bool>& revoke) {
    if (!revoke) return Tr("Taken back when everything is given back");
    return *revoke ? TrC("a licence", "Taken back") : Tr("Stays with the buyer");
}

// A refund keeps its own until the store says it is made, also when the
// dialog is opened again: one whose answer was lost is not made twice.
std::string Once() {
    static const char* const digits = "0123456789abcdef";
    std::random_device device;
    std::string out;
    for (int i = 0; i < 24; ++i) out += digits[device() & 15u];
    return out;
}

} // namespace

void SupportWindow::LoadOrder(const std::string& id) {
    async_.Run([store = Store(), id]() { return store.GetOrder(id); },
               [this, turn = openTurn_](const Result<UltraAdmin::Order>& order) {
                   if (turn != openTurn_) return;
                   if (order) {
                       ShowOrder(order.Value());
                       return;
                   }
                   ShowNothing(order.error.message);
                   if (order.error.status == 401) Failed(order.error);
               });
}

// What may be done to it, wherever it is shown.
std::vector<Act> SupportWindow::OrderActs(const UltraAdmin::Order& order, const Source& from) {
    std::vector<Act> acts;
    if (order.request && order.May("decide")) {
        acts.push_back({"suOrMake", Tr("Make the refund..."), [this, request = *order.request]() { WithFactor([this, request]() { DecideRefund(request, true); }); }, ButtonVariant::Primary});
        acts.push_back({"suOrDecline", Tr("Decline it..."), [this, request = *order.request]() { DecideRefund(request, false); }});
    } else if (!order.request && order.May("refund")) {
        acts.push_back({"suOrRefund", Tr("Give money back..."), [this, order, from]() { WithFactor([this, order, from]() { GiveBack(order, from); }); }});
    }
    if (order.request && order.request->yours)
        acts.push_back({"suOrWithdraw", Tr("Take the request back"), [this, id = order.request->id]() {
                            async_.Run([store = Store(), id]() { return store.WithdrawRefund(id); },
                                       [this](const Result<UltraAdmin::Order>& now) {
                                           if (!now) {
                                               Failed(now.error);
                                               return;
                                           }
                                           SetNotice(Tr("The request was taken back."));
                                           GotOrder(now.Value());
                                       });
                        }});
    if (order.May("end_recurring")) acts.push_back({"suOrEnd", Tr("End the recurring payment..."), [this, order]() { EndRecurring(order); }});
    return acts;
}

void SupportWindow::ShowOrder(const UltraAdmin::Order& order) {
    auto& pane = StartDetail();
    pane.AddChild(Ui::MakeWrapped("suOrderTitle", order.name.empty() ? order.app : order.name, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    pane.AddChild(Ui::MakeWrapped("suOrderLine", TrF("Order {0}", order.id) + (order.publisher.empty() ? "" : "  ·  " + order.publisher), Ui::SizeSmall(), LabelVariant::Muted));

    if (order.request) {
        const RefundRequest& request = *order.request;
        auto box = MakeBox("suOrRequest", Tr("A refund was asked for"));
        auto facts = MakeFacts("suOrRequestFacts");
        AddFact(facts, "suOqAmount", Tr("Amount"), MoneyText(request.amount, request.currency));
        AddFact(facts, "suOqBy", Tr("Asked for by"), TrF("{0}, {1}", request.askedBy, MomentText(request.askedAt)));
        AddFact(facts, "suOqLicence", Tr("Licence"), LicenceText(request.revoke));
        AddFact(facts, "suOqWhy", Tr("Why"), request.note);
        box->AddChild(facts);
        if (request.yours) AddText(box, "suOqYours", Tr("You asked for it: somebody who manages the money decides."), LabelVariant::Muted);
        if (request.conversation > 0 && me_.Opens("feedback"))
            AddActs(box, "suOqActs", {{"suOqTalk", Tr("Read the conversation"),
                                       [this, id = std::to_string(request.conversation)]() { OpenFrom({Opened::Kind::Conversation, id, {}}); }}});
        pane.AddChild(box);
    }

    auto box = MakeBox("suOrderBox", Tr("Order"));
    auto facts = MakeFacts("suOrderFacts");
    AddFact(facts, "suOrAmount", Tr("Price"), MoneyText(order.amount, order.currency));
    AddFact(facts, "suOrStatus", Tr("Status"), OrderStatusText(order.status, order.statusName));
    AddFact(facts, "suOrAt", TrC("an order", "Paid"), MomentText(order.at));
    AddFact(facts, "suOrEmail", Tr("Paid under"), order.email);
    if (order.receiptNo > 0) AddFact(facts, "suOrReceipt", Tr("Receipt"), std::to_string(order.receiptNo));
    AddFact(facts, "suOrProvider", Tr("Paid with"), order.provider);
    AddFact(facts, "suOrTransaction", Tr("Transaction"), order.transaction);
    AddFact(facts, "suOrLicence", Tr("Licence"), order.licenceId);
    if (!order.revokedAt.empty()) AddFact(facts, "suOrRevoked", Tr("Licence taken back"), MomentText(order.revokedAt) + "  ·  " + order.revokedReason);
    if (!order.cycle.empty()) {
        AddFact(facts, "suOrUntil", Tr("Paid until"), DayText(order.paidUntil));
        AddFact(facts, "suOrValid", Tr("Runs until"), DayText(order.validUntil));
        if (!order.cancelledAt.empty())
            AddFact(facts, "suOrCancelled", Tr("Cancelled on"), DayText(order.cancelledAt) + (order.cancelledBy.empty() ? "" : "  ·  " + order.cancelledBy));
        if (order.endDue) AddFact(facts, "suOrDue", Tr("To do"), Tr("The recurring payment is not ended at the payment provider yet."));
    }
    if (order.refunded != "0.00") AddFact(facts, "suOrRefunded", Tr("Given back"), MoneyText(order.refunded, order.currency));
    AddFact(facts, "suOrNotes", Tr("Notes"), order.notes);
    box->AddChild(facts);
    std::vector<Act> acts = OrderActs(order, {});
    if (me_.Opens("people"))
        acts.push_back({"suOrPerson", Tr("Open the buyer's account"), [this, id = order.id]() { OpenFrom({Opened::Kind::Person, {}, Source::Order(id)}); }});
    if (!order.publisherSlug.empty() && HasDesk("publisher"))
        acts.push_back({"suOrPublisher", Tr("All about the publisher"), [this, slug = order.publisherSlug]() { OpenFrom({Opened::Kind::Desk, slug, {}, "publisher"}); }});
    AddActs(box, "suOrderActs", acts);
    pane.AddChild(box);

    if (!order.payments.empty()) {
        auto payments = MakeBox("suPayments", Tr("Payments"));
        int n = 0;
        for (const Payment& payment : order.payments) {
            std::string line = DayText(payment.at) + "  ·  " + PaymentText(payment.kind, payment.name) + "  ·  " + MoneyText(payment.amount, payment.currency);
            if (payment.receiptNo > 0) line += "  ·  " + TrF("receipt {0}", payment.receiptNo);
            if (!payment.note.empty()) line += "  ·  " + payment.note;
            AddText(payments, "suPayment" + std::to_string(n++), line);
        }
        pane.AddChild(payments);
    }
    AddHistory(pane, "suOrderHistory", order.history);
}

// After something was done to it: shown anew where it was shown.
void SupportWindow::GotOrder(const UltraAdmin::Order& order) {
    if (open_.kind == Opened::Kind::Order && open_.id == order.id) ShowOrder(order);
    else if (open_.kind == Opened::Kind::Conversation) Open(open_, true);
    if (view_ == View::Orders) Reload();
    RefreshWaiting();
}

void SupportWindow::GiveBack(const UltraAdmin::Order& order, const Source& from) {
    Action action;
    action.id = "gb";
    action.title = TrF("Give money back for {0}", order.name);
    action.intro = TrF("{0} can be given back.", MoneyText(order.left, order.currency));
    if (order.limit)
        action.intro += " " + (*order.limit == "0.00" ? Tr("It is asked for, and somebody who manages the money decides.")
                                                      : TrF("You can give back up to {0} yourself now; more than that is asked for, and somebody who manages the money decides.",
                                                            MoneyText(*order.limit, "EUR")));
    action.button = Tr("Give it back");
    action.dangerous = true;
    action.fields = {
        {"amount", TrF("Amount in {0}", order.currency), FieldKind::Line, NumberText(order.left), {}, Tr("Say how much."), {}},
        {"licence", Tr("Licence"), FieldKind::Choice, {}, {}, {},
         {{"", LicenceText(std::nullopt)}, {"revoke", LicenceText(true)}, {"keep", LicenceText(false)}}},
        {"note", Tr("Why"), FieldKind::Line, {}, Tr("The audit log keeps it"), order.limit ? Tr("Say why.") : std::string(), {}},
    };
    if (me_.twoFactor) action.fields.push_back(CodeField());
    std::shared_ptr<std::string>& once = refundOnce_[me_.id + "/" + order.id];
    if (!once) once = std::make_shared<std::string>(Once());
    AskFor<RefundDone>(
        window_.get(), async_, action,
        [store = Store(), id = order.id, from, once](const Values& values) {
            Refund refund;
            refund.amount = NumberFrom(values.at("amount"));
            if (!values.at("licence").empty()) refund.revoke = values.at("licence") == "revoke";
            refund.note = values.at("note");
            refund.once = *once;
            if (values.count("code")) refund.code = values.at("code");
            refund.from = from;
            Result<RefundDone> done = store.GiveBack(id, refund);
            if (!done && done.error.code == "already_made") {
                // The earlier one, whose answer was lost, was made with another amount: what is asked for next is a new one.
                *once = Once();
                done.error.message = Tr("The refund you asked for before was made, though its answer was lost. Close this and read the order again before you give back more.");
            }
            return done;
        },
        [this](const RefundDone& done) {
            refundOnce_.erase(me_.id + "/" + done.order.id);
            SetNotice(done.made ? Tr("The money is given back.") : Tr("That is more than you give back alone: it was asked for, and waits for whoever manages the money."));
            GotOrder(done.order);
        });
}

void SupportWindow::EndRecurring(const UltraAdmin::Order& order) {
    Action action;
    action.id = "er";
    action.title = Tr("End the recurring payment");
    action.intro = TrF("Nothing more is charged for {0}. What is paid for runs until its day.", order.name);
    action.button = Tr("End it");
    AskFor<UltraAdmin::Order>(window_.get(), async_, action, [store = Store(), id = order.id](const Values&) { return store.EndRecurring(id); },
                              [this](const UltraAdmin::Order& now) {
                                  SetNotice(Tr("The recurring payment is ended."));
                                  GotOrder(now);
                              });
}

void SupportWindow::DecideRefund(const RefundRequest& request, bool make) {
    Action action;
    action.id = "dr";
    action.title = make ? Tr("Make the refund") : Tr("Decline the refund");
    action.intro = TrF("{0} for {1}, asked for by {2}: {3}", MoneyText(request.amount, request.currency), request.name, request.askedBy, request.note);
    if (make) action.intro += "\n" + TrF("The licence: {0}", LicenceText(request.revoke));
    action.button = make ? Tr("Give it back") : Tr("Decline");
    action.dangerous = make;
    action.fields = {{"answer", Tr("To your colleague"), FieldKind::Line, {}, {}, make ? std::string() : Tr("Say why."), {}}};
    if (make && me_.twoFactor) action.fields.push_back(CodeField());
    AskFor<UltraAdmin::Order>(
        window_.get(), async_, action,
        [store = Store(), id = request.id, make](const Values& values) {
            return store.DecideRefund(id, make, values.at("answer"), values.count("code") ? values.at("code") : std::string());
        },
        [this, make](const UltraAdmin::Order& now) {
            SetNotice(make ? Tr("The money is given back.") : Tr("Declined. Your colleague reads why."));
            GotOrder(now);
        });
}

} // namespace UltraAdminSupport
