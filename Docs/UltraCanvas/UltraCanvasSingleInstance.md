# UltraCanvasSingleInstance

Lets an application run **one copy per user**. A second start does not open
another window: it asks the copy already running to come forward, handing it
whatever this start was asked for, and quits.

```cpp
#include "UltraCanvasSingleInstance.h"

int main() {
    UltraCanvasSingleInstance instance("org.ultraos.deviceexplorer", "DeviceExplorer");
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return 0;   // the running copy came forward

    UltraCanvasApplication app;
    if (!app.Initialize("DeviceExplorer")) return 1;
    if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
        return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "DeviceExplorer");

    // ... create and show the main window ...
    instance.ListenRaise();   // a later start brings the main window forward
    app.Run();
    instance.Close();         // before the windows go
    return 0;
}
```

An application that opens files hands the second start's files to the running
copy instead of only raising it:

```cpp
int OpenFilesMain(const std::vector<std::string>& pathsFromCommandLine,
                  const std::function<void(const std::vector<std::string>&)>& openInRunningCopy) {
    UltraCanvasSingleInstance instance("org.ultraos.ultrapaint", "UltraPaint");
    const auto start = instance.Claim(UltraCanvasSingleInstance::MakeOpenRequest(pathsFromCommandLine));
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return 0;   // the running copy opens them
    // ... Initialize, open pathsFromCommandLine, show ...
    instance.ListenOpen(openInRunningCopy);   // opens a later start's files, raises what shows them
    // ... app.Run(); instance.Close(); ...
    return 0;
}
```

And in the application's `CMakeLists.txt`, after its `add_executable`:

```cmake
ultracanvas_single_instance(DeviceExplorer)
```

## How it decides

**Who runs** is decided by an operating-system lock
([UltraCanvasInstanceLock](UltraCanvasInstanceLock.md)) on
`<settings folder>/instances/<appId>.lock` — or in the folder `Claim()` is
given, as UltraMail does with its data folder. The system drops the lock when
the process ends, however it ends, so two starts at the same moment can never
both stay, and a crash never blocks the next start.

**Coming forward** travels over UltraMessage, the per-user message bus: a
request on the topic `<appId>.show` to the running copy's endpoint
`<appId>.instance`, which answers before it acts. The first copy hosts the bus
when nothing else does. A copy started a moment earlier may not listen yet, so
a later start keeps asking for up to fifteen seconds. Between the tries it takes
the lock again: a copy whose window has closed but whose process is still
ending answers nothing, and once it has gone the lock is free and the new
start simply runs (`First`) instead of saying it is already running. On
Windows a copy that never finishes ending is ended by the exit watchdog ten
seconds after its main loop (see
[UltraCanvasWindowsDiagnostics](UltraCanvasWindowsDiagnostics.md)), inside
those fifteen.

The bus is hosted by whichever program connected first - the desktop, a
copy preloaded with it, any UltraMessage client - and goes when that program
ends. A listening copy therefore **watches its connection**: once a second
it checks it, and when the bus has gone it joins again, hosting the new one
when nobody else does. Without that, a copy that outlived the bus's host
answered nothing for the rest of its life, and every later start ended in
"already running".

The request also carries **the monitor the start was made on**, where that is
known (`UltraCanvasLaunchScreen.h`). While the handler runs, a hidden window it
shows opens there, and with `LaunchScreen::moveOpenWindow` - a desktop's click
- an open window it raises moves there. The application does nothing for it.

The running copy **answers from the bus thread at once** and only then queues
the request for its UI thread. A window that is busy - a native dialog that
holds the event loop, a long load - therefore never makes the other start wait
and give up; that start quits at once, and the request is carried out when the
window is free. For the same reason an application calls `Listen` /
`ListenOpen` **before** anything at start-up that can block, such as opening the
command line's files (a file that cannot be read shows a native error
dialog): a start made meanwhile is answered, and its request runs once the
event loop does. A handler may therefore refer to windows that are still
being built when `Listen` is called.

| `Claim()` answers | Meaning |
|---|---|
| `First` | This process holds the lock: carry on. Also the answer when the lock cannot be taken for any other reason (an unwritable folder, a platform without locks) — better two copies than none. |
| `HandedOff` | Another copy runs and took the request: quit. |
| `First` after a take-over | With `TakeOverOlderCopies`: the running copy was an older build and gave way (or was ended); `TookOver()` is true. |
| `AlreadyRunning` | Another copy held the lock for the whole fifteen seconds without answering (busy, or a build without UltraMessage): say so with `RunAlreadyRunningAlert`, then quit. |

