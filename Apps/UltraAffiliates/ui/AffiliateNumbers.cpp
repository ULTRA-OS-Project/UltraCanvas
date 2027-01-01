// Apps/UltraAffiliates/ui/AffiliateNumbers.cpp
// The overview (the money, the period's numbers, the chart by week, what each
// campaign and product brought, the commissions), the payouts with their
// statements, and the affiliates brought in.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateWindow.h"

#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineBarChart.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>

using namespace UltraCanvas;

namespace UltraAffiliates {

namespace {
constexpr int kCommissionsAtOnce = 25;

// The link that brings affiliates in, as the links page names it (AffiliateLinks.cpp).
constexpr const char* kJoinTarget = "/join";

double AmountValue(const Money& amount) {
    return amount.Valid() ? static_cast<double>(amount.Minor()) / std::pow(10.0, amount.Decimals()) : 0.0;
}

// The three sources a commission comes from, always in the same order and
// the same colours. Told apart with every kind of colour vision on the light
// and on the dark ground, and at 3:1 against it.
ChartPalette SourcePalette(bool dark) {
    if (dark) return ChartPalette("UltraAffiliates dark", {Color(51, 140, 237), Color(231, 102, 36), Color(0, 168, 136)});
    return ChartPalette("UltraAffiliates", {Color(37, 125, 224), Color(244, 114, 48), Color(0, 184, 148)});
}

ChartTheme ThemeOfChart(const UltraCanvasTheme& theme) {
    ChartTheme look = theme.dark ? ChartThemes::Dark() : ChartThemes::Light();
    look.name = theme.dark ? "UltraAffiliates dark" : "UltraAffiliates";
    look.backgroundColor = CardStyle::FromTheme(theme).backgroundColor;
    look.plotAreaColor = look.backgroundColor;
    look.legendBackground = look.backgroundColor;
    look.gridColor = theme.roles.line;
    look.axisLineColor = theme.roles.line;
    look.axisTickColor = theme.roles.line;
    look.axisLabelColor = theme.roles.inkMuted;
    look.titleTextColor = theme.roles.ink;
    look.legendTextColor = theme.roles.ink;
    look.palette = SourcePalette(theme.dark);
    return look;
}

std::vector<std::string> CommissionRow(const Commission& line) {
    return {DayText(line.date), line.product, SourceText(line), PercentText(line.percent), MoneyText(line.amount), CommissionText(line)};
}

std::shared_ptr<Ui::Table> CommissionTable(const std::string& id) {
    return std::make_shared<Ui::Table>(id, std::vector<Ui::Column>{{Tr("Date")}, {Tr("Product")}, {Tr("Through")}, {Tr("Your share"), true}, {Tr("Amount"), true}, {Tr("State")}}, 1);
}

void ShowCommissions(Ui::Table& table, const std::vector<Commission>& lines) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> tips;
    for (const Commission& line : lines) {
        rows.push_back(CommissionRow(line));
        tips.push_back(HeldText(line));
    }
    table.SetRows(rows, tips);
}
} // namespace

