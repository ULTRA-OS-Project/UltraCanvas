// Apps/UltraToDo/ui/UltraToDoWindow.cpp
// See UltraToDoWindow.h.
// Version: 0.12.0 - the board of the ULTRA OS desktop
// Version: 0.11.0 - a task's panel names the next of its reminders and alarms; To do / History as wide as
//                  their texts
// Version: 0.10.0 - the daily check (CheckTasks), starting with the computer; files pasted with Ctrl+V and
//                  dropped (TakeFiles); the thumbnails moved to ThumbnailLoader
// Version: 0.9.0 - two displays, switched in the top bar: Full, or Compact (two lines a task, the
//                  attached files as mini thumbnails); the main buttons white and bold (StylePrimary)
// Version: 0.8.0 - the marker is a small ring gauge (compact CircularRing); the time left beside it
// Version: 0.7.0 - the settings page (Ctrl+,): Simple, or with task supervision (Start, the blinking)
// Version: 0.6.0 - the urgency marker and time left in the button line; blinking; Start / Pause
// Version: 0.5.0 - the columns filled one after the other; Attach, Edit and Delete as icons with tooltips
// Version: 0.4.0 - the list in columns when the window is wide enough (LayoutColumns)
// Version: 0.3.0 - Done on every task moves it to the history (To do | History); Reopen brings it back
// Version: 0.2.0 - the panels' pastel is their border, their fill a faint tint of it
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraToDoWindow.h"

#include "ClipboardFiles.h"
#include "SettingsDialog.h"
#include "TaskDialog.h"
#include "ToDoFormat.h"
#include "ToDoTheme.h"

#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasLaunchAtLogin.h"
#include "UltraCanvasModalDialog.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRATODO_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"
#endif

#include <algorithm>
#include <filesystem>
#include <iostream>

#ifndef ULTRATODO_VERSION
#error "ULTRATODO_VERSION must come from Docs/UltraToDo/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraToDo {

namespace {
const char* const kAppId = "org.ultraos.ultratodo";
constexpr unsigned kTickMs = 15000;      // how often reminders and alarms are looked for
// The computer's startup list knows UltraToDo by this name.
const char* const kStartupId = "org.ultraos.UltraToDo";
// The ULTRA OS desktop, drawing the notifications nothing else does
// (UltraCanvasNotificationToastHost).
const char* const kToastHostId = "org.ultraos.notifications";
// Ticks further apart than this: the computer slept in between.
constexpr int64_t kSleepGapSeconds = 5 * 60;
constexpr size_t kWarningLines = 8;          // the tasks the daily check names in its dialog
constexpr int kMinWidth = 620;                // the top bar with its longest texts, Quit among them
constexpr float kViewMinWidth = 200.0f;      // "To do" / "History"
constexpr size_t kPanelSignals = 2;          // the reminders and alarms a task's panel names
constexpr size_t kNoticeLines = 3;           // and above the list, which shows them anyway
constexpr int kTicksPerRefresh = 4;      // the "start in ..." texts follow the clock once a minute

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float height) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}
} // namespace

UltraToDoWindow::UltraToDoWindow(UltraCanvasApplication& app)
    : app_(app), store_(ToDoStore::DefaultFolder()), thumbnails_(app) {}

UltraToDoWindow::~UltraToDoWindow() {
    if (timer_) app_.StopTimer(timer_);
    if (blinkTimer_) app_.StopTimer(blinkTimer_);
    if (lockListener_) RemoveSessionLockListener(lockListener_);
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    DisconnectBus();
}

std::string UltraToDoWindow::WindowTitle() const {
    return board_ ? std::string(kBoardTitle) : std::string("UltraToDo ") + ULTRATODO_VERSION;
}

bool UltraToDoWindow::Create(const std::optional<BoardArea>& board) {
    settings_ = ToDoSettings::Load(store_.Folder());
    if (!store_.Load(loadError_))
        std::cerr << "UltraToDo: " << loadError_ << "\n";
    store_.ClearPasted();   // what a paste left behind when the program was ended

    if (!BuildWindow(board)) return false;
    if (board) PlaceBoard(*board);   // before it is shown, or the window manager chooses the screen
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    // A click on a notification after the broker's host has gone (Windows,
    // the Action Center) comes here; elsewhere this does nothing.
    RegisterNotificationActivator(kAppId, [this](const NotificationActivation& click) {
        const auto fields = DecodeNotificationQuery(click.launch);
        const auto task = fields.find("task");
        PresentTask(task == fields.end() ? std::string() : task->second);
    });

    // Unlocked again: the user is back (locked, a waking computer waits for that).
    lockListener_ = AddSessionLockListener([this](bool locked) {
        locked_ = locked;
        if (!locked) CheckTasks(CheckReason::Return, NowSeconds());
    });

    lastTick_ = NowSeconds();
    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { Tick(); });
    return true;
}