## Files from the system: Finder and the Dock

On macOS a file double-clicked in Finder, opened with *Open With* or dropped on
the application's icon in the Dock starts nothing and is on no command line: the
running application gets an event, and one that was not running gets it right
after its start. Such files arrive in the same handler as a later start's -
`ListenOpen`'s paths, `Listen`'s request - so an application does nothing for
them. Files that come before it listens wait, and `Close()` ends it. An
application with a handler of its own
(`UltraCanvasApplicationBase::SetOpenFilesHandler`) keeps getting them itself;
one that does not use this class needs that handler. The same goes for the files
another app opens with a phone's application.

macOS offers an application only the kinds of file its bundle names: the
`CFBundleDocumentTypes` in `package-macos.sh`, which a new application that opens
files adds to. `LSHandlerRank` is `Owner` for a program's own files, `Alternate`
for files it opens beside others, and `None` for what it takes only when it is
dropped on the icon.

## A newer build takes over

An application that runs for a long time in the background - started with the
desktop, closed only to the tray, as UltraNotifications - would otherwise keep
the old build running after an update: starting the new one brought the old
window forward, and the update showed only after the old copy was quit by
hand. Such an application opts in before `Claim()`:

```cpp
int TakeOverMain(const std::string& version) {
    UltraCanvasSingleInstance instance("org.ultraos.ultranotifications", "UltraNotifications");
    instance.TakeOverOlderCopies(version, true);   // the application's own version, from its changelog
    const auto start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return 0;   // the same or a newer copy runs
    // First: nothing ran, or an older copy gave way (instance.TookOver())
    return 0;
}
```

The start first asks the running copy on `<appId>.yield`, with its version.
A copy that also opted in compares (`CompareVersions`): when the start is
newer it answers *yes*, refuses any further `show` request, and quits on its
UI thread - `UltraCanvasApplicationBase::RequestExit()`, or what
`SetOnYield` gave. The start then waits for the lock, as for a copy still
ending, and runs. A running copy of the same or a newer version answers *no*
and is brought forward as before.

A copy built before there was a take-over has no `<appId>.yield`
subscription, and the bus says so (`NotHandled`). With
`endCopiesThatCannotYield` the start ends it
(`UltraCanvasDesktopShell::KillProcess`, Linux and Windows) - it is the
endpoint on the bus longest, and is ended only when it still cannot be asked
on the next try, so a copy that has only just joined is never taken for one.
When another copy did answer, the one that cannot is a start still waiting
and nothing is ended. Without the flag, or where the copy cannot be ended,
such a copy is brought forward as before. Ending loses whatever the copy has
not saved, so the flag is for an application that holds nothing of its own.

## API

