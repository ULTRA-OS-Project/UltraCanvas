// Apps/UltraToDo/ui/TaskDialog.cpp
// See TaskDialog.h.
// Version: 0.4.0 - any number of reminders and alarms (SignalRows) in place of one of each
// Version: 0.3.0 - pictures and files pasted (Ctrl+V, Paste) and dropped; the attachments with thumbnails,
//                  in a list that scrolls
// Version: 0.2.0 - follows the theme: its surface, buttons by role and texts by ink, also while open
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "TaskDialog.h"

#include "ClipboardFiles.h"
#include "SignalRows.h"
#include "ThumbnailLoader.h"
#include "ToDoFormat.h"
#include "ToDoTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTimePicker.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <memory>

using namespace UltraCanvas;

namespace UltraToDo {

namespace {
constexpr float kLabelWidth = 134.0f;
constexpr float kDescriptionHeight = 96.0f;
// The list of attachments shows three files and the start of a fourth, then
// scrolls - fewer when many reminders need the room; a file's thumbnail there
// keeps the panels' shape.
constexpr float kAttachmentListHeight = 112.0f;
// The reminders and alarms the line below them says the moments of.
constexpr size_t kSummarySignals = 2;
constexpr int kFirstReminderMinutes = 15;
constexpr float kRowThumbHeight = Theme::kControlHeight - 4.0f;
constexpr float kRowThumbWidth = kRowThumbHeight * Theme::kThumbWidth / Theme::kThumbHeight;

// What the dialog collects while it is open: the files added, the ones taken
// off, and what the list of attachments shows.
struct AttachmentEdits {
    std::vector<ToDoAttachment> kept;     // already on the task, still on it
    std::vector<std::string> added;       // paths chosen in this dialog
    std::vector<std::string> removed;     // ToDoAttachment::file of the ones taken off
    TaskDialogFiles files;                // the window's: thumbnails, folders
};

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float height) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

std::shared_ptr<UltraCanvasLabel> MakeCaption(const std::string& id, const std::string& text) {
    auto caption = Theme::MakeRoleLine(id, text, Theme::kControlHeight, Theme::SizeBody(), LabelVariant::Muted);
    caption->SetElementSize(Size2Df(kLabelWidth, Theme::kControlHeight));
    caption->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
    return caption;
}

std::string FileNameOf(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).filename());
}

// The list of attachments in the dialog: one row per file with a button that
// takes it off again.
void FillAttachmentList(UltraCanvasContainer* list, const std::shared_ptr<AttachmentEdits>& edits) {
    list->ClearChildren();
    auto addRow = [list, &edits](const std::string& id, const std::string& name, const std::string& path,
                                 std::function<void()> remove) {
        auto row = MakeRow(id, Theme::kControlHeight);
        if (edits->files.thumbnails) {
            auto image = CreateImageElement(id + ".thumb", kRowThumbWidth, kRowThumbHeight);
            image->SetFitMode(ImageFitMode::Contain);
            image->layoutItem.SetFlexShrink(0);
            edits->files.thumbnails->Request(path, image);
            row->AddChild(image);
        }
        auto label = Theme::MakeRoleLine(id + ".name", name, Theme::kControlHeight, Theme::SizeBody());
        label->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        row->AddChild(label);
        auto button = Theme::MakePill(id + ".remove", Tr("Remove"), 72);
        // The list - with this button in it - is rebuilt after the click,
        // not inside it: the button is gone once the list is cleared.
        button->onClick = [list, edits, remove]() {
            remove();
            if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                app->PostToUIThread([list, edits]() { FillAttachmentList(list, edits); });
        };
        row->AddChild(button);
        list->AddChild(row);
    };
    // The files added in this dialog on top, the last one first.
    for (size_t i = edits->added.size(); i-- > 0;) {
        const std::string path = edits->added[i];
        addRow("tdAdded" + std::to_string(i), FileNameOf(path), path, [edits, path]() {
            auto& added = edits->added;
            added.erase(std::remove(added.begin(), added.end(), path), added.end());
        });
    }
    for (size_t i = 0; i < edits->kept.size(); ++i) {
        const std::string file = edits->kept[i].file;
        const std::string path = edits->files.pathOf ? edits->files.pathOf(file) : std::string();
        addRow("tdAttached" + std::to_string(i), edits->kept[i].name, path, [edits, file]() {
            auto& kept = edits->kept;
            kept.erase(std::remove_if(kept.begin(), kept.end(),
                                      [&file](const ToDoAttachment& a) { return a.file == file; }),
                       kept.end());
            edits->removed.push_back(file);
        });
    }
    if (edits->kept.empty() && edits->added.empty()) {
        list->AddChild(Theme::MakeRoleLine("tdNoAttachments", Tr("No files attached"), Theme::kControlHeight,
                                           Theme::SizeBody(), LabelVariant::Faint));
    }
}