bool UltraToDoWindow::BuildWindow(const std::optional<BoardArea>& board) {
    if (window_ && !board_) window_->GetWindowSize(windowWidth_, windowHeight_);
    const std::optional<BoardArea> before = board_;
    board_ = board;
    WindowConfig config;
    config.title = WindowTitle();
    if (board) {
        config.type = WindowType::Borderless;
        config.width = board->width;
        config.height = board->height;
        config.minWidth = 200;
        config.minHeight = 150;
        config.resizable = false;
        config.minimizable = false;
        config.maximizable = false;
    } else {
        config.width = windowWidth_;
        config.height = windowHeight_;
        config.minWidth = kMinWidth;
        config.minHeight = 420;
    }
    config.backgroundColor = Theme::PageBackground();
    const std::shared_ptr<UltraCanvasWindow> made = CreateWindow(config);
    if (!made) {
        board_ = before;
        return false;
    }
    const std::shared_ptr<UltraCanvasWindow> old = window_;
    // What points into the old window's panels goes before they do.
    blinking_.clear();
    panels_.clear();
    window_ = made;
    shown_ = false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Theme::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Theme::kPagePadding);

    topBar_ = BuildTopBar();
    window->AddChild(topBar_);

    notice_ = Theme::MakeWrapped("todo.notice", "", Theme::SizeBody(), Theme::Ink());
    notice_->SetPadding(8, 14, 8, 14);
    notice_->layoutItem.SetFlexShrink(0);
    notice_->SetVisible(false);
    if (!noticeText_.empty()) SetNotice(noticeText_, noticePastel_);
    window->AddChild(notice_);

    list_ = CreateScrollableContainer("todo.list", 0, 0, 0, 0);
    // A column of rows, each with columns_ panels side by side (Rebuild).
    list_->layout.SetFlexColumn().SetFlexGap(Theme::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    // The upright bar only while the tasks do not fit - on a board they often
    // do - and never one across.
    ContainerStyle scrolling = list_->GetContainerStyle();
    scrolling.autoShowHorizontalScrollbar = false;
    list_->SetContainerStyle(scrolling);
    // Room for the scrollbar on the right and for the panels' borders.
    list_->SetPadding(2, 16, 2, 2);
    window->AddChild(list_);
    columns_ = ColumnsFor(config.width);
    window->onWindowResize = [this](int width, int) { LayoutColumns(width); };

    ApplyLook();

    window->InstallEventFilter("ultratodo-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown});
    // Where the pointer is: a paste goes to the task under it.
    window->InstallEventFilter("ultratodo-pointer", [this](const UCEvent& event) {
        pointer_ = Point2Df(static_cast<float>(event.pointerWindow.x), static_cast<float>(event.pointerWindow.y));
        return false;
    }, {UCEventType::MouseMove});
    window->InstallEventFilter("ultratodo-drop", [this](const UCEvent& event) {
        if (event.droppedFiles.empty()) return false;
        // A dialog is open over the window: it takes files itself.
        // The history's finished tasks take none.
        const AttachableFiles dropped = FilesAmong(event.droppedFiles);
        if (!history_ && UltraCanvasDialogManager::GetActiveDialogCount() == 0 &&
            (!dropped.files.empty() || dropped.folders > 0))
            TakeFiles(dropped, Point2Df(static_cast<float>(event.pointerWindow.x),
                                        static_cast<float>(event.pointerWindow.y)));
        return true;
    }, {UCEventType::Drop});
    window->onWindowClosing = [this]() {
        if (keepRunning_ || board_) {
            // In the background: the window goes, the reminders stay.
            window_->Hide();
            shown_ = false;
            return false;
        }
        app_.RequestExit();
        return true;
    };

    Rebuild();
    if (old) {
        old->onWindowClosing = nullptr;
        old->Close();
    }
    return true;
}

void UltraToDoWindow::Begin(bool background) {
    SetKeepRunning(background || StartsWithComputer());
    if (background) {
        // As the user signs in: at the first tick, when the desktop is there
        // to show a notification.
        signInCheck_ = true;
        return;
    }
    Show();
    // From the loop, so that a dialog opens over a window that is there.
    app_.PostToUIThread([this]() { CheckTasks(CheckReason::Start, NowSeconds()); });
}

void UltraToDoWindow::Show() {
    if (!window_) return;
    window_->Show();
    shown_ = true;
}

void UltraToDoWindow::Present() {
    if (!window_) return;
    if (!shown_) {
        // Hidden as a board, whose place is the desktop's to say: the window.
        if (board_) ChangeWindow(std::nullopt);
        Rebuild();
        Show();
    }
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
}

void UltraToDoWindow::PresentWindow() {
    if (board_) ChangeWindow(std::nullopt);
    Present();
}

// ----- the board -----

bool UltraToDoWindow::ChangeWindow(const std::optional<BoardArea>& board) {
    if (UltraCanvasDialogManager::GetActiveDialogCount() > 0) return false;
    return BuildWindow(board);
}

void UltraToDoWindow::PlaceBoard(const BoardArea& area) {
    board_ = area;
    window_->SetWindowSize(area.width, area.height);
    window_->SetWindowPosition(area.x, area.y);
}

void UltraToDoWindow::ShowBoard(const BoardArea& area) {
    if (!window_) return;
    if (!board_ && !ChangeWindow(area)) {
        Present();   // the window, with the dialog over it
        return;
    }
    PlaceBoard(area);
    if (!shown_) {
        Rebuild();
        Show();
        PlaceBoard(area);   // a window manager may place a window it has not seen itself
    }
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
}

void UltraToDoWindow::MoveBoard(const BoardArea& area) {
    if (window_ && board_ && shown_) PlaceBoard(area);
}

void UltraToDoWindow::HideBoard() {
    if (!window_ || !board_ || !shown_) return;
    window_->Hide();
    shown_ = false;
}

void UltraToDoWindow::SetKeepRunning(bool keep) {
    keepRunning_ = keep;
    if (quit_) quit_->SetVisible(keep || board_);
}

void UltraToDoWindow::PresentTask(const std::string& taskId) {
    markedTask_ = store_.Find(taskId) ? taskId : std::string();
    Rebuild();
    Present();
}

// ===========================================================================
// The window's parts
// ===========================================================================
std::shared_ptr<UltraCanvasContainer> UltraToDoWindow::BuildTopBar() {
    auto bar = MakeRow("todo.top", Theme::kAddButtonSize);
    bar->layout.SetFlexGap(14);

    // The round button that writes a new task, at the top left.
    addButton_ = Theme::MakeAddButton("todo.add");
    addButton_->layoutItem.SetFlexShrink(0);
    addButton_->SetTooltip(Tr("New task (Ctrl+N)"));
    addButton_->onClick = [this]() { NewTask(); };
    bar->AddChild(addButton_);

    auto titles = CreateContainer("todo.titles", 0, 0, 0, Theme::kAddButtonSize);
    titles->layout.SetFlexColumn().SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    titles->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    heading_ = Theme::MakeLine("todo.heading", "UltraToDo", 26, Theme::SizeTitle(), Theme::Ink(), FontWeight::Bold);
    titles->AddChild(heading_);
    summary_ = Theme::MakeLine("todo.summary", "", 18, Theme::SizeSmall(), Theme::InkMuted());
    titles->AddChild(summary_);
    bar->AddChild(titles);

    // The display: every task as its full panel, or compact - two lines a
    // task (Ctrl+L switches).
    display_ = CreateSegmentedControl("todo.display", 0, 0, 72, Theme::kControlHeight);
    display_->AddSegment("", NormalizePath(GetResourcesDir() + "media/icons/view-details.svg"));
    display_->AddSegment("", NormalizePath(GetResourcesDir() + "media/icons/view-list.svg"));
    display_->SetSegmentTooltip(0, Tr("Full display: every task with its details (Ctrl+L)"));
    display_->SetSegmentTooltip(1, Tr("Compact display: two lines a task (Ctrl+L)"));
    {
        SegmentedControlStyle style = display_->GetStyle();
        style.iconAsMask = true;   // the icons in the segments' text colour
        display_->SetStyle(style);
        display_->SetFollowTheme(true);
    }
    display_->SetSelectedIndex(settings_.Compact() ? 1 : 0);
    display_->layoutItem.SetFlexShrink(0);
    display_->onSegmentSelected = [this](int index) {
        // The bar - with this control in it - stays; only the list is rebuilt.
        SetDisplay(index == 1 ? DisplayMode::Compact : DisplayMode::Full);
    };
    bar->AddChild(display_);

    // The settings page (SettingsDialog).
    auto settings = Theme::MakeIconButton("todo.settings", "settings.svg", Tr("Settings (Ctrl+,)"));
    settings->onClick = [this]() { OpenSettings(); };
    bar->AddChild(settings);

    // The open tasks, or the history of the finished ones; the counts are
    // set by UpdateSummary.
    view_ = CreateSegmentedControl("todo.view", 0, 0, kViewMinWidth, Theme::kControlHeight);
    view_->AddSegment(Tr("To do"));
    view_->AddSegment(Tr("History"));
    view_->SetSelectedIndex(history_ ? 1 : 0);
    // As wide as its texts, which are longer in some languages.
    view_->SetWidthMode(SegmentWidthMode::FitContent);
    view_->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints viewLimits = view_->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    viewLimits.minWidth = CSSLayout::Dimension::Px(kViewMinWidth);
    view_->boxConstraints = viewLimits;
    view_->layoutItem.SetFlexShrink(0);
    view_->SetTooltip(Tr("The tasks to do, or the history of the finished ones (Ctrl+H)"));
    view_->onSegmentSelected = [this](int index) {
        // The bar - with this control in it - stays; only the list is rebuilt.
        ShowHistory(index == 1);
    };
    bar->AddChild(view_);

    quit_ = Theme::MakePill("todo.quit", Tr("Quit"), 64);
    quit_->SetTooltip(Tr("Stop UltraToDo running in the background, and its reminders with it (Ctrl+Q)"));
    quit_->onClick = [this]() { app_.RequestExit(); };
    quit_->SetVisible(keepRunning_ || board_);
    bar->AddChild(quit_);
    if (board_) {
        auto close = Theme::MakeIconButton("todo.close", "desktop/titlebar-close.svg", Tr("Close"));
        close->onClick = [this]() { HideBoard(); };
        bar->AddChild(close);
    }
    return bar;
}

std::shared_ptr<UltraCanvasContainer> UltraToDoWindow::BuildPanel(const ToDoTask& task, int64_t now) {
    const std::string id = "todo.task." + task.id;
    const ToDoUrgency urgency = UrgencyOf(task, now);
    const Color pastel = Theme::UrgencyPastel(urgency);

    auto panel = CreateContainer(id, 0, 0, 0, 0);
    Theme::ApplyPanel(panel, pastel);
    // The task a notification was clicked for: its border in the strong
    // lavender of a mark instead of its pastel.
    if (task.id == markedTask_)
        panel->SetBorders(Theme::kPanelBorder, Theme::PastelMark(Theme::Lavender()), Theme::kPanelRadius);
    panel->SetPadding(14, 16, 12, 16);
    panel->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel->size.height = CSSLayout::Dimension::Auto();
    panel->layoutItem.SetFlexShrink(0);

    // ----- title, urgency -----
    auto head = MakeRow(id + ".head", 28);
    auto title = Theme::MakeLine(id + ".title", task.title, 28, Theme::SizeHeading(),
                                 task.done ? Theme::InkMuted() : Theme::Ink(), FontWeight::Bold);
    title->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    head->AddChild(title);
    auto mark = CreateBadge(id + ".urgency", 0, 0, UrgencyText(task, now));
    mark->SetColor(Theme::PastelMark(pastel));
    mark->layoutItem.SetFlexShrink(0);
    head->AddChild(mark);
    panel->AddChild(head);

    // ----- planned end, estimate, latest start; reminders and alarms -----
    std::string schedule = ScheduleText(task, now);
    const std::string signals = SignalsText(task, now, kPanelSignals);
    if (!signals.empty()) schedule += (schedule.empty() ? "" : "\n") + signals;
    if (!schedule.empty())
        panel->AddChild(Theme::MakeWrapped(id + ".schedule", schedule, Theme::SizeSmall(), Theme::InkMuted()));

    // ----- description -----
    if (!task.description.empty())
        panel->AddChild(Theme::MakeWrapped(id + ".description", task.description, Theme::SizeBody(),
                                           task.done ? Theme::InkMuted() : Theme::Ink()));

    // ----- attachments -----
    if (!task.attachments.empty()) panel->AddChild(BuildAttachments(task));

    // ----- the marker and the time left; Attach, Edit, Delete, Start, Done -
    // or, in the history, Delete and Reopen -----
    auto foot = MakeRow(id + ".foot", Theme::kControlHeight);
    foot->size.height = CSSLayout::Dimension::Auto();
    if (!task.done) {
        AddMarker(foot, panel.get(), task, now, Theme::kMarkerSize);
        auto left = Theme::MakeRoleWrapped(id + ".left", MarkerText(task, now), Theme::SizeSmall(),
                                           LabelVariant::Muted);
        if (UrgencyLevel(task, now) >= 2.0) left->SetTextColor(Theme::MarkerRed());
        left->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        foot->AddChild(left);
    } else {
        foot->AddStretchSpacer(1);
    }
    AddButtons(foot, task);
    panel->AddChild(foot);
    return panel;
}

// The compact display: two lines a task. The first is the title, how urgent
// it is and the buttons; the second the marker, the time left (or, in the
// history, the schedule) and the attached files as mini thumbnails - a click
// opens one. The description is the title's tooltip.
std::shared_ptr<UltraCanvasContainer> UltraToDoWindow::BuildCompactPanel(const ToDoTask& task, int64_t now) {
    const std::string id = "todo.task." + task.id;
    const ToDoUrgency urgency = UrgencyOf(task, now);
    const Color pastel = Theme::UrgencyPastel(urgency);

    auto panel = CreateContainer(id, 0, 0, 0, 0);
    Theme::ApplyPanel(panel, pastel, Theme::kCompactRadius);
    if (task.id == markedTask_)
        panel->SetBorders(Theme::kPanelBorder, Theme::PastelMark(Theme::Lavender()), Theme::kCompactRadius);
    panel->SetPadding(6, 12, 6, 12);
    panel->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel->size.height = CSSLayout::Dimension::Auto();
    panel->layoutItem.SetFlexShrink(0);

    // ----- the title, how urgent, the buttons -----
    auto head = MakeRow(id + ".head", Theme::kControlHeight);
    auto title = Theme::MakeLine(id + ".title", task.title, Theme::kControlHeight, Theme::SizeBody(),
                                 task.done ? Theme::InkMuted() : Theme::Ink(), FontWeight::Bold);
    title->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    if (!task.description.empty()) title->SetTooltip(task.description);
    head->AddChild(title);
    auto mark = CreateBadge(id + ".urgency", 0, 0, UrgencyText(task, now));
    mark->SetColor(Theme::PastelMark(pastel));
    mark->layoutItem.SetFlexShrink(0);
    head->AddChild(mark);
    AddButtons(head, task);
    panel->AddChild(head);

    // ----- the marker, the time left, the attached files -----
    auto info = MakeRow(id + ".info", Theme::kCompactLine);
    std::string text;
    if (!task.done) {
        AddMarker(info, panel.get(), task, now, Theme::kCompactMarkerSize);
        text = MarkerText(task, now);
    } else {
        text = ScheduleText(task, now);
        text = text.substr(0, text.find('\n'));
    }
    auto left = Theme::MakeRoleLine(id + ".left", text, Theme::kCompactLine, Theme::SizeSmall(), LabelVariant::Muted);
    if (!task.done && UrgencyLevel(task, now) >= 2.0) left->SetTextColor(Theme::MarkerRed());
    left->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    info->AddChild(left);
    for (size_t i = 0; i < task.attachments.size(); ++i) {
        const ToDoAttachment& attachment = task.attachments[i];
        auto image = CreateImageElement(id + ".mini." + std::to_string(i), Theme::kMiniThumbWidth,
                                        Theme::kMiniThumbHeight);
        image->SetFitMode(ImageFitMode::Contain);
        image->SetMouseCursor(UCMouseCursor::Hand);
        image->SetTooltip(TrF("Open {0}", attachment.name));
        image->layoutItem.SetFlexShrink(0);
        const std::string taskId = task.id, file = attachment.file;
        image->onClick = [this, taskId, file]() { OpenAttachment(taskId, file); };
        thumbnails_.Request(store_.AttachmentPath(task.id, attachment.file), image);
        info->AddChild(image);
    }
    panel->AddChild(info);
    return panel;
}

// The marker: a small ring gauge in the urgency colour (green, orange, red
// and the shades between), filling as the task grows urgent - a sliver with
// time to spare, half at the latest start, full at the planned end, empty
// without a date - in a round frame that blinks orange when the task should
// be started now; an overdue task's panel blinks red. Blinking is task
// supervision's (Settings).
void UltraToDoWindow::AddMarker(const std::shared_ptr<UltraCanvasContainer>& row, UltraCanvasContainer* panel,
                                const ToDoTask& task, int64_t now, float size) {
    const std::string id = "todo.task." + task.id;
    const ToDoUrgency urgency = UrgencyOf(task, now);
    const Color pastel = Theme::UrgencyPastel(urgency);
    const double level = UrgencyLevel(task, now);
    const float frame = size >= Theme::kMarkerSize ? 2.0f : 1.0f;   // the padding and the frame round it
    const float radius = size / 2.0f + 2.0f * frame;
    auto ring = CreateContainer(id + ".ring", 0, 0, 0, 0);
    ring->SetPadding(frame);
    ring->size.width = CSSLayout::Dimension::Auto();
    ring->size.height = CSSLayout::Dimension::Auto();
    ring->SetBorders(frame, Theme::PanelFill(pastel), radius);
    ring->layoutItem.SetFlexShrink(0);
    auto marker = CreateGaugeDiagramElement(id + ".marker", 0, 0, size, size);
    marker->SetMode(GaugeMode::CircularRing);
    marker->SetRingCompact(true);
    marker->SetRingValueText(false);
    marker->SetRingThickness(size * 4.5f / Theme::kMarkerSize);
    marker->SetMinValue(0);
    marker->SetMaxValue(100);
    marker->SetValue(level < 0 ? 0.0 : std::max(8.0, level * 50.0));
    marker->SetGaugeColor(Theme::UrgencyColor(level));
    marker->SetTrackColor(Theme::Roles().line);
    marker->SetBackgroundColor(Theme::PanelFill(pastel));
    marker->SetTooltip(level < 0 ? Tr("No planned end") : UrgencyText(task, now));
    ring->AddChild(marker);
    row->AddChild(ring);

    if (!settings_.Supervised()) {
    } else if (urgency == ToDoUrgency::Overdue) {
        blinking_.push_back({panel, Theme::PanelBorder(pastel), false,
                             settings_.Compact() ? Theme::kCompactRadius : Theme::kPanelRadius});
    } else if (urgency == ToDoUrgency::StartNow && task.started == 0) {
        blinking_.push_back({ring.get(), Theme::PanelFill(pastel), true, radius, frame});
    }
}

// Attach, Edit, Delete, Start, Done - or, in the history, Delete and Reopen.
void UltraToDoWindow::AddButtons(const std::shared_ptr<UltraCanvasContainer>& row, const ToDoTask& task) {
    const std::string id = "todo.task." + task.id;
    const std::string taskId = task.id;
    if (!task.done) {
        auto attach = Theme::MakeIconButton(id + ".attach", "paperclip.svg",
                                            Tr("Attach documents or pictures to the task - or drop them on it, "
                                               "or paste them with Ctrl+V while the pointer is on it"));
        attach->onClick = [this, taskId]() { AttachTo(taskId); };
        row->AddChild(attach);
        auto edit = Theme::MakeIconButton(id + ".edit", "edit.svg", Tr("Edit the task"));
        edit->onClick = [this, taskId]() { EditTask(taskId); };
        row->AddChild(edit);
    }
    auto remove = Theme::MakeIconButton(id + ".delete", "delete.svg",
                                        Tr("Delete the task and the files attached to it"));
    remove->onClick = [this, taskId]() { ConfirmDelete(taskId); };
    row->AddChild(remove);
    // The list - with this button in it - is rebuilt after the click.
    if (task.done) {
        auto reopen = Theme::MakePill(id + ".reopen", Tr("Reopen"), 72, /*main=*/true);
        reopen->SetTooltip(Tr("Move the task back to the list of tasks to do"));
        reopen->onClick = [this, taskId]() { app_.PostToUIThread([this, taskId]() { SetDone(taskId, false); }); };
        row->AddChild(reopen);
        return;
    }
    // Start / Pause: the work on it began, or stopped - with task
    // supervision only (Settings).
    if (settings_.Supervised()) {
        auto start = task.started == 0 ? Theme::MakePill(id + ".start", Tr("Start"), 64)
                                       : Theme::MakePill(id + ".pause", Tr("Pause"), 64);
        start->SetTooltip(task.started == 0
                              ? Tr("I have started working on this task: no more reminders to start it")
                              : Tr("I am not working on this task now"));
        const bool starting = task.started == 0;
        start->onClick = [this, taskId, starting]() {
            app_.PostToUIThread([this, taskId, starting]() { SetStarted(taskId, starting); });
        };
        row->AddChild(start);
    }
    auto done = Theme::MakePill(id + ".done", Tr("Done"), 72, /*main=*/true);
    done->SetTooltip(Tr("Mark the task done and move it to the history"));
    done->onClick = [this, taskId]() { app_.PostToUIThread([this, taskId]() { SetDone(taskId, true); }); };
    row->AddChild(done);
}

// The attached files as thumbnails with their names under them, as a mail
// shows its attachments; a click opens the file.
std::shared_ptr<UltraCanvasContainer> UltraToDoWindow::BuildAttachments(const ToDoTask& task) {
    const std::string id = "todo.task." + task.id + ".files";
    auto strip = CreateContainer(id, 0, 0, 0, 0);
    strip->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(Theme::kInnerGap);
    strip->size.height = CSSLayout::Dimension::Auto();
    strip->layoutItem.SetFlexShrink(0);
    for (size_t i = 0; i < task.attachments.size(); ++i) {
        const ToDoAttachment& attachment = task.attachments[i];
        const std::string fileId = id + "." + std::to_string(i);
        auto tile = CreateContainer(fileId, 0, 0, Theme::kThumbWidth + 12, 0);
        tile->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        tile->size.height = CSSLayout::Dimension::Auto();
        tile->SetPadding(6);
        tile->SetBackgroundColor(Theme::Dark() ? Theme::Roles().raised : Color(255, 255, 255, 200));
        tile->SetBorders(1.0f, Theme::Roles().line, 10.0f);

        auto image = CreateImageElement(fileId + ".thumb", Theme::kThumbWidth, Theme::kThumbHeight);
        image->SetFitMode(ImageFitMode::Contain);
        image->SetMouseCursor(UCMouseCursor::Hand);
        image->SetTooltip(TrF("Open {0}", attachment.name));
        const std::string taskId = task.id, file = attachment.file;
        image->onClick = [this, taskId, file]() { OpenAttachment(taskId, file); };
        thumbnails_.Request(store_.AttachmentPath(task.id, attachment.file), image);
        tile->AddChild(image);

        auto name = Theme::MakeLine(fileId + ".name", attachment.name, 16, Theme::SizeSmall(), Theme::InkMuted());
        name->SetElementSize(Size2Df(Theme::kThumbWidth, 16));
        name->SetAlignment(TextAlignment::Center);
        tile->AddChild(name);
        strip->AddChild(tile);
    }
    return strip;
}

void UltraToDoWindow::Rebuild() {
    if (!list_) return;
    const int64_t now = NowSeconds();
    const int scroll = list_->GetVerticalScrollPosition();
    blinking_.clear();
    panels_.clear();
    list_->ClearChildren();

    // The history is the finished tasks, the latest finished first (the
    // order Sorted gives them); the list is the open ones.
    std::vector<std::shared_ptr<UltraCanvasContainer>> panels;
    for (const ToDoTask& task : store_.Sorted(now)) {
        if (task.done != history_) continue;
        panels.push_back(settings_.Compact() ? BuildCompactPanel(Supervision(task), now)
                                             : BuildPanel(Supervision(task), now));
        if (!task.done) panels_.emplace_back(task.id, panels.back().get());
    }
    // Column by column: the first column is filled from the top with the
    // most urgent tasks, then the next, each holding the same number (the
    // last ones one fewer at most), so the order reads down the first
    // column and on at the top of the next. A column is as tall as its own
    // panels; the columns share the width equally.
    if (!panels.empty()) {
        const size_t perColumn = (panels.size() + static_cast<size_t>(columns_) - 1) / static_cast<size_t>(columns_);
        auto columns = CreateContainer("todo.columns", 0, 0, 0, 0);
        columns->layout.SetFlexRow().SetFlexGap(Theme::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        columns->size.height = CSSLayout::Dimension::Auto();
        columns->layoutItem.SetFlexShrink(0);
        for (int column = 0; column < columns_; ++column) {
            auto stack = CreateContainer("todo.column" + std::to_string(column), 0, 0, 0, 0);
            stack->layout.SetFlexColumn()
                .SetFlexGap(settings_.Compact() ? Theme::kCompactGap : Theme::kGap)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            stack->size.height = CSSLayout::Dimension::Auto();
            stack->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
            const size_t first = static_cast<size_t>(column) * perColumn;
            for (size_t index = first; index < first + perColumn && index < panels.size(); ++index)
                stack->AddChild(panels[index]);
            columns->AddChild(stack);
        }
        list_->AddChild(columns);
    }
    const size_t shown = panels.size();
    if (shown == 0) {
        auto empty = CreateContainer("todo.empty", 0, 0, 0, 0);
        Theme::ApplyPanel(empty, Theme::Lavender());
        empty->SetPadding(24);
        empty->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        empty->size.height = CSSLayout::Dimension::Auto();
        std::string heading, text;
        if (history_) {
            heading = Tr("No finished tasks yet");
            text = Tr("A task's Done button moves it here. Reopen brings it back to the list.");
        } else {
            heading = store_.Tasks().empty() ? Tr("Nothing to do yet") : Tr("Everything is done");
            text = Tr("Press the round + at the top left to write a task: what is to be done, "
                      "by when, how long it takes - and a reminder before it has to be started.");
        }
        empty->AddChild(Theme::MakeLine("todo.empty.title", heading, 28, Theme::SizeHeading(), Theme::Ink(),
                                        FontWeight::Bold));
        empty->AddChild(Theme::MakeWrapped("todo.empty.text", text, Theme::SizeBody(), Theme::InkMuted()));
        if (!loadError_.empty())
            empty->AddChild(Theme::MakeWrapped("todo.empty.error", loadError_, Theme::SizeBody(), Theme::Danger()));
        list_->AddChild(empty);
    }
    list_->ScrollToVertical(scroll);
    UpdateSummary(now);
    UpdateBlinkTimer();
}

int UltraToDoWindow::ColumnsFor(int width) {
    const float available = static_cast<float>(width) - 2.0f * Theme::kPagePadding - Theme::kListPaddingX;
    const int fit = static_cast<int>((available + Theme::kGap) / (Theme::kColumnMinWidth + Theme::kGap));
    return std::clamp(fit, 1, Theme::kMaxColumns);
}

void UltraToDoWindow::LayoutColumns(int width) {
    const int columns = ColumnsFor(width);
    if (columns == columns_) return;   // the rows share out the new width themselves
    columns_ = columns;
    Rebuild();
}

void UltraToDoWindow::UpdateSummary(int64_t now) {
    int open = 0, overdue = 0, startNow = 0, finished = 0;
    for (const ToDoTask& task : store_.Tasks()) {
        if (task.done) {
            ++finished;
            continue;
        }
        ++open;
        const ToDoUrgency urgency = UrgencyOf(task, now);
        if (urgency == ToDoUrgency::Overdue) ++overdue;
        else if (urgency == ToDoUrgency::StartNow && Supervision(task).started == 0) ++startNow;
    }
    std::string text = TrN("{n} open task", "{n} open tasks", open);
    if (overdue > 0) text += "   ·   " + TrN("{n} overdue", "{n} overdue", overdue);
    if (startNow > 0) text += "   ·   " + TrN("{n} to start now", "{n} to start now", startNow);
    if (summary_) summary_->SetText(text);
    if (view_) {
        view_->SetSegmentText(0, TrF("To do ({0})", open));
        view_->SetSegmentText(1, TrF("History ({0})", finished));
    }
    if (window_) window_->SetWindowTitle(overdue > 0 ? "(" + std::to_string(overdue) + ") " + WindowTitle()
                                                     : WindowTitle());
}

void UltraToDoWindow::ApplyLook() {
    if (window_) window_->SetBackgroundColor(Theme::PageBackground());
    if (addButton_) {
        // Styled by hand (white, bold text), so it does not follow the theme
        // by itself; the panels' buttons are made anew by Rebuild.
        Theme::StylePrimary(addButton_, Theme::kAddButtonSize);
        addButton_->SetFontSize(Theme::kAddButtonFont);
    }
    if (heading_) heading_->SetTextColor(Theme::Ink());
    if (summary_) summary_->SetTextColor(Theme::InkMuted());
    if (notice_) {
        Theme::ApplyPanel(notice_, Theme::Peach());
        notice_->SetTextColor(Theme::Ink());
    }
    Rebuild();
    if (window_) window_->RequestRedraw();
}

bool UltraToDoWindow::OnKey(const UCEvent& event) {
    if (IsPasteKey(event)) {
        if (!history_) TakeFiles(FilesOnClipboard(store_.PastedFolder(), /*textFirst=*/false), pointer_);
        return true;
    }
    if (event.type != UCEventType::KeyDown) return false;
    if (board_ && event.virtualKey == UCKeys::Escape) {
        HideBoard();   // as the desktop's other boards
        return true;
    }
    if (!event.ctrl) return false;
    auto is = [&event](char lower, UCKeys key) {
        return event.character == lower || event.character == lower - 32 || event.virtualKey == key;
    };
    if (is('n', UCKeys::N)) {
        NewTask();
        return true;
    }
    if (event.character == ',') {
        OpenSettings();
        return true;
    }
    if (is('h', UCKeys::H)) {
        ShowHistory(!history_);
        return true;
    }
    if (is('l', UCKeys::L)) {
        SetDisplay(settings_.Compact() ? DisplayMode::Full : DisplayMode::Compact);
        return true;
    }
    if (is('q', UCKeys::Q)) {
        app_.RequestExit();
        return true;
    }
    return false;
}

// ===========================================================================
// Changing the tasks
// ===========================================================================
TaskDialogFiles UltraToDoWindow::DialogFiles(const std::vector<std::string>& attach) {
    TaskDialogFiles files;
    files.attach = attach;
    files.pasteFolder = store_.PastedFolder();
    files.thumbnails = &thumbnails_;
    files.onClosed = [this]() { store_.ClearPasted(); };
    return files;
}

void UltraToDoWindow::NewTask(const std::vector<std::string>& files) {
    ToDoTask fresh;
    TaskDialog::Show(window_.get(), fresh, DialogFiles(files), [this](TaskDialogResult& result) {
        const std::string id = store_.Put(result.task, NowSeconds());
        std::string error;
        for (const std::string& path : result.attach)
            if (!store_.AddAttachment(id, path, error)) std::cerr << "UltraToDo: " << error << "\n";
        markedTask_.clear();
        Save();
        Rebuild();
        OfferStartup();
    });
}

void UltraToDoWindow::EditTask(const std::string& id) {
    const ToDoTask* task = store_.Find(id);
    if (!task) return;
    TaskDialogFiles files = DialogFiles();
    files.pathOf = [this, id](const std::string& file) { return store_.AttachmentPath(id, file); };
    TaskDialog::Show(window_.get(), *task, std::move(files), [this](TaskDialogResult& result) {
        const std::string id = result.task.id;
        // What came due while the dialog was open, by the times the task had.
        CheckTasks(CheckReason::Clock, NowSeconds());
        // The attachment list is the store's: what the dialog took off goes
        // first, what it added is copied in after.
        if (const ToDoTask* current = store_.Find(id)) result.task.attachments = current->attachments;
        store_.Put(result.task, NowSeconds());
        for (const std::string& file : result.detach) store_.RemoveAttachment(id, file);
        std::string error;
        for (const std::string& path : result.attach)
            if (!store_.AddAttachment(id, path, error)) std::cerr << "UltraToDo: " << error << "\n";
        Save();
        Rebuild();
        OfferStartup();
    });
}

void UltraToDoWindow::ConfirmDelete(const std::string& id) {
    const ToDoTask* task = store_.Find(id);
    if (!task) return;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete \"{0}\" and the files attached to it?", task->title), Tr("Delete task"),
        [this, id](bool confirmed) {
            if (!confirmed) return;
            store_.Remove(id);
            if (markedTask_ == id) markedTask_.clear();
            Save();
            Rebuild();
        },
        window_.get());
}

