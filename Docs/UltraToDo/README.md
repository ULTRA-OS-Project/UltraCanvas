# UltraToDo

The task list of ULTRA OS. A round **+** at the top left writes a task; below
it every task is a panel with round corners and a pastel border, the most urgent first.
A task can have a planned end, an estimate of the time it takes, a
description, files attached to it as to a mail (shown as thumbnails), and any
number of reminders and alarms, each at a time of its own. Once a day, and when the computer starts, it warns of the tasks that are overdue or
have to be started, until they are marked done.

## Contents

- [Using it](#using-it)
- [How urgent a task is](#how-urgent-a-task-is)
- [Settings](#settings)
- [Blinking](#blinking)
- [Reminders and alarms](#reminders-and-alarms)
- [Attachments](#attachments)
- [Where the tasks are kept](#where-the-tasks-are-kept)
- [Command line](#command-line)
- [Building](#building)

## Using it

Attach, Edit and Delete are round icon buttons; resting the pointer on one
says what it does.

| Part | What it does |
|---|---|
| The round **+** (top left, Ctrl+N) | writes a new task |
| *To do* / *History* (top right, Ctrl+H) | the tasks to do, or the history of the finished ones, with their counts |
| The display switch (beside the gear, Ctrl+L) | *Full* - every task as its whole panel - or *Compact*: two lines a task (see below) |
| The marker (left of the buttons) | a small ring that fills and changes colour as the task grows urgent: a green sliver with time to spare, half and orange at the latest start, full and red at the planned end, empty without a date; beside it the time left and when the task is due ("1 h 30 min left · Due Today, 11:46", "2 h late · Was due Today, 08:16") |
| *Start* / *Pause* (with task supervision) | tells UltraToDo you have started working on the task: it says *In progress since ...*, stops the blinking ring and the reminder to start; *Pause* takes it back |
| *Done* | marks the task done and moves it to the history |
| *Reopen* (in the history) | moves the task back to the list of tasks to do |
| A panel's mark (top right) | how urgent it is: *Overdue by 2 h*, *Start now*, *Start in 30 min*, *No date*; *Done* in the history |
| Paper clip (*Attach*) | adds documents, pictures or any other file to the task (open tasks) |
| Ctrl+V, or files dropped on the window | attaches the picture or the files to the task under the pointer; beside the panels it opens a new task with them (see [Attachments](#attachments)) |
| Pencil (*Edit*) | everything about the task, in the task dialog (open tasks) |
| Bin (*Delete*) | deletes the task and the files attached to it, after asking |

**On the ULTRA OS desktop.** The desktop's own button for UltraToDo (the
tools under the desktop numbers) shows it as a board: without a frame, over
the whole space between the bars, as the Sticker board and the widgets. The
same button hides it, as do Escape, opening another board and the cross at
the top right; *Quit* beside the cross ends the program. Hidden, it goes on giving
its reminders. Started in any other way - from the Applications window, a
file manager, a prompt - UltraToDo is a window with a frame, and turns back
into one when it was a board.

**Columns.** A window wide enough for two panels side by side shows the
list in columns - one below about 900 px, then two, three, up to four,
sharing the width. The columns are filled one after the other: the most
urgent tasks down the first column, then on at the top of the next, each
column holding the same number (the last ones one fewer at most).

**Compact display.** The second segment of the display switch (Ctrl+L)
shows every task on two lines: the title, its urgency mark and the buttons
on the first; the marker, the time left and the attached files as mini
thumbnails 12 px high on the second - a click on one opens it, resting the
pointer on it names it, and resting it on the title shows the description.
The choice is kept in the settings file.

*Done*, *Reopen* and the round **+** carry their text in white, bold, on
the theme's accent - darkened where the accent is too light for white to
read.

The task dialog has the title, the description, the planned end (a day, and
a time of day if it has one; a day alone means the end of that day), the
estimated time (days, hours, minutes), the
[reminders and alarms](#reminders-and-alarms) and the attachments - with a
thumbnail each, added with *Attach files*, *Paste* or by dropping them on the
dialog. The lines under the reminders say what it all comes to: the planned
end, the time needed, the latest start and when the next reminders and alarms
come.

## How urgent a task is

The order is set by the **latest start** - the latest moment a task can be
started and still be finished by its planned end:

```
latest start = planned end - estimated time
```

A report due on Friday that takes two days is more urgent on Wednesday than
a call due on Thursday that takes five minutes, so it is listed first. The
list, from the top:

| Panel | Tasks |
|---|---|
| rose | overdue: the planned end has passed |
| peach | the latest start has passed: every further minute is late |
| butter | to be started within a day |
| mint | planned, with more than a day to spare |
| sky | without a planned end, in the order they were written |

Within each group the earliest latest start comes first. Finished tasks are
not in the list: *Done* moves them to the history, where they are listed in
grey, the latest finished first, with the time each was finished. The pastel is the
panel's border; the fill is a faint tint of it over the theme's panel
colour, so the text stays readable in either look.

## Settings

The gear at the top (Ctrl+,) opens the settings page. Its first entry is
the **level of management**:

| Level | What it gives |
|---|---|
| *Simple* (the default) | tasks with their planned end, the time they need, the marker, reminders and alarms |
| *With task supervision* | as Simple, and UltraToDo follows the work: the *Start* / *Pause* button and the blinking warnings below |

The choice is kept in `<data>/UltraToDo/settings.json`, with the display
(`"display": "full"` or `"compact"`). A start recorded
under supervision is kept, but means nothing under Simple: the task shows,
and is reminded, as one not started.

Below it, the **daily check**:

| Choice | What it does |
|---|---|
| *Warn of overdue tasks and tasks to start* (on by default) | the warning described under [Daily check](#daily-check) (`"dailyCheck"`) |
| *Start UltraToDo with the computer* | adds UltraToDo to the programs the computer starts as you sign in, in the background. The entry is the computer's own (`~/.config/autostart` on Linux, the `Run` list on Windows, a login item on macOS), so removing it there switches it off here too |

## Blinking

With task supervision two things blink, so an urgent task is seen from across the room:

- **an orange ring** round the marker of a task whose latest start has come
  and that is not started - until *Start* is pressed;
- **a red border** round the panel of a task past its planned end - until
  it is *Done*.

Where the desktop asks for reduced motion both are drawn steady instead.

## Daily check

UltraToDo warns of every open task that is **overdue** and every one that
**has to be started by the end of today** (its latest start is today or has
passed; under supervision, not one already started). The warning is a desktop
notification, a line above the list, and - with the window open - a dialog
that waits to be answered. It names the tasks, the most urgent first, and
comes back every day until they are marked *Done* (or get a later planned
end).

| When | It warns |
|---|---|
| the program runs into a new day | at 8:00, not at midnight |
| the computer starts and you sign in | every time, a few seconds after signing in - with *Start UltraToDo with the computer* |
| you start UltraToDo yourself | the first time that day; after that the list shows the same |
| the computer wakes up, or is unlocked | when the last check was at least an hour ago |

A task the warning names gets no second notification for a reminder or an
alarm that is due at the same moment. Started with the computer, UltraToDo
has no window: when the desktop has no notification service to show the
warning, the window opens with it.

The first time a task with a planned end is saved, UltraToDo asks once
whether to start with the computer. The answer can be changed in the
[settings](#settings), where the daily check can be switched off as well.

## Reminders and alarms

**Add reminder or alarm** in the task dialog adds a row; a task can have as
many as it needs, and the bin at the end of a row takes it off again. A row
says:

| Part | Choices |
|---|---|
| what comes | a *Reminder*, which is shown and goes again, or an *Alarm*, which also opens a dialog that stays until it is answered |
| how much time | 1 to 999 minutes, hours, days or weeks |
| when | *before the latest start*, *at the latest start*, *before the planned end*, *at the planned end*, *after the planned end*, or *on a date* - a day and a time of its own |

So a task can say two weeks ahead that it is coming, the day before that it
has to be started, ring at its planned end and once more an hour after it. A
new task is given its first reminder, 15 minutes before the latest start,
together with its planned end; take it off if it is not wanted.

- A task without a planned end can only be reminded of *on a date*. The rows
  counted from its start or end stay, and come once it has one.
- A date that has passed is not taken: the dialog says so and stays open.
- A task already started (*Start*) gets none of those before or at the latest
  start; the others still come. A finished task gets none.
- Once the planned end has passed, a reminder of the time before it is not
  given any more; an alarm, and what is set after the end or on a date, is.

A task's panel names the next two and how many follow.

Every 15 seconds UltraToDo looks for one that is due. It is put on the
desktop as a notification (a `system.notification` on UltraMessage - the
desktop's notification service shows it), and in the window as a line above
the list; an alarm also opens a dialog that waits to be answered. A click on
the notification brings the window forward with the task marked. Each one
is given once. Several of a task's that were missed while the program was not
running come as one: the latest alarm, or else the latest reminder. When the
planned end, the estimate or a row is changed, the ones that have a new time
still to come are given at it.

The reminders run while UltraToDo runs. With *Start UltraToDo with the
computer* in the settings (or started with `--background`) they come without
the window: closing the window then hides it, and *Quit* ends the program.

## Attachments

A file attached to a task is **copied** into the task's folder, as a mail
keeps what was attached to it, so the task still has it after the original
moved or was deleted. The panel shows each one as a thumbnail with its name
under it - a photo or a drawing itself, a PDF's first page, a document's
first lines (the pictures UltraFiler makes), else the type's icon - and a
click opens it in the program the system opens it with. Thumbnails are made
on worker threads, so a large file never holds the window up.

A picture or files get to a task in four ways:

- **choosing** them: the paper clip on the panel, *Attach files* in the task
  dialog;
- **pasting in the task dialog**: Ctrl+V, Shift+Insert or *Paste*. Files
  copied in a file manager are attached; a copied picture - a screenshot, one
  from a web page or a paint program - becomes a file named
  *Pasted image 2026-12-23 14-05-12.png*. Copied text is pasted into the
  field that has the focus, as always; *Paste* takes the picture even where
  the clipboard holds text as well;
- **pasting in the list**: Ctrl+V attaches to the task under the pointer, and
  beside the panels opens a new task with the files attached;
- **dropping** files on a task's panel, beside the panels (a new task) or on
  the task dialog.

A copied picture is kept in the format the other program copied it in (PNG or
JPEG as a rule, else WebP or GIF); a bitmap or a TIFF is written as PNG. Files
of any kind can be attached. A folder cannot; the files in it can. The
history's finished tasks take no files.

## Where the tasks are kept

```
<data>/UltraToDo/tasks.json                    every task
<data>/UltraToDo/attachments/<task id>/<file>  the files attached to one
<data>/UltraToDo/settings.json                 the settings
<data>/UltraToDo/pasted/                       pasted pictures until their task is saved
```

`<data>` is the user's application data folder: `~/.local/share` (or
`$XDG_DATA_HOME`) on Linux, `%APPDATA%` on Windows,
`~/Library/Application Support` on macOS. The task file is written beside
itself and renamed into place, so a write that fails leaves the list as it
was. It also holds when the daily check last ran (`"lastCheck"`). A task's
reminders and alarms are its `"signals"`; a file from before there could be
several is read as it was, one reminder and one alarm a task.

## Command line

```
UltraToDo                the window
UltraToDo --background   no window: the daily check, the reminders and alarms run
UltraToDo --version
UltraToDo --board <x>,<y>,<width>,<height>        a board without a frame, there
UltraToDo --move-board <x>,<y>,<width>,<height>   moves the board, if it is open
UltraToDo --hide-board                            hides it, if it is open
```

The last three are what the ULTRA OS desktop asks with: the place in the
pixels of the screen, the size in the window's own units
(`core/ToDoBoard.h`). They reach the copy that is running; without one,
`--board` starts it, and the other two do nothing.

One copy runs per user: a second start brings the running one forward.

## Building

Built with the framework (`BUILD_ULTRATODO`, on by default); the
notifications need the UltraMessage module, without which warnings, reminders
and alarms are shown in the window alone. The task model and the store
(`Apps/UltraToDo/core`, library `UltraToDoCore`) have no UI;
`Tests/UltraToDoTests.cpp` (with `BUILD_TESTS`) checks the order, the
reminders, the daily check and the store.
