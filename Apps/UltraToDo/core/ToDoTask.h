// Apps/UltraToDo/core/ToDoTask.h
// One task of UltraToDo, and the arithmetic every view of it shares: when it
// has to be started, how urgent it is, the order the list shows, and which
// reminders and alarms are due.
//
// A task may have a planned end (`due`) and an estimate of the work it takes.
// From the two follows the moment it has to be started at the latest:
//
//   latest start = planned end - estimated time
//
// The list is ordered by that moment, not by the planned end (once overdue,
// a task goes to the top): a report due on
// Friday that takes two days is more urgent on Wednesday than a call due on
// Thursday that takes five minutes.
//
// A task has any number of reminders and alarms (ToDoSignal), each with a
// time of its own: at, or some time before, the latest start; at, before or
// after the planned end; or on a date, which a task without a planned end can
// have as well.
//
// Each is given once. The daily check is not: every day, and whenever the
// computer starts or wakes up, it warns of the tasks that have to be started
// and of the overdue ones, until they are done (TasksToWarnOf).
//
// Times are seconds since the epoch; a planned end without a time of day is
// the end of that day (23:59:59, local time). Nothing here reads a clock or
// touches a file: `now` is always handed in, so the tests run on fixed times.
// Version: 0.4.0 - any number of reminders and alarms (ToDoSignal), in place of one of each
// Version: 0.3.0 - the daily check: TasksToWarnOf, DailyCheckDue, ReturnCheckDue
// Version: 0.2.0 - started (Start / Pause), UrgencyLevel for the marker; a started task is not reminded to start
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace UltraToDo {

// A file kept with a task, as an e-mail keeps its attachments: copied into
// the task's folder under `file`, shown under the name it had (`name`).
struct ToDoAttachment {
    std::string name;   // the name shown: the original file name
    std::string file;   // the file name inside the task's attachment folder
};

// A reminder says it and goes; an alarm waits to be answered.
enum class ToDoNoticeKind { Reminder, Alarm };

// One reminder or alarm of a task, and when it comes.
struct ToDoSignal {
    enum class When {
        BeforeStart,   // `minutes` before the latest start; 0: at it
        BeforeEnd,     // `minutes` before the planned end; 0: at it
        AfterEnd,      // `minutes` after the planned end
        OnDate         // at the moment `at`
    };
    ToDoNoticeKind kind = ToDoNoticeKind::Reminder;
    When when = When::BeforeStart;
    int minutes = 0;
    int64_t at = 0;
    // The moment it was last given for: it comes again once the task's dates
    // - or it - have changed.
    int64_t givenFor = 0;
};

struct ToDoTask {
    std::string id;
    std::string title;
    std::string description;

    int64_t due = 0;              // the planned end; 0: none
    bool dueHasTime = false;      // false: the whole day (due is 23:59:59 of it)
    int estimateMinutes = 0;      // the estimated time to solve it; 0: not estimated
    std::vector<ToDoSignal> signals;   // its reminders and alarms, in the order they were added

    bool done = false;
    // When the user said they started working on it ("Start"); 0: not
    // started. A started task is not reminded to be started, and does not
    // blink for it.
    int64_t started = 0;
    int64_t created = 0;
    int64_t completed = 0;

    std::vector<ToDoAttachment> attachments;

    bool HasDue() const { return due > 0; }
};

// The latest moment the task can be started and still be finished by its
// planned end; 0 for a task without one.
int64_t LatestStartOf(const ToDoTask& task);
// When one of its reminders or alarms comes; 0: never - it is counted from a
// planned end the task has not.
int64_t SignalTimeOf(const ToDoTask& task, const ToDoSignal& signal);
// The ones still to come after `now`, the earliest first: not the reminders
// to start a task already started.
std::vector<ToDoSignal> SignalsToCome(const ToDoTask& task, int64_t now);

enum class ToDoUrgency {
    Overdue,       // the planned end has passed
    StartNow,      // the latest start has passed: every further minute is late
    Soon,          // has to be started within a day
    Later,         // planned, with more than a day to spare
    Unscheduled,   // no planned end
    Finished
};
ToDoUrgency UrgencyOf(const ToDoTask& task, int64_t now);

// The list's order at `now`: overdue tasks first, then those whose latest
// start has passed, then the rest of the planned ones - within each by their
// latest start, the earliest first - then open tasks without a planned end in
// the order they were written, then finished tasks, the latest finished
// first.
// How urgent a task is on a continuous scale, for the marker that runs from
// green to orange to red:
//   0 .. 1   before the latest start: 0 with kUrgencyHorizon or more to
//            spare, 1 at the latest start
//   1 .. 2   between the latest start and the planned end
//   2        at or past the planned end
// -1 for a task without a planned end, or a finished one.
constexpr int64_t kUrgencyHorizon = 48 * 60 * 60;
double UrgencyLevel(const ToDoTask& task, int64_t now);

bool MoreUrgent(const ToDoTask& a, const ToDoTask& b, int64_t now);
void SortByUrgency(std::vector<ToDoTask>& tasks, int64_t now);

// A reminder or an alarm that is due.
struct ToDoNotice {
    std::string taskId;
    ToDoSignal signal;
    int64_t when = 0;   // the moment it was due
};
// The reminders and alarms due at `now` that have not been given yet, the
// earliest first - one for a task: of several that came due together, or
// while the program was not running, the latest alarm, or else the latest
// reminder. A reminder of something before the planned end says nothing any
// more once that has passed.
std::vector<ToDoNotice> DueNotices(const std::vector<ToDoTask>& tasks, int64_t now);
// Records every reminder and alarm of the task whose time has come as given.
void MarkSignalsGiven(ToDoTask& task, int64_t now);

// ----- the daily check -----
// The tasks the check warns of at `now`, the most urgent first: the open ones
// past their planned end, and those not started that have to be started by the
// end of this day - the check comes in the morning, and a task to start at
// three in the afternoon would otherwise be named the day after. Neither
// asks whether a reminder or an alarm was given: a task is named every time
// until it is done.
std::vector<ToDoTask> TasksToWarnOf(const std::vector<ToDoTask>& tasks, int64_t now);

// Whether the check of this day is still to come: none was made today
// (`lastCheck`; 0: never), and it is kDailyCheckHour or later. A start of the
// program asks NewDay alone, whatever the hour.
constexpr int kDailyCheckHour = 8;
bool NewDay(int64_t lastCheck, int64_t now);
bool DailyCheckDue(int64_t lastCheck, int64_t now);
// Whether the user coming back - the computer woke up, or was unlocked - is
// told again: on a new day, or kReturnCheckGap after the last check, so that
// locking the screen for a coffee does not repeat it.
constexpr int64_t kReturnCheckGap = 60 * 60;
bool ReturnCheckDue(int64_t lastCheck, int64_t now);

// ----- local time -----
// A local date and time as seconds since the epoch, and back.
int64_t MakeLocalTime(int year, int month, int day, int hour, int minute, int second);
struct LocalTimeParts {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};
LocalTimeParts SplitLocalTime(int64_t seconds);
// The planned end for a day without a time of day: its last second.
int64_t EndOfLocalDay(int year, int month, int day);

} // namespace UltraToDo
