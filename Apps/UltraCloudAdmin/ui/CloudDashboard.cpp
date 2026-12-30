// Apps/UltraCloudAdmin/ui/CloudDashboard.cpp
// The dashboard: what there is now, and the figures of a range of days beside
// the range before it - tiles, charts, the cost by storage hoster and the
// packages.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudAdminWindow.h"

#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineBarChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineLineChart.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasFormLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <iterator>
#include <limits>
#include <vector>

using namespace UltraCanvas;

namespace UltraCloudAdmin {

using UltraAffiliates::DayText;
using UltraAffiliates::MoneyList;
using UltraAffiliates::MoneyText;
using UltraAffiliates::WeekText;

namespace {
constexpr int kChartHeight = 240;
constexpr float kDateWidth = 128.0f;

std::string PresetLabel(Preset preset) {
    switch (preset) {
        case Preset::Today: return Tr("Today");
        case Preset::Days7: return Tr("7 days");
        case Preset::Days30: return Tr("30 days");
        case Preset::ThisMonth: return Tr("This month");
        case Preset::LastMonth: return Tr("Last month");
        case Preset::ThisYear: return Tr("This year");
        case Preset::LastYear: return Tr("Last year");
    }
    return {};
}

std::string SizeText(int64_t bytes) { return UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(std::max<int64_t>(bytes, 0))); }
std::string SizeText(const std::optional<int64_t>& bytes) { return bytes ? SizeText(*bytes) : Tr("not known"); }
std::string CountText(int64_t count) { return UltraLocalisation::FormatInteger(count); }
std::string MoneyText(const std::optional<Money>& amount) { return amount ? UltraAffiliates::MoneyText(*amount) : Tr("not known"); }

double AmountValue(const Money& amount) {
    return amount.Valid() ? static_cast<double>(amount.Minor()) / std::pow(10.0, amount.Decimals()) : 0.0;
}

// "1 Dec 2026 – 29 Dec 2026", one day alone for a range of one.
std::string RangeText(const std::string& from, const std::string& to) {
    return from == to ? DayText(from) : DayText(from) + " \xE2\x80\x93 " + DayText(to);
}

// "+12 %" of a number against the one before; empty when there was none to
// hold it against.
std::string ChangeText(double now, double before) {
    if (before <= 0 || now < 0) return {};
    const double change = now / before - 1.0;
    const double rounded = std::round(change * 100.0) / 100.0;
    if (rounded == 0) return UltraLocalisation::FormatPercent(0, 0);
    const std::string text = UltraLocalisation::FormatPercent(std::abs(rounded), 0);
    return (rounded > 0 ? "+" : "\xE2\x88\x92") + text;   // a minus sign, not a hyphen
}

// What a tile says under its number: the change, and what it was before.
std::string BeforeText(const std::string& change, const std::string& before) {
    return change.empty() ? TrF("before: {0}", before) : TrF("{0}, before: {1}", change, before);
}

// A tile with a line under its number.
std::shared_ptr<UltraCanvasCard> Tile(const std::string& id, const std::string& what, const std::string& value, const std::string& note, bool bad = false) {
    auto tile = Ui::MakeTile(id, what, value);
    if (bad)
        if (auto* number = dynamic_cast<UltraCanvasLabel*>(tile->GetContent()->FindChildById(id + "Value"))) number->SetTextColor(Ui::Roles().danger);
    tile->AddContent(Ui::MakeWrapped(id + "Note", note.empty() ? "\xC2\xA0" : note, Ui::SizeSmall(), LabelVariant::Muted));
    tile->SetAccessibleName(what + ": " + value + (note.empty() ? "" : ". " + note));
    return tile;
}

// Cards beside each other, equally wide and as tall as the tallest needs.
std::shared_ptr<UltraCanvasContainer> CardRow(const std::string& id, size_t columns) {
    auto row = CreateFormGrid(id, Ui::kGap, Ui::kGap);   // its settings are a grid's that never scrolls
    row->size.width = CSSLayout::Dimension::Pct(100);   // known before the cards are measured, whose texts wrap in it
    CSSLayout::GridTrackSize equal;
    equal.kind = CSSLayout::GridTrackSizeKind::Fr;
    equal.value = CSSLayout::Dimension::Fr(1);
    row->layout.SetGridColumns(std::vector<CSSLayout::GridTrackSize>(columns, equal));
    row->layout.SetGridAlignItems(CSSLayout::AlignItems::Stretch);
    return row;
}

// ----- the charts -----
// The same colour for the same thing in every chart: income (and the storage
// it is paid for) blue, costs orange, the accounts green. Told apart with
// every kind of colour vision on the light and on the dark ground, and at 3:1
// against it (UltraAffiliates' chart has the same three).
Color Blue(bool dark) { return dark ? Color(51, 140, 237) : Color(37, 125, 224); }
Color Orange(bool dark) { return dark ? Color(231, 102, 36) : Color(244, 114, 48); }
Color Green(bool dark) { return dark ? Color(0, 168, 136) : Color(0, 184, 148); }

ChartTheme ThemeOfChart(const std::vector<Color>& colors) {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    ChartTheme look = theme.dark ? ChartThemes::Dark() : ChartThemes::Light();
    look.name = theme.dark ? "UltraCloud Admin dark" : "UltraCloud Admin";
    look.backgroundColor = CardStyle::FromTheme(theme).backgroundColor;
    look.plotAreaColor = look.backgroundColor;
    look.legendBackground = look.backgroundColor;
    look.gridColor = theme.roles.line;
    look.axisLineColor = theme.roles.line;
    look.axisTickColor = theme.roles.line;
    look.axisLabelColor = theme.roles.inkMuted;
    look.titleTextColor = theme.roles.ink;
    look.legendTextColor = theme.roles.ink;
    look.palette = ChartPalette(look.name, colors);
    return look;
}

// What stands under a bar: the day, the day a week begins, the month.
std::string StepText(const Step& step, const std::string& kind) {
    if (kind != "month") return WeekText(step.from);
    const std::optional<UCDate> day = DayOfIso(step.from);
    if (!day) return step.from;
    std::tm when{};
    when.tm_year = day->year - 1900;
    when.tm_mon = day->month - 1;
    when.tm_mday = day->day;
    return UltraLocalisation::FormatDatePattern(when, "MMM yy", UltraLocalisation::CurrentFormats());
}

std::vector<std::string> StepNames(const Economics& figures) {
    std::vector<std::string> names;
    for (const Step& step : figures.course) names.push_back(StepText(step, figures.step));
    return names;
}

// The unit the largest of the sizes is told in, and how many bytes it has.
struct Unit {
    double bytes;
    std::string name;   // " GB", the language's own
};
Unit UnitOf(int64_t largest) {
    const std::string patterns[] = {TrC("file size", "{0} KB"), TrC("file size", "{0} MB"), TrC("file size", "{0} GB"), TrC("file size", "{0} TB"),
                                    TrC("file size", "{0} PB")};
    double bytes = 1024.0;
    size_t unit = 0;
    while (static_cast<double>(largest) >= bytes * 1024.0 && unit + 1 < std::size(patterns)) {
        bytes *= 1024.0;
        ++unit;
    }
    std::string name = patterns[unit];
    const size_t at = name.find("{0}");
    if (at != std::string::npos) name.erase(at, 3);
    return {bytes, name};
}

template <typename ChartType>
void Finish(ChartType& chart, const std::string& name, const std::vector<Color>& colors) {
    chart.SetTheme(ThemeOfChart(colors));
    chart.SetAccessibleName(name);
    chart.layoutItem.SetFlexShrink(0);
}
} // namespace

