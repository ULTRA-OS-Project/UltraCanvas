// Apps/UltraToDo/ui/ToDoFormat.h
// The texts UltraToDo makes of a task's times: a duration ("2 h 30 min"), a
// moment ("Today, 14:00"; "Tue, 17 Nov 2026"), what a task's urgency says
// ("Overdue by 3 h", "Start in 2 d 4 h") and the line a reminder or an alarm
// is announced with. All through Tr (UltraLocalisation).
// Version: 0.3.0 - SignalsText; NoticeText for a reminder or an alarm at any time
// Version: 0.2.0 - WarningTitle, WarningText: what the daily check says
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/ToDoTask.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraToDo {

// "45 min", "2 h", "2 h 30 min", "3 d", "3 d 4 h"; "" for nothing.
std::string FormatDuration(int64_t minutes);
// A moment as a person says it: today and tomorrow by name, another day by
// its date; the time of day when `withTime`.
std::string FormatMoment(int64_t when, bool withTime, int64_t now);
// The mark on a task's panel: "Overdue by 3 h", "Start now", "Start in 2 h",
// "No date", "Done".
std::string UrgencyText(const ToDoTask& task, int64_t now);
// The details under a task's title: its planned end, the time it needs and
// when it has to be started. "" for a task with neither date nor estimate.
std::string ScheduleText(const ToDoTask& task, int64_t now);
// The time left ("3 h 20 min"), how late ("2 h late"), "No date".
std::string CountdownText(const ToDoTask& task, int64_t now);
// The line beside the marker in a panel's buttons: "Due today, 17:00",
// "Was due today, 03:45", "No due date"; a started task adds "In progress
// since 10:30".
std::string TimeLeftText(const ToDoTask& task, int64_t now);
// The line beside the ring marker: the time left or how late, then when it
// is due - "1 h 30 min left · Due Today, 11:46", "2 h late · Was due Today,
// 08:16", "No due date"; a started task adds "In progress since 10:30".
std::string MarkerText(const ToDoTask& task, int64_t now);
// The reminders and alarms still to come, the next first: "Reminder: Today,
// 14:00   ·   Alarm at the planned end" - at most `maxShown` of them, then
// how many more there are. "" for none.
std::string SignalsText(const ToDoTask& task, int64_t now, size_t maxShown);
// What a reminder or an alarm says about its task.
std::string NoticeText(const ToDoTask& task, const ToDoSignal& signal, int64_t now);

// What the daily check says of the tasks it names (TasksToWarnOf): the title
// of its notification and its dialog, and a line for each - its title and
// "Overdue by 2 d", "Start in 3 h" - at most `maxLines` of them, then how
// many more there are.
std::string WarningTitle();
std::string WarningText(const std::vector<ToDoTask>& tasks, int64_t now, size_t maxLines);

// The current time, in seconds since the epoch.
int64_t NowSeconds();

} // namespace UltraToDo
