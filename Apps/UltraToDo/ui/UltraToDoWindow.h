// Apps/UltraToDo/ui/UltraToDoWindow.h
// UltraToDo's window: a round "+" at the top left that writes a new task,
// and below it every task as a pastel panel with round corners, the most
// urgent first (SortByUrgency: by the latest moment it can be started and
// still be finished by its planned end). A panel shows the title with the
// box that marks it done, how urgent it is, the planned end, the estimated
// time and the latest start, the description, and the attached files as
// thumbnails - a click opens one in the program the system opens it with.
// A window wide enough for two panels side by side shows the list in
// columns - up to four, sharing the width - filled one after the other: the
// most urgent tasks down the first column, then on at the top of the next.
//
// Each panel's button line starts with a ring marker - a small ring gauge
// whose colour and fill run from green (time to spare) through orange (the
// latest start has come) to red (past the planned end) - and the time left
// and when the task is due beside it. A task to start
// now that is not started has the marker's ring blink orange; an overdue
// one has its panel's border blink red (steady where the desktop asks for
// reduced motion). Start tells the program work on the task has begun: the
// orange blink and the reminder to start stop; Pause takes it back. Start
// and the blinking are task supervision's: the settings page (the gear,
// Ctrl+,) sets the level of management, Simple (the default) or With task
// supervision.
//
// Two displays, switched in the top bar (or Ctrl+L) and kept in the
// settings: Full, the panel described above; or Compact, two lines a task -
// the title with how urgent it is and the buttons, then the marker, the time
// left and the attached files as mini thumbnails 12 px high.
//
// Done on a panel moves the task to the history (To do | History at the
// top), where Reopen brings it back.
//
// Reminders and alarms: every 15 seconds the window looks for one that is
// due (DueNotices). It puts it on the desktop as a notification
// (system.notification on UltraMessage, where the bus is in the build) and
// says it in the window too, so it is not missed where no notification
// service draws it. A click on the notification brings the window forward
// with the task marked.
//
// The daily check: once a day the window warns of the overdue tasks and the
// ones to start by the end of the day (TasksToWarnOf), every day until they
// are done - at the first start of the day, or at kDailyCheckHour where the
// program runs on - and again when the computer starts (--background, from its
// startup list), wakes up or is unlocked. A task it names is not announced a
// second time by a reminder or an alarm due at the same moment. With the
// window hidden and no service on the desktop that shows notifications, the
// window comes with what was announced.
//
// Files come to a task by its Attach button, by dropping them on its panel,
// and by pasting (Ctrl+V) with the pointer on it: files copied in a file
// manager, or a picture. Dropped or pasted beside the panels they open a new
// task with them attached.
//
// Started with --background - or listed to start with the computer (Settings) -
// the window can be closed: the program stays, keeps the reminders going, and
// comes forward at the next start; Quit ends it.
// As a board (core/ToDoBoard.h) the same page fills the place between the
// desktop's bars, without a frame and with a close button in the top bar;
// closed, it is hidden and the program stays. A start by hand - or a
// notification clicked while the board is hidden - shows the window again.
// Version: 0.9.0 - as a board of the ULTRA OS desktop (ShowBoard, MoveBoard, HideBoard)
// Version: 0.8.0 - the daily check, starting with the computer; files pasted and dropped on a task;
//                  the thumbnails moved to ThumbnailLoader
// Version: 0.7.0 - two displays: Full or Compact (two lines a task), switched in the top bar
// Version: 0.6.0 - the marker is a small ring gauge
// Version: 0.5.0 - the settings page: Simple, or with task supervision
// Version: 0.4.0 - the urgency marker and time left in the button line, blinking, Start / Pause
// Version: 0.3.0 - the list in columns when the window is wide enough
// Version: 0.2.0 - Done on every task moves it to the history (To do | History)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/ToDoBoard.h"
#include "core/ToDoSettings.h"
#include "core/ToDoStore.h"
#include "ui/ThumbnailLoader.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasSessionLock.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasSegmentedControl;
    class UltraCanvasContainer;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasModalDialog;
    struct UCEvent;
}

