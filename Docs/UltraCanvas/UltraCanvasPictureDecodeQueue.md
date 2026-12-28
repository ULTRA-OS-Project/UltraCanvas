# UltraCanvasPictureDecodeQueue

<!-- doc-check: std::vector<std::string> photos; -->

Decodes the pictures a scrolling view draws on worker threads, each to the
exact pixels it covers on the screen, and keeps them within a budget.

```cpp
#include "UltraCanvasPictureDecodeQueue.h"

class PhotoStrip : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        UltraCanvasUIElement::Render(ctx, dirtyRect);
        std::vector<UltraCanvasPictureDecodeQueue::Request> missing;
        const double scale = ctx->GetDeviceScale();
        double y = 0;
        for (const std::string& path : photos) {
            UltraCanvasPictureDecodeQueue::Request request;
            request.path = path;
            request.width = static_cast<int>(200 * scale);    // the screen's pixels
            request.height = static_cast<int>(150 * scale);
            UltraCanvasPictureDecodeQueue::Picture picture;
            if (!decoder.Find(request, picture)) missing.push_back(request);
            else if (picture.pixmap)
                ctx->DrawPixmap(*picture.pixmap, Rect2Dd(0, y, 200, 150), ImageFitMode::Cover);
            y += 160;
        }
        decoder.Want(missing);    // in place of what was asked for before
    }

    std::vector<std::string> photos;

private:
    // On the UI thread, once for all that is ready by then. Raw `this` is
    // safe: nothing is called once the queue is destroyed.
    UltraCanvasPictureDecodeQueue decoder{[this]() { RequestRedraw(); }};
};
```

## Why it exists

`UCImage::Get()` and `DrawImage()` read, decode and scale a picture where they
are called. The first paint of each picture pays for it, and in a scroll that
is every frame in which a row comes into view. The image caches only help the
second time, and they are shared with everything the application draws: a few
screens of photos push each other, and the icons, out.

`Find()` is a lookup. What it does not find is painted as a quiet tile and
handed to `Want()`, the most urgent first: what is in view, then what a scroll
reaches next. `Want()` replaces what was asked for before and has not begun,
so a fast scroll leaves no backlog of pictures nobody sees.

## Request

| Field | Default | |
|---|---|---|
| `path` | | the file, UTF-8 |
| `width`, `height` | 0 | the box in the screen's pixels: units times `GetDeviceScale()` |
| `fit` | `Cover` | `Cover`, `Contain` or `Fill` |
| `zoom` | 1 | `Cover`: enlarged by this |
| `focusX`, `focusY` | 0.5 | `Cover`: the point that stays in view, 0 to 1 |

A `Cover` or `Fill` picture is exactly as large as its box, a `Contain` one
fits in it. Drawn at whole pixels with smoothing off
(`IRenderContext::SetImageSmoothing`) it is copied, not resampled.

## Reference

| Call | |
|---|---|
| `Find(request, picture)` | false while nothing of the file is there. `picture.exact` is false for another size or cut of it, to be shown until the right one is ready: ask for that one too. `picture.pixmap` is null for a file that cannot be decoded |
| `Want(requests)` | the most urgent first; what is there or being decoded is left out |
| `Forget(path)`, `Clear()` | the file was written anew, or all of them |
| `SetBudget(bytes)` | 64 MB by default; what was not drawn for longest goes first |
| `Waiting()`, `BytesHeld()` | what is asked for and not decoded, and the memory taken |

Every call is made on the UI thread. One to three workers start with the first
`Want()`, fewer than the machine has cores, and end with the queue; its
destructor waits for a decode in progress. `picture.stamp` is the version of
the file the picture was read from, for an
[`UltraCanvasImageFileWatch`](UltraCanvasImageFileWatch.md).

The album uses it with `AlbumConfig::decodeInBackground`
([UltraCanvasAlbum](UltraCanvasAlbumExamples.md)). `Tests/AlbumTouchScrollTest.cpp`
checks both.
