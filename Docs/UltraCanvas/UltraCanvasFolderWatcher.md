# UltraCanvasFolderWatcher

Watches **one directory** and reports when its content changes — an entry
created, deleted, renamed, or written to, by this process or any other. Not
recursive: it answers *"did the folder I am showing change"*, which is what a
file display needs.

```cpp
#include "UltraCanvasFolderWatcher.h"

UltraCanvasFolderWatcher watcher;
if (!watcher.Watch(folder,
                   [this]() { dirty.store(true); },
                   [this]() { watchLost.store(true); })) {
    // No backend on this platform — fall back to polling.
}
```

## The callback runs on the watcher's thread

It must do nothing but hand the news over — set an atomic, post an event — and
return. Anything else races the UI.

One user action can produce **several** callbacks: saving a file is typically a
create, one or more writes, and a rename. Coalesce on the receiving side; the
watcher deliberately does not debounce for you, because how long to wait is the
caller's decision, not the filesystem's.

## API

| Call | Meaning |
|---|---|
| `Watch(path, onChanged, onFailed = nullptr)` | Watch `path`, replacing whatever was watched before. **False** when this build has no native backend, when `path` is empty or has no callback, or when the folder cannot be watched (gone, no permission, out of watch descriptors). |
| `Stop()` | Stop watching. Joins the backend thread, so **no callback runs after it returns** — which is what makes it safe for the callback to capture the caller. Safe to call twice, and safe if `Watch()` failed. |
| `IsWatching()` / `WatchedPath()` | What is being watched, if anything. |
| `NativeBackendAvailable()` | *static.* Whether this build has a backend at all. False means every `Watch()` will fail, so a caller can skip trying. |
| `UltraCanvasFolderWatchHold hold(folders)` | Keeps every watch in the process off `folders` and everything below them for as long as `hold` lives — see [*Letting go of a folder about to change*](#letting-go-of-a-folder-about-to-change). `hold.Released()` says how many running watches it released. |

The destructor calls `Stop()`.

## Letting go of a folder about to change

On Windows a watch holds its folder open (with delete sharing, so the folder
itself can still be deleted), and Windows will not let a folder go while
anything holds it. On FAT and exFAT, the file systems of most USB sticks and
external drives, a deleted folder stays listed as *delete pending* until the
last handle closes. On every Windows file system, a folder **above** a held one
cannot be renamed or moved, not even to the Recycle Bin. A second file display
showing a subfolder of the folder being deleted was enough to cause this.

So whatever deletes, renames or moves a folder holds watches off it until it is
done:

```cpp
#include "UltraCanvasFolderWatcher.h"

{
    UltraCanvasFolderWatchHold hold({folder});   // folder: UTF-8
    // ... delete, rename or move `folder` ...
}   // watches may start there again
```

Taking the hold releases every running watch on those folders or below them.
Each one stops as if it had died: its `onFailed` runs, at once and on the
hold's thread, and its `WatchedPath()` stays, so its owner polls that path
instead, as it does for a pulled USB stick. While the hold lives, `Watch()` on
a path there answers false, so a display refreshing in the meantime polls
rather than watching again. Holds may overlap, and each lifts only its own
folders. Paths are compared by their names, without regard to case on Windows
(`Lei2` is not below `Lei`). A hold is safe from any thread.

`UltraCanvasFilerWidget` takes one for a delete (permanent or to the trash) and
for a move, for as long as the queue runs, and for a folder rename.

## A watch that dies on its own

`Watch()` succeeding is not a promise that the watch lasts. The volume the
folder is on is unmounted, the share drops, the folder is deleted, the handle is
invalidated — and the watch is simply over. Nothing arrives after that, which is
indistinguishable from a folder nobody is touching: a file display then stops
noticing changes and looks frozen until the user navigates away. That was a real
bug — pulling a USB stick while one of its folders was open left the view
showing a listing that no longer existed.

`onFailed` is how the caller hears about it. It fires **at most once**, from the
watcher's thread, under the same rules as `onChanged` — hand the news over and
return. It never fires because of `Stop()` or the destructor, so a caller does
not have to tell "it broke" apart from "I ended it", and it is safe for it to
capture the caller.

The answer to it is the same as the answer to `Watch()` returning false: start
polling the folder. Keep polling it even when it is gone — a missing folder
fingerprints to a stable value, so the same comparison notices the volume being
plugged back in. `UltraCanvasFilerWidget::HandleLostNativeWatch()` is the worked
example.

On Linux the watch is retired by the kernel with `IN_IGNORED` (and `IN_UNMOUNT`
before it when the filesystem goes away); both arrive whether or not they were
asked for. `IN_Q_OVERFLOW` is deliberately *not* a failure: events were lost,
but the watch is alive and a rescan covers it.

## A drive being removed

A watch on Windows is also a handle on the **drive**, and an open handle vetoes
"Safely remove" - Windows' own, Explorer's, UltraFiler's - so a file display
left on a USB stick used to keep it from being removed. The Windows backend
therefore registers its handle for the drive's removal events
(`CM_Register_Notification`): asked whether the drive may go, it closes the
handle and lets the removal proceed; if the removal is then refused it opens
the folder again and reports one change, since what happened meanwhile went
unseen; if the drive goes, the watch is over and `onFailed` runs, as for a
stick pulled out. Every UltraCanvas program gets this from the watcher
without doing anything.

FSEvents (macOS) keeps nothing open in the process and inotify (Linux) does
not hold a mount, so neither ever stands in the way of a removal.

## Backends

| Platform | Backend |
|---|---|
| Linux, BSD | `inotify` — one watch on the directory, a thread waiting on the queue and a self-pipe so `Stop()` wakes it immediately |
| Windows | `ReadDirectoryChangesW` — overlapped, on a directory handle opened with `FILE_SHARE_DELETE`, so the watched folder itself can be renamed or deleted; for what the handle still blocks, see [*Letting go of a folder about to change*](#letting-go-of-a-folder-about-to-change); the handle lets go of a drive being removed ([*A drive being removed*](#a-drive-being-removed)) |
| macOS | FSEvents — a stream on the folder, delivered on a private serial dispatch queue; events for subfolders are dropped, so it answers for this folder only like the others |
| Android, WebAssembly | none yet — `Watch()` returns false and the caller polls |

Every backend is already listening when `Watch()` returns — inotify adds its
watch, Windows issues its first read and FSEvents registers its stream before
it returns — so a change made right after is reported. That is what lets a
caller start the watch first and list the folder second without a gap between
the two.

On macOS the watch ends when FSEvents reports `RootChanged` (the folder was
deleted, moved away or replaced) or `Unmount` for the volume it is on. Events
FSEvents could not keep apart — `MustScanSubDirs`, or dropped by the kernel or
the user-space daemon — count as a change, never as a failure: the stream is
alive and a rescan covers them.

Platform code lives under `UltraCanvas/OS/<Platform>/`; the core file holds no
operating system calls at all. A platform is wired up by dropping its backend
there and adding it to the `ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH` condition in
`cmake/UltraCanvasPlatformFeatures.cmake`. That decision has to be made above the
subdirectories because the library and `Tests/` both consume it: without the
define the core file compiles a null-returning fallback, so the two scopes
disagreeing is a duplicate symbol at link time in one direction and a missing
one in the other.

## Falling back

A caller must handle `Watch()` returning false — it is the normal answer on a
platform without a backend, and a possible one everywhere (a folder can vanish
between being listed and being watched). The
[Filer widget](UltraCanvasFilerWidget.md#watching-the-shown-folder) shows the
shape: try the watcher, and keep a polling worker for when it says no — or for
when it later says the watch is over.
