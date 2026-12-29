# UltraCanvasPhotoLibrary

<!-- doc-check: void ShowPhotos(const std::vector<PhotoLibraryItem>& photos); -->
<!-- doc-check: void ShowTile(const std::string& id, const std::string& path); -->
<!-- doc-check: void ShowPhoto(const std::string& path); -->
<!-- doc-check: std::vector<PhotoLibraryItem> selected; void Say(const std::string& text); -->
<!-- doc-check: std::unique_ptr<UltraCanvasPhotoLibrary> library; PhotoLibraryItem item; std::string cache; -->

The photos and videos of the device: what the phone's own gallery shows,
newest first, after the permission the platform asks for, and what a user does
with them there - share, delete, mark as a favourite. An app does
not search a phone's storage itself - it may not - and it does not have to:
the system keeps the list, the dates, the favourites and small pictures.

```cpp
#include "UltraCanvasPhotoLibrary.h"

library = UltraCanvasPhotoLibrary::Open();
library->onChanged = [&]() { library->ListItems(ShowPhotos); };

if (CanReadPhotos(library->GetAccess()))
    library->ListItems(ShowPhotos);
else
    library->RequestAccess([&](PhotoLibraryAccess answer) {
        if (CanReadPhotos(answer)) library->ListItems(ShowPhotos);
    });
```

Every call is made on the UI thread and answered there, later; none waits for
the disk. An answer never comes after the library has been destroyed.

## Platforms

| | Backend |
|---|---|
| Android 9 on | MediaStore, through `PhotoLibrary.java`. The app's activity must be `UltraCanvasActivity` |
| Linux, Windows, macOS | the user's Pictures and Videos folders with everything below them, or `PhotoLibraryOptions::folders`; the date is the camera's (EXIF), or the file's |
| iOS, browser | none yet: `GetAccess()` is `Unavailable` and the listing empty |

On Android the manifest names what is asked for: `READ_MEDIA_IMAGES`,
`READ_MEDIA_VIDEO`, `READ_MEDIA_VISUAL_USER_SELECTED` and, up to Android 12,
`READ_EXTERNAL_STORAGE` (`Apps/UltraAlbum/android/AndroidManifest.xml`).

## Access

| `PhotoLibraryAccess` | Meaning | What to offer |
|---|---|---|
| `Unavailable` | this platform has no backend | nothing |
| `NotAsked` | the user has not been asked | `RequestAccess` |
| `Denied` | refused; the system will ask again | `RequestAccess` |
| `Blocked` | refused for good; the system no longer asks | `OpenAccessSettings` |
| `Limited` | only the photos the user chose (Android 14) | what is there, and `RequestAccess` again to choose others |
| `Full` | everything | - |

`CanReadPhotos` is true for the last two. The user can change the answer in
the system's settings at any time, which nothing announces: read `GetAccess()`
again when the window comes back to the front (`onWindowFocus`). Under
`Limited` list again then too: which photos are chosen may have changed though
the access has not.

## Calls

| Call | |
|---|---|
| `Open(options)` | the platform's library; never null |
| `GetAccess()` | the access now, without asking |
| `RequestAccess(done)` | the system's prompt; `done` with the access after it |
| `OpenAccessSettings()` | the app's page in the system's settings; false where there is none |
| `ListItems(done)` | every photo and video, newest first |
| `RequestThumbnail(item, side, outputPath, done)` | writes a JPEG or PNG whose shorter side is about `side` pixels, turned upright; `done(false)` when it could not be made |
| `RequestFile(item, cacheFolder, done)` | a path the framework's readers can open: the file itself, or a copy in `cacheFolder` where the platform gives out no path; empty when the photo is gone |
| `onChanged` | the gallery changed: photos taken, deleted, edited or marked. Bursts are gathered into one call |

```cpp
library->RequestThumbnail(item, 256, cache + "/" + item.id + ".jpg",
                          [&](bool made) { if (made) ShowTile(item.id, cache + "/" + item.id + ".jpg"); });
library->RequestFile(item, cache, ShowPhoto);
```

## Sharing, deleting, favourites

`Perform(action, items, done)` does one thing with several photos and videos;
`CanPerform(action)` says whether it can be done here, so that an app shows no
button for what would not work.

| `PhotoLibraryAction` | On Android |
|---|---|
| `Share` | the share sheet; the user picks the app, which may read these items and no others |
| `Trash` | Android 11 on: into the gallery's trash, where the system keeps them for some weeks |
| `Favourite`, `Unfavourite` | Android 11 on: the gallery's own mark |

Android itself asks the user before everything but `Share`, so an app need not
ask as well, and needs no permission to write. On desktops none of it is there
yet.

```cpp
if (library->CanPerform(PhotoLibraryAction::Trash))
    library->Perform(PhotoLibraryAction::Trash, selected, [&](PhotoLibraryResult result) {
        if (result == PhotoLibraryResult::Failed) Say("That did not work.");
        if (result == PhotoLibraryResult::Done) library->ListItems(ShowPhotos);
    });
```

| `PhotoLibraryResult` | |
|---|---|
| `Done` | done; for `Share`, the sheet is on the screen - what is picked there is not told |
| `Cancelled` | the user said no to the system's question |
| `TooMany` | more than `MostPhotoLibraryItems(action)`: 500 to share, 2000 for the others |
| `Failed` | it could not be done |

A `PhotoLibraryItem` has its `id` (stable while the photo exists; a path on a
desktop), `isVideo`, `takenAt` and `modifiedAt` (seconds since 1970),
`width` / `height` (0 when not known), `durationMs`, `favourite`, `fileSize`,
`name` and `album` (the folder's name).

For a grid of them, `UltraCanvasAlbum::onThumbnailNeeded` says which
thumbnails are wanted now
([UltraCanvasAlbum](UltraCanvasAlbumExamples.md)); `Apps/UltraAlbum` puts the
two together, with a cache on disk.
