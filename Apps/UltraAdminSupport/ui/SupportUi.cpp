// Apps/UltraAdminSupport/ui/SupportUi.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportUi.h"

#include "UltraCanvasFormLayout.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <ctime>
#include <optional>

using namespace UltraCanvas;

namespace UltraAdminSupport {

namespace {

// The moment an ISO time names ("2027-01-02T10:11:12Z", "...+00:00"): the portal writes UTC.
std::optional<std::time_t> TimeOf(const std::string& iso) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d%*c%d:%d:%d", &year, &month, &day, &hour, &minute, &second) < 5) return std::nullopt;
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31) return std::nullopt;
    // The days since 1970 (Howard Hinnant's days_from_civil): no C library call for UTC is there on every system.
    const int y = month <= 2 ? year - 1 : year;
    const int era = y / 400;
    const int ofEra = y - era * 400;
    const int ofYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const long long days = era * 146097LL + ofEra * 365 + ofEra / 4 - ofEra / 100 + ofYear - 719468;
    return static_cast<std::time_t>(days * 86400 + hour * 3600 + minute * 60 + second);
}

// A number of the portal's with as many places as it has there: a yen has none.
std::string Written(const std::string& number, bool grouped) {
    double value = 0;
    if (!TryParseFloat(number, value)) return number;
    const auto point = number.find('.');
    return UltraLocalisation::FormatNumber(value, point == std::string::npos ? 0 : static_cast<int>(number.size() - point - 1), grouped);
}

} // namespace

std::string MomentText(const std::string& iso) {
    const std::optional<std::time_t> when = TimeOf(iso);
    return when ? UltraLocalisation::FormatDateTime(*when, UltraLocalisation::DateStyle::Medium) : DayText(iso);
}

std::string AgeText(const std::string& iso) {
    const std::optional<std::time_t> when = TimeOf(iso);
    if (!when) return DayText(iso);
    const long long minutes = (std::time(nullptr) - *when) / 60;
    if (minutes < 1) return Tr("just now");
    if (minutes < 60) return TrN("{n} minute", "{n} minutes", minutes);
    if (minutes < 48 * 60) return TrN("{n} hour", "{n} hours", minutes / 60);
    return TrN("{n} day", "{n} days", minutes / (24 * 60));
}

std::string MoneyText(const std::string& amount, const std::string& currency) {
    return amount.empty() ? std::string() : Written(amount, true) + "\xC2\xA0" + currency;   // a no-break space
}

std::string NumberText(const std::string& number) { return Written(number, false); }

std::string NumberFrom(const std::string& typed) {
    double value = 0;
    return UltraLocalisation::ParseNumber(typed, value) ? FormatFloatClassic(value, 12) : typed;
}

std::string WaitingKindText(const WaitingGroup& group) {
    if (group.kind == "help") return Tr("A question to the team");
    if (group.kind == "factors") return Tr("A lost second factor");
    if (group.kind == "refunds") return Tr("A refund to decide");
    if (group.kind == "ads") return Tr("An ad to confirm");
    if (group.kind == "apps") return Tr("An app's release to review");
    if (group.kind == "products") return Tr("A product to release");
    if (group.kind == "publishers") return Tr("A publisher that applied");
    if (group.kind == "affiliates") return Tr("An affiliate that applied");
    if (group.kind == "verify") return Tr("A check of UltraVerify");
    if (group.kind == "reports") return Tr("A report");
    return group.name;
}

std::string TrustText(const std::string& trust) {
    if (trust == "account") return Tr("Signed in: the account is known.");
    if (trust == "address")
        return Tr("Not signed in, but this address was proved. Enough for a lost sign-in and for an order paid for under it; for nothing else.");
    return Tr("Nobody has shown who this is: nothing is done to an account. Answer how to go on - sign in, or prove the address on the help page.");
}

std::string AboutKindText(const std::string& kind) {
    if (kind == "order") return Tr("A purchase");
    if (kind == "storage") return Tr("Cloud storage");
    if (kind == "account") return Tr("The account and signing in");
    if (kind == "app") return Tr("An app they publish");
    if (kind == "decision") return Tr("A decision they got");
    return kind.empty() ? Tr("Nothing was picked") : kind;
}

std::string AccountStateText(const std::string& state) {
    if (state == "active") return Tr("Active");
    if (state == "closed") return Tr("Closed");
    if (state == "deleting") return Tr("Closed by its owner, and being erased");
    if (state == "erased") return Tr("Erased");
    return state;
}