void UltraToDoWindow::SetDone(const std::string& id, bool done) {
    const ToDoTask* task = store_.Find(id);
    if (!task || !store_.SetDone(id, done, NowSeconds())) return;
    const std::string title = task->title;
    Save();
    // Where the task went, on the line above the list.
    SetNotice(done ? TrF("\"{0}\" is done and in the history.", title)
                   : TrF("\"{0}\" is back in the list of tasks to do.", title),
              done ? Theme::Mint() : Theme::Sky());
    Rebuild();
}

void UltraToDoWindow::SetStarted(const std::string& id, bool started) {
    const ToDoTask* task = store_.Find(id);
    if (!task || !store_.SetStarted(id, started, NowSeconds())) return;
    const std::string title = task->title;
    Save();
    SetNotice(started ? TrF("\"{0}\" is in progress.", title) : TrF("\"{0}\" is paused.", title),
              started ? Theme::Mint() : Theme::Sky());
    Rebuild();
}

void UltraToDoWindow::UpdateBlinkTimer() {
    // Steady where the desktop asks for less motion, and when nothing
    // blinks; the marks are then drawn "on".
    const bool still = app_.GetHostAppearance().reduceMotion;
    if (blinking_.empty() || still) {
        if (blinkTimer_) {
            app_.StopTimer(blinkTimer_);
            blinkTimer_ = 0;
        }
        blinkOn_ = false;
        Blink();   // to "on", once
        return;
    }
    if (!blinkTimer_) blinkTimer_ = app_.StartTimer(Theme::kBlinkMs, true, [this](TimerId) { Blink(); });
}

