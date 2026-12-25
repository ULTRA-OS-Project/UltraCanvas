// Apps/UltraToDo/ui/SignalRows.cpp
// See SignalRows.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SignalRows.h"

#include "ToDoFormat.h"
#include "ToDoTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTimePicker.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <iterator>
#include <string>

using namespace UltraCanvas;

namespace UltraToDo {

namespace {
constexpr float kRowGap = 6.0f;
constexpr size_t kRowsShown = 4;   // more than these scroll
constexpr int kMostOfAUnit = 999;
constexpr int kUnitMinutes[] = {1, 60, 24 * 60, 7 * 24 * 60};

// What a row offers as its time. "At" is "before" with no time between, and
// has no amount to set.
struct WhenChoice {
    ToDoSignal::When when;
    bool amount;
};
constexpr WhenChoice kWhenChoices[] = {
    {ToDoSignal::When::BeforeStart, true}, {ToDoSignal::When::BeforeStart, false},
    {ToDoSignal::When::BeforeEnd, true},   {ToDoSignal::When::BeforeEnd, false},
    {ToDoSignal::When::AfterEnd, true},    {ToDoSignal::When::OnDate, false},
};

std::vector<std::string> WhenTexts() {   // in the order of kWhenChoices
    return {Tr("before the latest start"), Tr("at the latest start"), Tr("before the planned end"),
            Tr("at the planned end"), Tr("after the planned end"), Tr("on a date")};
}

int WhenIndexOf(const ToDoSignal& signal) {
    const bool amount = signal.when != ToDoSignal::When::OnDate && signal.minutes > 0;
    for (size_t i = 0; i < std::size(kWhenChoices); ++i)
        if (kWhenChoices[i].when == signal.when && kWhenChoices[i].amount == amount) return static_cast<int>(i);
    // After the planned end by nothing is at it.
    return 3;
}

const WhenChoice& WhenOf(const UltraCanvasDropdown* when) {
    const int index = when->GetSelectedIndex();
    return kWhenChoices[index >= 0 && index < static_cast<int>(std::size(kWhenChoices)) ? index : 0];
}

// The largest unit the minutes are a whole number of.
int UnitIndexOf(int minutes) {
    int unit = 0;
    for (size_t i = 0; i < std::size(kUnitMinutes); ++i)
        if (minutes > 0 && minutes % kUnitMinutes[i] == 0) unit = static_cast<int>(i);
    return unit;
}

template <typename T>
T* Place(const std::shared_ptr<UltraCanvasContainer>& box, const std::shared_ptr<T>& element) {
    element->layoutItem.SetFlexShrink(0);
    box->AddChild(element);
    return element.get();
}
} // namespace

// The rows' list, which goes to its end - to a row just added - once that row
// has its place.
class SignalRows::List : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    void ShowEnd() {
        toEnd_ = true;
        InvalidateLayout();
    }
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasContainer::Arrange(finalRect, ctx);
        if (!toEnd_) return;
        toEnd_ = false;
        ScrollToVertical(static_cast<int>(static_cast<float>(GetChildCount()) * (Theme::kControlHeight + kRowGap)));
    }

private:
    bool toEnd_ = false;
};