// ===========================================================================
// The page
// ===========================================================================
void CloudAdminWindow::BuildDashboard() {
    UltraCanvasContainer& pane = NewPane();
    nowPane_ = Ui::MakeColumn("caNow", Ui::kGap);
    pane.AddChild(nowPane_);
    pane.AddChild(BuildRangeRow());
    rangePane_ = Ui::MakeColumn("caRange", Ui::kGap);
    pane.AddChild(rangePane_);
    if (figures_) ShowFigures();
    else rangePane_->AddChild(Ui::MakeWrapped("caLoading", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted));
}

std::shared_ptr<UltraCanvasContainer> CloudAdminWindow::BuildRangeRow() {
    auto both = Ui::MakeColumn("caRangeRow", 8.0f);
    both->SetPadding(4, 0, 0, 0);

    presetChoice_ = std::make_shared<UltraCanvasSegmentedControl>("caPresets", 0, 0, 0, Ui::kControlHeight);
    presetChoice_->SetAccessibleName(Tr("Range"));
    presetChoice_->SetAllowNoSelection(true);
    presetChoice_->SetWidthMode(SegmentWidthMode::FitContent);
    presetChoice_->size.width = CSSLayout::Dimension::Auto();
    for (const Preset preset : kPresets) presetChoice_->AddSegment(PresetLabel(preset));
    presetChoice_->layoutItem.SetFlexShrink(1);
    presetChoice_->onSegmentSelected = [this](int index) {
        if (settingRange_ || index < 0 || static_cast<size_t>(index) >= std::size(kPresets)) return;
        SetRange(RangeOf(kPresets[index], TodayUtc()), index);
    };
    auto presets = Ui::MakeRow("caPresetRow");   // a row of its own: in another language the words are longer
    presets->AddChild(presetChoice_);
    presets->AddStretchSpacer(1);
    both->AddChild(presets);

    auto row = Ui::MakeRow("caDaysRow");
    row->size.height = CSSLayout::Dimension::Auto();
    rangeText_ = Ui::MakeWrapped("caRangeText", "", Ui::SizeBody(), LabelVariant::Muted);
    row->AddChild(Ui::Grow(rangeText_));

    const auto picker = [this](const std::string& id, const std::string& name) {
        auto field = CreateDatePicker(id, 0, 0, kDateWidth, Ui::kControlHeight);
        field->SetAccessibleName(name);
        field->SetFollowTheme(true);
        field->SetMaxDate(TodayUtc());
        field->layoutItem.SetFlexShrink(0);
        field->onDateChanged = [this](const UCDate&) {
            if (settingRange_ || !fromPicker_ || !toPicker_) return;
            Range range{fromPicker_->GetSelectedDate(), toPicker_->GetSelectedDate()};
            if (!range.from.IsValid() || !range.to.IsValid()) return;
            // The other end follows rather than leaving a range that ends before it begins.
            if (range.to < range.from) {
                if (range.to == range_.to) range.to = range.from;
                else range.from = range.to;
            }
            SetRange(range, -1);
        };
        return field;
    };
    const auto caption = [](const std::string& id, const std::string& text) {
        auto label = Ui::MakeLine(id, text, Ui::SizeBody(), LabelVariant::Muted);
        label->size.width = CSSLayout::Dimension::Auto();
        label->layoutItem.SetFlexShrink(0);
        return label;
    };
    row->AddChild(caption("caFromCaption", TrC("a range of days", "From")));
    fromPicker_ = picker("caFrom", TrC("a range of days", "The first day"));
    row->AddChild(fromPicker_);
    row->AddChild(caption("caToCaption", TrC("a range of days", "to")));
    toPicker_ = picker("caTo", TrC("a range of days", "The last day"));
    row->AddChild(toPicker_);
    both->AddChild(row);
    SetRange(range_, preset_);
    return both;
}

