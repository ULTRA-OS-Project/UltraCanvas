// Apps/UltraAffiliates/ui/AffiliateUi.cpp
// Version: 0.1.1 - the room beside the scrollbar is ScrollbarStyle::Gutter()
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateUi.h"

#include "UltraCanvasFormLayout.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <optional>

using namespace UltraCanvas;

namespace UltraAffiliates {

// ===========================================================================
// The texts
// ===========================================================================
std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string StateLabel(const std::string& state) {
    if (state == "applied") return Tr("Waiting for the review");
    if (state == "active") return TrC("affiliate", "Active");
    if (state == "paused") return TrC("affiliate", "Paused");
    if (state == "blocked") return TrC("affiliate", "Blocked");
    if (state == "banned") return TrC("affiliate", "Banned");
    if (state == "closed") return TrC("affiliate", "Closed");
    return state;
}

BadgeVariant StateVariant(const std::string& state) {
    if (state == "active") return BadgeVariant::Successful;
    if (state == "applied") return BadgeVariant::Info;
    if (state == "paused") return BadgeVariant::Warning;
    if (state == "blocked" || state == "banned") return BadgeVariant::Danger;
    return BadgeVariant::Neutral;
}

std::string SanctionLabel(const std::string& kind) {
    if (kind == "block") return StateLabel("blocked");
    if (kind == "ban") return StateLabel("banned");
    if (kind == "lift") return TrC("affiliate", "Lifted");
    return kind;
}

std::string MoneyText(const Money& amount) {
    if (!amount.Valid()) return "-";
    const int decimals = amount.Decimals();
    const double value = static_cast<double>(amount.Minor()) / std::pow(10.0, decimals);
    return UltraLocalisation::FormatNumber(value, decimals) + "\xC2\xA0" + amount.Currency();   // a no-break space
}

std::string MoneyList(const std::vector<Money>& amounts) {
    std::string out;
    for (const Money& amount : amounts) out += (out.empty() ? "" : ", ") + MoneyText(amount);
    return out.empty() ? "-" : out;
}

std::string PercentText(const std::string& percent) {
    double value = 0;
    if (!TryParseFloat(percent, value)) return percent;
    return UltraLocalisation::FormatPercent(value / 100.0);
}

std::string DaysText(int days) { return TrN("{n} day", "{n} days", days); }

namespace {
// "YYYY-MM-DD" as a calendar day.
std::optional<std::tm> DayOf(const std::string& iso) {
    if (iso.size() < 10) return std::nullopt;
    std::tm day{};
    day.tm_year = std::atoi(iso.substr(0, 4).c_str()) - 1900;
    day.tm_mon = std::atoi(iso.substr(5, 2).c_str()) - 1;
    day.tm_mday = std::atoi(iso.substr(8, 2).c_str());
    if (day.tm_year < 70 || day.tm_mon < 0 || day.tm_mon > 11 || day.tm_mday < 1 || day.tm_mday > 31) return std::nullopt;
    return day;
}
} // namespace

std::string DayText(const std::string& iso) {
    const std::optional<std::tm> day = DayOf(iso);
    return day ? UltraLocalisation::FormatDate(*day, UltraLocalisation::DateStyle::Medium) : iso;
}

std::string WeekText(const std::string& iso) {
    const std::optional<std::tm> day = DayOf(iso);
    if (!day) return iso;
    // The short date without its year: the order and the separators stay the language's.
    std::string text = UltraLocalisation::FormatDate(*day, UltraLocalisation::DateStyle::Short);
    const std::string year = std::to_string(day->tm_year + 1900);
    size_t at = text.find(year);
    size_t length = year.size();
    if (at == std::string::npos) {   // a two-digit year is the last part, or the first of three
        length = 2;
        at = text.size() >= 2 && text.compare(text.size() - 2, 2, year.substr(2)) == 0 ? text.size() - 2 : 0;
    }
    text.erase(at, length);
    const auto separator = [](char c) { return c == '/' || c == '-' || c == ' ' || c == ','; };
    while (!text.empty() && separator(text.back())) text.pop_back();
    while (!text.empty() && (separator(text.front()) || text.front() == '.')) text.erase(text.begin());
    return text;
}

std::string PriceText(const Product& product) {
    const std::string price = MoneyText(product.price);
    if (product.pricing == "monthly") return TrF("{0} a month", price);
    if (product.pricing == "yearly") return TrF("{0} a year", price);
    return price;
}

std::string SourceText(const Commission& line) {
    if (line.basis == "super") return TrF("The share of {0}", line.affiliate);
    if (line.basis == "bound_customer") return TrF("Customer {0}", line.customer);
    return line.label.empty() ? Tr("Your link") : TrF("Your link, {0}", line.label);
}

std::string CommissionText(const Commission& line) {
    if (line.state == "pending" && line.awaitsDelivery) return Tr("Waiting for delivery");
    if (line.state == "pending") return line.approveAfter.empty() ? Tr("Pending") : TrF("Pending until {0}", DayText(line.approveAfter));
    if (line.state == "reversal") return Tr("Taken back");
    if (line.state == "forfeited") return Tr("Forfeited");
    return line.paid ? Tr("Paid") : Tr("Approved");
}

std::string HeldText(const Commission& line) {
    if (line.heldUntil.empty() || line.released || line.held.IsZero()) return {};
    return TrF("{0} held until {1}", MoneyText(line.held), DayText(line.heldUntil));
}

std::string ErrorText(const Error& error) {
    if (error.status == 401) return Tr("You are signed out of your UltraAccount. Sign in again.");
    if (error.code == "too_many_requests") return Tr("Too many tries. Wait a while and try again.");
    if (error.code == "wrong_code") return Tr("That is not the code, or it is older than ten minutes. Ask for a new one.");
    if (error.code == "not_sent") return Tr("The text could not be sent. Try again later.");
    if (error.code == "email_not_verified") return Tr("Confirm your email address first: the account mailed you a link.");
    if (error.code == "invalid") return Tr("Look at the fields marked below.");
    return error.message;
}

std::string FieldErrorText(const std::string& field, const FieldError& error) {
    if (error.code == "required") return Tr("This is needed.");
    if (error.code == "taken") return Tr("That name is taken.");
    if (error.code == "unknown") return Tr("There is no active affiliate of that name.");
    if (error.code == "max_length") return Tr("This is too long.");
    if (field == "phone") return Tr("With the country's code, digits only: +491701234567.");
    if (field == "handle") return Tr("3 to 32 letters, digits, dots or underscores.");
    if (field == "website") return Tr("This is not a web address.");
    if (field == "skrill_email") return Tr("This is not an email address.");
    return error.message;
}

// ===========================================================================
// The elements
// ===========================================================================
namespace Ui {

std::shared_ptr<UltraCanvasLabel> MakeLine(const std::string& id, const std::string& text, float size, LabelVariant variant, FontWeight weight) {
    auto label = CreateLabel(id, 0, 0, 0, size + 12.0f, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    return label;
}

std::shared_ptr<UltraCanvasLabel> MakeWrapped(const std::string& id, const std::string& text, float size, LabelVariant variant, FontWeight weight) {
    auto label = MakeLine(id, text, size, variant, weight);
    label->SetWrap(TextWrap::WrapWord);
    label->size.height = CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexShrink(0);
    return label;
}

std::shared_ptr<UltraCanvasButton> MakePill(const std::string& id, const std::string& text, float minWidth, ButtonVariant variant) {
    auto button = CreateButton(id, 0, 0, minWidth, kControlHeight, text);
    button->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(minWidth);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    button->SetThemeVariant(variant);
    button->SetFollowTheme(true);
    return button;
}

std::shared_ptr<UltraCanvasTextArea> MakeArea(const std::string& id, const std::string& name, const std::string& text) {
    auto area = std::make_shared<UltraCanvasTextArea>(id, 0, 0, 0, 66);
    area->SetWordWrap(true);
    area->SetShowLineNumbers(false);
    area->SetHighlightSyntax(false);
    area->SetBorders(1, Roles().lineStrong);   // an area has no border of its own; a line of text beside it has this one
    area->SetText(text);
    area->SetAccessibleName(name);
    return area;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float height) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    DisableScrollbars(row);
    return row;
}

std::shared_ptr<UltraCanvasContainer> MakeColumn(const std::string& id, float gap) {
    auto column = CreateContainer(id, 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->size.height = CSSLayout::Dimension::Auto();
    column->layoutItem.SetFlexShrink(0);
    DisableScrollbars(column);
    return column;
}

std::shared_ptr<UltraCanvasContainer> MakeScrollColumn(const std::string& id, float gap) {
    auto column = CreateContainer(id, 0, 0, 0, 0);
    ContainerStyle style = column->GetContainerStyle();
    style.autoShowScrollbars = true;
    style.autoShowHorizontalScrollbar = false;   // the content wraps to the pane's width
    column->SetContainerStyle(style);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->SetPadding(2);
    return Grow(column);
}

std::shared_ptr<UltraCanvasCard> MakeSection(const std::string& id, const std::string& title, const std::string& note) {
    auto card = CreateCard(id, title, note);
    card->layoutItem.SetFlexShrink(0);
    card->GetContent()->layout.SetFlexGap(kInnerGap);
    if (auto label = card->GetTitleLabel()) {
        label->SetFontSize(SizeBody());
        label->SetFontWeight(FontWeight::Bold);
    }
    if (auto label = card->GetSubtitleLabel()) {
        label->SetFontSize(SizeSmall());
        label->SetWrap(TextWrap::WrapWord);
        label->size.height = CSSLayout::Dimension::Auto();
    }
    return card;
}

std::shared_ptr<UltraCanvasCard> MakeTile(const std::string& id, const std::string& what, const std::string& value) {
    auto card = CreateCard(id, "", "");
    card->GetContent()->layout.SetFlexGap(2);
    card->AddContent(MakeWrapped(id + "What", what, SizeSmall(), LabelVariant::Muted));
    card->AddContent(MakeWrapped(id + "Value", value, SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    card->SetAccessibleName(what + ": " + value);
    return Grow(card);
}

// ----- the table -----
namespace {
constexpr int kFillLeast = 120;   // the column that takes the rest, as long as the others can give way
constexpr int kTextLeast = 70;    // no column of texts is cut below this
} // namespace

Table::Table(const std::string& id, const std::vector<Column>& columns, int fillColumn, int mostRows)
    : UltraCanvasListView(id, 0, 0, 0, 0), rows_(std::make_shared<UltraCanvasMultiColumnListModel>()), fillColumn_(fillColumn), mostRows_(mostRows) {
    for (const Column& column : columns) {
        rows_->AddColumn(ListColumnDef(column.title, 100, column.number ? TextAlignment::Right : TextAlignment::Left));
        numbers_.push_back(column.number);
    }
    cut_.assign(columns.size(), false);
    tooltipProvider = [this](int row, int column) {
        // Nothing from here means the row's own tip.
        if (row < 0 || row >= rows_->GetItemCount() || column < 0 || static_cast<size_t>(column) >= cut_.size() || !cut_[static_cast<size_t>(column)])
            return std::string();
        const MultiColumnListItem& item = rows_->GetItem(row);
        const std::string text = static_cast<size_t>(column) < item.labels.size() ? item.labels[static_cast<size_t>(column)] : std::string();
        return item.tooltip.empty() ? text : text + "\n" + item.tooltip;
    };
    SetModel(rows_);
    SetShowHeader(true);
    SetRowHeight(kRowHeight);
    ListViewStyle style = GetStyle();
    style.headerHeight = kHeaderHeight;
    style.rowHeight = kRowHeight;
    style.showHeader = true;
    SetStyle(style);
    SetFollowTheme(true);
    SetSelection(std::make_shared<UltraCanvasSingleSelection>());
    layoutItem.SetFlexShrink(0);
    SetRows({});
}

void Table::SetRows(const std::vector<std::vector<std::string>>& rows, const std::vector<std::string>& tips) {
    std::vector<MultiColumnListItem> items;
    items.reserve(rows.size());
    for (const auto& row : rows) {
        items.emplace_back(row);
        if (items.size() <= tips.size()) items.back().tooltip = tips[items.size() - 1];
    }
    rows_->SetItems(std::move(items));
    FitHeight();
}

void Table::FitHeight() {
    const int shown = std::clamp(rows_->GetItemCount(), 1, mostRows_);
    const int bar = sideways_ ? static_cast<int>(GetStyle().scrollbarStyle.Gutter()) : 0;
    SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(static_cast<float>(kHeaderHeight + shown * kRowHeight + 2 + bar)));
    InvalidateLayout();
}

void Table::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    if (ctx && !ColumnsUserAdjusted()) {
        FontStyle font = UltraCanvasTheme::Current().Font(ThemeTextRole::Body);
        // The columns fill the table to the pixel. Whether the rows scroll is
        // reckoned here, not read off the scrollbars: those still belong to
        // the widths of the last time.
        const int inner = static_cast<int>(GetHeight() - GetTotalBorderVertical() - GetTotalPaddingVertical()) - kHeaderHeight;
        int rest = static_cast<int>(GetWidth() - GetTotalBorderHorizontal() - GetTotalPaddingHorizontal());
        if (rows_->GetRowCount() * kRowHeight > inner) rest -= static_cast<int>(GetStyle().scrollbarStyle.Gutter());
        std::vector<int> widths(static_cast<size_t>(rows_->GetColumnCount()), 0);
        for (int column = 0; column < rows_->GetColumnCount(); ++column) {
            if (column == fillColumn_) continue;
            widths[static_cast<size_t>(column)] = std::max(MeasureColumnTextWidth(ctx, column, font), MeasureHeaderWidth(ctx, column)) + 18;
            rest -= widths[static_cast<size_t>(column)];
        }
        // More than there is room for: the widest texts are cut short, never
        // an amount, and nothing has to be scrolled sideways.
        while (rest < kFillLeast) {
            int widest = -1;
            for (int column = 0; column < rows_->GetColumnCount(); ++column)
                if (column != fillColumn_ && !numbers_[static_cast<size_t>(column)] && widths[static_cast<size_t>(column)] > kTextLeast &&
                    (widest < 0 || widths[static_cast<size_t>(column)] > widths[static_cast<size_t>(widest)]))
                    widest = column;
            if (widest < 0) break;
            --widths[static_cast<size_t>(widest)];
            ++rest;
        }
        // Still too much: it does scroll sideways, and then there is no
        // reason to cut the text of the column that takes the rest.
        const int wanted = MeasureColumnTextWidth(ctx, fillColumn_, font) + 18;
        const int least = std::clamp(wanted, kTextLeast, kFillLeast);
        widths[static_cast<size_t>(fillColumn_)] = std::max(rest, least);
        if (sideways_ != (rest < least)) {
            sideways_ = !sideways_;
            FitHeight();
        }
        for (int column = 0; column < rows_->GetColumnCount(); ++column) {
            const int width = widths[static_cast<size_t>(column)];
            cut_[static_cast<size_t>(column)] = width < MeasureColumnTextWidth(ctx, column, font);
            if (width != GetColumnWidth(column)) SetColumnWidth(column, width);
        }
    }
    UltraCanvasListView::Render(ctx, dirtyRect);
}

// ----- the form -----
Form::Form(const std::string& id) : id_(id), grid_(CreateFormGrid(id, 10.0f, 14.0f)) {
    grid_->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);   // a caption beside the field's first line, not beside its hint
}

void Form::AddRow(const std::string& name, const std::string& caption, const std::shared_ptr<UltraCanvasUIElement>& control, const std::string& hint) {
    const std::string id = id_ + "_" + name;
    auto label = CreateFormCaption(id + "Caption", caption);
    label->SetFontSize(SizeBody());
    label->SetFollowTheme(true);
    CSSLayout::BoxConstraints limits = label->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minHeight = CSSLayout::Dimension::Px(kControlHeight);
    label->boxConstraints = limits;
    auto cell = MakeColumn(id + "Cell", 2);
    control->layoutItem.SetFlexShrink(0);
    cell->AddChild(control);
    Row row;
    row.name = name;
    if (!hint.empty()) {
        row.hint = MakeWrapped(id + "Hint", hint, SizeSmall(), LabelVariant::Faint);
        cell->AddChild(row.hint);
    }
    row.line = std::dynamic_pointer_cast<UltraCanvasTextInput>(control);
    row.area = std::dynamic_pointer_cast<UltraCanvasTextArea>(control);
    row.error = MakeWrapped(id + "Error", "", SizeSmall());
    row.error->SetTextColor(Roles().danger);
    row.error->SetVisible(false);
    cell->AddChild(row.error);
    AddFormRow(grid_, label, cell);
    rows_.push_back(std::move(row));
}

std::shared_ptr<UltraCanvasTextInput> Form::AddLine(const std::string& name, const std::string& caption, const std::string& hint, const std::string& text) {
    auto input = CreateTextInput(id_ + "_" + name, 0, 0, 0, kControlHeight);
    input->SetText(text);
    input->SetAccessibleName(caption);
    AddRow(name, caption, input, hint);
    return input;
}

std::shared_ptr<UltraCanvasTextArea> Form::AddArea(const std::string& name, const std::string& caption, const std::string& hint, const std::string& text) {
    auto area = MakeArea(id_ + "_" + name, caption, text);
    AddRow(name, caption, area, hint);
    return area;
}

std::string Form::ShowErrors(const FieldErrors& errors) {
    for (const Row& row : rows_) {
        const auto found = errors.find(row.name);
        row.error->SetText(found == errors.end() ? std::string() : FieldErrorText(row.name, found->second));
        row.error->SetVisible(found != errors.end());
        if (row.hint) row.hint->SetVisible(row.hint->GetText() != row.error->GetText());   // what is wrong may be just what the hint says
    }
    std::string rest;
    for (const auto& error : errors)
        if (!Has(error.first)) rest += (rest.empty() ? "" : "\n") + error.second.message;
    return rest;
}

std::string Form::Value(const std::string& name) const {
    for (const Row& row : rows_)
        if (row.name == name) return Trimmed(row.line ? row.line->GetText() : row.area ? row.area->GetText() : std::string());
    return {};
}

bool Form::Has(const std::string& name) const {
    return std::any_of(rows_.begin(), rows_.end(), [&name](const Row& row) { return row.name == name; });
}

} // namespace Ui
} // namespace UltraAffiliates
