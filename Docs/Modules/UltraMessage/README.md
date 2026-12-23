# UltraMessage — The Message Channel

**Status:** Phase 1 implemented (channel and journal); Phase 2 in progress —
adapter framework, the Linux `freedesktop-notifications` adapter, the
`windows-notification-listener` adapter, the presenters that put
applications' notifications on screen (`freedesktop-presenter`,
`windows-presenter`, `macos-presenter`), the toast host that draws them where nothing else does
(`UltraCanvasNotificationToastHost`, in the ULTRA OS desktop), UltraMail
publishing to the feed and notifying of new mail, and the
`UltraCanvasMessageCenter` element. The rest of Phases 2–4 is in the proposal.
**Version:** 0.6.0
**Author:** UltraCanvas Framework / ULTRA OS
**Last Modified:** 2026-12-23

UltraMessage is the message channel of the ULTRA OS stack: one API through
which applications send structured messages to each other, receive what other
applications publish, and — with Phase 3 — expose commands others may invoke.
Its model is the RISC OS Wimp: a message is posted to everyone or to one
application, a *recorded* post bounces back when nobody acknowledged it, and a
request gets exactly one reply. A per-user **broker** routes everything and
keeps a **journal** of the persistent topics, which is what the ULTRA OS
desktop's message centre will list.

The research and the full design — the platform survey, the wire format, the
adapters that will feed messenger and mail notifications onto the bus, the
security model and the delivery plan — is the proposal,
`Docs/Research/UltraMessageDesignProposal.md`. This document is the reference
for what is built. The registry entry is `Masterfile_modules.md` §13.

**It is not a network protocol** (everything is local to one user session;
mail and messengers come in through UltraNet) and **not a scripting
language** (UltraScript is a separate module, §14, and a client of this one).

---

## 1. What is built