void CloudAdminWindow::SetRange(const Range& range, int preset) {
    const bool other = !(range == range_);
    range_ = range;
    preset_ = preset;
    settingRange_ = true;
    if (preset < 0) presetChoice_->DeselectAll();
    else presetChoice_->SetSelectedIndex(preset);
    if (fromPicker_) fromPicker_->SetSelectedDate(range.from);
    if (toPicker_) toPicker_->SetSelectedDate(range.to);
    settingRange_ = false;
    if (other) LoadFigures();
}

void CloudAdminWindow::LoadFigures() {
    // A preset asked again tomorrow is tomorrow's.
    if (preset_ >= 0) {
        const Range today = RangeOf(kPresets[preset_], TodayUtc());
        if (!(today == range_)) {
            SetRange(today, preset_);
            return;
        }
    }
    const int turn = ++figuresTurn_;
    refresh_->SetDisabled(true);
    async_.Run([service = Service(), range = range_]() { return service.GetEconomics(range); },
               [this, turn](const Result<Economics>& figures) {
                   if (turn != figuresTurn_) return;   // another range has been chosen since
                   refresh_->SetDisabled(!SignedIn());
                   if (!figures) {
                       // Figures of another range must not stand under this one's days.
                       figures_.reset();
                       if (rangePane_) rangePane_->ClearChildren();
                       Failed(figures.error);
                       return;
                   }
                   SetNotice("");
                   figures_ = figures.Value();
                   ShowFigures();
               });
}