namespace UltraToDo {

struct AttachableFiles;
struct TaskDialogFiles;

class UltraToDoWindow {
public:
    explicit UltraToDoWindow(UltraCanvas::UltraCanvasApplication& app);
    ~UltraToDoWindow();

    // With `board`, as a board there.
    bool Create(const std::optional<BoardArea>& board = std::nullopt);
    // Once, after Create: shows the window - or, `background`, leaves it
    // hidden - and makes the start's check of the tasks.
    void Begin(bool background);
    void Show();
    // Another start handed over (UltraCanvasSingleInstance): forward, shown
    // first when it was hidden.
    void Present();
    // The same for a start by hand: as a window, also when the board is open.
    void PresentWindow();
    // The board: forward at that place; moved there, wherever it lies among
    // the windows, if it is open; hidden, if it is open.
    void ShowBoard(const BoardArea& area);
    void MoveBoard(const BoardArea& area);
    void HideBoard();
    void SetKeepRunning(bool keep);
    // A click on one of UltraToDo's notifications: forward, the task marked.
    void PresentTask(const std::string& taskId);

private:
    // The window with everything in it, as a board or not, in place of the
    // one before: whether a window has a frame is settled when it is made.
    bool BuildWindow(const std::optional<BoardArea>& board);
    // The other kind of window; false when it is kept because a dialog is
    // open over it, with what is being written there.
    bool ChangeWindow(const std::optional<BoardArea>& board);
    void PlaceBoard(const BoardArea& area);
    std::string WindowTitle() const;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildPanel(const ToDoTask& task, int64_t now);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildCompactPanel(const ToDoTask& task, int64_t now);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildAttachments(const ToDoTask& task);
    // A panel's parts in either display: the urgency ring (`size` across) -
    // and what of it blinks - and the buttons.
    void AddMarker(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& row,
                   UltraCanvas::UltraCanvasContainer* panel, const ToDoTask& task, int64_t now, float size);
    void AddButtons(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& row, const ToDoTask& task);
    // Full or Compact: the list built again, the choice kept in the settings.
    void SetDisplay(DisplayMode mode);
    void Rebuild();
    // The columns (see the top of this file): how many fit in `width`, the
    // window's client width; the list is built again when that changes.
    static int ColumnsFor(int width);
    void LayoutColumns(int width);
    void UpdateSummary(int64_t now);
    void ApplyLook();
    bool OnKey(const UltraCanvas::UCEvent& event);
    // The settings page; and a task as the level of management shows it
    // (without task supervision, never started).
    void OpenSettings();
    // Whether the computer starts UltraToDo as the user signs in (its own
    // startup list), and the question whether it may: once, when the first
    // task with a planned end is there to be warned of.
    bool StartsWithComputer() const;
    void SetStartWithComputer(bool start);
    void OfferStartup();
    ToDoTask Supervision(const ToDoTask& task) const;

    // `files`: to be attached to it (UTF-8 paths).
    void NewTask(const std::vector<std::string>& files = {});
    void EditTask(const std::string& id);
    void ConfirmDelete(const std::string& id);
    // Done moves a task to the history, Reopen brings it back to the list.
    void SetDone(const std::string& id, bool done);
    void ShowHistory(bool history);
    // Start / Pause: the user began working on the task, or stopped.
    void SetStarted(const std::string& id, bool started);
    // The blinking (see the top of this file): one step, and the timer that
    // runs while something blinks.
    void Blink();
    void UpdateBlinkTimer();
    void AttachTo(const std::string& id);
    // Attaches files to a task and says so above the list.
    void AttachFiles(const std::string& id, const std::vector<std::string>& paths);
    // Files pasted or dropped at a point of the window (see the top of this
    // file). TaskAt: the open task whose panel is there; "" for none.
    void TakeFiles(const AttachableFiles& found, const UltraCanvas::Point2Df& at);
    std::string TaskAt(const UltraCanvas::Point2Df& at) const;
    TaskDialogFiles DialogFiles(const std::vector<std::string>& attach = {});
    void OpenAttachment(const std::string& taskId, const std::string& file);
    bool Save();

