# UltraCanvasFolderAccess — picked folders kept across launches

`UltraCanvasFolderAccess.h` keeps the folders a person picked reachable from
one launch of an application to the next, where the system ties a folder to
the moment it was picked.

That is iOS. An iOS app sees its own container and nothing else: a folder in
iCloud Drive, under *On My iPhone* outside the app, in another app's
documents or on a server the Files app knows is reachable only through the
document picker (`UltraCanvasNativeDialogs::SelectFolder`), and only until
the app quits. `FolderAccess` keeps that access as a security-scoped bookmark
and opens it again at the next start, so the folder's path can be listed,
read and written like any other.

Everywhere else a folder is reachable by its path alone: `Supported()` is
false, `Remember` answers false, `Restore` an empty list, and nothing is
stored.

## Keeping a picked folder

```cpp
#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasNativeDialogs.h"

#include <string>
#include <vector>

using namespace UltraCanvas;

std::vector<std::string> places;

void AddPlace() {
    const std::string path = UltraCanvasNativeDialogs::SelectFolder("Add a folder");
    if (path.empty()) return;              // cancelled
    if (!FolderAccess::Remember(path)) {
        // Refused, or not iOS: the folder is open for this launch only.
    }
    places.push_back(path);
}
```

`Remember` takes a path `SelectFolder` returned during this launch: the
bookmark is made from the URL the picker answered with, which carries the
grant, never from a URL rebuilt from the path. Remembering one twice is
harmless.

## At the next start

```cpp
#include "UltraCanvasFolderAccess.h"

#include <string>
#include <vector>

std::vector<std::string> RestorePlaces() {
    // Each remembered folder with its access open again, in the order they
    // were remembered, under the path it has now.
    return UltraCanvas::FolderAccess::Restore();
}
```

Call `Restore` before anything opens a path inside such a folder - a tab the
last session left there, a recent file. A folder renamed or moved in the Files
app comes back under its new path (iOS reports the bookmark stale, and it is
made again). One that no longer leads anywhere - deleted, its provider
removed - is forgotten. One whose provider does not answer this time (an
account signed out, a server away) is kept, and may answer next time. Later
calls answer from what is open.

`Forget(path)` stops keeping a folder and ends this launch's access to it:
move any display out of it first, since nothing there can be read after.

## Files not on the device

iCloud Drive keeps a file it has not downloaded as a hidden stand-in beside
where the file would be: `.Report.pdf.icloud`, a property list with the
file's name and size. Opening the path `Report.pdf` fails until the file is
fetched. `FolderAccess` reads the stand-in and fetches the file:

```cpp
#include "UltraCanvasFolderAccess.h"

#include <cstdint>
#include <iostream>
#include <string>

using namespace UltraCanvas;

// A listing: the stand-in shown as the file it stands for.
bool ListAs(const std::string& placeholder, std::string& name, uint64_t& size) {
    return FolderAccess::ReadCloudPlaceholder(placeholder, name, size);
}

// Opening: fetched first when it is not here.
void OpenDocument(const std::string& path) {
    if (!FolderAccess::NeedsDownload(path)) {
        std::cout << "open " << path << "\n";
        return;
    }
    FolderAccess::Download(path, [path](bool ok, const std::string& why) {
        if (ok) std::cout << "open " << path << "\n";      // on the UI thread
        else std::cout << "not downloaded: " << why << "\n";
    });
}
```

- `ReadCloudPlaceholder` reads the file, with no Apple API, so it answers on
  every platform (a Mac disk copied elsewhere carries stand-ins too). The name
  recorded in it wins over the one in the file name, unless it is not a plain
  name; an unreadable one still stands for the file its name gives, size 0.
- `NeedsDownload` (iOS) is true when the stand-in is there and the file is
  not, or when the provider reports the file not current
  (`NSURLUbiquitousItemDownloadingStatusKey`) - which covers providers other
  than iCloud that list a file under its own name before fetching it.
- `Download` (iOS) asks iCloud to start (`startDownloadingUbiquitousItemAtURL`)
  and makes a coordinated read (`NSFileCoordinator`) off the UI thread, which
  has any provider deliver the file. `done` runs on the UI thread: true once
  the file can be read, false with the provider's reason (offline, the
  account signed out), or after five minutes without an answer. Elsewhere it
  calls `done(true, "")` at once and `NeedsDownload` is false.