void UltraToDoWindow::Blink() {
    blinkOn_ = !blinkOn_;
    for (const BlinkItem& item : blinking_) {
        if (item.ring)
            item.element->SetBorders(item.width, blinkOn_ ? Theme::MarkerOrange() : item.off, item.radius);
        else
            item.element->SetBorders(Theme::kPanelBorder, blinkOn_ ? Theme::MarkerRed() : item.off, item.radius);
    }
    if (window_ && !blinking_.empty()) window_->RequestRedraw();
}

ToDoTask UltraToDoWindow::Supervision(const ToDoTask& task) const {
    // Without task supervision a start recorded earlier means nothing: the
    // task shows and is reminded as one not started.
    if (settings_.Supervised() || task.started == 0) return task;
    ToDoTask plain = task;
    plain.started = 0;
    return plain;
}

void UltraToDoWindow::OpenSettings() {
    const bool startsNow = StartsWithComputer();
    SettingsDialog::Show(window_.get(), settings_, startsNow, [this, startsNow](const ToDoSettings& chosen, bool start) {
        settings_ = chosen;
        settings_.startupAsked = true;   // the choice was there to be made
        std::string error;
        if (!settings_.Save(store_.Folder(), error))
            UltraCanvasDialogManager::ShowError(TrF("The settings could not be saved: {0}", error), Tr("Settings"),
                                                nullptr, window_.get());
        if (start != startsNow) SetStartWithComputer(start);
        Rebuild();
    });
}