std::string OrderStatusText(const std::string& status, const std::string& name) {
    if (status == "open") return TrC("an order", "Not paid");
    if (status == "pending") return TrC("an order", "Pending");
    if (status == "paid") return TrC("an order", "Paid");
    if (status == "cancelled") return TrC("an order", "Cancelled");
    if (status == "failed") return TrC("an order", "Failed");
    if (status == "chargeback") return TrC("an order", "Charged back");
    if (status == "refunded") return TrC("an order", "Refunded");
    return name.empty() ? status : name;
}

std::string PaymentText(const std::string& kind, const std::string& name) {
    if (kind == "sale") return TrC("a payment", "Sale");
    if (kind == "renewal") return TrC("a payment", "Renewal");
    if (kind == "refund") return TrC("a payment", "Refund");
    if (kind == "chargeback") return TrC("a payment", "Charged back");
    return name.empty() ? kind : name;
}

std::string ReportStateText(const std::string& state, const std::string& name) {
    if (state == "open") return TrC("reports", "Open");
    if (state == "resolved") return TrC("reports", "Resolved");
    if (state == "dismissed") return TrC("reports", "Dismissed");
    return name.empty() ? state : name;
}

std::string ReportAboutText(const std::string& kind, const std::string& name) {
    if (kind == "app") return Tr("App");
    if (kind == "release") return Tr("Release");
    if (kind == "merchant") return Tr("Publisher");
    if (kind == "ad") return Tr("Advertisement");
    if (kind == "review") return TrC("reports", "Review");
    return name.empty() ? kind : name;
}

// What is written down about an account or an order, in words; an action
// that came later stands as the portal names it.
std::string HistoryText(const HistoryLine& line) {
    const std::string& action = line.action;
    std::string text = action;
    if (action == "person.open") text = TrC("what was done", "The account was opened");
    else if (action == "person.search") text = TrC("what was done", "Found in a search");
    else if (action == "account.signed_out" || action == "account.signed_out_everywhere") text = TrC("what was done", "Signed out everywhere");
    else if (action == "account.close") text = TrC("what was done", "The account was closed");
    else if (action == "account.reactivate") text = TrC("what was done", "The account was opened again by its owner");
    else if (action == "account.delete_requested") text = TrC("what was done", "The owner asked for the account to be erased");
    else if (action == "account.delete_cancelled") text = TrC("what was done", "The owner keeps the account after all");
    else if (action == "account.factor_removal_asked") text = TrC("what was done", "Taking off a lost second factor was asked for");
    else if (action == "account.factor_removal_confirmed") text = TrC("what was done", "Taking off the second factor was confirmed");
    else if (action == "account.factor_removal_stopped") text = TrC("what was done", "The second factor stays on");
    else if (action == "account.factor_removed") text = TrC("what was done", "The second factor was taken off");
    else if (action == "storage.account.stop") text = TrC("what was done", "The cloud storage was stopped");
    else if (action == "storage.account.allow") text = TrC("what was done", "The cloud storage was allowed again");
    else if (action == "storage.account.amount") text = TrC("what was done", "An amount of storage was given");
    else if (action == "storage.account.no_amount") text = TrC("what was done", "The storage is the plan's again");
    else if (action == "order.open") text = TrC("what was done", "Ordered");
    else if (action == "order.paid") text = TrC("what was done", "Paid");
    else if (action == "order.renewed") text = TrC("what was done", "Renewed");
    else if (action == "order.claim") text = TrC("what was done", "Joined to the buyer's account");
    else if (action == "order.refund") text = TrC("what was done", "Money given back");
    else if (action == "order.refund_asked") text = TrC("what was done", "A refund was asked for");
    else if (action == "order.refund_approved") text = TrC("what was done", "The refund was made");
    else if (action == "order.refund_declined") text = TrC("what was done", "The refund was declined");
    else if (action == "order.refund_withdrawn") text = TrC("what was done", "The request for a refund was taken back");
    else if (action == "order.refund_failed") text = TrC("what was done", "The payment provider did not give the money back");
    else if (action == "order.disputed") text = TrC("what was done", "The payment is disputed");
    else if (action == "order.chargeback") text = TrC("what was done", "Charged back");
    else if (action == "order.subscription_cancel") text = TrC("what was done", "Cancelled by the buyer");
    else if (action == "order.recurring_ended") text = TrC("what was done", "The recurring payment was ended");

    // What goes with it: the reason and the amount as they are, the rest under its name.
    std::string from, which;
    for (const auto& part : line.detail) {
        const std::string& name = part.first;
        const std::string& value = part.second;
        // Who it was stands in the line above, and the page is about that account or app.
        if (value.empty() || value == "null" || value == "false" || name == "app" || name == "by" || name == "asked_by" || name == "confirmed_by") continue;
        if (name == "conversation") {
            if (value == "0") continue;
            from = name;
            which = value;
        } else if (name == "opened_from") from = value;
        else if (name == "which") which = value;
        else if (name == "message" || name == "note" || name == "reason" || name == "why" || name == "amount") text += "  ·  " + value;
        else if (name == "again") text += "  ·  " + Tr("for the second time within a day");
        else if (name == "due" || name == "erase_after") text += "  ·  " + TrF("due on {0}", MomentText(value));
        else if (name == "revoked") text += "  ·  " + Tr("the licence went with it");
        else text += "  ·  " + name + ": " + value;
    }
    if (from == "conversation") text += "  ·  " + TrF("from conversation {0}", which);
    else if (from == "order") text += "  ·  " + TrF("from order {0}", which);
    else if (from == "report") text += "  ·  " + TrF("from report {0}", which);
    return text;
}

