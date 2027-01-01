// Apps/UltraAdminSupport/ui/SupportUi.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportUi.h"

#include "UltraCanvasFormLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <cstdlib>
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
    if (amount.empty()) return {};
    // As many places as the portal writes; a yen has none.
    const auto point = amount.find('.');
    const int places = point == std::string::npos ? 0 : static_cast<int>(amount.size() - point - 1);
    return UltraLocalisation::FormatNumber(std::strtod(amount.c_str(), nullptr), places) + "\xC2\xA0" + currency;   // a no-break space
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

std::string HistoryText(const HistoryLine& line) {
    std::string text = line.action;
    for (const auto& part : line.detail)
        if (!part.second.empty() && part.second != "null") text += "  ·  " + part.first + ": " + part.second;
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
    box->AddChild(Ui::MakeWrapped(id + "Title", title, Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    return box;
}

Container MakeFacts(const std::string& id) {
    auto facts = CreateFormGrid(id, 4.0f, 12.0f);
    facts->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);   // a caption beside the first line of what wraps
    return facts;
}

void AddFact(const Container& facts, const std::string& id, const std::string& caption, const std::string& text) {
    if (text.empty()) return;
    auto name = Ui::MakeWrapped(id + "Caption", caption, Ui::SizeSmall(), LabelVariant::Muted);
    AddFormRow(facts, std::static_pointer_cast<UltraCanvasLabel>(name), Ui::MakeWrapped(id, text, Ui::SizeSmall()));
}

void AddText(const Container& box, const std::string& id, const std::string& text, LabelVariant variant) {
    if (!text.empty()) box->AddChild(Ui::MakeWrapped(id, text, Ui::SizeSmall(), variant));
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