bool UltraToDoWindow::StartsWithComputer() const {
    return LaunchAtLoginAvailable() && IsLaunchAtLoginEnabled(kStartupId);
}

void UltraToDoWindow::SetStartWithComputer(bool start) {
    LaunchAtLoginEntry entry;
    entry.id = kStartupId;
    entry.displayName = "UltraToDo";
    entry.iconName = "UltraToDo";
    entry.arguments = {"--background"};
    std::string error;
    if (!SetLaunchAtLogin(entry, start, error)) {
        UltraCanvasDialogManager::ShowError(error, Tr("Settings"), nullptr, window_.get());
        return;
    }
    // Closing the window leaves it running from now on, as after a start
    // with the computer - or ends it again.
    SetKeepRunning(start);
}

void UltraToDoWindow::OfferStartup() {
    if (settings_.startupAsked || !settings_.dailyCheck || !LaunchAtLoginAvailable()) return;
    const auto& tasks = store_.Tasks();
    if (std::none_of(tasks.begin(), tasks.end(), [](const ToDoTask& task) { return !task.done && task.HasDue(); }))
        return;
    settings_.startupAsked = true;
    std::string error;
    if (!settings_.Save(store_.Folder(), error)) std::cerr << "UltraToDo: " << error << "\n";
    if (StartsWithComputer()) return;
    // After the task dialog, whose Save brought us here, has gone.
    app_.PostToUIThread([this]() {
        UltraCanvasDialogManager::ShowConfirmation(
            Tr("Start UltraToDo with the computer, in the background? It can then remind you of your tasks and warn "
               "you of overdue ones without its window being open."),
            Tr("Start UltraToDo with the computer"),
            [this](bool confirmed) {
                if (confirmed) SetStartWithComputer(true);
            },
            window_.get());
    });
}