// ===========================================================================
// The elements
// ===========================================================================
Container MakeBox(const std::string& id, const std::string& title) {
    auto box = Ui::MakeColumn(id, 6);
    box->SetPadding(10, 12, 10, 12);
    box->SetBorders(1, Ui::Roles().line, 8);
    box->SetBackgroundColor(Ui::Roles().panel);
    if (!title.empty()) box->AddChild(Ui::MakeWrapped(id + "Title", title, Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    return box;
}

Container MakeFacts(const std::string& id) {
    auto facts = CreateFormGrid(id, 4.0f, 12.0f);
    facts->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);   // a caption beside the first line of what wraps
    return facts;
}

// An address or a number is read whole, in a narrow window too.
static std::shared_ptr<UltraCanvasUIElement> Breaking(const std::shared_ptr<UltraCanvasUIElement>& label) {
    if (auto text = std::dynamic_pointer_cast<UltraCanvasLabel>(label)) {
        text->SetWrap(TextWrap::WrapWordChar);
        text->SetInsertHyphens(false);   // one in a number or an address would be read as part of it
    }
    return label;
}

void AddFact(const Container& facts, const std::string& id, const std::string& caption, const std::string& text) {
    if (text.empty()) return;
    auto name = Ui::MakeWrapped(id + "Caption", caption, Ui::SizeSmall(), LabelVariant::Muted);
    AddFormRow(facts, std::static_pointer_cast<UltraCanvasLabel>(name), Breaking(Ui::MakeWrapped(id, text, Ui::SizeSmall())));
}

void AddText(const Container& box, const std::string& id, const std::string& text, LabelVariant variant) {
    if (!text.empty()) box->AddChild(Breaking(Ui::MakeWrapped(id, text, Ui::SizeSmall(), variant)));
}

void AddActs(const Container& box, const std::string& id, const std::vector<Act>& acts) {
    if (acts.empty()) return;
    auto row = CreateContainer(id, 0, 0, 0, 0);
    row->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->size.height = CSSLayout::Dimension::Auto();
    row->layoutItem.SetFlexShrink(0);
    DisableScrollbars(row);
    for (const Act& act : acts) {
        auto button = Ui::MakePill(act.id, act.text, 72, act.variant);
        CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.maxWidth = CSSLayout::Dimension::Pct(100);   // in a narrow window a long translation ends in "...", and the tooltip has it all
        button->boxConstraints = limits;
        button->SetTooltip(act.text);
        button->onClick = [run = act.act]() {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->PostToUIThread(run);
        };
        row->AddChild(button);
    }
    box->AddChild(row);
}

std::shared_ptr<UltraCanvasCard> MakeEntry(const std::string& id, const std::string& title, const std::string& line, std::function<void()> open) {
    auto card = CreateCard(id, title, line);
    card->layoutItem.SetFlexShrink(0);
    Ui::QuietCard(card);
    if (open)
        card->onClick = [run = std::move(open)]() {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->PostToUIThread(run);
        };
    return card;
}

void AddHistory(UltraCanvasContainer& pane, const std::string& id, const std::vector<HistoryLine>& history) {
    if (history.empty()) return;
    auto box = MakeBox(id, Tr("What was done"));
    int n = 0;
    for (const HistoryLine& line : history) {
        const std::string row = id + std::to_string(n++);
        AddText(box, row, TrF("{0}, {1}", MomentText(line.at), line.by.empty() ? Tr("the store itself") : line.by), LabelVariant::Muted);
        AddText(box, row + "What", HistoryText(line));
    }
    pane.AddChild(box);
}

} // namespace UltraAdminSupport