    // Reminders and alarms (see the top of this file).
    void Tick();
    // Why the tasks are looked at: the clock (every Tick), the program's
    // start by hand or as the user signs in, or the user coming back - the
    // computer woke up or was unlocked. It decides whether the daily check is
    // due (WarnNow); a reminder or an alarm that is due is given either way.
    enum class CheckReason { Clock, Start, SignIn, Return };
    bool WarnNow(CheckReason reason, int64_t now) const;
    void CheckTasks(CheckReason reason, int64_t now);
    void Announce(const std::vector<ToDoTask>& warned,
                  const std::vector<std::pair<ToDoTask, ToDoNotice>>& notices, int64_t now);
    // What was announced while the window was hidden, and no service of the
    // desktop shows (NotOnScreen: the bus said so): the window comes with it.
    void ShowUnseen();
    void NotOnScreen();
    // The daily check's dialog, in place of an earlier one still open.
    void ShowWarningDialog(const std::vector<ToDoTask>& warned, int64_t now);
    // The line above the list: what was announced last, or done.
    void SetNotice(const std::string& text, const UltraCanvas::Color& pastel);
    bool PostDesktopNotification(const std::string& summary, const std::string& body, bool critical,
                                 const std::string& taskId);
    void DisconnectBus();

    UltraCanvas::UltraCanvasApplication& app_;
    ToDoStore store_;
    ToDoSettings settings_;
    std::string loadError_;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> topBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> addButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> heading_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> summary_;
    // To do | History: the open tasks, or the finished ones.
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> view_;
    // Full | Compact (settings_.display).
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> display_;
    bool history_ = false;
    int columns_ = 1;             // the panels side by side in the list now

    // What blinks: a panel's border red (overdue), or a marker's ring
    // orange (to start now and not started). Rebuilt with the list.
    struct BlinkItem {
        UltraCanvas::UltraCanvasContainer* element = nullptr;   // the panel (overdue), or the marker's ring
        UltraCanvas::Color off;                                  // its border between blinks
        bool ring = false;                                       // the marker's ring: orange; else the panel: red
        float radius = 0;                                        // its corners
        float width = 2.0f;                                      // the ring's frame
    };
    std::vector<BlinkItem> blinking_;
    bool blinkOn_ = false;
    UltraCanvas::TimerId blinkTimer_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> quit_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> list_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_;   // the last reminder, in the window

    std::string noticeText_;      // and what it says, for the next window
    UltraCanvas::Color noticePastel_;

    std::optional<BoardArea> board_;   // where, while the window is a board
    int windowWidth_ = 760;            // the window's, kept while it is a board
    int windowHeight_ = 820;
    bool keepRunning_ = false;
    bool shown_ = false;
    int themeHandler_ = 0;
    std::string markedTask_;      // the task a notification was clicked for
    int ticks_ = 0;
    int64_t lastTick_ = 0;        // a gap in the ticks: the computer slept
    bool signInCheck_ = false;    // the check at sign-in waits for the first tick
    bool locked_ = false;         // the session, where the platform tells
    UltraCanvas::SessionLockListenerId lockListener_ = 0;
    std::weak_ptr<UltraCanvas::UltraCanvasModalDialog> warning_;
    std::function<void()> unseen_;   // the dialogs of what was announced while hidden

    UltraCanvas::Point2Df pointer_;   // where the pointer was last seen in the window
    std::vector<std::pair<std::string, UltraCanvas::UltraCanvasContainer*>> panels_;   // the open tasks on show

    UltraCanvas::TimerId timer_ = 0;
    ThumbnailLoader thumbnails_;

    // The bus (UltraMessage), connected at the first notice.
    uint64_t endpoint_ = 0;
    bool busFailed_ = false;
    std::mutex postedMutex_;
    std::map<std::string, std::string> posted_;   // notification id -> task id
};

} // namespace UltraToDo
