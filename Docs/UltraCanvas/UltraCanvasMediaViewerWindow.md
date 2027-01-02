# UltraCanvasMediaViewerWindow

One file, full size, in its own window.

```cpp
#include "UltraCanvasMediaViewerWindow.h"

UltraCanvasMediaViewerWindow viewerWindow;   // a member, not a local
viewerWindow.Show("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                  hostWindow.get());
```

## What it is for

The companion to a preview pane. A pane sized to the side of a file manager
answers *is this the file I meant*; a window answers *let me actually look at
it*. For a font that is the whole difference — the pane shows a two-letter
specimen, and what you double-clicked for is every glyph the file contains. For
a spreadsheet or a document it is the difference between a thumbnail and the
thing itself.

It hosts an `UltraCanvasMediaViewer`, so it needs no per-format case of its own:
images, video, audio, documents, spreadsheets, e-books, 3D models and fonts all
open the same way, and Prev / Next - or a finger's swipe - walk the rest of the
folder.

`UltraCanvasImageViewer` is still the right choice for a picture that wants zoom
and pan over a dark lightbox. This is the general one. Either closes its window
when it is destroyed.

## Using it

Hold the object, not a local — it owns the window, and a viewer window that goes
out of scope closes immediately.

```cpp
class MyWindow {
    // ...the rest of your window class...
    void OnFileActivated(const std::string& path);

    std::shared_ptr<UltraCanvasWindow> window;      // the application's main window
    UltraCanvasMediaViewerWindow mediaWindow;
};

void MyWindow::OnFileActivated(const std::string& path) {
    // No title: the window is called after the file on show, and follows it.
    mediaWindow.Show(path, window.get());
}
```

The window appears at once. Until the file is open it shows a turning ring
where the file will be and the file's name in the info bar and the title -
never *No media* - and the file is opened once a frame of that has been
drawn (`UltraCanvasMediaViewer::OpenFileWhenShown`). Reading a large folder
and decoding a large picture no longer hold the window back.

| Call | What it does |
| --- | --- |
| `Show(path, host, options)` | Opens `path`. Returns false only when the window could not be created. |
| `Close()` | Closes the window and releases the file. |
| `IsOpen()` | Whether a window is up. |
| `GetViewer()` | The `UltraCanvasMediaViewer` inside, or null. |

`MediaViewerWindowOptions`:

| Field | Default | Meaning |
| --- | --- | --- |
| `title` | empty | Window title; empty means the name of the file on show, following the arrow keys. |
| `browseFolder` | `true` | Open the rest of the folder as a playlist, so the next file is one key away. `false` shows the one file alone. |
| `requestFile`, `fileCount`, `fileIndex` | none | The files to walk in place of the folder, in your order, each fetched when it is reached: `UltraCanvasMediaViewer::SetFilesOnRequest`. The path given to `Show` is number `fileIndex`. For a photo library's items. |
| `phoneLayout` | `false` | The viewer's [layout for a phone](UltraCanvasMediaViewer.md#layout-for-a-phone), with a Back button that closes the window. The window is then as narrow as its host (otherwise at least 640 wide, for the toolbar). |
| `caption` | none | What the phone layout's header says of each file: `UltraCanvasMediaViewer::SetCaptionProvider`. |
| `width` / `height` | 1040 × 720 | Size used when there is no `host`. |
| `background` | dark | The window's background. |

**The host window matters.** Given one, the viewer opens *over* it — same
position, same size, owned by it — so it appears where the user is looking
rather than at the screen origin. Without one it is centred at the default size.

**One window per instance.** `Show()` on an instance that already has a window
replaces what is in it. That is deliberate: a user double-clicking through a
folder gets one window that keeps up, not a window per file. An application that
wants several open at once holds several instances.

**Escape closes it**, as it does in every other viewer window in the framework -
unless the viewer takes it first: out of full screen (F11, the toolbar's
full-screen button), the slide show of a deck or the open Details panel. That
Escape ends only those, and the next one closes the window.

## A file the viewer cannot show

`Show()` opens the window anyway and lets the viewer say so inside it, because
a double-click that appears to do nothing is worse than a window saying the
format is not supported. A caller that would rather decide first asks
`UltraCanvasMediaViewer::IsSupportedMedia(path)` and does something else with
the ones that come back false.

## Closing the file

`Close()` calls `CloseFile()` on the viewer before dropping the window, and so
does closing the window by its title bar, a phone's back key or the Back
button: no video goes on playing, and no
document engine is left holding the file — on Windows an open handle blocks a
rename, which is exactly the trap a file manager falls into. A host that shows
the same file in a preview pane should close *that* before opening the window,
for the same reason.

## See also

- [UltraCanvasMediaViewer](UltraCanvasMediaViewer.md) — the viewer inside it
- [UltraCanvasImageViewer](../../UltraCanvas/include/UltraCanvasImageViewer.h) — the zoom/pan lightbox
- [UltraCanvasFontViewer](UltraCanvasFontViewer.md) — what a font opens as