// ===========================================================================
// The overview
// ===========================================================================
void AffiliateWindow::BuildOverview() {
    const Profile& profile = *me_->profile;
    UltraCanvasContainer& pane = NewPane("");

    auto head = Ui::MakeRow("uaHead", Ui::SizeTitle() + 14.0f);
    auto name = Ui::MakeLine("uaHandle", profile.handle, Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold);
    name->size.width = CSSLayout::Dimension::Auto();
    head->AddChild(name);
    head->AddChild(CreateBadge("uaState", 0, 0, StateLabel(profile.state), StateVariant(profile.state)));
    head->AddStretchSpacer(1);
    auto refresh = Ui::MakePill("uaRefresh", Tr("Refresh"), 90);
    refresh->onClick = [this]() { LoadMe(); };
    head->AddChild(refresh);
    pane.AddChild(head);

    if (const Sanction* sanction = profile.InForce()) AddSanction(pane, *sanction, true);
    if (profile.Waiting()) {
        AddReview(pane);
        return;
    }
    if (profile.state == "paused")
        pane.AddChild(Ui::MakeWrapped("uaPausedText", Tr("Your links win nothing until you go on. What you have earned stays yours."), Ui::SizeBody()));
    if (!profile.identityBy.empty()) AddIdentity(pane);      // somebody from before UltraVerify, who was not met yet

    // ----- the money, a line for each currency it was earned in -----
    auto money = Ui::MakeSection("uaMoney", Tr("Your money"));
    AddPayoutWait(*money);
    if (profile.sums.empty()) {
        money->AddContent(Ui::MakeWrapped("uaMoneyNone", Tr("Nothing earned yet: share a link to a product, and what it sells is listed here."), Ui::SizeBody(),
                                          LabelVariant::Muted));
    } else {
        auto table = std::make_shared<Ui::Table>("uaMoneyTable", std::vector<Ui::Column>{{Tr("Currency")}, {Tr("Pending"), true}, {Tr("Held back"), true},
                                                                                       {Tr("Balance"), true}, {Tr("On its way"), true}, {Tr("Paid"), true}});
        std::vector<std::vector<std::string>> rows;
        std::string notes;
        double minimum = 0;
        TryParseFloat(programme_->payoutMinimum, minimum);
        for (const Sum& sum : profile.sums) {
            rows.push_back({sum.currency, MoneyText(sum.pending), MoneyText(sum.held), MoneyText(sum.balance), MoneyText(sum.toPay), MoneyText(sum.paid)});
            std::string note;
            if (sum.payable) note = TrF("The {0} balance is in the next payout.", sum.currency);
            else if (sum.balance.IsPositive())
                note = TrF("The {0} balance is paid from {1} up and carried over until then.", sum.currency, UltraLocalisation::FormatNumber(minimum, 2));
            if (!sum.nextRelease.empty() && sum.nextReleaseAmount.IsPositive())
                note += (note.empty() ? "" : " ") + TrF("{0} of what is held back comes free on {1}.", MoneyText(sum.nextReleaseAmount), DayText(sum.nextRelease));
            if (!note.empty()) notes += (notes.empty() ? "" : "\n") + note;
        }
        table->SetRows(rows);
        money->AddContent(table);
        if (!notes.empty()) money->AddContent(Ui::MakeWrapped("uaMoneyNote", notes, Ui::SizeSmall(), LabelVariant::Muted));
    }
    pane.AddChild(money);

    // ----- the period, and what is told of it -----
    auto period = Ui::MakeRow("uaPeriodRow");
    period->AddChild(Ui::Grow(Ui::MakeLine("uaPeriodTitle", Tr("Your numbers"), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));
    auto choice = std::make_shared<UltraCanvasSegmentedControl>("uaPeriod", 0, 0, 380, Ui::kControlHeight);
    choice->SetAccessibleName(Tr("Period"));
    const std::vector<int>& periods = programme_->periods;
    int chosen = 0;
    for (size_t i = 0; i < periods.size(); ++i) {
        choice->AddSegment(DaysText(periods[i]));
        if (periods[i] == days_) chosen = static_cast<int>(i);
    }
    if (!periods.empty()) {
        days_ = periods[static_cast<size_t>(chosen)];
        choice->SetSelectedIndex(chosen);
    }
    choice->layoutItem.SetFlexShrink(0);
    choice->onSegmentSelected = [this, periods](int index) {
        if (index < 0 || static_cast<size_t>(index) >= periods.size() || periods[static_cast<size_t>(index)] == days_) return;
        days_ = periods[static_cast<size_t>(index)];
        LoadNumbers();
    };
    period->AddChild(choice);
    pane.AddChild(period);

    numbersPane_ = Ui::MakeColumn("uaNumbers", Ui::kGap);
    numbersPane_->AddChild(Ui::MakeWrapped("uaNumbersLoading", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted));
    pane.AddChild(numbersPane_);

    if (!profile.clicksByProduct.empty()) {
        auto section = Ui::MakeSection("uaClicks", Tr("Where the clicks went"), TrF("In the last {0}", DaysText(programme_->linkDays)));
        auto table = std::make_shared<Ui::Table>("uaClicksTable", std::vector<Ui::Column>{{Tr("Product")}, {Tr("Clicks"), true}}, 0, 6);
        std::vector<std::vector<std::string>> rows;
        for (const ProductClicks& row : profile.clicksByProduct)
            rows.push_back({row.app.empty() ? Tr("The whole store") : row.product, UltraLocalisation::FormatInteger(row.clicks)});
        table->SetRows(rows);
        section->AddContent(table);
        pane.AddChild(section);
    }

    auto section = Ui::MakeSection("uaCommissions", Tr("Commissions"));
    commissionTable_ = CommissionTable("uaCommissionTable");
    commissionTable_->SetVisible(false);
    section->AddContent(commissionTable_);
    auto none = Ui::MakeWrapped("uaCommissionsNone", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted);
    section->AddContent(none);
    moreCommissions_ = section->AddActionButton("uaCommissionsMore", Tr("Show more"), [this]() { LoadCommissions(); }, 110.0f);
    moreCommissions_->SetVisible(false);
    pane.AddChild(section);

    commissions_.clear();
    LoadNumbers();
    LoadCommissions();
}

void AffiliateWindow::LoadNumbers() {
    async_.Run([client = client_, token = session_.token, days = days_]() { return client.GetNumbers(token, days); },
               [this, days = days_](const Result<Numbers>& numbers) {
                   if (days != days_ || !numbersPane_) return;   // another period has been chosen since
                   if (numbers) ShowNumbers(numbers.Value());
                   else if (!Handled(numbers.error)) SetNotice(ErrorText(numbers.error), true);
               },
               pane_alive_);
}

void AffiliateWindow::ShowNumbers(const Numbers& numbers) {
    numbersPane_->ClearChildren();
    auto tiles = Ui::MakeRow("uaTiles");
    tiles->size.height = CSSLayout::Dimension::Auto();
    tiles->layout.SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tiles->AddChild(Ui::MakeTile("uaTileClicks", Tr("Clicks"), UltraLocalisation::FormatInteger(numbers.clicks)));
    tiles->AddChild(Ui::MakeTile("uaTileSales", Tr("Sales"), UltraLocalisation::FormatInteger(numbers.sales)));
    tiles->AddChild(Ui::MakeTile("uaTileCustomers", Tr("New customers"), UltraLocalisation::FormatInteger(numbers.customers)));
    tiles->AddChild(Ui::MakeTile("uaTileEarned", Tr("Earned"), numbers.earned.empty() ? UltraLocalisation::FormatInteger(0) : MoneyList(numbers.earned)));
    numbersPane_->AddChild(tiles);

    for (const Series& series : numbers.chart) AddChart(*numbersPane_, series);

    if (!numbers.campaigns.empty()) {
        auto section = Ui::MakeSection("uaCampaigns", Tr("By campaign"));
        auto table = std::make_shared<Ui::Table>("uaCampaignTable", std::vector<Ui::Column>{{Tr("Campaign")}, {Tr("Clicks"), true}, {Tr("Sales"), true}, {Tr("Earned"), true}}, 0, 8);
        std::vector<std::vector<std::string>> rows;
        for (const Campaign& row : numbers.campaigns)
            rows.push_back({row.label.empty() ? Tr("(no campaign)") : row.label, UltraLocalisation::FormatInteger(row.clicks),
                            UltraLocalisation::FormatInteger(row.sales), MoneyList(row.earned)});
        table->SetRows(rows);
        section->AddContent(table);
        numbersPane_->AddChild(section);
    }
    if (!numbers.products.empty()) {
        auto section = Ui::MakeSection("uaSold", Tr("What sold"));
        auto table = std::make_shared<Ui::Table>("uaSoldTable", std::vector<Ui::Column>{{Tr("Product")}, {Tr("Sales"), true}, {Tr("Earned"), true}}, 0, 8);
        std::vector<std::vector<std::string>> rows;
        for (const ProductSales& row : numbers.products) rows.push_back({row.product, UltraLocalisation::FormatInteger(row.sales), MoneyList(row.earned)});
        table->SetRows(rows);
        section->AddContent(table);
        numbersPane_->AddChild(section);
    }
}

void AffiliateWindow::AddChart(UltraCanvasContainer& pane, const Series& series) {
    if (series.weeks.empty()) return;
    auto section = Ui::MakeSection("uaChart" + series.currency, TrF("Earned by week, {0}", series.currency));
    auto chart = CreateEngineBarChart("uaChartBars" + series.currency, 0, 0, 0, 240);
    std::vector<std::string> weeks;
    EngineBarSeries links{Tr("Your links"), {}}, customers{Tr("Your customers"), {}}, share{Tr("Affiliates you brought in"), {}};
    for (const Week& week : series.weeks) {
        weeks.push_back(WeekText(week.from));
        links.values.push_back(AmountValue(week.links));
        customers.values.push_back(AmountValue(week.customers));
        share.values.push_back(AmountValue(week.share));
    }
    chart->SetTheme(ThemeOfChart(UltraCanvasTheme::Current()));
    chart->SetCategories(weeks);
    chart->SetSeries({links, customers, share});
    chart->SetArrangement(ChartBarArrangement::Stacked);
    chart->SetSlotFill(0.55);
    chart->SetValueFormat("", "", false, 2);
    chart->SetShowLegend(true);
    chart->SetLegendPosition(ChartLegendPosition::TopStart);
    chart->SetAccessibleName(TrF("Earned by week, {0}", series.currency));
    chart->layoutItem.SetFlexShrink(0);
    section->AddContent(chart);
    pane.AddChild(section);
}

void AffiliateWindow::LoadCommissions() {
    async_.Run([client = client_, token = session_.token, offset = static_cast<int>(commissions_.size())]() {
                   return client.Commissions(token, offset, kCommissionsAtOnce);
               },
               [this](const Result<CommissionPage>& page) {
                   if (!commissionTable_) return;
                   if (!page) {
                       if (!Handled(page.error)) SetNotice(ErrorText(page.error), true);
                       return;
                   }
                   const CommissionPage& got = page.Value();
                   commissions_.insert(commissions_.end(), got.items.begin(), got.items.end());
                   ShowCommissions(*commissionTable_, commissions_);
                   commissionTable_->SetVisible(!commissions_.empty());
                   if (auto none = dynamic_cast<UltraCanvasLabel*>(pane_->FindChildById("uaCommissionsNone"))) {
                       none->SetText(Tr("No commissions yet."));
                       none->SetVisible(commissions_.empty());
                   }
                   moreCommissions_->SetVisible(!got.items.empty() && static_cast<int>(commissions_.size()) < got.total);
               },
               pane_alive_);
}

// ===========================================================================
// The payouts
// ===========================================================================
void AffiliateWindow::AddPayoutWait(UltraCanvasCard& section) {
    if (!me_ || !me_->profile || me_->profile->payoutsFrom.empty()) return;
    section.AddContent(Ui::MakeWrapped("uaPayoutWait", TrF("Where your money goes was changed. To protect you, the store makes no payout before {0}.",
                                                           DayText(me_->profile->payoutsFrom)), Ui::SizeBody()));
}

void AffiliateWindow::BuildPayouts() {
    UltraCanvasContainer& pane = NewPane(Tr("Payouts"));
    auto section = Ui::MakeSection("uaPayouts", Tr("What you were paid"));
    AddPayoutWait(*section);
    auto table = std::make_shared<Ui::Table>("uaPayoutTable", std::vector<Ui::Column>{{Tr("Up to")}, {Tr("Amount"), true}, {Tr("State")}, {Tr("Reference")}}, 3, 8);
    table->SetVisible(false);
    table->onSelectionChanged = [this](const std::vector<int>& rows) {
        if (!rows.empty()) SelectPayout(rows.front());
    };
    section->AddContent(table);
    auto none = Ui::MakeWrapped("uaPayoutsNone", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted);
    section->AddContent(none);
    pane.AddChild(section);
    statementPane_ = Ui::MakeColumn("uaStatement", Ui::kGap);
    pane.AddChild(statementPane_);

    async_.Run([client = client_, token = session_.token]() { return client.Payouts(token); },
               [this, table, none](const Result<std::vector<Payout>>& payouts) {
                   if (!payouts) {
                       if (!Handled(payouts.error)) SetNotice(ErrorText(payouts.error), true);
                       return;
                   }
                   payouts_ = payouts.Value();
                   std::vector<std::vector<std::string>> rows;
                   for (const Payout& p : payouts_)
                       rows.push_back({DayText(p.until), MoneyText(p.gross.IsZero() ? p.amount : p.gross),
                                       p.state == "paid" ? TrF("Paid on {0}", DayText(p.paidOn)) : Tr("On its way"), p.reference});
                   table->SetRows(rows);
                   table->SetVisible(!rows.empty());
                   none->SetText(Tr("Nothing has been paid yet. Once a balance reaches the minimum, it is in the next payout."));
                   none->SetVisible(rows.empty());
                   if (!rows.empty()) {
                       table->GetSelection()->Select(0);
                       SelectPayout(0);
                   }
               },
               pane_alive_);
}

void AffiliateWindow::SelectPayout(int row) {
    if (row < 0 || static_cast<size_t>(row) >= payouts_.size() || !statementPane_) return;
    const int64_t id = payouts_[static_cast<size_t>(row)].id;
    const std::string mark = "uaStatement" + std::to_string(id);
    if (statementPane_->FindChildById(mark)) return;   // it is shown
    async_.Run([client = client_, token = session_.token, id]() { return client.GetStatement(token, id); },
               [this](const Result<Statement>& statement) {
                   if (!statementPane_) return;
                   if (statement) ShowStatement(statement.Value());
                   else if (!Handled(statement.error)) SetNotice(ErrorText(statement.error), true);
               },
               pane_alive_);
}

void AffiliateWindow::ShowStatement(const Statement& statement) {
    const Payout& p = statement.payout;
    statementPane_->ClearChildren();
    auto section = Ui::MakeSection("uaStatement" + std::to_string(p.id), TrF("Payout {0}", p.id),
                                   p.regardless ? Tr("Paid below the minimum, because your account is being closed.") : std::string());
    section->SetTrailing(CreateBadge("uaPayoutState", 0, 0, p.state == "paid" ? Tr("Paid") : Tr("On its way"),
                                     p.state == "paid" ? BadgeVariant::Successful : BadgeVariant::Info));

    std::string made = TrF("Commissions {0}", MoneyText(statement.commissions));
    if (!statement.held.IsZero()) made += "  ·  " + TrF("held back {0}", MoneyText(statement.held));
    if (!statement.released.IsZero()) made += "  ·  " + TrF("come free {0}", MoneyText(statement.released));
    if (!statement.takenBack.IsZero()) made += "  ·  " + TrF("taken back {0}", MoneyText(statement.takenBack));
    made += "  ·  " + TrF("paid out {0}", MoneyText(p.amount));
    section->AddContent(Ui::MakeWrapped("uaStatementSums", made, Ui::SizeBody()));
    if (p.vat.IsPositive())
        section->AddContent(Ui::MakeWrapped("uaStatementVat", TrF("With {0} VAT, {1}: {2} transferred.", PercentText(p.vatPercent), MoneyText(p.vat), MoneyText(p.gross)),
                                            Ui::SizeBody()));
    std::string to = !p.skrillEmail.empty() ? "Skrill, " + p.skrillEmail : p.details;
    for (size_t at = to.find('\n'); at != std::string::npos; at = to.find('\n', at)) to.replace(at, 1, ", ");   // the lines typed, on one
    section->AddContent(Ui::MakeWrapped("uaStatementTo",
                                        to.empty() ? Tr("There were no bank details when this was made: add them under Your details, and write to the store.")
                                                   : TrF("To: {0}", to),
                                        Ui::SizeSmall(), LabelVariant::Muted));

    if (!statement.lines.empty()) {
        auto table = CommissionTable("uaStatementLines");
        ShowCommissions(*table, statement.lines);
        section->AddContent(table);
    }
    if (!statement.releases.empty()) {
        section->AddContent(Ui::MakeWrapped("uaReleasesTitle", Tr("Held back before, now free"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        auto table = std::make_shared<Ui::Table>("uaReleases", std::vector<Ui::Column>{{Tr("Date")}, {Tr("Product")}, {Tr("Sold on")}, {Tr("Amount"), true}}, 1, 8);
        std::vector<std::vector<std::string>> rows;
        for (const Release& r : statement.releases) rows.push_back({DayText(r.date), r.product, DayText(r.soldOn), MoneyText(r.amount)});
        table->SetRows(rows);
        section->AddContent(table);
    }

    if (!p.documentUrl.empty()) {
        auto document = section->AddActionButton("uaDocument", Tr("Open the credit note"), [url = p.documentUrl]() { OpenURL(url); }, 150.0f);
        document->SetTooltip(TrF("{0} of {1}, in your browser: print it or save it as a PDF there", p.documentNo, DayText(p.documentIssued)));
    }
    section->AddActionButton("uaStatementSave", Tr("Save as CSV"), [this, id = p.id]() {
        SaveAs("affiliate-payout-" + std::to_string(id) + ".csv", Tr("Table (CSV)"), "csv",
               [client = client_, token = session_.token, id]() { return client.StatementCsv(token, id); });
    }, 120.0f);
    statementPane_->AddChild(section);
}

// ===========================================================================
// The affiliates brought in
// ===========================================================================
void AffiliateWindow::BuildRecruits() {
    const Profile& profile = *me_->profile;
    UltraCanvasContainer& pane = NewPane(Tr("Affiliates you brought in"));
    auto section = Ui::MakeSection("uaJoin", Tr("Bring somebody in"),
                                   TrF("Whoever follows this link and becomes an affiliate earns you {0} of what they earn, on top of it. It costs them nothing.",
                                       PercentText(programme_->superPercent)));
    auto row = Ui::MakeRow("uaJoinRow");
    auto link = Ui::Grow(CreateTextInput("uaJoinLink", 0, 0, 0, Ui::kControlHeight));
    link->SetText(profile.joinLink);
    link->SetReadOnly(true);
    link->SetAccessibleName(Tr("Your link"));
    row->AddChild(link);
    auto copy = Ui::MakePill("uaJoinCopy", Tr("Copy"), 90, ButtonVariant::Primary);
    copy->onClick = [this, text = profile.joinLink]() { CopyText(text); };
    row->AddChild(copy);
    auto code = Ui::MakePill("uaJoinCode", Tr("QR code"), 90);
    code->onClick = [this]() { MakeLinkTo(kJoinTarget); };
    row->AddChild(code);
    section->AddContent(row);
    if (!profile.superaffiliate.empty())
        section->AddContent(Ui::MakeWrapped("uaSuper", TrF("{0} brought you in.", profile.superaffiliate), Ui::SizeSmall(), LabelVariant::Muted));
    pane.AddChild(section);

    auto list = Ui::MakeSection("uaRecruits", Tr("Affiliates"));
    if (profile.recruits.empty()) {
        list->AddContent(Ui::MakeWrapped("uaRecruitsNone", Tr("Nobody yet."), Ui::SizeBody(), LabelVariant::Muted));
    } else {
        auto table = std::make_shared<Ui::Table>("uaRecruitTable", std::vector<Ui::Column>{{TrC("affiliate", "Name")}, {Tr("State")}, {Tr("Earned for you"), true}});
        std::vector<std::vector<std::string>> rows;
        for (const Recruit& recruit : profile.recruits) rows.push_back({recruit.handle, StateLabel(recruit.state), MoneyList(recruit.earned)});
        table->SetRows(rows);
        list->AddContent(table);
    }
    pane.AddChild(list);
}

} // namespace UltraAffiliates