// Files chosen, pasted or dropped: each once, and shown.
void AddFiles(UltraCanvasContainer* list, const std::shared_ptr<AttachmentEdits>& edits,
              const std::vector<std::string>& paths) {
    if (paths.empty()) return;
    for (const std::string& path : paths)
        if (std::find(edits->added.begin(), edits->added.end(), path) == edits->added.end())
            edits->added.push_back(path);
    FillAttachmentList(list, edits);
    list->ScrollToVertical(0);
}
} // namespace

void TaskDialog::Show(UltraCanvasWindowBase* parent, const ToDoTask& task, TaskDialogFiles files,
                      std::function<void(TaskDialogResult&)> onSave) {
    const bool editing = !task.id.empty();
    const int64_t now = NowSeconds();

    DialogConfig config;
    config.title      = editing ? Tr("Edit task") : Tr("New task");
    config.width      = 760;
    config.height     = 680;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;
    config.showIcon   = false;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Theme::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);

    auto form = CreateContainer("tdForm", 0, 0, 0, 0);
    form->layout.SetFlexColumn().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    form->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    form->SetPadding(2);

    // ----- title, description -----
    auto title = CreateTextInput("tdTitle", 0, 0, 0, Theme::kControlHeight);
    title->SetPlaceholder(Tr("What is to be done?"));
    title->SetText(task.title);
    {
        auto row = MakeRow("tdTitleRow", Theme::kControlHeight);
        row->AddChild(MakeCaption("tdTitleLabel", Tr("Task")));
        title->layoutItem.SetFlexGrow(1);
        row->AddChild(title);
        form->AddChild(row);
    }

    auto description = std::make_shared<UltraCanvasTextArea>("tdDescription", 0, 0, 0, kDescriptionHeight);
    description->SetWordWrap(true);
    description->SetShowLineNumbers(false);
    description->SetHighlightSyntax(false);
    description->SetText(task.description, false);
    description->SetPlaceholder(Tr("Details, steps, links ..."));
    {
        auto row = MakeRow("tdDescriptionRow", kDescriptionHeight);
        row->AddChild(MakeCaption("tdDescriptionLabel", Tr("Description")));
        description->layoutItem.SetFlexGrow(1);
        row->AddChild(description);
        form->AddChild(row);
    }

    // ----- planned end: a day, and a time of day if it has one -----
    UCDate dueDate = UCDate::Today().AddDays(1);
    UCTime dueTime(17, 0);
    if (task.HasDue()) {
        const LocalTimeParts parts = SplitLocalTime(task.due);
        dueDate = UCDate(parts.year, parts.month, parts.day);
        if (task.dueHasTime) dueTime = UCTime(parts.hour, parts.minute);
    }
    // A checkbox does not size itself to its text: each takes the rest of
    // its row, which holds a longer translation too.
    auto hasDue = UltraCanvasCheckbox::CreateCheckbox("tdHasDue", 0, 0, 0, Theme::kControlHeight,
                                                      Tr("The task has a planned end"), task.HasDue());
    hasDue->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    auto date = CreateDatePicker("tdDueDate", 0, 0, 150, Theme::kControlHeight);
    date->SetSelectedDate(dueDate);
    date->layoutItem.SetFlexShrink(0);
    auto time = CreateTimePicker24h("tdDueTime", 0, 0, 100, Theme::kControlHeight);
    time->SetTime(dueTime);
    time->layoutItem.SetFlexShrink(0);
    auto hasTime = UltraCanvasCheckbox::CreateCheckbox("tdHasTime", 0, 0, 0, Theme::kControlHeight,
                                                       Tr("At a time of day"), task.dueHasTime);
    hasTime->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    {
        auto row = MakeRow("tdDueRow", Theme::kControlHeight);
        row->AddChild(MakeCaption("tdDueLabel", Tr("Planned end")));
        row->AddChild(hasDue);
        form->AddChild(row);
        auto when = MakeRow("tdWhenRow", Theme::kControlHeight);
        when->AddChild(MakeCaption("tdWhenLabel", ""));
        when->AddChild(date);
        when->AddChild(time);
        when->AddChild(hasTime);
        form->AddChild(when);
    }

    // ----- estimated time -----
    const int estimate = std::max(0, task.estimateMinutes);
    auto days = CreateIntSpinner("tdEstimateDays", 0, 0, 70, Theme::kControlHeight, 0, 365, estimate / (24 * 60));
    auto hours = CreateIntSpinner("tdEstimateHours", 0, 0, 70, Theme::kControlHeight, 0, 23, (estimate / 60) % 24);
    auto minutes = CreateIntSpinner("tdEstimateMinutes", 0, 0, 70, Theme::kControlHeight, 0, 59, estimate % 60, 5);
    {
        auto row = MakeRow("tdEstimateRow", Theme::kControlHeight);
        row->AddChild(MakeCaption("tdEstimateLabel", Tr("Estimated time")));
        row->AddChild(days);
        row->AddChild(Theme::MakeRoleLine("tdDaysUnit", Tr("d"), Theme::kControlHeight, Theme::SizeBody(), LabelVariant::Muted));
        row->AddChild(hours);
        row->AddChild(Theme::MakeRoleLine("tdHoursUnit", Tr("h"), Theme::kControlHeight, Theme::SizeBody(), LabelVariant::Muted));
        row->AddChild(minutes);
        row->AddChild(Theme::MakeRoleLine("tdMinutesUnit", Tr("min"), Theme::kControlHeight, Theme::SizeBody(), LabelVariant::Muted));
        form->AddChild(row);
    }

    // ----- reminders and alarms -----
    auto signals = std::make_shared<SignalRows>();
    {
        auto row = CreateContainer("tdSignalsRow", 0, 0, 0, 0);
        row->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        row->size.height = CSSLayout::Dimension::Auto();
        row->layoutItem.SetFlexShrink(0);
        row->AddChild(MakeCaption("tdSignalsLabel", Tr("Reminders")));
        row->AddChild(signals->Build(task.signals, task.HasDue()));
        form->AddChild(row);
    }

    // What the schedule comes to, as it is being set.
    auto summary = Theme::MakeRoleWrapped("tdSummary", "", Theme::SizeSmall(), LabelVariant::Muted);
    summary->layoutItem.SetFlexShrink(0);
    form->AddChild(summary);

    // ----- attachments -----
    auto edits = std::make_shared<AttachmentEdits>();
    edits->kept = task.attachments;
    edits->added = files.attach;
    edits->files = std::move(files);
    auto attachments = CreateContainer("tdAttachments", 0, 0, 0, kAttachmentListHeight);
    attachments->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    ContainerStyle listStyle = attachments->GetContainerStyle();
    listStyle.autoShowScrollbars = true;
    listStyle.autoShowHorizontalScrollbar = false;
    attachments->SetContainerStyle(listStyle);
    attachments->size.height = CSSLayout::Dimension::Auto();
    attachments->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    FillAttachmentList(attachments.get(), edits);
    std::shared_ptr<UltraCanvasButton> pasteButton;
    {
        auto row = CreateContainer("tdAttachRow", 0, 0, 0, kAttachmentListHeight);
        row->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        row->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        row->AddChild(MakeCaption("tdAttachLabel", Tr("Attachments")));
        row->AddChild(attachments);
        auto attach = Theme::MakePill("tdAttach", Tr("Attach files"), 96);
        attach->SetTooltip(Tr("Documents, pictures or any other file: a copy is kept with the task"));
        attach->onClick = [list = attachments.get(), edits, dlg]() {
            FileDialogOptions options;
            options.title = Tr("Attach files");
            options.parentWindow = dlg;
            UltraCanvasFileLoader::OpenMultipleFilesDialog(
                options, [list, edits](DialogResult result, const std::vector<std::string>& paths) {
                    if (result == DialogResult::OK) AddFiles(list, edits, paths);
                });
        };
        pasteButton = Theme::MakePill("tdPaste", Tr("Paste"), 96);
        pasteButton->SetTooltip(Tr("Attach the picture or the files on the clipboard (Ctrl+V)"));
        auto ways = CreateContainer("tdAttachWays", 0, 0, 0, 0);
        ways->layout.SetFlexColumn().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        ways->size.width = CSSLayout::Dimension::Auto();
        ways->size.height = CSSLayout::Dimension::Auto();
        ways->layoutItem.SetFlexShrink(0);
        ways->AddChild(attach);
        ways->AddChild(pasteButton);
        row->AddChild(ways);
        form->AddChild(row);
    }

    dialog->AddChild(form);

    // The theme's danger colour, set again when the look changes (a colour
    // set on a label is the theme's ink again after a change).
    auto error = Theme::MakeRoleLine("tdError", "", 18, Theme::SizeBody());
    error->SetTextColor(Theme::Danger());
    error->layoutItem.SetFlexShrink(0);
    dialog->AddChild(error);

    // ----- pasting and dropping -----
    // The button says why nothing was attached; Ctrl+V does only where there
    // was something to attach, and leaves text to the field with the focus.
    pasteButton->onClick = [list = attachments.get(), edits, error = error.get()]() {
        const AttachableFiles found = FilesOnClipboard(edits->files.pasteFolder, /*textFirst=*/false);
        AddFiles(list, edits, found.files);
        error->SetText(found.Problem());
    };
    dialog->InstallEventFilter(
        "tdFiles",
        [list = attachments.get(), edits, error = error.get()](const UCEvent& event) {
            AttachableFiles found;
            if (event.type == UCEventType::Drop) {
                found = FilesAmong(event.droppedFiles);
            } else if (IsPasteKey(event)) {
                found = FilesOnClipboard(edits->files.pasteFolder, /*textFirst=*/true);
            }
            if (found.files.empty() && found.folders == 0 && !found.unreadablePicture) return false;
            AddFiles(list, edits, found.files);
            error->SetText(found.Problem());
            return true;
        },
        {UCEventType::KeyDown, UCEventType::Drop});

    // ----- Cancel / Save -----
    auto buttons = MakeRow("tdButtons", Theme::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Theme::MakePill("tdCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto save = Theme::MakePill("tdSave", editing ? Tr("Save") : Tr("Add task"), 100, /*main=*/true);
    buttons->AddChild(save);
    dialog->AddChild(buttons);

    // The task as the fields say it is.
    auto collect = [base = task, title = title.get(), description = description.get(), hasDue = hasDue.get(),
                    date = date.get(), hasTime = hasTime.get(), time = time.get(), days = days.get(),
                    hours = hours.get(), minutes = minutes.get(),
                    signals = std::weak_ptr<SignalRows>(signals)]() {
        ToDoTask out = base;
        out.title = title->GetText();
        out.description = description->GetText();
        out.due = 0;
        out.dueHasTime = false;
        const UCDate day = date->GetSelectedDate();
        if (hasDue->IsChecked() && day.IsValid()) {
            const UCTime at = time->GetTime();
            if (hasTime->IsChecked() && at.IsValid()) {
                out.due = MakeLocalTime(day.year, day.month, day.day, at.hour, at.minute, 0);
                out.dueHasTime = true;
            } else {
                out.due = EndOfLocalDay(day.year, day.month, day.day);
            }
        }
        out.estimateMinutes = static_cast<int>(days->GetValue()) * 24 * 60 +
                              static_cast<int>(hours->GetValue()) * 60 + static_cast<int>(minutes->GetValue());
        if (const auto rows = signals.lock()) out.signals = rows->Collect();
        return out;
    };

    // The parts that only mean something with a planned end follow its box.
    auto refresh = [collect, now, summary = summary.get(), hasDue = hasDue.get(), date = date.get(),
                    hasTime = hasTime.get(), time = time.get(), signals = std::weak_ptr<SignalRows>(signals)]() {
        const bool due = hasDue->IsChecked();
        date->SetDisabled(!due);
        hasTime->SetDisabled(!due);
        time->SetDisabled(!due || !hasTime->IsChecked());
        if (const auto rows = signals.lock()) rows->SetHasEnd(due);
        const ToDoTask preview = collect();
        std::string text = preview.HasDue() ? ScheduleText(preview, now)
                                            : Tr("Without a planned end the task is listed after the planned ones.");
        if (std::any_of(preview.signals.begin(), preview.signals.end(),
                        [&preview](const ToDoSignal& s) { return SignalTimeOf(preview, s) == 0; }) && !preview.HasDue())
            text += " " + Tr("Reminders and alarms counted from its start or end will not come.");
        const std::string coming = SignalsText(preview, now, kSummarySignals);
        if (!coming.empty()) text += (text.empty() ? "" : "\n") + coming;
        summary->SetText(text);
    };
    refresh();
    // A new task given its planned end is reminded of shortly before it has
    // to be started; once, so that one taken off stays off.
    hasDue->onStateChanged = [refresh, remind = !editing, hasDue = hasDue.get(),
                              signals = std::weak_ptr<SignalRows>(signals)](CheckedState, CheckedState) mutable {
        const auto rows = signals.lock();
        if (remind && rows && hasDue->IsChecked()) {
            remind = false;
            rows->AddFirst({ToDoNoticeKind::Reminder, ToDoSignal::When::BeforeStart, kFirstReminderMinutes});
        }
        refresh();
    };
    hasTime->onStateChanged = [refresh](CheckedState, CheckedState) { refresh(); };
    date->onDateChanged = [refresh](const UCDate&) { refresh(); };
    time->onTimeChanged = [refresh](const UCTime&) { refresh(); };
    days->onValueChanged = [refresh](double) { refresh(); };
    hours->onValueChanged = [refresh](double) { refresh(); };
    minutes->onValueChanged = [refresh](double) { refresh(); };
    signals->onChanged = refresh;

    auto result = std::make_shared<TaskDialogResult>();
    save->onClick = [dlg, collect, edits, result, error = error.get()]() {
        ToDoTask out = collect();
        const int64_t saved = NowSeconds();
        if (out.title.find_first_not_of(" \t\r\n") == std::string::npos) {
            error->SetText(Tr("Give the task a title."));
            return;
        }
        // A date that was set and has passed would never come; one given
        // already is a reminder the task had, and stays.
        if (std::any_of(out.signals.begin(), out.signals.end(), [saved](const ToDoSignal& s) {
                return s.when == ToDoSignal::When::OnDate && s.at <= saved && s.givenFor != s.at;
            })) {
            error->SetText(Tr("The date of a reminder or alarm has passed: choose a later one."));
            return;
        }
        // The others whose time has passed by what was set here: the person
        // has the task before them, and is not told of it at once.
        MarkSignalsGiven(out, saved);
        result->task = std::move(out);
        result->attach = edits->added;
        result->detach = edits->removed;
        dlg->CloseDialog(DialogResult::OK);
    };

    // The dialog's surface, its sections and everything in it by the theme's
    // roles, and with the theme while it is open: the elements follow on
    // their own, the error line's danger colour is set again here.
    dialog->SetFollowTheme(true);
    const int themeHandler = UltraCanvasTheme::AddChangeHandler(
        [error = error.get()](const UltraCanvasTheme&) { error->SetTextColor(Theme::Danger()); });

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        // The rows of reminders are kept until here: the elements know them
        // weakly.
        [result, onSave, themeHandler, edits, signals](DialogResult r) {
            UltraCanvasTheme::RemoveChangeHandler(themeHandler);
            if (r == DialogResult::OK && onSave) onSave(*result);
            if (edits->files.onClosed) edits->files.onClosed();
        },
        parent);
    dlg->SetFocusedElement(title.get());
}

} // namespace UltraToDo
