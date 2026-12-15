# UltraCanvasStrokePreview

A sample of a line as it will be drawn: a stroke of a given width in screen
pixels across a small field, in the line's colour. A drawing program puts one
beside its line width field and hands it the width at the view's zoom, so the
person sees how thick the line really is on screen - 0.25 pt at 400 % is one
pixel, 8 pt at 25 % two.

**Header:** `UltraCanvasStrokePreview.h` · **Base:** `UltraCanvasUIElement`

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> row; double zoom; Color lineColour; float widthPt; -->
```cpp
#include "UltraCanvasStrokePreview.h"

auto preview = CreateStrokePreview("LineWidthPreview", 60, 24);
preview->SetStrokeWidth(widthPt * static_cast<float>(zoom));   // document points at the view's zoom
preview->SetStrokeColor(lineColour);
row->AddChild(preview);
```

## What it shows

- The line runs across the field, a few pixels in from either end, centred
  vertically, as wide as `SetStrokeWidth` says. A width below one pixel is
  drawn as thin as it is, antialiased, as the drawing shows it.
- A width wider than the field is drawn as wide as the field, with a small
  "+" at its right end that says the line is wider than shown.
- The field is the page's white with a light grey frame by default;
  `SetFieldColors(field, frame)` changes them (a transparent frame draws
  none).

It takes no events and no focus. Give it a size (or a flex basis) like any
other element; it has no intrinsic size of its own.

## API

| Call | What it does |
|---|---|
| `UltraCanvasStrokePreview(identifier, x, y, w, h)` | The element. |
| `CreateStrokePreview(identifier, w, h)` | The same at 0, 0. |
| `SetStrokeWidth(float px)` / `GetStrokeWidth()` | The line's width in screen pixels (at least 0). |
| `SetStrokeColor(const Color&)` / `GetStrokeColor()` | The line's colour. |
| `SetFieldColors(field, frame)` | The colours behind the line and of the frame. |

ArtCreator shows one beside every line width field (its shape tools and its
Line card), updated when the width, the zoom or the line colour changes.
