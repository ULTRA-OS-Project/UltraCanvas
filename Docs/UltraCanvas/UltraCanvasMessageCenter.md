# UltraCanvasMessageCenter — The Desktop Message Centre

**Status:** Phase 2 of UltraMessage (first UI consumer of the feed)
**Version:** 0.4.1 - macOS-like chrome: icon buttons of one size beside the heading, a status bar (`GetFooter`), one full-width column per row (the time no longer cut off), slim scroll bars, a magnifier in the search field, each section's count as a chip in its tab
**Earlier:** 0.4.0 - a run of one sender's messages under one name; Delete and a right-click menu (*Delete all from …*); the list keeps its place when rows change; the application's icon found from its id
**Author:** UltraCanvas Framework / ULTRA OS
**Last Modified:** 2026-12-04

`UltraCanvasMessageCenter` is the desktop message centre as one composite
element: every chat message, mail and system notification on the UltraMessage
feed (`Masterfile_modules.md` §12, `Docs/Modules/UltraMessage/README.md`) in
one structured view, for any application to embed — UltraNotifications
(which is this element in a window of its own), the ULTRA OS desktop,
UltraMail's toolbox, the DemoApp page. It is built from catalogue elements
only and it is a client of the bus and nothing else: it never talks to a
messenger or a mail server.

**File location:** `include/Plugins/UltraMessage/UltraCanvasMessageCenter.h`,
`Plugins/UltraMessage/UltraCanvasMessageCenter.cpp`
**Library target:** `UltraMessageCenter` (links the UltraCanvas library and
`UltraMessage`; built whenever UltraMessage is)
**Demo:** `Apps/DemoApp/UltraCanvasMessageCenterExamples.cpp` (ULTRA OS
modules › Ultra Message)
**Tests:** `Tests/UltraMessage/test_messagecenter.cpp` (target
`UltraMessageCenterTests`, in-tree)

---

## Contents

