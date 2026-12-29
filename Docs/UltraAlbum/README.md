# UltraAlbum

The photos and videos of your phone in one grid, newest first, by day, month
or year. It reads the phone's own gallery and has no internet permission:
nothing leaves the phone unless you share it.

## Contents

- [Using it](#using-it)
- [Access to your photos](#access-to-your-photos)
- [Thumbnails](#thumbnails)
- [On a computer](#on-a-computer)
- [Building](#building)
- [Not there yet](#not-there-yet)

## Installing it

For a phone with Android 9 or later, 64-bit ARM (nearly every phone):

1. On the phone, open
   [the newest release's UltraAlbum](https://github.com/ULTRA-OS-Project/UltraCanvas/releases/latest/download/UltraAlbum-Android-arm64.apk).
   A release gets it about twenty minutes after it appears; until then the
   link finds nothing, and the
   [list of releases](https://github.com/ULTRA-OS-Project/UltraCanvas/releases)
   has the one before.
2. Open the downloaded file. The first time, Android asks to allow the
   browser to install apps.

A newer one installs over it and keeps your settings. Only a test build from
before the releases carried it has to be uninstalled first; your photos stay
where they are.

## Using it

| | |
|---|---|
| Drag up or down | scrolls; a quick flick runs on |
| The handle at the right edge | drags through the whole library and names the month |
| Pinch | more or fewer columns, from seven on a phone down to one, kept for the next start; one in a row shows each photo whole |
| *Years*, *Months*, *Days* | what the headers group by, kept for the next start |
| Tap | opens the photo or video |
| Swipe over an open one | to the left the next (older) one, to the right the previous |
| Tap an open one | hides what stands above and below it, and brings it back; a video pauses |
| The arrow at the upper left, or the back key | returns to the grid |
| The three dots at the upper right | the slideshow, the zoom, the previous and the next one |
| *Select*, or hold a photo | selects; hold and drag selects all between. *Done* or the back key ends it |
| *Share*, below the selected photos | the phone's share sheet: you pick the app they go to |
| *Favourite* | marks them with a heart; *Unfavourite* when all of them have one |
| *Delete* | moves them to the phone's trash, from where its own gallery app can bring them back |

A video shows its length at the lower right, a favourite a heart at the lower
left. A photo taken or deleted meanwhile appears or goes by itself. The look
is light or dark as the phone's, and the texts follow the text size set in the
phone's settings.

Before it deletes or marks anything Android asks once more itself. *Favourite*
and *Delete* need Android 11 or later, and no more than 500 photos can be
shared, or 2000 deleted, at a time.

## Access to your photos

The first page says what the access is for; *Allow access* brings up the
phone's own question. After that:

| Your answer | What UltraAlbum shows |
|---|---|
| Allow all | everything |
| Select photos (Android 14 and later) | the photos you chose, with *Choose more* above them |
| Don't allow | a page with *Ask again* |
| Don't allow, twice | Android no longer asks: *Open settings* leads to the switch |

A change made in the phone's settings is seen when you come back.

## Thumbnails

Made as they come into view - sharper ones when one or two stand in a row -
and, while there is nothing else to do and UltraAlbum is in front, for the
newest 5000 beforehand. They are kept in the app's cache, up to 500 MB; above
that the oldest go. Clearing the app's cache in the phone's settings only
means they are made again.

## On a computer

UltraAlbum also builds for Linux, Windows and macOS, to be developed and
tried there. It then shows the Pictures and Videos folders, with the folders
in them, or the ones it is started with:

```sh
UltraAlbum ~/Pictures/Holiday
```

A photo's date is the one the camera wrote, or the file's.

## Building

The CMake target is `UltraAlbum` (option `BUILD_ULTRAALBUM`). For a phone see
`Apps/UltraAlbum/android/README.md`. The tests are `UltraAlbumTests` (dates,
the gallery's listing, the thumbnail store) and `UltraAlbumWindowTest` (the
window over a gallery the test plays).

## Not there yet

Albums, search and editing; sharing and deleting on a computer, or from an
open photo; a pinch to zoom an open photo;
HEIC photos full size on Android; the iPhone.