| Call | Meaning |
|---|---|
| `UltraCanvasSingleInstance(appId, displayName)` | `appId` is reverse-DNS (`"org.ultraos.deviceexplorer"`); the lock file and the bus topic are named after it. `displayName` is what the alert says. |
| `Claim(request = {}, lockDirectory = "")` | Takes the lock; when another copy holds it, offers it `request` (a JSON object). Call **after** the command line is read — a mode that prints and exits (`--help`, `--list`) must not claim — and **before** `Initialize`, so a second start costs no window system. |
| `Listen(handler)` | A later start's request arrives in `handler(const JSONValue&)` on the UI thread. UltraClipboard reads `search` and `editId` from it. Files the system hands over itself come as a request too (`MakeOpenRequest`; see *Files from the system*). |
| `ListenRaise()` | `Listen` with `BringToFront()` as the handler — what a single-window application needs. |
| `ListenOpen(openPaths)` | For an application that opens files: a later start's files arrive in `openPaths(const std::vector<std::string>&)` — absolute, UTF-8 — and the application opens them the way it opens a file while running (a new window, a tab, an import), then raises what shows them. A later start without files gets `BringToFront()`. |
| `MakeOpenRequest(paths)` | The `Claim()` request carrying this start's files, `{"paths": [...]}`. Each path is made absolute against this process's working folder — the running copy was started somewhere else — and an argument containing `://` (a URL) passes through unchanged. |
| `RequestPaths(request)` | The paths of such a request, for an application that uses `Listen` with a handler of its own. |
| `TakeOverOlderCopies(version, endCopiesThatCannotYield = false)` | Before `Claim()`: this build is `version`, and a running copy of an older one gives way to it (see *A newer build takes over*). Also makes this copy give way to a newer start once it listens. |
| `SetOnYield(onYield)` | What this copy does on its UI thread when a newer start takes over; by default `RequestExit()`. It must end the process: the newer start waits fifteen seconds for the lock. |
| `TookOver()` | True when `Claim()` answered `First` because an older copy gave way or was ended. |
| `CompareVersions(a, b)` | Negative when `a` is older than `b`, 0 when the same, positive when newer - part by part as numbers (`"0.1.10"` after `"0.1.9"`; a missing part is 0, letters after a part's digits are ignored). |
| `SetScriptable(scriptable)` | Before `Listen()`: whether UltraScripts of other applications may control this one, once its user has allowed it (see *Scripts*); on by default. |
| `Close()` | Stops listening. The lock stays until the object goes, so no second copy slips in while this one shuts down. |
| `BringToFront()` | Restores and raises the first window that is not a dialog, or the open dialog, which keeps what is typed in it. A window on another virtual desktop (workspace) is brought to the one in view, where the start that asked for it was made - with its window, when a dialog is what comes forward (`UltraCanvasWindowBase::MoveToCurrentDesktop`, which `RaiseAndFocus` calls; X11 - elsewhere the system decides whether the window comes over or the desktop changes). |
| `RunAlreadyRunningAlert(app, displayName)` | *"<displayName> is already running."*, then runs the event loop until it is dismissed. Returns `EXIT_SUCCESS`. When this process's `Claim()` answered `AlreadyRunning`, the alert also says why the running copy's window did not come by itself: the bus's own reason when the bus could not be joined ("It could not be asked to come forward: ..." - a bus folder that is not this user's alone, a path too long for a socket), or "It did not answer when asked to come forward." when the copy is on the bus and silent. All of it in the application's language (`Tr`, the standard set): `Claim()` loads the language before it asks the bus, since the bus words its reason when it refuses. |
| `HandOffMessage(displayName, note)` | The one line a start says on the terminal about the copy already running, without the line end, in the person's language: `HandOffNote::Running` ("... is already running."), `BroughtForward` ("...: brought it forward.", the default), `RequestTaken` ("...: handed the request to it.") or `OpeningHere` ("... but did not answer: opening a window here."). For the applications that are started from a terminal or by the desktop with `--background`; it loads the language itself when the start has no application yet. |

## Scripts

While it listens, an application can be controlled by the scripts of others,
and its own scripts can control others:

```js
const viewer = application("UltraViewer");
viewer.open("/home/me/photo.jpg");
viewer.window().choose("View", "Zoom In");
```

`UltraCanvasScriptBridge` (`UltraCanvasScriptBridge.h`) does that on the same
endpoint; `Listen()` starts it, `Close()` ends it. The application asks its
user once for each application that wants to control it. Its windows, buttons
and menus are what a script finds; for `ListenOpen` applications also
`open(path)`. What else an application offers it says with
`UltraScriptApplications::SetVisitor` - see
[UltraScript](../Modules/UltraScript/README.md#other-applications).

An application whose windows show secrets keeps scripts out with
`SetScriptable(false)`: UltraPassword and UltraAuthenticator do.

## Why it is compiled into the application

The hand-off needs UltraMessage, a separate module the core library does not
link. `ultracanvas_single_instance(<target>)`
(`cmake/UltraCanvasSingleInstance.cmake`) therefore compiles
`core/AppEntry/UltraCanvasSingleInstance.cpp`, and `UltraCanvasScriptBridge.cpp`
with it, into the executable and links UltraMessage where the build has it. Without UltraMessage the lock still stops
a second copy, and `Claim()` answers `AlreadyRunning` rather than `HandedOff`.

## Who uses it

UltraMail (lock in its data folder: one copy per mailbox), UltraClipboard
(hands over the search and the entry to edit), DeviceExplorer, UOS-Settings,
UltraNetMonitor, UltraPassword, UltraAuthenticator, UltraCleaner,
EmailCleaner, UltraClaude, the UltraAI dashboard, UltraSocial, UltraFIBU and
UltraWin Manager raise their window. UltraNotifications, started with the
desktop and kept in the background, also lets a newer build take over
(`TakeOverOlderCopies`). The document applications - Texter,
UltraFiler, UltraViewer, UltraPaint, ArtCreator, UltraVideo and AnchorPoint -
use `ListenOpen`: a file opened from the file manager while one of them runs
opens in the running copy. Command-line tools (`ultramsg`, `anchorpoint-cli`,
`ultrafibu`) do not use it: scripts run several of them at once, and a helper
process an application starts itself (UltraFiler's elevated helper) must
never claim.