void UltraToDoWindow::ShowHistory(bool history) {
    if (history_ == history) return;
    history_ = history;
    if (view_ && view_->GetSelectedIndex() != (history ? 1 : 0)) view_->SetSelectedIndex(history ? 1 : 0);
    list_->ScrollToVertical(0);
    Rebuild();
}

void UltraToDoWindow::SetDisplay(DisplayMode mode) {
    if (settings_.display == mode) return;
    settings_.display = mode;
    if (display_ && display_->GetSelectedIndex() != (mode == DisplayMode::Compact ? 1 : 0))
        display_->SetSelectedIndex(mode == DisplayMode::Compact ? 1 : 0);
    std::string error;
    if (!settings_.Save(store_.Folder(), error)) std::cerr << "UltraToDo: " << error << "\n";
    Rebuild();
}

void UltraToDoWindow::AttachTo(const std::string& id) {
    FileDialogOptions options;
    options.title = Tr("Attach files");
    options.parentWindow = window_.get();
    UltraCanvasFileLoader::OpenMultipleFilesDialog(
        options, [this, id](DialogResult result, const std::vector<std::string>& paths) {
            if (result == DialogResult::OK && !paths.empty()) AttachFiles(id, paths);
        });
}

void UltraToDoWindow::AttachFiles(const std::string& id, const std::vector<std::string>& paths) {
    const ToDoTask* task = store_.Find(id);
    if (!task) return;
    const std::string title = task->title;
    std::string error, errors, names;
    for (const std::string& path : paths) {
        if (store_.AddAttachment(id, path, error))
            names += (names.empty() ? "" : ", ") + PathToUtf8(PathFromUtf8(path).filename());
        else
            errors += error + "\n";
    }
    Save();
    if (!names.empty()) SetNotice(TrF("Attached to \"{0}\": {1}", title, names), Theme::Mint());
    Rebuild();
    if (!errors.empty()) UltraCanvasDialogManager::ShowError(errors, Tr("Attach files"), nullptr, window_.get());
}