- [1. What it shows](#1-what-it-shows)
- [2. Quick start](#2-quick-start)
- [3. API](#3-api)
- [4. Threading and cost](#4-threading-and-cost)
- [5. Rules kept](#5-rules-kept)

## 1. What it shows

```
┌ All (4) | Chats (2) | Mail (1) | System (1) ──── [🔍 Search messages] [Refresh] ┐
│ [Unread] [telegram] [mail] [org.ultraos.filer]                                  │
├───────────────┬──────────────────────────────────┬─────────────────────────────┤
│ Sources       │ ● [T] Ada Lovelace        09:12  │ Ada Lovelace — Engine [↗][✓][🗑] │
│  All messages │       engine review at 9?        │ telegram · 09:12 · via Demo │
│  Chats (2)    │ ● [M] Konrad Zuse         Mon    │ ┌─────────────────────────┐ │
│   Telegram (2)│       Z3 relay order             │ │ Are we still on for the │ │
│    Ada (1)    │   [D] Downloads           21.09. │ │ engine review at 9?     │ │
│  Mail (1)     │       Download finished — arch…  │ │                         │ │
│   erika@…     │                                  │ └─────────────────────────┘ │
│  System       │                                  │ [Action] [Action]           │
│   Downloads   │                                  │                             │
├───────────────┴──────────────────────────────────┴─────────────────────────────┤
│ 4 messages · 2 unread                                   ● Connected  [host's]  │
└────────────────────────────────────────────────────────────────────────────────┘
```

| Part | Element | What it does |
|---|---|---|
| Sections | `UltraCanvasSegmentedControl` | *All / Chats / Mail / System*: the three feed topics, or all of them; each tab carries its message count as a chip (`SetSegmentBadge`; none on an empty section), and the control is as wide as its captions and chips need |
| Search | `UltraCanvasTextInput` | a magnifier inside the field (`SetLeadingIcon`); matches sender, title, snippet, body and source, in capitals or not and with their accents or without |
| Filters | `UltraCanvasChip` | *Unread*, and one chip per service seen (`telegram`, `mail`, an application id) |
| Sources | `UltraCanvasTreeView` | under *All*: *All messages*, then each section with its sources; under *Chats*, *Mail* or *System* only that section. The chats grouped by messenger (*WhatsApp*, *LINE*, *Telegram*), then their conversations; mail accounts; applications - each with its unread count. Rebuilt in place (the scroll position stays), with the list's thin, rounded scrollbar |
| Rows | `UltraCanvasListView` | newest first; one column the row delegate lays out across the list's width: the unread mark (red when urgent; gone once read, as in a mail client), the application's icon, who (bold while unread) with the time right-aligned beside it, what below. Slim scroll bars (`ScrollbarStyle::Minimal`, hidden at rest); no horizontal one. Delete removes the selected row; a right-click offers *Dismiss* and *Dismiss all from …* |
| Detail | `UltraCanvasLabel` ×2 + `UltraCanvasTextArea` + `UltraCanvasButton` | read as a mail: the heading (`MessageCenterEntry::heading` - a notification's summary, a mail's subject, a chat's sender and conversation) wrapped whole, with *Open*, *Mark read / unread* and *Dismiss* beside it as icon buttons of one size (Ghost, each named by its tooltip; *Open* only where `CanOpen`); source · time · via; then the text on a white page of its own (a display-only text area: selectable, scrolled, *This message has no further text.* when there is none). A notification's own actions are text buttons of one width below it |
| Status bar | `UltraCanvasContainer` (`GetFooter()`) + `UltraCanvasLabel` ×2 | along the bottom: *n messages · m unread* (a passing note in red in its place), then the bus as a green or red dot with *Connected* / *Not connected*, its address in the tooltip. A host adds its own controls at the right end (UltraNotifications its *Quit*) |

A row is one of:

| Topic | Who (first line) | What (second line) | Source |
|---|---|---|---|
| `messaging.message` | the sender (`· group` for a group chat) | the text's first line | the conversation (`<service>:<conversationId>`) |
| `mail.message` | the sender | the subject | the account |
| `system.notification` | the application | summary — body | the application |

The icon is `MessageCenterEntry::icon`: the `icon` of the message's body
(a notification's own, or the one an adapter copied into its mirror) - an
image file, a `file://` URI or an icon-theme name (`FindDesktopIconFile`).
Windows' notification listener gives each notification its application's
logo, the one the Start menu and the taskbar show. A message without one
that names its application (`MessageCenterEntry::appId`: a notification's
`appId`, or the one an adapter copied into its mirror) shows that
application's icon, found by `UltraCanvasDesktopShell::FindApplicationIcon`
(on Windows by its AppUserModelID, as the Start menu does; elsewhere its
desktop entry's). Only a row with neither shows the application's initial on
a disc.

Messages that follow one another from the same sender - the same section,
conversation (or mail account, or application) and sender - stand under one
name: the first, newest row of the run is drawn in full, each row under it
(`IsContinuationRow`) short, with its text only, until another sender's row
comes. A notification that repeats ("You may have new messages" from one
messenger) is one heading with its lines under it.

The list keeps its place when its rows are rebuilt - a row read, one more
arriving, one dismissed - so a click on an unread row far down does not scroll
it back to the top. Delete dismisses the selected row and selects the one that
takes its place. The right-click menu on a row offers *Open*, *Mark read /
unread*, then *Dismiss* (Del) and *Dismiss all from <sender> (<n>)*
(`DismissFromSameSender`), each with its icon; with
`SetKeepRowsDismissedElsewhere`, where a row goes only when the user deletes
it, they read *Delete* and *Delete all from …*.

A chat or mail row an adapter *mirrored* from a notification (its body has
`mirrorOf`) replaces the notification's own row, so a Telegram toast is listed
once, as a chat; dismissing it also closes the toast. A message that
`replaces` another takes its row. A notice sent with `UltraMsgFlag_NoJournal`
is no row at all: it is a passing alert (UltraMail's new-mail notification,
whose messages are rows already as `mail.message`), and the centre lists only
what the journal holds, so every row is one it can find again.

## 2. Quick start

```cpp
#include "Plugins/UltraMessage/UltraCanvasMessageCenter.h"
using namespace UltraCanvas;

auto center = CreateMessageCenter("messages", 0, 0, 0, 0);
window->AddChild(center);
center->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

center->onOpen = [](const MessageCenterEntry& e) {
    // "Open" or a double-click: e.section says Chats / Mail / System,
    // e.message is the journaled UltraMsgMessage — launch UltraMail, focus
    // the messenger, ... The element marks the row read first.
};
center->onUnreadCountChanged = [](int unread) { /* the dock badge */ };

center->Connect();   // the per-user bus; hosts the broker when none runs
```

`Connect()` opens an endpoint (`org.ultraos.messagecenter`), reads the last
`GetHistoryLimit()` rows of the three feed topics from the journal and
subscribes to `messaging.message`, `mail.message`, `system.notification`,
`system.notification.dismissed`, `feed.read` and `feed.dismissed`. It installs
the UltraCanvas UI dispatcher (`UltraMsg_UseUltraCanvasApplication`) when none
is installed yet, so deliveries arrive on the UI thread; a program without an
application (a test) pumps `UltraMsg_ProcessPending` itself. A private bus for
a demo or a test is `DefaultConnectOptions()` with `busPath` and
`journalPath = ":memory:"` set.

## 3. API

| Call | Purpose |
|---|---|
| `Connect(options)`, `Disconnect()`, `IsConnected()`, `GetEndpoint()` | the bus; `DefaultConnectOptions()` is the starting point |
| `Refresh()`, `SetHistoryLimit(n)` | re-read the journal (default 500 rows) |
| `SetSection(s)`, `SetSource(key)`, `SetSourceService(service)`, `SetServiceFilter(service)`, `SetUnreadOnly(b)`, `SetSearchText(t)` | what is shown; the controls call these, a host may too (`SetSourceService` is a messenger's node in the tree) |
| `SetKeepRowsDismissedElsewhere(b)` | on: a row goes only by `Dismiss` (or `RemoveEntry`) here - not with a `system.notification.dismissed` or `feed.dismissed` from elsewhere (a toast closed, cleared from the system's list), nor when `Refresh` no longer finds it. Off by default |
| `GetUnreadCount()`, `GetVisibleCount()`, `GetEntries()`, `GetSelectedEntry()` | state |
| `Ingest(message)`, `RemoveEntry(id)`, `Clear()` | rows without a bus (a host feeding its own, tests) |
| `MarkRead(id, read)`, `Dismiss(id)`, `InvokeAction(id, actionId)`, `Open(id)` | what the buttons do |
| `DismissFromSameSender(id)` | every row from the sender of `id` at once (the right-click menu's last entry) |
| `OpenDefault(entry)`, `CanOpen(entry)` | what *Open* does without an `onOpen` - the notification's first action, else its application in front (`UltraCanvasDesktopShell::OpenApplication`: its window, or started) - for a host whose `onOpen` handles some rows itself; whether *Open* does anything for a row (the button and the menu entry show only then) |
| `DetailText(entry)` | the detail pane's text: the body without the heading it starts with |
| `IsContinuationRow(row)` | whether the shown row continues the run of the row above it (same sender), and is drawn short |
| `onOpen`, `onSelectionChanged`, `onUnreadCountChanged`, `onError` | callbacks |
| `SetStyle(MessageCenterStyle)` | colours, sizes, and `showSources` / `showDetail` / `showSearch` / `showFilters` for a compact embedding; a style set here stops the element following the theme |
| `MessageCenterStyle::FromTheme(theme, base)`, `ApplyTheme(theme)` | the theme's roles over a style's sizes and flags (below) |
| `GetListView()`, `GetSourcesTree()`, `GetSectionControl()`, `GetSearchInput()`, `GetDetailPane()`, `GetStatusLabel()`, `GetDismissButton()`, `GetFooter()` | the parts, for a host that restyles or renames them; the status bar for a host's own controls |
| `BuildEntry(message, out)`, `SectionForTopic(topic)`, `FormatTime(ms, nowMs)` | the translation, static, for tests |

Under the theme policy the element follows the framework theme
(`UltraCanvasTheme.md`) like any other: `MessageCenterStyle::FromTheme` puts
the panel behind the feed and the detail, the well behind the sources, the
soft accent behind the chosen row (with ink on it) and the hover fill, ink
and muted ink, the accent for the unread mark and danger for an urgent one
over the style's sizes and flags, and the element re-colours its feed,
sources and labels from it on every change; the header's and the filter
row's controls follow on their own. A host that sets its own colours calls
`SetStyle` (which stops the following) or `SetFollowTheme(true)` after it
for the roles over its sizes:

```cpp
auto center = CreateMessageCenter("center");
MessageCenterStyle compact = center->GetStyle();
compact.showSources = false;
center->SetStyle(MessageCenterStyle::FromTheme(UltraCanvasTheme::Current(), compact));
center->SetFollowTheme(true);   // the theme's colours over the compact shape, on every change
```

Its own texts - the sections, *Search messages*, *Unread*, *Refresh*, the
detail pane's tooltips and notes, the status bar's counts (plural forms,
`TrN`) and connection - are in the person's
language (`Tr`, the standard set).

What the element posts back, so sources and other feeds stay in step:

| The user | Journal | Bus |
|---|---|---|
| selects or reads a row | `UltraMsg_MarkRead` | `feed.read {messageId}` |
| marks it unread | `UltraMsg_MarkUnread` | — |
| dismisses a row | `UltraMsg_Dismiss` | `feed.dismissed {messageId}`; for a notification (or a mirror of one) also `system.notification.dismissed {notificationId}`, which the adapter turns into `NotificationClosed` |
| presses a notification's button | marks read | `system.notification.action {notificationId, actionId}` |
| opens a row | marks read | `onOpen`, else the notification's first action, else its application in front (a Windows notification read through the listener has no actions: its application is brought forward or started by its AppUserModelID) |

Selecting a row marks it read, as a mail client does; *Mark unread* undoes it.

## 4. Threading and cost

Deliveries run on the UI thread. `Refresh`, `MarkRead`, `Dismiss` and the
posts are short blocking round trips to the local broker (a Unix socket or
named pipe on the same machine); they are called from the UI thread. Every
row is kept in memory; with the default history of 500 rows that is trivial,
and the ListView virtualises what it paints.

## 5. Rules kept

No control is painted by hand: the only direct drawing is the ListView row
delegate, which is the view's licence (`UltraCanvasUIElements.md` § *The two
legitimate exceptions*). Everything around it — segments, chips, the search
field, the tree, the labels, every button — is a catalogue element with its
keyboard, focus and theming behaviour.
