# UltraCanvasExportPreview

What a picture will look like in the file it is about to be saved as. The
square on the right shows a piece of the picture enlarged; the small picture
left of it is all of it, with a frame round that piece. Drag the frame to look
elsewhere; the *Zoom* list under the small picture enlarges the piece 1 to 5
times.

The [save settings dialog](UltraCanvasFileDialog.md#a-preview-of-the-file) has
one beside its controls as soon as the caller gives the picture's pixels, so a
program rarely needs to place one itself.

**Header:** `UltraCanvasExportPreview.h` · **Base:** `UltraCanvasContainer`

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> row; std::shared_ptr<VectorStorage::VectorDocument> drawing; std::shared_ptr<UltraCanvasLabel> sizeLabel; -->
```cpp
#include "UltraCanvasExportPreview.h"

FileSavePicture picture;
picture.width = 794;                 // the drawing's page, at 96 DPI
picture.height = 1123;
picture.drawing = true;
picture.pixels = UltraCanvasFileLoader::DrawingPixels(drawing);

auto preview = CreateExportPreview("ExportPreview", 432, 260);
preview->SetPicture(picture);
UltraCanvasExportPreview* raw = preview.get();
preview->onStateChanged = [raw, sizeLabel]() {
    if (raw->GetState() == ExportPreviewState::Ready && raw->GetFileSize() > 0)
        sizeLabel->SetText(std::to_string(raw->GetFileSize()));
};
row->AddChild(preview);

FileSaveSettings webp = UltraCanvasFileLoader::GetSaveSettings("webp");
webp.SetInt("quality", 30);
preview->ShowExport(webp, FileSaveImageSize());     // again on every change of a control
```

## What it shows

- **The file itself, not a simulation.** The picture is written with the image
  writer and the options those settings give, to a temporary file, and that
  file is read back. A low JPEG quality shows its blocks, an indexed PNG its
  bands, a type without transparency its white ground.
- At 2×, as it starts, one pixel of the file is a sharp square of 2 × 2; the
  list, or `SetZoom`, makes it 1 to 5. A see-through part shows a chequered ground.
- It opens on the part of the picture with the most detail - a page of a
  drawing is mostly empty paper - and stays where the person moves it.
- `GetFileSize()` is the size of the file written. What the writer adds from
  the original - a colour profile, a camera's notes - is not in it, so say
  "about".

## Moving the part shown

| Do this | and |
|---|---|
| press or drag on the small picture | the frame goes there |
| drag the enlarged part | it goes with the pointer |
| the arrow keys | a tenth of the part, with Shift most of it |
| choose a *Zoom* | it is enlarged that many times, about the same middle |

## How long it takes

`ShowExport` returns at once. When the controls have rested for a moment, a
thread writes the part shown first, on its own, and then the whole file, which
replaces it and gives the size. A change in between drops the work under way.
Where the part took so long that the whole file would take more than five
seconds (AVIF at its slowest, of a large picture), only the parts looked at
are made: the state becomes `Ready` with `GetFileSize()` 0. For a palette (GIF,
an indexed PNG) and an icon the whole file is always made, since a part of it
would have other colours.

A picture of more than 100 million pixels has no preview (`Failed`, with the
reason in `GetFailureText()`).

`UltraCanvasApplication` waits for previews still being made before the image
library shuts down (`FinishBackgroundWork`); nothing to do for a program.

## API

| Call | What it does |
|---|---|
| `UltraCanvasExportPreview(identifier, x, y, w, h)` | The element. The enlarged part is a square on the right, at most as high as the element; the small picture and the zoom list have what is left beside it, a third of the width at least. |
| `CreateExportPreview(identifier, w, h)` | The same at 0, 0. |
| `CanPreview(extensionOrPath)` | Static: whether this build writes *and* reads the type. |
| `SetPicture(const FileSavePicture&)` | The picture: size, whether it is a drawing, and `pixels`. |
| `ShowExport(settings, size)` | Shows it as those settings (`FileSaveSettings::format`) write it at that size. |
| `GetState()` / `onStateChanged` | `Empty`, `Updating`, `Ready`, `Failed`. |
| `GetFileSize()` | The file's bytes, or 0 while not known. |
| `GetFailureText()` | Why there is no preview, in the person's language. |
| `SetZoom(int)` / `GetZoom()` | How much the part is enlarged, 1 to 5 (`kMostZoom`); 2 by default. The list shows it. |
| `SetFontSize(float)` | The size of the zoom list's text; the theme's body size unless set. |
| `GetVisibleArea()` / `SetVisibleAreaCenter(point)` / `onVisibleAreaChanged` | The part shown, in pixels of the exported picture. |
| `GetExportedPixels(Rect2Di* area)` | The exported pixels at hand and where they lie. |
| `GetZoomBounds()` / `GetMapBounds()` | Where the two pictures are drawn in the element. |

`FileSavePicture::pixels` (a `FileSavePixelSource`) is asked on the UI thread:
a bitmap once, at its own size, a drawing at each size chosen.
`UltraCanvasFileLoader::PicturePixels(image)` and `DrawingPixels(document)`
make one.
