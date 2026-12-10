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

## Notes

- **The program's own state.** The bookmarks are in the app's user defaults
  (`UltraCanvasFolderAccess`), not in a file the person sees: nothing to load
  or save through `UltraCanvasFileLoader`.
- **The UI thread.** Every call belongs there, as the picker does.
- **iCloud files not on the device.** A listing shows them, but reading one
  that iCloud has not downloaded yet fails until the Files app has fetched it.
- **Implementation.** `core/UltraCanvasFolderAccess.cpp` (nothing to keep)
  and `OS/iOS/UltraCanvasiOSFolderAccess.mm` (bookmarks), after Apple's
  *Providing access to directories*.

## Used by

UltraFiler on iOS: *+ Drive > Folder from the Files app...* and the tree's
*Files app* section.
