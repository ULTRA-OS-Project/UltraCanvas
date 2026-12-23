// Apps/UltraToDo/core/ToDoTask.cpp
// See ToDoTask.h.
// Version: 0.4.0 - any number of reminders and alarms
// Version: 0.3.0 - the daily check
// Version: 0.2.0 - UrgencyLevel; no reminder to start a task already started
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ToDoTask.h"

#include <algorithm>
#include <ctime>

namespace UltraToDo {

namespace {
constexpr int64_t kDay = 24 * 60 * 60;

// The group a task is listed in: 0 overdue, 1 to start now, 2 planned,
// 3 open without a planned end, 4 finished.
int GroupOf(const ToDoTask& task, int64_t now) {
    switch (UrgencyOf(task, now)) {
        case ToDoUrgency::Overdue:     return 0;
        case ToDoUrgency::StartNow:    return 1;
        case ToDoUrgency::Soon:
        case ToDoUrgency::Later:       return 2;
        case ToDoUrgency::Unscheduled: return 3;
        case ToDoUrgency::Finished:    return 4;
    }
    return 3;
}

// Whether a signal of this task is one to give at all, whenever its time is.
bool StillMeant(const ToDoTask& task, const ToDoSignal& signal) {
    // A task already started needs nothing to say it has to be started.
    return !(signal.when == ToDoSignal::When::BeforeStart && task.started != 0);
}

bool DueNow(const ToDoTask& task, const ToDoSignal& signal, int64_t now) {
    const int64_t at = SignalTimeOf(task, signal);
    if (at <= 0 || now < at || signal.givenFor == at || !StillMeant(task, signal)) return false;
    // Once the planned end has passed, a reminder of the time before it says
    // nothing the overdue mark does not.
    const bool beforeEnd = task.HasDue() && at < task.due && signal.when != ToDoSignal::When::OnDate;
    return signal.kind == ToDoNoticeKind::Alarm || !beforeEnd || now < task.due;
}
} // namespace

int64_t LatestStartOf(const ToDoTask& task) {
    if (!task.HasDue()) return 0;
    const int64_t work = static_cast<int64_t>(std::max(0, task.estimateMinutes)) * 60;
    return std::max<int64_t>(1, task.due - work);
}

int64_t SignalTimeOf(const ToDoTask& task, const ToDoSignal& signal) {
    if (signal.when == ToDoSignal::When::OnDate) return signal.at;
    if (!task.HasDue()) return 0;
    const int64_t span = static_cast<int64_t>(std::max(0, signal.minutes)) * 60;
    switch (signal.when) {
        case ToDoSignal::When::BeforeStart: return std::max<int64_t>(1, LatestStartOf(task) - span);
        case ToDoSignal::When::BeforeEnd:   return std::max<int64_t>(1, task.due - span);
        case ToDoSignal::When::AfterEnd:    return task.due + span;
        case ToDoSignal::When::OnDate:      break;
    }
    return 0;
}

std::vector<ToDoSignal> SignalsToCome(const ToDoTask& task, int64_t now) {
    std::vector<ToDoSignal> coming;
    if (task.done) return coming;
    for (const ToDoSignal& signal : task.signals)
        if (SignalTimeOf(task, signal) > now && StillMeant(task, signal)) coming.push_back(signal);
    std::stable_sort(coming.begin(), coming.end(), [&task](const ToDoSignal& a, const ToDoSignal& b) {
        return SignalTimeOf(task, a) < SignalTimeOf(task, b);
    });
    return coming;
}

ToDoUrgency UrgencyOf(const ToDoTask& task, int64_t now) {
    if (task.done) return ToDoUrgency::Finished;
    if (!task.HasDue()) return ToDoUrgency::Unscheduled;
    if (now >= task.due) return ToDoUrgency::Overdue;
    const int64_t start = LatestStartOf(task);
    if (now >= start) return ToDoUrgency::StartNow;
    if (start - now <= kDay) return ToDoUrgency::Soon;
    return ToDoUrgency::Later;
}

double UrgencyLevel(const ToDoTask& task, int64_t now) {
    if (task.done || !task.HasDue()) return -1.0;
    if (now >= task.due) return 2.0;
    const int64_t start = LatestStartOf(task);
    if (now >= start) {
        const int64_t span = task.due - start;
        return span > 0 ? 1.0 + static_cast<double>(now - start) / static_cast<double>(span) : 2.0;
    }
    const double spare = static_cast<double>(start - now) / static_cast<double>(kUrgencyHorizon);
    return std::clamp(1.0 - spare, 0.0, 1.0);
}

bool MoreUrgent(const ToDoTask& a, const ToDoTask& b, int64_t now) {
    const int groupA = GroupOf(a, now), groupB = GroupOf(b, now);
    if (groupA != groupB) return groupA < groupB;
    if (groupA <= 2) {
        const int64_t startA = LatestStartOf(a), startB = LatestStartOf(b);
        if (startA != startB) return startA < startB;
        if (a.due != b.due) return a.due < b.due;
    } else if (groupA == 4) {
        if (a.completed != b.completed) return a.completed > b.completed;
    }
    if (a.created != b.created) return a.created < b.created;
    return a.id < b.id;
}

void SortByUrgency(std::vector<ToDoTask>& tasks, int64_t now) {
    std::stable_sort(tasks.begin(), tasks.end(),
                     [now](const ToDoTask& a, const ToDoTask& b) { return MoreUrgent(a, b, now); });
}

std::vector<ToDoNotice> DueNotices(const std::vector<ToDoTask>& tasks, int64_t now) {
    std::vector<ToDoNotice> due;
    for (const ToDoTask& task : tasks) {
        if (task.done) continue;
        const ToDoSignal* chosen = nullptr;
        for (const ToDoSignal& signal : task.signals) {
            if (!DueNow(task, signal, now)) continue;
            const bool alarm = signal.kind == ToDoNoticeKind::Alarm;
            const bool chosenAlarm = chosen && chosen->kind == ToDoNoticeKind::Alarm;
            if (!chosen || (alarm && !chosenAlarm) ||
                (alarm == chosenAlarm && SignalTimeOf(task, signal) >= SignalTimeOf(task, *chosen)))
                chosen = &signal;
        }
        if (chosen) due.push_back({task.id, *chosen, SignalTimeOf(task, *chosen)});
    }
    std::stable_sort(due.begin(), due.end(),
                     [](const ToDoNotice& a, const ToDoNotice& b) { return a.when < b.when; });
    return due;
}

void MarkSignalsGiven(ToDoTask& task, int64_t now) {
    for (ToDoSignal& signal : task.signals) {
        const int64_t at = SignalTimeOf(task, signal);
        if (at > 0 && at <= now) signal.givenFor = at;
    }
}

std::vector<ToDoTask> TasksToWarnOf(const std::vector<ToDoTask>& tasks, int64_t now) {
    const LocalTimeParts today = SplitLocalTime(now);
    const int64_t dayEnd = EndOfLocalDay(today.year, today.month, today.day);
    std::vector<ToDoTask> named;
    for (const ToDoTask& task : tasks) {
        if (task.done || !task.HasDue()) continue;
        const bool overdue = now >= task.due;
        const bool toStart = task.started == 0 && LatestStartOf(task) <= dayEnd;
        if (overdue || toStart) named.push_back(task);
    }
    SortByUrgency(named, now);
    return named;
}

bool NewDay(int64_t lastCheck, int64_t now) {
    if (lastCheck <= 0) return true;
    const LocalTimeParts last = SplitLocalTime(lastCheck), today = SplitLocalTime(now);
    return last.year != today.year || last.month != today.month || last.day != today.day;
}

bool DailyCheckDue(int64_t lastCheck, int64_t now) {
    return NewDay(lastCheck, now) && SplitLocalTime(now).hour >= kDailyCheckHour;
}

bool ReturnCheckDue(int64_t lastCheck, int64_t now) {
    return NewDay(lastCheck, now) || now - lastCheck >= kReturnCheckGap;
}

int64_t MakeLocalTime(int year, int month, int day, int hour, int minute, int second) {
    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_sec = second;
    tm.tm_isdst = -1;   // the zone's rule for that date
    const std::time_t t = std::mktime(&tm);
    return t == static_cast<std::time_t>(-1) ? 0 : static_cast<int64_t>(t);
}

LocalTimeParts SplitLocalTime(int64_t seconds) {
    const std::time_t t = static_cast<std::time_t>(seconds);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    LocalTimeParts parts;
    parts.year = tm.tm_year + 1900;
    parts.month = tm.tm_mon + 1;
    parts.day = tm.tm_mday;
    parts.hour = tm.tm_hour;
    parts.minute = tm.tm_min;
    parts.second = tm.tm_sec;
    return parts;
}

int64_t EndOfLocalDay(int year, int month, int day) {
    return MakeLocalTime(year, month, day, 23, 59, 59);
}

} // namespace UltraToDo