| Piece | Where |
|---|---|
| Public API (`UltraMsg_*`) | `UltraCanvas/include/UltraMessage/UltraMessage.h`, `UltraMessageTypes.h` |
| C++ layer and typed topic helpers | `UltraCanvas/include/UltraMessage/UltraMessageEndpoint.h` |
| UltraCanvas UI-thread bridge (header-only) | `UltraCanvas/include/UltraMessage/UltraMessageUltraCanvas.h` |
| Codec, identifiers, topic matching, default paths | `UltraCanvas/core/UltraMessage/UltraMessageCodec.cpp` |
| Schema registry and the well-known topics | `UltraCanvas/core/UltraMessage/UltraMessageSchemas.cpp` |
| Transport: Unix domain socket / Windows named pipe | `UltraCanvas/core/UltraMessage/UltraMessageTransport.cpp` |
| Broker: sessions, routing, bounce, request/reply, control RPC | `UltraCanvas/core/UltraMessage/UltraMessageBroker.cpp` |
| Journal on UltraDatabase | `UltraCanvas/core/UltraMessage/UltraMessageJournal.cpp` |
| Endpoint client and the API implementation | `UltraCanvas/core/UltraMessage/UltraMessageEndpoint.cpp` |
| Adapter interface (`IAdapter`, `IAdapterHost`) and registry | `UltraCanvas/core/UltraMessage/UltraMessageAdapter.h`, `UltraMessageAdapters.cpp` |
| `freedesktop-notifications` adapter (GDBus) | `UltraCanvas/OS/Linux/UltraMessage/UltraMessageFreedesktopNotifications.cpp` |
| `windows-notification-listener` adapter (C++/WinRT) | `UltraCanvas/OS/MSWindows/UltraMessage/UltraMessageWindowsNotificationListener.cpp` |
| `freedesktop-presenter` adapter (GDBus): applications' notifications on screen | `UltraCanvas/OS/Linux/UltraMessage/UltraMessageFreedesktopPresenter.cpp` |
| `windows-presenter` adapter (toasts under the poster's AppUserModelID, notification-area balloons before Windows 10 1903) | `UltraCanvas/OS/MSWindows/UltraMessage/UltraMessageWindowsPresenter.cpp`, `UltraMessageWindowsToasts.cpp` |
| `macos-presenter` adapter (Notification Center, osascript outside a bundle) | `UltraCanvas/OS/MacOS/UltraMessage/UltraMessageMacOSPresenter.mm` |
| The presenters' shared half: what a notification says, which update shows where, what a click publishes | `Internal::ReadPresentedContent`, `PresentedNotifications`, `PublishPresenterResponse` in `UltraCanvas/core/UltraMessage/UltraMessageAdapter.h` |
| UltraMail → `mail.message`, and its new-mail notification | `Apps/UltraMail/engine/UltraMailFeedPublisher.{h,cpp}`, `Apps/UltraMail/engine/UltraMailNewMail.{h,cpp}` |
| `ultramsg` command line | `Apps/UltraMessageCli/main.cpp` |
| One copy per application: the single-instance hand-off (`<appId>.show`, request / reply, endpoint `<appId>.instance`) that UltraMail, UltraClipboard and the other single-window apps use | `UltraCanvas/include/UltraCanvasSingleInstance.h`, `UltraCanvas/core/AppEntry/UltraCanvasSingleInstance.cpp` (compiled into each app by `ultracanvas_single_instance()`) |
| Scripts of one application controlling another (`app.command.invoke` with the `script.*` verbs, [UltraScript](../UltraScript/README.md#other-applications)), on the same endpoint | `UltraCanvas/include/UltraCanvasScriptBridge.h`, `UltraCanvas/core/AppEntry/UltraCanvasScriptBridge.cpp` |
| `UltraCanvasMessageCenter` element (target `UltraMessageCenter`) | `UltraCanvas/include/Plugins/UltraMessage/UltraCanvasMessageCenter.h`, `UltraCanvas/Plugins/UltraMessage/UltraCanvasMessageCenter.cpp` |
| `UltraCanvasNotificationToast` element and `UltraCanvasNotificationToastHost` (target `UltraMessageCenter`): notifications on screen where nothing else draws them | `UltraCanvas/include/Plugins/UltraMessage/UltraCanvasNotificationToast.h`, `UltraCanvas/Plugins/UltraMessage/UltraCanvasNotificationToast.cpp` |
| Tests (56 cases; the adapter and presenter ones on a private D-Bus session, the presenters' shared half on every platform; 11 more for the message centre and the toasts in-tree) | `Tests/UltraMessage/` |

Library target `UltraMessage` (`libultramessage.a`), built whenever
UltraDatabase is (`ULTRACANVAS_ENABLE_ULTRAMESSAGE`, on by default). It links
UltraDatabase and UltraLocalisation - both UI-free - and nothing of the widget
layer, so tools and tests stay
headless; `Tests/UltraMessage/CMakeLists.txt` also configures on its own
where the UI library cannot be built.

## 2. Ten-line tour

<!-- doc-check: void OpenPaths(const UltraCanvas::JSONValue& request); -->
```cpp
#include <UltraMessage/UltraMessageEndpoint.h>
#include <UltraMessage/UltraMessageUltraCanvas.h>   // only in an UltraCanvas app
using namespace UltraMessage;

UltraMsg_UseUltraCanvasApplication();   // callbacks on the UI thread from now on

auto bus = Endpoint::Connect({.appId = "org.ultraos.ultramail", .displayName = "UltraMail"});
bus->Subscribe("app.open.request", [&](const UltraMsgMessage& m) { OpenPaths(m.body); });

MailMessage mail;                        // typed helper, see §5
mail.account = "me@example.org"; mail.from = {"Ada", "ada@example.org"}; mail.subject = "Hi";
bus->Post("mail.message", MakeMailMessage(mail));   // journaled: the feed shows it

UltraMsgMessage reply;                   // request / reply, 3 s timeout
bus->RequestBlocking("org.ultraos.ultraviewer", "app.command.invoke",
                     UltraCanvas::JSON::Parse(R"({"verb":"export","args":{"format":"pdf"}})"),
                     std::chrono::seconds(3), reply);
```

The first application to connect and find no broker hosts one in-process;
every later one connects to it. When the hosting process exits, the
endpoints still connected reconnect by themselves and one of them hosts the
next broker (a lock file beside the socket decides; no two processes ever
both win) - see *When the broker goes* in §3.1. On ULTRA OS the shell will
host it permanently.

At exit the module stops what the process still has open - its endpoints, and
the broker with its adapters when it hosts one - unless Windows is already
ending the process. In the shared core that clean-up is a DLL's at-exit
handler, which Windows runs at `DLL_PROCESS_DETACH`, after every other thread
has been killed wherever it was: locking, joining or leaving a COM apartment
there can wait for ever, and a host that did kept running with no window
(UltraFiler then held its single-instance lock, so the next start said it was
already running). So the handler does nothing then; the system closes the
pipe and the journal file with the process. A program that wants the broker's
clients told first calls `UltraMsg_Shutdown()` itself before `main` returns.

## 3. The API

Everything is a free function with the `UltraMsg_` prefix; blocking calls
return `UltraMsgResult` (`ok`, `code`, `message`; `explicit operator bool`),
endpoints and subscriptions are opaque `UltraMsgHandle`s.

### 3.1 Endpoint

| Call | Purpose |
|---|---|
| `UltraMsg_Connect(options, &error)` | Join the bus as `options.appId` (reverse DNS). Hosts a broker when none answers and `startBrokerIfAbsent` is set. `busPath` / `journalPath` override the platform defaults. |
| `UltraMsg_Disconnect(endpoint)` | Leave; every subscription of the endpoint ends, including deliveries already queued for the UI thread. |

**When the broker goes.** The broker lives in whichever program connected
first, and goes when that program ends. An endpoint whose connection drops
without `UltraMsg_Disconnect` reconnects by itself (`autoReconnect`, on by
default): first after 200 ms, then at growing intervals up to five seconds.
It hosts the next broker when `startBrokerIfAbsent` allows and nobody else
has, gets a new instance id, and registers its subscriptions again under the
same handles, so their callbacks keep coming; a subscription made with
`replaySinceMs` gets what was journaled since the drop. Requests and control
calls in flight fail with `NotConnected`, and so does what is sent until the
endpoint is back - `UltraMsg_IsConnected` says when. Without this, a program
that outlived the broker's host heard nothing for the rest of its life.
| `UltraMsg_IsConnected`, `UltraMsg_GetEndpointInfo`, `UltraMsg_GetBrokerInfo` | State: instance id, verified process id, whether the broker is in this process, its bus and journal paths. |
| `UltraMsg_ListEndpoints`, `UltraMsg_ResolveApp` | Who is on the bus; the instance ids of one application, first-connected first. |

### 3.2 Sending — the Wimp set

| Call | Semantics |
|---|---|
| `UltraMsg_Post(endpoint, topic, body, options)` | Fire and forget, to `*` or `options.to` (an app id or instance id). |
| `UltraMsg_PostRecorded(…, onBounce)` | The broker expects an acknowledgement from at least one subscriber within `ttlSeconds` (default 5); with none, `onBounce` runs with the original message. |
| `UltraMsg_Request(endpoint, target, topic, body, timeoutMs, outReply)` | Blocking request / reply. Fails with `NoSuchTarget`, `NotHandled` (the target has no subscription for the topic) or `Timeout`; an error reply carries its code and message. Never depends on the UI dispatcher, so it is safe from the UI thread. |
| `UltraMsg_RequestAsync(…, onReply)` | The same, with a callback. |
| `UltraMsg_Reply`, `UltraMsg_ReplyError` | Answer a request received through a subscription. Replies are not validated against the topic's schema. |
| `UltraMsg_Acknowledge` | Explicit acknowledgement for subscriptions created with `manualAck`; otherwise the return of the callback acknowledges. |

`UltraMsgSendOptions` carries `to`, `conversation` (the feed groups by it),
`ttlSeconds`, `flags` (`Persistent`, `Urgent`, `Silent`, `NoJournal`,
`Replace` + `replaces`), and inline `attachments` (≤ 1 MiB each; larger
payloads travel as a file path).

### 3.3 Receiving

`UltraMsg_Subscribe(endpoint, pattern, callback, options)` — patterns are an
exact topic, one wildcard segment (`mail.*`, `*.message`), a trailing `#`
(`app.#`) or `#` alone. Options: `manualAck`, `includeOwn` (also see what
this endpoint posts), `onWorkerThread` (bypass the UI dispatcher),
`replaySinceMs` (journaled history first, oldest to newest, then live).
`UltraMsg_Unsubscribe(subscription)` ends it. Called on the UI thread, no
callback of the subscription runs after it returns, not even for a message
that was already queued for the UI thread; such deliveries are dropped
unacknowledged, as if they had arrived a moment later. An object can
therefore unsubscribe in its destructor and free what its callbacks capture.
A callback already running on another thread at that moment still finishes.
`UltraMsg_Disconnect` ends every subscription of the endpoint the same way.

**Threading.** Callbacks run through the dispatcher installed with
`UltraMsg_SetUIDispatcher`; an UltraCanvas application installs
`PostToUIThread` by calling `UltraMsg_UseUltraCanvasApplication()` once. With
no dispatcher, callbacks wait until `UltraMsg_ProcessPending()` drains them on
the caller's thread — what tools and tests do. A subscription with
`onWorkerThread`, or an endpoint connected with `deliverOnUIThread = false`,
runs its callbacks on the transport thread as frames arrive; such a callback
must not make a blocking call (`UltraMsg_Request`, journal queries) on the same
endpoint, because the thread it would wait on is the one it runs on. `Post`,
`Reply` and `Acknowledge` are fine there.

### 3.4 Journal

Served by the broker, which alone opens the database, so one process holds the
SQLite file at a time:

| Call | Purpose |
|---|---|
| `UltraMsg_Query(endpoint, query, out)` | Filter by topic patterns, conversation, sender app id, `service`, time range, unread, dismissed, `textContains`; newest first, `limit` / `offset`. |
| `UltraMsg_Count`, `UltraMsg_GetMessage` | The same filter as a count; one message by id. |
| `UltraMsg_MarkRead`, `UltraMsg_MarkUnread`, `UltraMsg_Dismiss`, `UltraMsg_Delete` | State changes by id list; dismissing also marks read; deletion is real. |
| `UltraMsg_ListConversations` | Conversation rows with unread and total counts, newest first. |
| `UltraMsg_SetRetention(pattern, days, maxRows)` | Per-pattern retention; the defaults are 90 days and 50 000 rows for everything. Applied when the broker starts and every ten minutes. |
| `UltraMsg_Export(query, path)` | JSON lines, one message per line. |

What is journaled: every `Notice` or `RecordedNotice` whose topic's schema says
*persistent* (`messaging.message`, `mail.message`, `system.notification`) or
whose sender set `UltraMsgFlag_Persistent`, unless it set `NoJournal`. The
broker writes before it fans out, so what a feed shows is always something it
can find again. Text search is a `LIKE` over the extracted text (`text`,
`subject` + `snippet`, `summary` + `body`) in this phase.

Default locations: bus `$XDG_RUNTIME_DIR/ultramessage/bus.sock` (Linux),
`$TMPDIR/ultramessage/bus.sock` (macOS), `\\.\pipe\UltraMessage-<session>`
(Windows); journal `~/.local/share/UltraMessage/journal.db`,
`~/Library/Application Support/UltraMessage/journal.db`,
`%LOCALAPPDATA%\UltraMessage\journal.db` - or under `$XDG_DATA_HOME` when
that is set, on every platform: the framework's machine-local data root
(`UltraCanvasDataFolder.h`). A `ultramessage` folder an earlier version left
on Linux is moved into `UltraMessage` on the first broker start. Socket, lock
file and directories are owner-only.

**The bus folder must be this user's alone.** Whoever holds the folder the
socket lies in decides which broker an application meets there. Without
`$XDG_RUNTIME_DIR` the bus lies at `/tmp/ultramessage-<uid>/ultramessage/`, a
name any account can work out and make first. So on Linux, macOS and the BSDs
a broker hosts, and an endpoint joins, only where

- the bus folder is a real folder (not a link), owned by this user, and
  nobody else may write to it - the broker makes every folder it creates on
  the way owner-only, and tightens one of this user's that is looser; and
- the folder above it is this user's or the system's (root's), and not one
  everyone may write to - unless it has the sticky bit, as `/tmp` does, where
  an entry is its owner's alone to rename.

Otherwise the connect fails with `the bus folder ... is not this user's
alone: ...`, naming which of these it was, and nothing is written there. A program
running as root is let through: it joins a user's bus on purpose (a tool
started with `sudo`). A custom `busPath` follows the same rule.

A Unix socket's address holds a path of 107 bytes on Linux and 103 on macOS
and the BSDs. A bus path longer than that - a long `$XDG_RUNTIME_DIR`, a
sandbox's, a test's private folder - is reached through its folder on Linux
(the folder is opened and the socket named as `/proc/self/fd/<n>/bus.sock` -
`UltraCanvasUnixSocketAddress.h`),
so the bus stays where the path says and broker and endpoints need nothing
set. On macOS and the BSDs such a path is refused, and the error says so
(`bus path too long for a Unix socket: ...`): give a shorter `busPath` or
`TMPDIR` there.

**Why a bus could not be hosted or joined is said in the person's language.**
`UltraMsg_Connect`'s `error.message` is what an application shows - the
single-instance "already running" alert puts it on screen - so the reasons a
person can meet go through `Tr` (UltraLocalisation, the standard set): no
broker listening or reachable, a broker that cannot be started, the bus
folder that is not this user's alone, a bus path too long, a folder that
cannot be made or opened, a broker that does not confirm the connection.
They are worded when they happen, in the language loaded at that moment: a
program that has not loaded one (`ultramsg`, a test) gets the English, which
is also the catalogue key. What only a programmer meets stays English -
an invalid topic or pattern, a missing callback, a call on an endpoint that
is not connected, the journal's and the system calls' own errors.

### 3.5 Schemas and topics

`UltraMsg_RegisterSchema`, `UltraMsg_GetSchema`, `UltraMsg_ListSchemas`,
`UltraMsg_Validate`, `UltraMsg_IsPersistentTopic`, plus
`UltraMsg_TopicMatches`, `UltraMsg_IsValidTopic`, `UltraMsg_IsValidAppId`.
A schema names a topic or pattern, its fields with a type and whether they
are required, and whether the topic is persistent; `Post` refuses a body that
violates it. The well-known topics ship registered; applications add their
own under a vendor prefix (`com.example.myapp.*`). Their names are in
`namespace UltraMsgTopics`.

| Topic | Persistent | Body (see the proposal §5.3 for every field) |
|---|---|---|
| `messaging.message` | yes | `service`, `conversation{id,title,isGroup}`, `sender{id,name}`, `text`, `direction`, `read`, `attachments[]` |
| `mail.message` | yes | `account`, `folder`, `from{name,address}`, `to[]`, `subject`, `snippet`, `read`, `flagged` |
| `system.notification` | yes | `appName`, `category` (freedesktop: `im.received`, `email.arrived`, …), `summary`, `body`, `urgency`, `actions[]`; optional `icon` (the picture: a sender's portrait, the application's logo), `appIcon` (the application's own icon when `icon` shows something else - Windows heads the toasts with it, a balloon falls back to it), `desktopEntry`, and `launch` - the posting application's own note of what the notification is about, handed back to it with a click that reaches it outside the bus (`UltraCanvasNotificationActivation.h`); `displayed` names what already shows it. One an application posts goes on screen (§3.6, *Presenters*; §3.8 where no presenter can) unless it is `Silent` |
| `system.notification.action` / `.dismissed`, `feed.read` / `feed.dismissed` | no | feed ↔ adapter signalling |
| `app.lifecycle.started` / `.stopping` | no | published by the broker for every endpoint |
| `app.open.request` | no | `paths[]` / `urls[]`, `activate` — single-instance hand-off |
| `app.command.list` / `.invoke` / `.echo` | no | the Phase 3 command surface. `.invoke` carries the `script.*` verbs of UltraScript, for a caller with a [permission](#310-permissions); command manifests and the echo do not exist yet |
| `file.changed`, `clipboard.changed` | no | |

### 3.6 Adapters

`UltraMsg_ListAdapters`, `UltraMsg_EnableAdapter`, `UltraMsg_GetAdapterState`.
An adapter is a broker-side plugin (`Internal::IAdapter` in
`core/UltraMessage/UltraMessageAdapter.h`) that bridges a platform channel onto
the bus: it publishes under its own identity
(`org.ultraos.ultramessage.adapter.<name>`, verified) through the host the
broker hands it, and receives back the `system.notification.action` /
`.dismissed` messages the feed posts about notifications it produced. The
broker starts every adapter of its build when it starts, stops them when it
stops, and keeps the on/off switch in the journal (`adapters` table), so
`UltraMsg_EnableAdapter(ep, name, false)` holds across restarts.
`UltraMsgAdapterInfo` lists name, description, platform, the switch and the
`UltraMsgAdapterState`: `status` (`disabled`, `starting`, `running`,
`needs-permission`, `unavailable`, `error`), a `message`, a `remedy` where the
user can do something, and a `mode` the adapter defines.

**`freedesktop-notifications`** (Linux, built where `gio-2.0` is found; the
`UltraMessage` target exports `ULTRAMESSAGE_HAVE_GIO` then). It owns
`org.freedesktop.Notifications` on the session bus and serves `Notify`,
`CloseNotification`, `GetCapabilities` and `GetServerInformation` — mode
`server`: every desktop application's toast becomes a `system.notification`
(`appName`, `appId` from the `desktop-entry` hint, `category`, `summary`,
`body`, `urgency`, `actions[]`, `origin: "freedesktop"`, plus `adapter`,
`nativeId` and `senderPid`); a `replaces_id` becomes a replace of the earlier
message; `CloseNotification` publishes `system.notification.dismissed`; a
`system.notification.action` from the feed raises `ActionInvoked` and
`NotificationClosed` towards the application. Where another server already
owns the name (GNOME Shell, Plasma, dunst) the adapter takes **monitor mode**
(`org.freedesktop.DBus.Monitoring.BecomeMonitor` on a private connection):
the same `Notify` calls are read passively (`origin: "freedesktop-monitor"`,
no `nativeId`), and actions are not available; when the bus refuses
monitoring the state is `needs-permission` with the remedy. Toasts with
category `im.received` are additionally mirrored to `messaging.message`
(service from the desktop entry or app name, conversation and sender from the
summary, text from the body), `email*` ones to `mail.message` (sender from the
summary, subject from the body's first line); each mirror carries `mirrorOf`
with the notification's id. Where a notification server is installed but not
running — dunst, mako and xfce4-notifyd start by D-Bus activation on the first
`Notify` — the adapter asks the bus to start it (`StartServiceByName`) and
then watches in monitor mode, instead of taking the name and leaving every
application's notifications undrawn. A `Notify` carrying the hint
`x-ultramessage-id` comes from the `freedesktop-presenter` and is not
published again. In monitor mode a published notification carries
`displayed` (the desktop's own server drew it); served by the adapter, it
does not. On a session without any notification daemon installed the adapter
*is* the server, and a toast host on the bus draws what it receives (§3.8,
the ULTRA OS desktop); `ultramsg adapters disable freedesktop-notifications`
hands the name back.

**`windows-notification-listener`** (Windows, built where the C++/WinRT
projection headers are found — the MSYS2 `cppwinrt` package, which CI
installs, or the Windows SDK; the `UltraMessage` target then exports
`ULTRAMESSAGE_HAVE_WINRT` and links `runtimeobject`, `ole32` and `oleaut32`).
It reads the Action Center through
`Windows.UI.Notifications.Management.UserNotificationListener`: every toast
becomes a `system.notification` (`appName` and `appId` from the application's
display info and AppUserModelId, the first text line as `summary`, the rest
as `body`, `origin: "windows-listener"`, plus `adapter`, `nativeId` and
`createdMs`). Windows sends a desktop process no change event, so the adapter
polls every two seconds — mode `listener` — publishing what is new and a
`system.notification.dismissed` (`reason: "removed"`) for what left the
Action Center. It is read-only: a toast's buttons cannot be pressed from
outside the application, so a `system.notification.action` from the feed only
clears the toast, as a dismissal does. Access is the user's to grant
(Settings > Privacy & security > Notifications); until then the state is
`needs-permission` with that remedy, re-checked every few seconds so no
restart is needed. Where the listener is unavailable to the process (older
Windows, or a build without package identity) the state is `unavailable`.

**Presenters** are the way out to the screen. A `system.notification` that
an *application* posts (not one an adapter published, which came from the
screen already), without `UltraMsgFlag_Silent`, is handed by the broker to its
presenter adapters (`Internal::IAdapter::Present`, outside the routing lock);
the first that takes it shows it with the platform's own notification service,
so it looks, sounds and obeys do-not-disturb like every other program's. What
the user does with it comes back on the bus naming the notification's id: a
click as `system.notification.action` (`actionId`, `"default"` for the body),
a close by the user as `system.notification.dismissed` (`reason:
"dismissed"`). The other way, a `system.notification.dismissed` or `.action`
posted on the bus for a presented notification withdraws it from the screen,
and a notification sent with `UltraMsgFlag_Replace` updates the one it names.
Posting one is the whole API:

```cpp
UltraMessage::SystemNotification n;
n.appName = "UltraMail"; n.category = "email.arrived";
n.summary = "New mail from Ada Lovelace"; n.body = "The engine notes";
n.actions = {{"default", "Open"}};                    // the click on its body
UltraMsgSendOptions options;
options.flags = UltraMsgFlag_NoJournal;               // an alert only: the feed lists the mail itself
std::string id;
UltraMsg_Post(endpoint, UltraMsgTopics::SystemNotification, UltraMessage::MakeSystemNotification(n), options, &id);
// later: a system.notification.action with notificationId == id is the click
```

- **`freedesktop-presenter`** (Linux, with gio) calls `Notify` on whatever owns
  `org.freedesktop.Notifications` — GNOME Shell, Plasma, XFCE, dunst, mako —
  on a private connection, with the hints `category`, `urgency`,
  `desktop-entry` (from the body's `desktopEntry`), `sender-pid` and
  `x-ultramessage-id`; a body for a server with `body-markup` is escaped.
  `ActionInvoked` and a `NotificationClosed` with reason *dismissed* from that
  server come back as above. It finds out who draws notifications from
  `GetServerInformation` and asks again whenever the name changes hands; mode
  `forward` names the server. Where UltraMessage itself is the server (no
  notification daemon installed — the ULTRA OS case) no notification server
  would draw it: mode `none`, `Present` declines, and a toast host on the bus
  draws it instead (§3.8); the state says so, with the remedy for a session
  without one.
- **`windows-presenter`** (every Windows build) shows a toast under the
  posting application's own AppUserModelID - its `appId`, as
  `org.ultraos.ultramail` - so Windows heads it with that application's name
  and icon, not the broker host's (mode `toast`; Windows 10 1903 and later, in
  a build with C++/WinRT). The ID is registered for the user under
  `HKCU\Software\Classes\AppUserModelId\<appId>` (`DisplayName` = `appName`,
  `IconUri` = the application's icon file: `appIcon`, else `icon`), which Windows accepts from a program with no
  package identity and no Start-menu shortcut; the key stays, like an
  installed application's. The toast carries the icon as its logo, the
  notification's actions as up to three buttons, and is silent for `low`;
  focus assist and the user's per-application switch in Settings are
  respected (an application turned off shows nothing, not a balloon). A click
  is the `"default"` action, a button its action, a dismissal
  `system.notification.dismissed`, while the broker runs; an update
  (`UltraMsgFlag_Replace`) changes the toast in place. Every activation's
  arguments carry the action, the notification's id and its `launch`
  (`UltraCanvas::FormatNotificationArguments`), so once the broker host has
  quit, a click in the Action Center goes to the application's own activator
  (`UltraCanvas::RegisterNotificationActivator`) - Windows starts the
  application when it is not running - which has everything it needs. Each
  AppUserModelID is listed under `HKCU\Software\UltraCanvas\Notifications`
  for the uninstaller, which removes it with its activator. A presenter running
  from the MSIX package writes nothing there, because its registry writes stay
  in the package. It shows the toast under the posting process's own package
  AppUserModelID (`<family>!<Application Id>`, asked of Windows with the
  process the broker saw on the connection). The package manifest declares
  that application's name, icon and activator (*From the MSIX package* in
  `Docs/UltraCanvas/UltraCanvasNotificationActivation.md`). Where toasts are not
  available, or one cannot be shown, it is a notification-area balloon
  (`Shell_NotifyIconW`, `NIF_INFO`, mode `balloon`), which needs no
  registration: Windows heads it with the name of the process hosting the
  broker, so another application's notification carries its `appName` in the
  title, and its picture is the notification's icon file (a PNG or an
  `.ico`), else the application's own `appIcon` - a JPEG portrait shows the
  application's icon, not the broker host's; `critical` shows the warning
  icon. A balloon's click is the `"default"` action; the tray icon the
  click needs exists from the first balloon until it is clicked or ten minutes
  have passed. The `windows-notification-listener` skips what the presenter
  put up (`Internal::NotePresented` / `WasPresented`).
- **`macos-presenter`** (every macOS build) hands the notification to
  Notification Center through the UserNotifications framework: a banner that
  stays in the Notification Center list, the notification's other actions as
  buttons (up to three), `critical` time-sensitive and `low` passive and
  silent (macOS 12+), an icon that names a PNG, JPEG or GIF file as its
  picture, and the notifications of one application grouped. macOS names the
  notification after the application bundle hosting the broker and asks the
  user once to allow it (mode `notification-center`); another application's
  notification names that one in its subtitle. A click is the `"default"`
  action where the notification has one, a button its action, a dismissal
  `reason: "dismissed"`; each notification carries its bus id, so a click on
  one shown before the broker last started is still answered. Where the user
  did not allow notifications the state is `needs-permission`, with the place
  in System Settings. UserNotifications works only in an application bundle:
  where the broker runs in a process that is none (an executable started from
  the build tree, `ultramsgd`, a test) or macOS refuses the bundle, it shows
  them through `osascript`'s `display notification` (mode `script`): under
  Script Editor's name, without buttons, and a click opens nothing. The texts
  travel as script arguments, never inside the script.

**`displayed`.** The broker hands an application's notification to the
presenters *before* it journals and delivers it, and writes the name of the
presenter that took it into the body's `displayed`; an application's own
`displayed` is removed first (one that draws its own toast posts `Silent`).
The notification adapters write it on what they read from a service that drew
it (`freedesktop-notifications` in monitor mode, `windows-notification-listener`).
Every copy of a notification therefore says whether it is on screen, which is
what a toast host keys on.

**Category guessing.** Windows carries no category hint and most Linux
applications set none, so both adapters guess it from the application's
identity (`Internal::GuessAppKind` in `core/UltraMessage/UltraMessageAdapters.cpp`:
Telegram, Signal, WhatsApp, Discord, Slack, Teams … → `im.received`;
Thunderbird, Outlook, Windows Mail, Evolution, UltraMail … → `email.arrived`).
The chat and mail mirrors (`Internal::PublishMirror`) are shared by every
notification adapter. The list is a heuristic and easy to extend.

**UltraMail** publishes new mail itself (`UltraMail::FeedPublisher`,
`Apps/UltraMail/engine/`): the sync workers pass every stored envelope to it,
and it posts a `mail.message` (endpoint `org.ultraos.ultramail`) for the ones
that are news — unread, not deleted or draft, dated within the last 7 days —
at most 100 per account per ten minutes so an initial sync never floods the
feed. When an inbox sync ends it also puts one notification on screen
(`FeedPublisher::Notify`): a `system.notification` (category `email.arrived`,
action `default` = *Open*, `desktopEntry` `UltraMail`, `NoJournal`) naming the
sender and subject, or counting the messages, for the unread mail the sync
stored above the inbox's highest UID before it (`UltraMail::NewMailTracker`; an
account's first download and a cache reset announce nothing). The click comes
back as the action and opens the mail. Built with the engine wherever
`UltraMessage` is (`ULTRAMAIL_HAVE_ULTRAMESSAGE`); without it the publisher
compiles to a no-op.

### 3.7 The message centre element

`UltraCanvasMessageCenter` (`include/Plugins/UltraMessage/UltraCanvasMessageCenter.h`,
target `UltraMessageCenter`, [its doc](../../UltraCanvas/UltraCanvasMessageCenter.md))
is the feed's first UI consumer (proposal §11): one composite element with the
sections *All / Chats / Mail / System*, service and unread filter chips, search,
a tree of sources (conversations, mail accounts, applications), the rows, and
a detail pane whose buttons mark read, dismiss, open, and invoke a
notification's own actions. It queries the journal on `Connect()`, subscribes
to the three feed topics plus `system.notification.dismissed`, `feed.read` and
`feed.dismissed`, and posts `feed.read`, `feed.dismissed`,
`system.notification.dismissed` and `system.notification.action` back. A
mirrored chat or mail row stands in for the notification it came from, and a
notice sent with `NoJournal` (a passing alert such as UltraMail's new-mail
notification) is no row: the feed lists what the journal holds. The
DemoApp's *Ultra Message* page (under *ULTRA OS modules*) hosts it on a private bus with seeded traffic.

### 3.8 Toasts where nothing else draws notifications

`UltraCanvasNotificationToastHost` (`include/Plugins/UltraMessage/UltraCanvasNotificationToast.h`,
target `UltraMessageCenter`, [its doc](../../UltraCanvas/UltraCanvasNotificationToast.md))
is the screen of last resort, for where UltraMessage itself serves
`org.freedesktop.Notifications`. A client of the bus (app id
`org.ultraos.notifications`), it draws each live `system.notification` that is
not `Silent` and carries no `displayed` as an `UltraCanvasNotificationToast` in
a `WindowType::Notification` window (above everything, never focused),
stacked in a screen corner clear of the desktop's bars; a click or an action
button posts `system.notification.action`, the close button
`system.notification.dismissed`, which the freedesktop adapter turns into
`ActionInvoked` / `NotificationClosed` for the native application. A toast
leaves after 8 s (5 s for low urgency, never for critical, not while the
pointer rests on it) or when the notification is dismissed or acted on
anywhere on the bus; a replacement updates it. The ULTRA OS desktop hosts one
(`Apps/UltraDesktop`, top right beside its right bar). On a desktop with its
own notification server every notification carries `displayed` and the host
draws nothing.

### 3.9 Posting a notification from an application

What an application gives a `system.notification` it wants on screen, and the
one call that makes its clicks reach it however the notification was shown:

<!-- doc-check: void Open(const std::string& launch); UltraMsgHandle endpoint; std::string iconPngPath; std::string exportedPath; -->
```cpp
// Once, at the start (UltraCanvasNotificationActivation.h): on Windows, a click
// on the toast after the broker host quit - or with the application closed,
// which Windows then starts - comes here, on the UI thread. Elsewhere a no-op.
UltraCanvas::RegisterNotificationActivator("org.example.myapp",
    [](const UltraCanvas::NotificationActivation& click) { Open(click.launch); });

// Each notification.
UltraMessage::SystemNotification n;
n.appId   = "org.example.myapp";   // the AppUserModelID its Windows toast shows under
n.appName = "MyApp";               // what Windows heads the toast with
n.icon    = iconPngPath;           // its picture (a sender's portrait, or the logo)
n.appIcon = iconPngPath;           // the application's own icon, when the picture is something else
n.summary = "Export finished";
n.actions = {{"default", "Open"}};
n.launch  = UltraCanvas::EncodeNotificationQuery({{"file", exportedPath}});   // what the click opens
UltraMsg_Post(endpoint, UltraMsgTopics::SystemNotification, UltraMessage::MakeSystemNotification(n));
```

While the broker runs, the click also comes back over the bus as
`system.notification.action`; an application that acts on both opens the
thing once. `scripts/check_notification_activators.py` (CI) reports an
application under `Apps/` that posts a notification without registering an
activator; sample traffic posted `Silent` says so with
`// notification-activator-exempt: <why>`.

### 3.10 Permissions

Whether one application may control another is the user's to say, once, and
kept in the journal. The application that is to be controlled asks its user
and says what the answer was; the broker says who is asking - the caller's
application and the program file the operating system reports for it - so
neither can speak for itself.

```cpp
#include "UltraMessage/UltraMessage.h"

// In the application that is asked to do something, about the sender.
bool MayControl(UltraMsgHandle endpoint, const UltraMsgMessage& request, bool userSaysYes) {
    const std::string& caller = request.envelope.from.instanceId;
    bool allowed = false;
    UltraMsgPermission who;                                     // whom to ask about: name, program file
    UltraMsg_CheckPermission(endpoint, caller, allowed, who);
    if (allowed) return true;
    return userSaysYes && UltraMsg_GrantPermission(endpoint, caller);
}
```

- A permission is for the target that granted it, one caller and that
  caller's program file: another program that calls itself the same is asked
  about anew. An application is known by its id without the `.instance` of
  the single-instance endpoint.
- `UltraMsg_ListPermissions` and `UltraMsg_RevokePermission(endpoint, caller,
  target)` show and take back; `ultramsg permissions` does both.
- Without a journal nothing is kept: `CheckPermission` says no, and
  `GrantPermission` fails.
- The broker does not stop anything: the target checks before it acts, as
  `UltraCanvasScriptBridge` does. All of it is between programs of one user,
  who could do each other harm in other ways; it keeps a person informed
  and mistakes out, not malware.

## 4. The C++ layer

`UltraMessage::Endpoint` (`Connect`, `Subscribe`, `Post`, `PostRecorded`,
`Request` returning a `std::future` completed on the transport thread,
`RequestBlocking`, `Reply`, `ReplyError`, `Acknowledge`, `Query`, `MarkRead`,
`Dismiss`) disconnects in its destructor; `UltraMessage::Subscription`
unsubscribes in its.

## 5. Typed helpers

`MessagingMessage`, `MailMessage` and `SystemNotification` with
`MakeMessagingMessage` / `ParseMessagingMessage` and their siblings build and
read the well-known bodies; `ConversationKey(m)` is the `<service>:<id>` the
feed groups by. A messenger adapter or UltraMail fills the struct and posts
the JSON; the message centre parses it back.

## 6. `ultramsg`

```
ultramsg post <topic> [json-body] [--to <app>] [--conversation <id>] [--persistent]
ultramsg tail [pattern] [--json]        follow the bus
ultramsg query [--topic <pattern>] [--unread] [--text <s>] [--service <s>] [--limit <n>] [--json]
ultramsg conversations | endpoints | info
ultramsg adapters [enable <name> | disable <name>]     the broker's adapters, their state, the switch
ultramsg permissions [revoke <caller> <target>]        which application may control which
ultramsg mark-read <id>... | dismiss <id>... | delete <id>...
ultramsg export <path> [--topic <pattern>]
```

`--bus`, `--journal`, `--app` and `--no-broker` (fail rather than host a
broker) apply everywhere, after the command. `ultramsg post
system.notification '{"appName":"Test","summary":"Hello"}'` puts a
notification on screen through the presenter. `ultramsg tail` in one shell and `ultramsg post` in
another is the quickest two-process check of an installation.

## 7. Wire format and delivery guarantees

Frames are a 4-byte little-endian length and one UTF-8 JSON object with a
`t` field: `hello` / `welcome`, `ctl` / `ctlr` (control RPC: subscriptions,
directory, journal), `msg`, `deliver`, `ack`, `bounce`, `overflow`, `ping` /
`pong`, `bye`. The message envelope is the proposal's §5.2. The broker fills
`from` from the session that sent a message (an app cannot claim another's
identity) and marks it *verified* when the operating system's peer credentials
match the connecting process (Linux `SO_PEERCRED`, macOS `LOCAL_PEERPID`,
Windows `GetNamedPipeClientProcessId`).

- Per sender, messages arrive in send order.
- A notice is delivered at most once per subscription; a receiver whose
  outbound queue is full (4096 frames) loses messages and is told so with an
  `overflow` frame.
- A recorded notice is acknowledged by at least one receiver or bounced to
  its sender when the ttl passes; with no matching subscriber it bounces at
  once.
- A request gets exactly one reply or error — including when its target
  disconnects first.
- Persistent topics are journaled before fan-out.
- Nothing is queued across a reconnection: a notice posted while the
  receiver was off the bus is not delivered to it (a persistent one is in the
  journal, and a subscription with `replaySinceMs` gets it on its return).

## 8. Building and testing

```
cmake -B build                       # UltraMessage builds with UltraDatabase
cmake -B build -DULTRACANVAS_BUILD_ULTRAMESSAGE_TESTS=ON && cmake --build build --target UltraMessageTests
ctest --test-dir build -R UltraMessage

cmake -S Tests/UltraMessage -B build-um && cmake --build build-um && build-um/UltraMessageTests   # standalone
```

The suite hosts an in-process broker on a private bus path (`/tmp/ultramsg-test-<pid>/bus.sock`,
a per-process pipe name on Windows) and drives it over the real transport with
several endpoints; the journal is in memory. On Linux `test_main.cpp` also
starts a private `dbus-daemon --session` (its address goes to
`DBUS_SESSION_BUS_ADDRESS` for the test process only) so the adapter tests
drive the freedesktop adapter over real D-Bus — a client sending `Notify`, a
rival owning the name to force monitor mode — without touching the user's
bus; without `dbus-daemon` those tests skip. CI enables the suite on every
platform and runs it on Linux. The standalone tree takes UltraDatabase's
source list from `cmake/UltraDatabaseSources.cmake`, the same list the
in-tree build uses.

## 9. Not in this phase

- **Event-loop integration on Linux** through `AddFdWatch`: a reader thread
  serves every endpoint on every platform for now.
- **Reconnection** after the process hosting the broker exits: endpoints
  report `NotConnected`; the application reconnects. The ULTRA OS shell will
  host the broker permanently, which removes the case there.
- **FTS5** for text search.
- **The spool** for attachments over 1 MiB (a file path is passed instead).
- **The other Phase 2 adapters** (Apple Mail, Telegram); the adapter
  framework, `freedesktop-notifications`, `windows-notification-listener`,
  the Linux, Windows and macOS presenters, UltraMail
  publishing and notifying, the toast host and the `UltraCanvasMessageCenter`
  element are built (§3.6–§3.8).
- **Icon-theme names** in a notification's icon: the toast host draws an icon
  only when the notification names a file.
- **Commands** (Phase 3: `RegisterCommand` / `ListCommands` / `Invoke`,
  manifests) — the `app.command.*` topics are reserved for them; permissions and the `script.*` verbs of UltraScript are there.