void CloudAdminWindow::ShowFigures() {
    if (!nowPane_ || !rangePane_ || !figures_) return;   // another page meanwhile
    nowPane_->ClearChildren();
    rangePane_->ClearChildren();
    AddNow(*nowPane_, *figures_);
    AddRange(*rangePane_, *figures_);
    AddCharts(*rangePane_, *figures_);
    AddHosterCosts(*rangePane_, *figures_);
    AddPackages(*rangePane_, *figures_);
}

// ===========================================================================
// What there is now
// ===========================================================================
void CloudAdminWindow::AddNow(UltraCanvasContainer& pane, const Economics& figures) {
    const Now& now = figures.now;
    auto head = Ui::MakeRow("caNowHead");
    head->AddChild(Ui::Grow(Ui::MakeLine("caNowTitle", Tr("Now"), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));
    auto accounts = Ui::MakePill("caNowAccounts", Tr("Accounts in the browser"), 170, ButtonVariant::Ghost);
    accounts->SetTooltip(Tr("Opens the store's list: who keeps how much, an amount for one account, stopping one"));
    accounts->onClick = [this]() { OpenInBrowser("/operator/storage/accounts/"); };
    head->AddChild(accounts);
    pane.AddChild(head);

    auto tiles = CardRow("caNowTiles", 5);
    tiles->AddChild(Tile("caTileUsed", Tr("Storage used"), SizeText(now.usedBytes), TrF("{0} sold", SizeText(now.soldBytes))));
    tiles->AddChild(Tile("caTileAccounts", Tr("Accounts with files"), CountText(now.accounts), TrN("{n} file", "{n} files", now.files)));
    tiles->AddChild(Tile("caTilePaying", Tr("Paying accounts"), CountText(now.paying),
                         now.ending > 0 ? TrN("{n} of them ends with its period", "{n} of them end with their period", now.ending) : Tr("none is cancelled")));
    tiles->AddChild(Tile("caTileMonthly", Tr("Monthly income"), UltraAffiliates::MoneyText(now.monthlyNet),
                         TrF("{0} with VAT", UltraAffiliates::MoneyText(now.monthlyGross))));
    tiles->AddChild(Tile("caTileMonthlyCost", Tr("Monthly storage cost"), MoneyText(now.monthlyCost), Tr("for what is stored now")));
    pane.AddChild(tiles);

    // What wants a look, only when there is any.
    std::string states;
    const auto add = [&states](int64_t count, const std::string& text) {
        if (count > 0) states += (states.empty() ? "" : "  ·  ") + text;
    };
    add(now.nearlyFull, TrN("{n} account is nearly full", "{n} accounts are nearly full", now.nearlyFull));
    add(now.over, TrN("{n} account is over its limit", "{n} accounts are over their limit", now.over));
    add(now.stopped, TrN("{n} account is stopped", "{n} accounts are stopped", now.stopped));
    if (!states.empty()) pane.AddChild(Ui::MakeWrapped("caStates", states, Ui::SizeBody()));
}

// What the figures leave out, said before they are read.
void CloudAdminWindow::AddHints(UltraCanvasContainer& pane, const Economics& figures) {
    std::string hints;
    const auto add = [&hints](const std::string& text) { hints += (hints.empty() ? "" : "\n") + text; };
    if (!figures.connected) add(Tr("The store is connected to no storage: nothing can be stored or sold yet."));
    std::string unpriced;
    for (const HosterCost& hoster : figures.hosters)
        if (!hoster.priced) unpriced += (unpriced.empty() ? "" : ", ") + hoster.name;
    if (!unpriced.empty()) add(TrF("There are days without a price for {0}: the storage costs more than it says here. Prices are entered under Hosters and prices.", unpriced));
    if (figures.recordedSince.empty()) add(Tr("How much is stored has not been written down on any day yet: the store's daily timer does it."));
    else if (figures.range.from < figures.recordedSince)
        add(TrF("How much is stored is known from {0} on: the days before have no storage cost.", DayText(figures.recordedSince)));
    if (!figures.feesKnown) add(Tr("What the payment provider keeps of a payment is not entered and counts as nothing. It is entered under Hosters and prices."));
    if (!figures.otherCurrencies.empty()) add(TrF("Payments in other currencies are not in the sums: {0}.", MoneyList(figures.otherCurrencies)));
    if (!hints.empty()) pane.AddChild(Ui::MakeWrapped("caHints", hints, Ui::SizeSmall(), LabelVariant::Muted));
}

// ===========================================================================
// The range
// ===========================================================================
void CloudAdminWindow::AddRange(UltraCanvasContainer& pane, const Economics& figures) {
    const Summary &range = figures.range, &before = figures.before;
    rangeText_->SetText(TrF("{0}, compared with {1}", RangeText(range.from, range.to), RangeText(before.from, before.to)));
    const auto change = [](const Money& now, const Money& then) { return ChangeText(AmountValue(now), AmountValue(then)); };
    AddHints(pane, figures);   // under the choice of the range, which must not move while one is choosing
    using UltraAffiliates::MoneyText;
    auto tiles = CardRow("caRangeTiles", 5);
    tiles->AddChild(Tile("caTileIncome", Tr("Income without VAT"), MoneyText(range.income.net),
                         BeforeText(change(range.income.net, before.income.net), MoneyText(before.income.net)), range.income.net.IsNegative()));
    tiles->AddChild(Tile("caTileCost", Tr("Storage hosters"), MoneyText(range.cost), BeforeText(change(range.cost, before.cost), MoneyText(before.cost))));
    tiles->AddChild(Tile("caTileFees", Tr("Payment provider"), figures.feesKnown ? MoneyText(range.income.fees) : Tr("not entered"),
                         figures.feesKnown ? BeforeText(change(range.income.fees, before.income.fees), MoneyText(before.income.fees)) : std::string()));
    tiles->AddChild(Tile("caTileResult", Tr("What is left"), MoneyText(range.result), BeforeText(change(range.result, before.result), MoneyText(before.result)),
                         range.result.IsNegative()));
    tiles->AddChild(Tile("caTileJoined", Tr("New paying accounts"), CountText(range.joined),
                         BeforeText(ChangeText(static_cast<double>(range.joined), static_cast<double>(before.joined)), CountText(before.joined))));
    pane.AddChild(tiles);

    std::string line = TrF("{0} with VAT, of which {1} is VAT", MoneyText(range.income.gross), MoneyText(range.income.vat));
    line += "  ·  " + TrN("{n} payment", "{n} payments", range.income.payments);
    if (range.income.reversals > 0) line += "  ·  " + TrF("{0} paid back", MoneyText(range.income.refunds));
    if (range.left > 0) line += "  ·  " + TrN("{n} account stopped paying", "{n} accounts stopped paying", range.left);
    line += "  ·  " + TrF("stored at the end: {0}", SizeText(range.usedBytes));
    pane.AddChild(Ui::MakeWrapped("caRangeLine", line, Ui::SizeBody()));
}

void CloudAdminWindow::AddCharts(UltraCanvasContainer& pane, const Economics& figures) {
    if (figures.course.empty()) return;
    const bool dark = UltraCanvasTheme::Current().dark;
    const std::vector<std::string> names = StepNames(figures);
    const std::string by = figures.step == "day" ? Tr("By the day") : figures.step == "week" ? Tr("By the week, from Monday") : Tr("By the month");

    // ----- income and costs, one axis: both are money -----
    auto money = Ui::MakeSection("caMoney", TrF("Income and costs, {0}", figures.currency), by);
    auto bars = CreateEngineBarChart("caMoneyBars", 0, 0, 0, kChartHeight);
    EngineBarSeries income{Tr("Income without VAT"), {}}, costs{Tr("Storage hosters and payment provider"), {}};
    for (const Step& step : figures.course) {
        income.values.push_back(AmountValue(step.net));
        costs.values.push_back(step.cost + AmountValue(step.fees));
    }
    bars->SetCategories(names);
    bars->SetSeries({income, costs});
    bars->SetArrangement(ChartBarArrangement::Grouped);
    bars->SetSlotFill(0.6, 0.12);
    bars->SetValueFormat("", "", false, 2);
    bars->SetShowLegend(true);
    bars->SetLegendPosition(ChartLegendPosition::TopStart);
    Finish(*bars, TrF("Income and costs, {0}", figures.currency), {Blue(dark), Orange(dark)});
    money->AddContent(bars);
    pane.AddChild(money);

    // ----- how much is stored, and how many pay: each on an axis of its own -----
    auto pair = CardRow("caPair", 2);
    int64_t largest = 0;
    for (const Step& step : figures.course) largest = std::max(largest, step.usedBytes.value_or(0));
    const Unit unit = UnitOf(largest);
    EngineLineSeries stored, paying;
    stored.name = Tr("Storage used");
    paying.name = Tr("Paying accounts");
    for (const Step& step : figures.course) {
        stored.values.push_back(step.usedBytes ? static_cast<double>(*step.usedBytes) / unit.bytes : std::numeric_limits<double>::quiet_NaN());
        paying.values.push_back(static_cast<double>(step.paying));
    }
    const auto line = [&](const std::string& id, const EngineLineSeries& series, const Color& color, const std::string& suffix, int decimals) {
        auto section = Ui::MakeSection(id, series.name, by);
        auto chart = CreateEngineLineChart(id + "Line", 0, 0, 0, kChartHeight);
        chart->SetCategories(names);
        chart->SetSeries({series});
        chart->SetMode(EngineLineChartMode::Area);
        chart->SetLineWidth(2.0f);
        chart->SetAreaOpacity(0.16f);
        chart->SetShowEdgeLines(true);
        const bool few = names.size() <= 14;
        chart->SetShowMarkers(few);
        chart->SetCategoryPadding(few ? 0.5 : 0.0);   // the first and the last marker stay whole
        chart->SetValueFormat("", suffix, false, decimals);
        chart->SetShowLegend(false);   // one series: the title names it
        Finish(*chart, series.name, {color});
        section->AddContent(chart);
        return section;
    };
    const double top = static_cast<double>(largest) / unit.bytes;
    pair->AddChild(line("caStored", stored, Blue(dark), unit.name, top < 10 ? 1 : 0));
    pair->AddChild(line("caPaying", paying, Green(dark), "", 0));
    pane.AddChild(pair);
}

// ===========================================================================
// The tables
// ===========================================================================
void CloudAdminWindow::AddHosterCosts(UltraCanvasContainer& pane, const Economics& figures) {
    auto section = Ui::MakeSection("caHosters", Tr("Costs by storage hoster"),
                                   TrF("{0}. Reckoned from what was stored on every day and that day's prices: an estimate of the hoster's bill, not the bill.",
                                       RangeText(figures.range.from, figures.range.to)));
    if (figures.hosters.empty()) {
        section->AddContent(Ui::MakeWrapped("caHostersNone", Tr("Nothing was stored in these days."), Ui::SizeBody(), LabelVariant::Muted));
    } else {
        using UltraAffiliates::MoneyText;
        auto table = std::make_shared<Ui::Table>("caHosterTable",
                                                 std::vector<Ui::Column>{{Tr("Hoster")}, {Tr("Total"), true}, {Tr("Storage"), true}, {Tr("Requests"), true},
                                                                         {Tr("Traffic"), true}, {Tr("Fixed fee"), true}, {Tr("Stored on average"), true},
                                                                         {Tr("Writes"), true}, {Tr("Reads"), true}, {Tr("Fetched"), true}});   // the money first: a narrow window shows it without scrolling
        std::vector<std::vector<std::string>> rows;
        std::vector<std::string> tips;
        int64_t writes = 0, reads = 0, out = 0;
        Money storage = Money::Zero(figures.currency), requests = storage, traffic = storage, fixed = storage;
        for (const HosterCost& hoster : figures.hosters) {
            rows.push_back({hoster.name, MoneyText(hoster.total), MoneyText(hoster.storage), MoneyText(hoster.requests), MoneyText(hoster.traffic), MoneyText(hoster.fixed),
                            SizeText(hoster.averageBytes), CountText(hoster.writes), CountText(hoster.reads), SizeText(hoster.bytesOut)});
            tips.push_back(!hoster.priced ? Tr("There are days without a price: it costs more than this.") : hoster.inUse ? Tr("The files are stored here now.") : std::string());
            writes += hoster.writes, reads += hoster.reads, out += hoster.bytesOut;
            storage += hoster.storage, requests += hoster.requests, traffic += hoster.traffic, fixed += hoster.fixed;
        }
        if (rows.size() > 1) {
            rows.push_back({Tr("Total"), MoneyText(figures.range.cost), MoneyText(storage), MoneyText(requests), MoneyText(traffic), MoneyText(fixed), "",
                            CountText(writes), CountText(reads), SizeText(out)});
            tips.push_back("");
        }
        table->SetRows(rows, tips);
        section->AddContent(table);
    }
    section->AddActionButton("caHostersPrices", Tr("Prices"), [this]() { ShowPage(Page::Prices); }, 90.0f);
    pane.AddChild(section);
}

void CloudAdminWindow::AddPackages(UltraCanvasContainer& pane, const Economics& figures) {
    auto section = Ui::MakeSection("caPackages", TrC("subscriptions for sale", "Plans"),
                                   Tr("What there is now, whatever the days above. The cost is that of what the accounts keep, before what the hoster gives free."));
    auto table = std::make_shared<Ui::Table>("caPackageTable",
                                             std::vector<Ui::Column>{{TrC("subscriptions for sale", "Plan")}, {Tr("Size"), true}, {Tr("Accounts"), true}, {Tr("Stored"), true},
                                                                     {Tr("Monthly income"), true}, {Tr("Monthly cost"), true}, {Tr("Left per month"), true}});
    std::vector<std::vector<std::string>> rows;
    for (const Package& package : figures.packages) {
        const std::optional<Money> left = package.monthlyCost ? std::optional<Money>(package.monthlyNet - *package.monthlyCost) : std::nullopt;
        rows.push_back({package.paid ? (package.name.empty() ? package.size : package.name) : Tr("Free"), package.size, CountText(package.accounts), SizeText(package.usedBytes),
                        UltraAffiliates::MoneyText(package.monthlyNet), MoneyText(package.monthlyCost), MoneyText(left)});
    }
    table->SetRows(rows);
    section->AddContent(table);
    section->AddActionButton("caPackagesPlans", Tr("Open the plans"), [this]() { ShowPage(Page::Plans); }, 120.0f);
    pane.AddChild(section);
}

} // namespace UltraCloudAdmin