- `CloudPlaceholderPath(path)` is where the stand-in for `path` would be
  (`.<name>.icloud` beside it) - only the path, on every platform.

### On a worker thread

A copy runs on a worker, and waits there for each file that is not on the
device: `DownloadNow` makes the same coordinated read and returns once the
file is here, or with the reason it could not come. Its third argument is
asked a few times a second while it waits - the operation's Cancel - and
stops the read when it answers true:

```cpp
#include "UltraCanvasFolderAccess.h"

#include <atomic>
#include <string>

using namespace UltraCanvas;

// On a worker thread, never the UI thread.
bool FetchForCopy(const std::string& source, const std::atomic<bool>& cancel,
                  std::string& why) {
    if (!FolderAccess::NeedsDownload(source)) return true;
    return FolderAccess::DownloadNow(source, why, [&cancel]() { return cancel.load(); });
}
```

Five minutes without an answer stop it too. Elsewhere it returns true at once.

### In the file display

The file display (`UltraCanvasFilerWidget`) does all of this on iOS. A
stand-in is listed under the file's name and size, with
`FilerEntry::notDownloaded` set. Everything that reads a file fetches it
first:

- **Opening** - double-click, Enter, *Open with* the default application -
  fetches it with the busy pointer, and opens it once it is here.
- **Open with another application** - one the system lists, the host's own
  entries, *Other application…* - fetches every selected file that is not
  here, side by side, and hands them all over once the last has arrived.
- **Copy, paste, a drop, a move** fetch on the operation's worker: a file
  chosen itself, and every file inside a chosen folder (a stand-in found
  there is fetched and copied in its place - no stand-in reaches the
  destination). The progress window names the file being fetched, its
  Cancel stops the wait, and the count before a copy takes each stand-in at
  the size of its file.
- **Thumbnails and text pages** fetch on the thumbnail workers, for a file
  whose stand-in records at most `SetPreviewDownloadLimit` bytes (50 MB
  unless the host says otherwise; 0 fetches nothing for a preview). Only
  tiles on screen or about to scroll in ask, and a download stops when its
  tile scrolls away, the folder changes or the view closes. A bigger file,
  or one the provider could not deliver, keeps its type's icon, and is not
  tried again until the folder is read again.

A failure goes to `onError`, or into the operation's list of problems.

`UltraCanvasMediaViewer` lists the same stand-ins among a folder's files, and
downloads the one the arrow keys, a swipe or the slideshow reach under its
loading ring before it shows it (*Files iCloud has not put on the device* in
[UltraCanvasMediaViewer](UltraCanvasMediaViewer.md)).

## Notes

- **The program's own state.** The bookmarks are in the app's user defaults
  (`UltraCanvasFolderAccess`), not in a file the person sees: nothing to load
  or save through `UltraCanvasFileLoader`.
- **The UI thread.** `Remember`, `Forget`, `Restore` and `Download` belong
  there, as the picker does; `DownloadNow` never does. `ReadCloudPlaceholder`,
  `CloudPlaceholderPath` and `NeedsDownload` answer on any thread.
- **What a thumbnail costs.** Browsing an iCloud folder in a thumbnail view
  downloads the whole of each picture and document in view (within the
  limit): a host on a metered connection can lower the limit, or set it
  to 0. The pictures a folder's own icon shows are never downloaded
  for it - a folder of folders would download them all.
- **Implementation.** `core/UltraCanvasFolderAccess.cpp` (the stand-in
  reader; nothing to keep or fetch elsewhere) and
  `OS/iOS/UltraCanvasiOSFolderAccess.mm` (bookmarks, the coordinated read),
  after Apple's *Providing access to directories* and *File Coordination*.
- **Test.** `Tests/FolderAccessTest.cpp`: the stand-in reader, the stand-in's
  path, and the answers off iOS.

## Used by

UltraFiler on iOS: *+ Drive > Folder from the Files app...* and the tree's
*Files app* section; the file display's download of an iCloud file before it
is opened, opened with another application, copied or moved, or drawn as a
thumbnail; the media viewer's, before the preview pane or the full-size
viewer shows it.