std::shared_ptr<UltraCanvasContainer> SignalRows::Build(const std::vector<ToDoSignal>& signals, bool hasEnd) {
    hasEnd_ = hasEnd;
    auto column = CreateContainer("tdSignals", 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(kRowGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    column->size.height = CSSLayout::Dimension::Auto();
    column->layoutItem.SetFlexGrow(1).SetFlexShrink(1);

    auto list = std::make_shared<List>("tdSignalList", 0, 0, 0, Theme::kControlHeight);
    list->layout.SetFlexColumn().SetFlexGap(kRowGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ContainerStyle style = list->GetContainerStyle();
    style.autoShowScrollbars = true;
    style.autoShowHorizontalScrollbar = false;
    list->SetContainerStyle(style);
    list_ = list.get();
    auto none = Theme::MakeRoleLine("tdNoSignals", Tr("No reminders or alarms"), Theme::kControlHeight,
                                    Theme::SizeBody(), LabelVariant::Faint);
    none_ = none.get();
    list->AddChild(none);
    column->AddChild(list);

    auto add = Theme::MakePill("tdAddSignal", Tr("Add reminder or alarm"), 160);
    add->SetTooltip(Tr("A task can have any number of them, each at a time of its own"));
    add->onClick = [weak = weak_from_this()]() {
        auto self = weak.lock();
        if (!self) return;
        // An hour before the planned end; without one, tomorrow morning.
        ToDoSignal fresh;
        fresh.when = self->hasEnd_ ? ToDoSignal::When::BeforeEnd : ToDoSignal::When::OnDate;
        fresh.minutes = 60;
        self->AddRow(fresh);
        self->ShowList();
        self->list_->ShowEnd();
        self->Changed();
    };
    column->AddChild(add);

    for (const ToDoSignal& signal : signals) AddRow(signal);
    ShowList();
    return column;
}

void SignalRows::AddRow(const ToDoSignal& signal) {
    const int number = nextNumber_++;
    const std::string id = "tdSignal" + std::to_string(number);
    const auto changed = [weak = weak_from_this()]() {
        if (auto self = weak.lock()) self->Changed();
    };

    Row row;
    row.givenFor = signal.givenFor;
    row.box = CreateContainer(id, 0, 0, 0, Theme::kControlHeight);
    row.box->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row.box->layoutItem.SetFlexShrink(0);

    row.kind = Place(row.box, CreateDropdown(id + ".kind", 0, 0, 140, Theme::kControlHeight));
    row.kind->AddItem(Tr("Reminder"));
    row.kind->AddItem(Tr("Alarm"));
    row.kind->SetSelectedIndex(signal.kind == ToDoNoticeKind::Alarm ? 1 : 0, false);
    row.kind->SetAccessibleName(Tr("Reminder or alarm"));
    row.kind->SetTooltip(Tr("A reminder is shown and goes again; an alarm stays until it is answered"));

    const int minutes = std::max(0, signal.minutes);
    const int unit = UnitIndexOf(minutes);
    row.amount = Place(row.box, CreateIntSpinner(id + ".amount", 0, 0, 66, Theme::kControlHeight, 1, kMostOfAUnit,
                                                 std::max(1, minutes / kUnitMinutes[unit])));
    row.amount->SetAccessibleName(Tr("How much time"));
    row.unit = Place(row.box, CreateDropdown(id + ".unit", 0, 0, 72, Theme::kControlHeight));
    for (const std::string& text : {Tr("min"), Tr("h"), Tr("d"), Tr("wk")}) row.unit->AddItem(text);
    row.unit->SetSelectedIndex(unit, false);
    row.unit->SetAccessibleName(Tr("Unit of time"));

    auto when = CreateDropdown(id + ".when", 0, 0, 60, Theme::kControlHeight);
    for (const std::string& text : WhenTexts()) when->AddItem(text);
    when->SetSelectedIndex(WhenIndexOf(signal), false);
    when->SetAccessibleName(Tr("When it comes"));
    row.when = Place(row.box, when);
    when->layoutItem.SetFlexGrow(1).SetFlexShrink(1);

    // A row with no date of its own yet starts with tomorrow morning.
    UCDate day = UCDate::Today().AddDays(1);
    UCTime at(9, 0);
    if (signal.at > 0) {
        const LocalTimeParts parts = SplitLocalTime(signal.at);
        day = UCDate(parts.year, parts.month, parts.day);
        at = UCTime(parts.hour, parts.minute);
    }
    row.date = Place(row.box, CreateDatePicker(id + ".date", 0, 0, 132, Theme::kControlHeight));
    row.date->SetSelectedDate(day);
    row.time = Place(row.box, CreateTimePicker24h(id + ".time", 0, 0, 86, Theme::kControlHeight));
    row.time->SetTime(at);

    auto remove = Place(row.box, Theme::MakeIconButton(id + ".remove", "delete.svg", Tr("Remove")));
    remove->SetAccessibleName(Tr("Remove"));
    // The row - with this button in it - goes after the click, not inside it.
    remove->onClick = [weak = weak_from_this(), number]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([weak, number]() {
                if (auto self = weak.lock()) self->RemoveRow(number);
            });
    };

    row.kind->onSelectionChanged = [changed](int, const DropdownItem&) { changed(); };
    row.amount->onValueChanged = [changed](double) { changed(); };
    row.unit->onSelectionChanged = [changed](int, const DropdownItem&) { changed(); };
    row.when->onSelectionChanged = [changed](int, const DropdownItem&) { changed(); };
    row.date->onDateChanged = [changed](const UCDate&) { changed(); };
    row.time->onTimeChanged = [changed](const UCTime&) { changed(); };

    ShowParts(row);
    list_->AddChild(row.box);
    rows_.emplace_back(number, std::move(row));
}

void SignalRows::AddFirst(const ToDoSignal& signal) {
    if (!rows_.empty()) return;
    AddRow(signal);
    ShowList();
}

void SignalRows::RemoveRow(int number) {
    const auto found = std::find_if(rows_.begin(), rows_.end(),
                                    [number](const std::pair<int, Row>& row) { return row.first == number; });
    if (found == rows_.end()) return;
    list_->RemoveChild(found->second.box);
    rows_.erase(found);
    ShowList();
    Changed();
}

// The parts of a row its time is set with.
void SignalRows::ShowParts(const Row& row) const {
    const WhenChoice& choice = WhenOf(row.when);
    const bool onDate = choice.when == ToDoSignal::When::OnDate;
    row.amount->SetVisible(choice.amount);
    row.unit->SetVisible(choice.amount);
    row.date->SetVisible(onDate);
    row.time->SetVisible(onDate);
    row.amount->SetDisabled(!hasEnd_);
    row.unit->SetDisabled(!hasEnd_);
}

// As high as its rows, up to kRowsShown of them.
void SignalRows::ShowList() {
    none_->SetVisible(rows_.empty());
    const float shown = static_cast<float>(std::clamp<size_t>(rows_.size(), 1, kRowsShown));
    list_->size.height = CSSLayout::Dimension::Px(shown * (Theme::kControlHeight + kRowGap) - kRowGap);
    list_->InvalidateLayout();
}

void SignalRows::Changed() {
    for (const auto& [number, row] : rows_) ShowParts(row);
    if (onChanged) onChanged();
}

void SignalRows::SetHasEnd(bool hasEnd) {
    hasEnd_ = hasEnd;
    for (const auto& [number, row] : rows_) ShowParts(row);
}

std::vector<ToDoSignal> SignalRows::Collect() const {
    std::vector<ToDoSignal> signals;
    for (const auto& [number, row] : rows_) {
        ToDoSignal signal;
        signal.kind = row.kind->GetSelectedIndex() == 1 ? ToDoNoticeKind::Alarm : ToDoNoticeKind::Reminder;
        const WhenChoice& choice = WhenOf(row.when);
        signal.when = choice.when;
        if (choice.amount) {
            const int unit = std::clamp(row.unit->GetSelectedIndex(), 0, static_cast<int>(std::size(kUnitMinutes)) - 1);
            signal.minutes = static_cast<int>(row.amount->GetValue()) * kUnitMinutes[unit];
        }
        if (choice.when == ToDoSignal::When::OnDate) {
            const UCDate day = row.date->GetSelectedDate();
            const UCTime at = row.time->GetTime();
            if (day.IsValid() && at.IsValid())
                signal.at = MakeLocalTime(day.year, day.month, day.day, at.hour, at.minute, 0);
        }
        signal.givenFor = row.givenFor;
        signals.push_back(signal);
    }
    return signals;
}

} // namespace UltraToDo