void UltraToDoWindow::TakeFiles(const AttachableFiles& found, const Point2Df& at) {
    const std::string problem = found.Problem();
    if (!problem.empty()) SetNotice(problem, Theme::Peach());
    if (found.files.empty()) return;
    // The list - with the element the event is for - is rebuilt after it.
    app_.PostToUIThread([this, id = TaskAt(at), files = found.files]() {
        if (id.empty()) {
            NewTask(files);
            return;
        }
        AttachFiles(id, files);
        store_.ClearPasted();
    });
}

std::string UltraToDoWindow::TaskAt(const Point2Df& at) const {
    if (!list_ || !list_->ContainsInWindow(at)) return {};
    for (const auto& [id, panel] : panels_)
        if (panel->ContainsInWindow(at)) return id;
    return {};
}

void UltraToDoWindow::OpenAttachment(const std::string& taskId, const std::string& file) {
    std::string error;
    if (!FileAssociations::OpenWithDefaultApplication({store_.AttachmentPath(taskId, file)}, error))
        UltraCanvasDialogManager::ShowError(TrF("The file could not be opened: {0}", error), Tr("Open attachment"),
                                            nullptr, window_.get());
}

bool UltraToDoWindow::Save() {
    std::string error;
    if (store_.Save(error)) return true;
    UltraCanvasDialogManager::ShowError(TrF("The tasks could not be saved: {0}", error), Tr("Save"), nullptr,
                                        window_.get());
    return false;
}

// ===========================================================================
// Reminders and alarms
// ===========================================================================
void UltraToDoWindow::Tick() {
    const int64_t now = NowSeconds();
    const bool woke = now - lastTick_ > kSleepGapSeconds;
    lastTick_ = now;
    CheckReason reason = CheckReason::Clock;
    if (signInCheck_) reason = CheckReason::SignIn;
    else if (woke && !locked_) reason = CheckReason::Return;   // locked: nobody is there yet
    signInCheck_ = false;
    CheckTasks(reason, now);
    if (++ticks_ % kTicksPerRefresh == 0 && shown_) Rebuild();
}

bool UltraToDoWindow::WarnNow(CheckReason reason, int64_t now) const {
    if (!settings_.dailyCheck) return false;
    switch (reason) {
        case CheckReason::Clock:  return DailyCheckDue(store_.LastCheck(), now);
        case CheckReason::Start:  return NewDay(store_.LastCheck(), now);
        case CheckReason::SignIn: return true;
        case CheckReason::Return: return ReturnCheckDue(store_.LastCheck(), now);
    }
    return false;
}

void UltraToDoWindow::CheckTasks(CheckReason reason, int64_t now) {
    // Nothing to check - and nothing to save: an empty list may be a task
    // file that could not be read, which is not to be written over.
    if (store_.Tasks().empty()) return;
    std::vector<ToDoTask> tasks;
    for (const ToDoTask& task : store_.Tasks()) tasks.push_back(Supervision(task));

    const bool check = WarnNow(reason, now);
    std::vector<ToDoTask> warned;
    if (check) {
        warned = TasksToWarnOf(tasks, now);
        store_.SetLastCheck(now);
    }
    const std::vector<ToDoNotice> due = DueNotices(tasks, now);
    if (!check && due.empty()) return;
    std::vector<std::pair<ToDoTask, ToDoNotice>> given;
    for (const ToDoNotice& notice : due) {
        store_.MarkGiven(notice.taskId, now);
        // The warning names the task: its reminder or alarm says no more.
        if (std::any_of(warned.begin(), warned.end(),
                        [&notice](const ToDoTask& task) { return task.id == notice.taskId; }))
            continue;
        if (const ToDoTask* task = store_.Find(notice.taskId)) given.emplace_back(*task, notice);
    }
    Save();
    if (warned.empty() && given.empty()) return;
    Announce(warned, given, now);
    Rebuild();
}

