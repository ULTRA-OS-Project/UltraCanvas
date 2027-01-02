// Apps/UltraAdminShared/ui/ActionDialog.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "ActionDialog.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimePicker.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

using namespace UltraCanvas;
namespace Ui = UltraFeedback::Ui;

namespace UltraAdmin {

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

Field CodeField() {
    Field field;
    field.name = "code";
    field.caption = Tr("Your two-factor code");
    field.hint = Tr("What your authenticator app shows now");
    field.missing = Tr("Enter the code your authenticator app shows now.");
    return field;
}

namespace {

constexpr int kWidth = 560;
constexpr int kTallest = 720;           // more fields than that have room for scroll
constexpr int kPageWidth = 780, kPageHeight = 360;   // where a long text is read and changed
constexpr size_t kLongText = 400;
constexpr int kLongCaption = 30;        // a caption beyond that stands over its field: beside it there would be no room for one

// How tall a text is in the dialog, in lines: about, for the dialog's height.
int LinesOf(const std::string& text) { return text.empty() ? 0 : 1 + static_cast<int>(text.size()) / 72; }

std::string DayOf(const UCDate& day) {
    if (!day.IsValid()) return {};
    char text[16];
    std::snprintf(text, sizeof text, "%04d-%02d-%02d", day.year, day.month, day.day);
    return text;
}

UCDate DayFrom(const std::string& text) {
    UCDate day;
    if (std::sscanf(text.c_str(), "%d-%d-%d", &day.year, &day.month, &day.day) != 3) return UCDate{};
    return day;
}

// A day and a time where this machine is, as a moment everybody reads the same.
std::string MomentOf(const UCDate& day, const UCTime& time) {
    std::tm local{};
    local.tm_year = day.year - 1900;
    local.tm_mon = day.month - 1;
    local.tm_mday = day.day;
    local.tm_hour = time.hour;
    local.tm_min = time.minute;
    local.tm_isdst = -1;
    const std::time_t when = std::mktime(&local);
    if (when == static_cast<std::time_t>(-1)) return {};
    std::tm world{};
#ifdef _WIN32
    if (gmtime_s(&world, &when) != 0) return {};
#else
    if (!gmtime_r(&when, &world)) return {};
#endif
    char text[32];
    return std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%SZ", &world) ? std::string(text) : std::string();
}

// The fields as they stand in the dialog, each with the way to read it.
struct Filled {
    std::string name, missing;
    std::function<std::string()> read;
};

// Scrolls so far that the element is seen, when it stands in the pane.
void Follow(UltraCanvasContainer& pane, UltraCanvasUIElement* element) {
    const UltraCanvasContainer* over = element ? element->GetParentContainer() : nullptr;
    while (over && over != &pane) over = over->GetParentContainer();
    if (!over) return;
    const Rect2Df seen = pane.GetBoundsInWindow(), at = element->GetBoundsInWindow();
    constexpr float kRoom = 12.0f;
    float by = 0;
    if (at.y < seen.y + kRoom) by = at.y - seen.y - kRoom;
    else if (at.y + at.height > seen.y + seen.height - kRoom) by = std::min(at.y + at.height - seen.y - seen.height + kRoom, at.y - seen.y - kRoom);
    if (by != 0) pane.ScrollToVertical(static_cast<int>(static_cast<float>(pane.GetVerticalScrollPosition()) + by));
}

} // namespace

// ===========================================================================
// A dialog and its foot
// ===========================================================================
std::shared_ptr<UltraCanvasModalDialog> MakeDialog(const std::string& title, int width, int height) {
    DialogConfig config;
    config.title = title;
    config.width = width;
    config.height = height;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    dialog->SetFollowTheme(true);
    return dialog;
}

DialogFoot::DialogFoot(const std::shared_ptr<UltraCanvasModalDialog>& dialog, Async& async, const std::string& id) : dialog_(dialog), async_(async) {
    auto error = Ui::MakeWrapped(id + "Error", "", Ui::SizeBody());
    error->SetTextColor(Ui::Roles().danger);
    error_ = error.get();
    dialog->AddChild(error);
    auto spacer = CreateContainer(id + "Space", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);

    auto row = Ui::MakeRow(id + "Buttons", Ui::kControlHeight + 4);
    auto group = [&row](const std::string& name) {
        auto side = Ui::MakeRow(name);
        side->size.width = CSSLayout::Dimension::Auto();
        row->AddChild(side);
        return side.get();
    };
    left_ = group(id + "Left");
    row->AddStretchSpacer(1);
    right_ = group(id + "Right");
    auto cancel = Ui::MakePill(id + "Cancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg = dialog.get()]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons_.push_back(cancel.get());
    right_->AddChild(cancel);
    dialog->AddChild(row);
}

std::shared_ptr<UltraCanvasButton> DialogFoot::Add(const std::string& id, const std::string& text, ButtonVariant variant, Begin begin, bool left) {
    auto button = Ui::MakePill(id, text, 110, variant);
    button->onClick = [self = shared_from_this(), begin = std::move(begin)]() { self->Run(begin); };
    buttons_.push_back(button.get());
    (left ? left_ : right_)->AddChild(button);
    return button;
}

void DialogFoot::AddLink(const std::string& id, const std::string& text, const std::string& url) {
    auto link = Ui::MakePill(id, text, 120, ButtonVariant::Ghost);
    link->SetTextColors(Ui::Roles().accent, Ui::Roles().accentHover);   // the accent: it reads as a link
    link->onClick = [url]() { OpenURL(url); };
    left_->AddChild(link);
}

void DialogFoot::Say(const std::string& text) { error_->SetText(text); }

void DialogFoot::SetRunning(bool running) {
    running_ = running;
    for (UltraCanvasButton* button : buttons_) button->SetDisabled(running);
}

void DialogFoot::Run(const Begin& begin) {
    if (running_) return;   // asked already
    std::string missing;
    Work work = begin(missing);
    Say(missing);
    if (!work) return;
    SetRunning(true);
    async_.Run(std::move(work),
               [self = shared_from_this()](const Error& refused) {
                   self->SetRunning(false);
                   if (!refused.code.empty()) {
                       self->Say(refused.message);
                       if (self->onRefused) self->onRefused(refused);
                   } else if (const auto dialog = self->dialog_.lock()) dialog->CloseDialog(DialogResult::OK);
               },
               open_);
}

void DialogFoot::Show(UltraCanvasWindowBase* parent, UltraCanvasUIElement* first, std::function<void()> done) {
    const auto dialog = dialog_.lock();
    if (!dialog) return;
    dialog->onWindowClosing = [self = shared_from_this()]() {
        if (self->running_) self->Say(Tr("It is on its way: wait a moment, and you read what became of it."));
        return !self->running_;
    };
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [open = open_, done = std::move(done)](DialogResult answer) {
            *open = false;
            if (answer == DialogResult::OK && done) done();
        },
        parent);
    dialog->SetFocusedElement(first ? first : buttons_.back());
}

// ===========================================================================
// A dialog of fields
// ===========================================================================
void Ask(UltraCanvasWindowBase* parent, Async& async, const Action& action, std::function<Error(const Values&)> work, std::function<void()> done) {
    // A text that is there already and is read before it is sent - a policy -
    // has a page's room, not three lines'.
    const auto page = [](const Field& field) { return field.kind == FieldKind::Area && field.text.size() > kLongText; };
    const auto over = [page](const Field& field) { return utf8_length(field.caption) > kLongCaption || page(field); };
    const bool pages = std::any_of(action.fields.begin(), action.fields.end(), page);
    int fieldsHeight = 0;
    for (const Field& field : action.fields)
        fieldsHeight += page(field) ? kPageHeight + 12 : field.kind == FieldKind::Area ? 104 : field.kind == FieldKind::Check ? 18 + 20 * std::max(1, LinesOf(field.hint)) : 38;
    fieldsHeight += 26 * static_cast<int>(std::count_if(action.fields.begin(), action.fields.end(), over));
    const int rest = 128 + (LinesOf(action.about) + LinesOf(action.intro)) * 20 + 44;   // two lines for a refusal
    const bool scrolls = rest + fieldsHeight > kTallest;
    auto dialog = MakeDialog(action.title, pages ? kPageWidth : kWidth, scrolls ? kTallest : rest + fieldsHeight);
    const std::string id = action.id;
    if (!action.about.empty()) dialog->AddChild(Ui::MakeWrapped(id + "About", action.about, Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    if (!action.intro.empty()) dialog->AddChild(Ui::MakeWrapped(id + "Intro", action.intro, Ui::SizeBody(), LabelVariant::Muted));

    auto fields = std::make_shared<std::vector<Filled>>();
    auto attempt = std::make_shared<std::function<void()>>();
    UltraCanvasUIElement* first = nullptr;
    auto grid = CreateFormGrid(id + "Grid");
    for (const Field& field : action.fields) {
        const std::string name = id + "-" + field.name;
        std::shared_ptr<UltraCanvasUIElement> element;
        std::function<std::string()> read;
        if (field.kind == FieldKind::Area) {
            auto area = std::make_shared<UltraCanvasTextArea>(name, 0, 0, 0, page(field) ? kPageHeight : 92);
            area->SetWordWrap(true);
            area->SetShowLineNumbers(false);
            area->SetHighlightSyntax(false);
            area->SetPlaceholder(field.hint);
            area->SetBorders(1, Ui::Roles().line, 4);
            area->SetText(field.text, false);
            read = [in = area.get()]() { return Trimmed(in->GetText()); };
            element = area;
        } else if (field.kind == FieldKind::Check) {
            auto check = Ui::MakeCheck(name, field.hint, field.text == "1");
            read = [in = check.get()]() { return in->IsChecked() ? std::string("1") : std::string(); };
            element = check;
        } else if (field.kind == FieldKind::Choice) {
            auto choice = CreateDropdown(name, 0, 0, 0, Ui::kControlHeight);
            int index = 0;
            for (const auto& option : field.choices) {
                if (option.first == field.text) index = choice->GetItemCount();
                choice->AddItem(option.second, option.first);
            }
            choice->SetSelectedIndex(index, false);
            read = [in = choice.get()]() {
                const DropdownItem* item = in->GetSelectedItem();
                return item ? item->value : std::string();
            };
            element = choice;
        } else if (field.kind == FieldKind::Day || field.kind == FieldKind::Moment) {
            auto day = CreateDatePicker(name, 0, 0, 180, Ui::kControlHeight);
            day->SetPlaceholder(field.hint);
            if (const UCDate start = DayFrom(field.text); start.IsValid()) day->SetSelectedDate(start);
            read = [in = day.get()]() { return DayOf(in->GetSelectedDate()); };
            element = day;
            if (field.kind == FieldKind::Moment) {
                auto time = std::make_shared<UltraCanvasTimePicker>(name + "Time", 0, 0, 130, Ui::kControlHeight);
                time->SetFollowTheme(true);
                auto row = Ui::MakeRow(name + "Both");
                row->AddChild(day);
                row->AddChild(time);
                row->AddChild(Ui::MakeLine(name + "Where", Tr("in this machine's time"), Ui::SizeSmall(), LabelVariant::Muted));
                read = [in = day.get(), at = time.get()]() {
                    const UCDate chosen = in->GetSelectedDate();
                    const UCTime hour = at->GetTime();
                    return chosen.IsValid() && hour.IsValid() ? MomentOf(chosen, hour) : std::string();
                };
                element = row;
            }
        } else {
            auto line = CreateTextInput(name, 0, 0, 0, Ui::kControlHeight);
            if (field.kind == FieldKind::Email) line->SetInputType(TextInputType::Email);
            if (field.kind == FieldKind::Password) line->SetInputType(TextInputType::Password);
            line->SetText(field.text);
            line->SetPlaceholder(field.hint);
            line->onEnterPressed = [attempt](const std::string&) {
                (*attempt)();
                return true;
            };
            // A password keeps its blanks.
            read = [in = line.get(), whole = field.kind == FieldKind::Password]() { return whole ? in->GetText() : Trimmed(in->GetText()); };
            element = line;
        }
        // The cursor starts in the first field there is something to type into.
        const bool typed = field.kind == FieldKind::Line || field.kind == FieldKind::Email || field.kind == FieldKind::Password || field.kind == FieldKind::Area;
        if (!first && field.text.empty() && typed) first = element.get();
        if (over(field)) AddFormWideRow(grid, Ui::MakeWrapped(name + "Over", field.caption, Ui::SizeBody()));
        if (field.caption.empty() || over(field)) AddFormWideRow(grid, element);
        else AddFormRow(grid, name + "Row", field.caption, element);
        fields->push_back({field.name, field.missing, std::move(read)});
    }
    if (scrolls) {
        auto pane = Ui::MakeScrollColumn(id + "Scroll");
        pane->AddChild(grid);
        dialog->AddChild(pane);
        // The field the Tab key went to may stand below what is seen.
        dialog->InstallEventFilter(id + "Follow", [window = dialog.get(), pane = pane.get()](const UCEvent& event) {
            if (event.virtualKey == UCKeys::Tab) Follow(*pane, window->GetFocusedElement());
            return false;
        }, {UCEventType::KeyUp});
    } else if (!action.fields.empty()) {
        dialog->AddChild(grid);
    }

    auto foot = std::make_shared<DialogFoot>(dialog, async, id);
    if (!action.helpUrl.empty()) foot->AddLink(id + "Help", action.helpText, action.helpUrl);
    auto go = foot->Add(id + "Go", action.button, action.dangerous ? ButtonVariant::Standard : ButtonVariant::Primary,
                        [fields, work = std::move(work)](std::string& missing) -> DialogFoot::Work {
                            Values values;
                            for (const Filled& field : *fields) {
                                values[field.name] = field.read();
                                if (values[field.name].empty() && !field.missing.empty()) {
                                    missing = field.missing;
                                    return nullptr;
                                }
                            }
                            return [work, values]() { return work(values); };
                        });
    if (action.dangerous) go->SetStyle(UltraCanvasModalDialog::DestructiveOutlineStyle(UltraCanvasTheme::Current(), go->GetStyle()));
    // The dialog's own elements hold `attempt`, so it holds nothing that holds them.
    *attempt = [button = go.get()]() { button->onClick(); };
    foot->Show(parent, first, std::move(done));
}

} // namespace UltraAdmin