void UltraToDoWindow::Announce(const std::vector<ToDoTask>& warned,
                               const std::vector<std::pair<ToDoTask, ToDoNotice>>& notices, int64_t now) {
    std::string line, alarms;
    bool overdue = false, seen = true;
    if (!warned.empty()) {
        for (const ToDoTask& task : warned) overdue = overdue || UrgencyOf(task, now) == ToDoUrgency::Overdue;
        const std::string body = WarningText(warned, now, kWarningLines);
        seen = PostDesktopNotification(WarningTitle(), body, /*critical=*/true, warned.front().id);
        line = WarningTitle() + ":\n" + WarningText(warned, now, kNoticeLines);
    }
    for (const auto& [task, notice] : notices) {
        const bool alarm = notice.signal.kind == ToDoNoticeKind::Alarm;
        const std::string text = NoticeText(task, notice.signal, now);
        seen = PostDesktopNotification(alarm ? TrF("Alarm: {0}", task.title) : TrF("Reminder: {0}", task.title), text,
                                       alarm, task.id) && seen;
        line += (line.empty() ? "" : "\n") + text;
        if (alarm) alarms += (alarms.empty() ? "" : "\n") + text;
    }
    // In the window as well: a line above the list that stays until the
    // next one, and - for the daily warning and an alarm - a dialog that
    // waits to be answered.
    SetNotice(line, overdue || !alarms.empty() ? Theme::Rose() : Theme::Peach());
    markedTask_ = warned.empty() ? notices.front().second.taskId : warned.front().id;
    auto dialogs = [this, alarms, warned, now]() {
        if (!alarms.empty()) UltraCanvasDialogManager::ShowWarning(alarms, Tr("Task alarm"), nullptr, window_.get());
        if (!warned.empty()) ShowWarningDialog(warned, now);
    };
    unseen_ = nullptr;
    if (shown_) {
        dialogs();
        return;
    }
    unseen_ = std::move(dialogs);
    if (!seen) ShowUnseen();   // else the bus says whether anything shows it (NotOnScreen)
}

void UltraToDoWindow::ShowUnseen() {
    if (shown_ || !unseen_) return;
    const auto dialogs = std::move(unseen_);
    unseen_ = nullptr;
    Present();
    dialogs();
}

void UltraToDoWindow::NotOnScreen() {
#ifdef ULTRATODO_HAVE_ULTRAMESSAGE
    std::vector<std::string> hosts;
    if (endpoint_ != 0 && UltraMsg_ResolveApp(static_cast<UltraMsgHandle>(endpoint_), kToastHostId, hosts) &&
        !hosts.empty())
        return;
#endif
    ShowUnseen();
}

void UltraToDoWindow::ShowWarningDialog(const std::vector<ToDoTask>& warned, int64_t now) {
    if (auto earlier = warning_.lock()) earlier->CloseDialog(DialogResult::Cancel);
    DialogConfig config;
    config.title = WarningTitle();
    config.message = WarningText(warned, now, kWarningLines) + "\n\n" +
                     Tr("This warning comes back every day until the tasks are marked done.");
    config.dialogType = DialogType::Warning;
    config.buttons = DialogButtons::OK;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    warning_ = dialog;
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
}

void UltraToDoWindow::SetNotice(const std::string& text, const Color& pastel) {
    noticeText_ = text;
    noticePastel_ = pastel;
    if (!notice_) return;
    notice_->SetText(text);
    Theme::ApplyPanel(notice_, pastel);
    notice_->SetVisible(!text.empty());
}

bool UltraToDoWindow::PostDesktopNotification(const std::string& summary, const std::string& body, bool critical,
                                              const std::string& taskId) {
#ifdef ULTRATODO_HAVE_ULTRAMESSAGE
    if (busFailed_) return false;
    if (endpoint_ == 0 || !UltraMsg_IsConnected(static_cast<UltraMsgHandle>(endpoint_))) {
        endpoint_ = 0;
        UltraMsgConnectOptions options;
        options.appId = kAppId;
        options.displayName = "UltraToDo";
        options.deliverOnUIThread = false;   // its subscriptions run on the bus thread
        UltraMsgResult error;
        const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
        if (handle == UltraMsgInvalidHandle) {
            // No bus in this session: the window's own line has to do.
            busFailed_ = true;
            std::cerr << "UltraToDo: no notifications on the desktop: " << error.message << "\n";
            return false;
        }
        endpoint_ = static_cast<uint64_t>(handle);
        UltraMsgSubscribeOptions subscribe;
        subscribe.onWorkerThread = true;
        UltraMsg_Subscribe(handle, UltraMsgTopics::SystemNotificationAction,
                           [this](const UltraMsgMessage& m) {
                               const JSONValue* id = m.body.Find("notificationId");
                               if (!id || !id->IsString()) return;
                               std::string taskId;
                               {
                                   std::lock_guard<std::mutex> lock(postedMutex_);
                                   const auto it = posted_.find(id->GetString());
                                   if (it == posted_.end()) return;
                                   taskId = it->second;
                               }
                               app_.PostToUIThread([this, taskId]() { PresentTask(taskId); });
                           },
                           subscribe);
        // The bus takes a notification whether or not this desktop has a
        // service that shows it, and says which one does in the copy it
        // delivers (body.displayed).
        subscribe.includeOwn = true;
        UltraMsg_Subscribe(handle, UltraMsgTopics::SystemNotification,
                           [this](const UltraMsgMessage& m) {
                               if (m.envelope.from.appId != kAppId || m.body.Find("displayed")) return;
                               app_.PostToUIThread([this]() { NotOnScreen(); });
                           },
                           subscribe);
    }
    UltraMessage::SystemNotification n;
    n.appId = kAppId;
    n.appName = "UltraToDo";
    n.category = "x-ultraos.todo";
    n.summary = summary;
    n.body = body;
    n.icon = NormalizePath(GetResourcesDir() + "media/appicon/UltraToDo.png");
    n.urgency = critical ? "critical" : "normal";
    n.actions = {{"default", Tr("Open")}};
    n.launch = EncodeNotificationQuery({{"task", taskId}});
    JSONValue message = UltraMessage::MakeSystemNotification(n);
    message.Set("desktopEntry", "UltraToDo");
    std::string messageId;
    const UltraMsgResult r = UltraMsg_Post(static_cast<UltraMsgHandle>(endpoint_),
                                           UltraMsgTopics::SystemNotification, message, {}, &messageId);
    if (!r) {
        DisconnectBus();
        return false;
    }
    std::lock_guard<std::mutex> lock(postedMutex_);
    posted_[messageId] = taskId;
    return true;
#else
    (void)summary;
    (void)body;
    (void)critical;
    (void)taskId;
    return false;
#endif
}

void UltraToDoWindow::DisconnectBus() {
#ifdef ULTRATODO_HAVE_ULTRAMESSAGE
    if (endpoint_ != 0) UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
#endif
    endpoint_ = 0;
}

} // namespace UltraToDo
