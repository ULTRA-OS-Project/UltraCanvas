# UltraCanvasAlbum Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Album Layout Designs (research)](#album-layout-designs-research)
- [Class Reference](#class-reference)
  - [Construction & Factory](#construction--factory)
  - [Items](#items)
  - [Automatic video poster frames](#automatic-video-poster-frames)
  - [Thumbnails on demand](#thumbnails-on-demand)
  - [Pictures decoded in the background](#pictures-decoded-in-the-background)
  - [Pictures saved over](#pictures-saved-over)
  - [Configuration](#configuration)
  - [Section headers](#section-headers)
  - [Image fit](#image-fit)
  - [Hover video preview](#hover-video-preview)
  - [Hover animation preview (GIF / animated WebP)](#hover-animation-preview-gif--animated-webp)
  - [Actions & modes](#actions--modes)
  - [Image corners](#image-corners)
  - [Subtitle links](#subtitle-links)
  - [Events](#events)
- [Interaction](#interaction)
- [Demo](#demo)

## Overview

**UltraCanvasAlbum** is a self-rendered media gallery widget for displaying
**photo / video / music** albums. It is the grid-shaped companion to
`UltraCanvasSlideshow`: where the slideshow shows one timed image at a time, the
album shows many items at once in a selectable **layout design**, with per-item
crop / zoom / stretch fitting, optional action icons and three viewer modes
(visitor display, owner edit, admin).

Like the slideshow it paints all tiles, captions, badges and action buttons
directly in `Render()` — there are no child UI elements — so a large album stays
cheap and the whole look can be swapped by a single enum.

**Version:** 1.17.0
**Header:** `include/UltraCanvasAlbum.h`
**Source:** `core/UltraCanvasAlbum.cpp`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasContainer`

## Features

- **Six layout designs** — Uniform Grid, Justified, Masonry, Mosaic, Filmstrip, Cards
- **Mixed media** — photo / video / music items with type badges and cover/poster thumbnails
- **Thumbnails on demand** — the app is asked for the thumbnails of the tiles in view, for libraries of thousands of photos (`onThumbnailNeeded`)
- **Length and favourite marks** — a short text at a tile's lower right (`badgeText`), a heart at its lower left (`favourite`)
- **Automatic video poster frames** — a Video item with no cover has one extracted from the clip itself in the background and cached in memory (`videoPosterFrames`), so nothing has to be written next to read-only media
- **Three viewer modes** — `Display` (visitor), `UserEdit` (owner), `Admin`
- **Sizing by items-per-row OR by target image size**
- **Image fit per item** — `Crop` (with focus point), `Zoom`, `Stretch`, `Fit`
- **Action icons** — `AlwaysVisible`, `OnHover`, `ContextMenu` (with or without a kebab icon), `Hidden`; actions are gated per mode
- **Captions** — below the image, overlaid on a scrim, or hidden
- **Appearance** — background colour, item background, border + border colour, corner radius, drop shadow
- **Selection + drag-to-reorder** in edit / admin modes
- **Section headers** — items grouped by day, month, year or anything else, the current header pinned at the top while scrolling
- **For phones** — pinch for more or fewer columns, a finger-sized fast-scroll handle with a label, hold and drag to select
- **Manual scrolling** — vertical for grid layouts, horizontal for the filmstrip
- **Hover previews** — optional inline playback while a tile is hovered: a muted video preview on Video tiles (`videoHoverPreview`) and animated GIF / WebP playback on image tiles (`animationHoverPreview`)

## Header Include

```cpp
#include "UltraCanvasAlbum.h"
```

## Album Layout Designs (research)

The layout catalogue was drawn from the common photo-album / media-gallery
products and chosen so each design covers a distinct real-world need. They are
exposed through `AlbumLayout`:

| Design | Reference products | Behaviour | Best for |
| --- | --- | --- | --- |
| **UniformGrid** | Google Photos squares, classic CMS galleries | Fixed number of equal cells per row; every tile the same size. | Predictable, dense thumbnail walls. |
| **Justified** | Flickr, Google Photos "comfortable", Lightroom | Rows share a common height; each item keeps its aspect ratio so widths vary and the row's right edge stays flush. The last (short) row is not stretched. | Photo sets with mixed aspect ratios. |
| **Masonry** | Pinterest, Unsplash | Fixed column width; each item flows into the currently shortest column so heights vary and there are no vertical gaps. | Tall/short mixes, scrapbook feel. |
| **Mosaic** | Magazine / "featured cover" front pages | A featured hero spans a 2×2 block, the remaining items fill a 1×1 grid around it. | Album covers with one highlight. |
| **Filmstrip** | Music cover shelves, story reels, "more like this" | A single horizontally-scrolling row. | Carousels, music/video shelves. |
| **Cards** | Album / playlist browsers, store fronts | A uniform grid where every tile is a captioned square card with a frame and shadow. | Catalogues where the title matters as much as the image. |

Sizing is independent of the design and is driven either by a fixed **items per
row** (`AlbumSizingMode::ItemsPerRow`) or a **target image size**
(`AlbumSizingMode::ImageSize`), from which the column count / row height is
derived to fill the available width.

## Class Reference

### Construction & Factory

```cpp
UltraCanvasAlbum(const std::string& identifier, float x, float y, float w, float h);
UltraCanvasAlbum(const std::string& identifier, float w, float h);
explicit UltraCanvasAlbum(const std::string& identifier);
```

```cpp
auto album = CreateAlbum("media-album", 20, 80, 940, 560);
```

### Items

```cpp
struct AlbumItem {
    std::string mediaPath;      // photo, or the video / music file
    std::string thumbnailPath;  // explicit cover / poster (falls back to mediaPath)
    std::string title;          // primary caption line
    std::string subtitle;       // secondary line (artist, date, duration, ...)
    std::string description;    // longer related text (full-size view)
    std::string link;           // optional link target for the subtitle row
    std::string linkIconPath;   // optional icon drawn before the link text
    std::string id;             // optional stable id for callbacks
    AlbumMediaType mediaType = AlbumMediaType::Photo;  // Photo | Video | Music
    Point2Df focusPoint{0.5f, 0.5f};   // 0..1 crop / zoom focus
    double   aspectRatio = 0.0;        // 0 = derive from bitmap
    bool     featured = false;         // promoted in the Mosaic layout
    std::string section;               // the header the item stands under (see Section headers)
    std::string sectionDetail;         // the header's quieter text at the right end
    std::string badgeText;             // on the picture's lower right, in place of the type badge ("0:24")
    bool     favourite = false;        // a small heart on the picture's lower left
};

AlbumItem photo;
photo.mediaPath = "media/images/landscape.jpg";
photo.title     = "Mountain Dawn";
photo.subtitle  = "Photo · 2024";
photo.mediaType = AlbumMediaType::Photo;
album->AddItem(photo);
```

Video and music items draw `thumbnailPath` (cover art / poster frame) plus a
type badge. A **Video** item whose `thumbnailPath` is empty (or does not decode)
falls back to a poster frame extracted from its own clip — see
[Automatic video poster frames](#automatic-video-poster-frames). If neither
yields an image, a neutral placeholder with a play / note glyph is drawn.

### Automatic video poster frames

A Video tile does not need a pre-generated cover: with `videoPosterFrames` (on
by default) the album decodes one representative frame of `mediaPath` itself and
uses it as the tile image.

```cpp
AlbumConfig cfg;
cfg.videoPosterFrames  = true;    // default
cfg.videoPosterMaxSize = 640;     // longest edge of the cached frame, px
cfg.videoPosterTimeSec = -1.0f;   // <0 = auto (~10% in, capped at 1s)
album->SetConfig(cfg);

AlbumItem clip;
clip.title     = "Competition";
clip.mediaType = AlbumMediaType::Video;
clip.mediaPath = "media/videos/Video A more competition.mp4";
album->AddItem(clip);   // no thumbnailPath needed — the cover comes from the clip
```

How it behaves:

- **Never on the UI thread.** A cold clip can take seconds to open and seek, so
  the extraction runs on one lazily-started worker thread. The tile shows the
  placeholder until the frame lands, then repaints (and the aspect-driven
  layouts — Justified / Masonry — reflow around its real aspect ratio).
- **Only what is on screen.** Requests are queued by tiles as they draw, so
  laying out a large album does not start a decode per clip.
- **Cached in memory** for the widget's lifetime, keyed by media path, and
  dropped when the item list is replaced (`SetItems` / `ClearItems`). Nothing is
  written to disk — which is the point: an app cannot cache poster files next to
  clips inside a code-signed macOS `.app` bundle, an AppImage or any read-only
  install, so on those platforms pre-generating covers simply fails.
- **An explicit cover still wins.** `thumbnailPath` is used whenever it decodes;
  extraction is the fallback, not an override.
- **Needs a video backend** (`ULTRACANVAS_ENABLE_VIDEO`). With the null backend,
  or a clip that yields no frame, the slot is marked failed once (never retried)
  and the placeholder stays.

`UltraCanvasVideoThumbnail` (`include/UltraCanvasVideoThumbnail.h`) is the engine
behind this and can be called directly when an app *does* want to keep poster
files on disk — see its own docs.

### Thumbnails on demand

A phone's library is thousands of photos of several megabytes each: neither
their thumbnails nor their files can be there when the album opens. With
`onThumbnailNeeded` set, the album asks for them as they come into view and
never decodes a photo's own file or a video's frame for a tile:

```cpp
album->onThumbnailNeeded = [&](size_t index) { wanted.push_back(index); };

// Later, on the UI thread, when the picture for item 7 has been made:
album->SetItemThumbnail(7, "/path/to/cache/7.jpg");
```

A grid pinched to one or two in a row draws its tiles several times larger. An
app that makes thumbnails in more than one size says what each was made for
(`AlbumItem::thumbnailSide`, the last argument of `SetItemThumbnail`) and is
told when a tile is drawn more than a quarter larger than that; the thumbnail
it has stays until the sharper one comes:

```cpp
album->onSharperThumbnailNeeded = [&](size_t index, int side) { wanted.push_back(index); };

album->SetItemThumbnail(7, "/path/to/cache/7-1024.jpg", 1024);
```

- It is called **while the album paints**, for each visible tile without a
  readable thumbnail, first to last, then for the tiles of one view's height
  above and below. Note the index and do the work after the paint
  (`PostToUIThread`); change nothing on the album from inside it.
- It is called again at every paint until the thumbnail is there, so what is
  asked for last is what is in view now: replace the waiting list rather
  than adding to it.
- A tile that waits is an empty tile, with its badge, not the placeholder.
- `SetItemThumbnail` changes one item in place: the scroll position, the
  selection and the layout stay. An index that is not there is ignored.

`Apps/UltraAlbum` does this with
[`UltraCanvasPhotoLibrary`](UltraCanvasPhotoLibrary.md) and a cache on disk.

### Pictures decoded in the background

A tile's picture is read and decoded in the paint that first draws it. For a
page of an album that is not seen; in a scroll through hundreds, on a phone's
sharp screen, each new row stops the picture for some hundredths of a second.
`decodeInBackground` moves that to worker threads:

```cpp
AlbumConfig cfg = album->GetConfig();
cfg.decodeInBackground = true;
album->SetConfig(cfg);
```

- A tile stays quiet until its picture is there; the ones in view come first,
  then those within a view's height, in the direction of the scroll first. A
  scroll at a finger's speed finds them ready.
- Each is decoded once, to exactly the screen pixels its tile covers, and
  copied from then on. The album keeps about eight views of them (32 to 128
  MB; [`UltraCanvasPictureDecodeQueue`](UltraCanvasPictureDecodeQueue.md)).
- A tile that changes its size - a pinch - shows the picture it has,
  enlarged, until the sharp one is ready.
- Give the items their `aspectRatio`. A layout that follows the shape of the
  pictures reads each file whose shape it is not told, on the UI thread.
- `GetPicturesWaiting()` counts what is still being decoded.

It is off by default: an album of a few pictures is painted complete the first
time without it.

### Pictures saved over

A photo edited and saved over while the album shows it is drawn as it is now,
within a couple of seconds and without the app doing anything. Each paint
hands the paths of the pictures it drew to an
[`UltraCanvasImageFileWatch`](UltraCanvasImageFileWatch.md), whose worker
thread checks those files every 1.5 s; a changed one is dropped from the
shared image cache and the album relayouts (the new picture may have another
shape) and repaints. Nothing touches the disk on the paint path for it, and
only the tiles on screen are checked.

### Configuration

```cpp
AlbumConfig cfg;
cfg.layout        = AlbumLayout::UniformGrid;
cfg.mode          = AlbumMode::Display;
cfg.sizingMode    = AlbumSizingMode::ItemsPerRow;  // or ImageSize
cfg.itemsPerRow   = 4;
cfg.targetImageWidth = 220;   // used when sizingMode == ImageSize
cfg.pinchItemsPerRow    = true;   // two fingers change itemsPerRow (default off) ...
cfg.pinchMinItemsPerRow = 3;      // ... between these two
cfg.pinchMaxItemsPerRow = 7;
cfg.wholeAtOnePerRow    = true;   // Uniform Grid, one per row: each picture in its own proportions (default off)
cfg.holdToSelect     = true;      // a finger's hold on a tile starts selecting (default off)
cfg.fastScrollHandle = true;      // a handle a finger can drag, not the thin bar (default off)
cfg.fastScrollHideMs = 1500;      // it hides this long after a scroll; 0 = always there
cfg.sectionHeaderHeight  = 40;    // px; the texts are sectionFontSize points
cfg.stickySectionHeaders = true;  // the current header stays at the top (default)
cfg.targetRowHeight  = 200;   // Justified row height / Filmstrip height
cfg.gap           = 10;
cfg.imageDisplay  = AlbumImageDisplay::Crop;        // Crop | Zoom | Stretch | Fit
cfg.zoomFactor    = 1.25f;                          // extra magnification for Zoom
cfg.actionDisplay = AlbumActionDisplay::OnHover;    // AlwaysVisible | OnHover | ContextMenu | Hidden
cfg.actionAnchor  = AlbumActionAnchor::TopRightImage;     // which corner the icons hug (see below)
cfg.actionButtonSize = 28.0f;                       // diameter / side of each action button (px)
cfg.actionIconBackground = AlbumActionIconBackground::Round;  // Round | Square | RoundedSquare
cfg.actionIconBgColor = Color(0, 0, 0, 120);        // backing colour behind the glyph
cfg.showMenuIcon  = true;                           // ContextMenu: draw a kebab (⋮)
cfg.captionPlacement = AlbumCaptionPlacement::BelowImage;  // BelowImage | OverlayBottom | Hidden
cfg.backgroundColor     = Color(245, 245, 247, 255);
cfg.itemBackgroundColor = Color(255, 255, 255, 255);
cfg.showBorder    = true;
cfg.borderColor   = Color(208, 208, 214, 255);
cfg.borderWidth   = 1.0f;
cfg.cornerRadius  = 6.0f;          // tile frame corner radius
cfg.imageCornerRadius = -1.0f;     // image corners: <0 follow tile · 0 square · >0 explicit
cfg.linkColor     = Color(26, 115, 232, 255);  // subtitle-link colour (items with a `link`)
cfg.linkUnderline = true;
cfg.dropShadow    = true;
cfg.videoPosterFrames  = true;     // Video tiles without a cover extract one (default)
cfg.videoPosterMaxSize = 640;      // longest edge of the cached poster frame, px
cfg.videoPosterTimeSec = -1.0f;    // where to grab it; <0 = auto (~10% in, max 1s)
album->SetConfig(cfg);
```

Convenience setters: `SetLayout`, `SetMode`, `SetImageDisplay`,
`SetActionDisplay`, `SetItemsPerRow`, `SetTargetImageSize`.

### Section headers

Items next to each other with the same `section` stand together under a header
that reads it, with `sectionDetail` (a place, a count) at the right end where
there is room for both. While its items scroll by, the header stays at the top
and the next one pushes it out (`stickySectionHeaders`); a tap on a header
clicks nothing. An item without a section gets no header. Section headers work
in the Uniform Grid, Cards, Justified and Masonry layouts; Mosaic and Filmstrip
leave them out.

The album compares the texts and does not sort: hand the items over in order.
`SetItemSections` groups what is already there anew - days to months, say -
and keeps the item at the top of the view, and the selection, where they are:

```cpp
// the app knows each photo's date by its id
std::function<std::string(const std::string&)> monthOf = [](const std::string& id) {
    return id < "2026-12" ? std::string("November 2026") : std::string("December 2026");
};
album->SetItemSections([monthOf](const AlbumItem& item) {
    return AlbumSection{monthOf(item.id), ""};
});
```

An item the user drags to another section (edit modes) keeps its own `section`
and splits that section in two; an app that wants it to join sets the sections
again in `onItemsReordered`.

### Image fit

| `AlbumImageDisplay` | Mapping | Notes |
| --- | --- | --- |
| `Crop` | Cover + crop | Keeps aspect; the `focusPoint` chooses which part survives the crop. |
| `Zoom` | Cover × `zoomFactor` | Like Crop but magnified further around the focus point. |
| `Stretch` | Fill | Distorts the image to the exact cell. |
| `Fit` | Contain | Whole image, letterboxed onto the item background. |

### Hover video preview

Resting the cursor on a **Video** tile can play a short muted inline preview of
the clip (`AlbumItem::mediaPath`) in place of its static poster frame — the
YouTube / file-browser hover behaviour. Opt in per album:

```cpp
cfg.videoHoverPreview          = true;   // off by default
cfg.hoverPreviewDelayMs        = 400;    // cursor dwell before playback starts
cfg.hoverPreviewDurationSec    = 5.0f;   // preview length; 0 = play while hovered
cfg.hoverPreviewLoop           = false;  // restart clips shorter than the duration
cfg.hoverPreviewStartOffsetSec = 0.0f;   // skip into the clip (e.g. past intro black)
cfg.hoverPreviewMuted          = true;   // previews are silent unless opted in
cfg.hoverPreviewFps            = 24;     // frame-poll / repaint cadence
```

Playback starts only after the dwell delay, so a cursor merely crossing the
grid never opens a decoder; until the first frame arrives the poster stays, and
when the preview ends (duration elapsed, clip over, or the cursor leaves) the
poster returns. One decode session exists at a time. Activating a tile — click,
double-click, an action icon or a context-menu action — also ends the preview
before the app callback runs, and previews only play while the album's window
is the application's focused window: when a click opens the full video in its
own window the cursor typically still rests on the tile, and both rules
together guarantee the inline preview never plays alongside the real player.
The preview frame is
fitted exactly like the thumbnail (`imageDisplay`, focus point, hover zoom) so
nothing jumps when it starts or ends. Requires a real video backend
(`ULTRACANVAS_ENABLE_VIDEO`); with the null backend the static thumbnail simply
stays. The engine behind it, `UltraCanvasVideoHoverPreview`
(`include/UltraCanvasVideoHoverPreview.h`), is reusable by any widget that
paints video covers.

### Hover animation preview (GIF / animated WebP)

Resting the cursor on a tile whose bitmap is an **animated image** (GIF,
animated WebP) can play the animation in place of its static first frame — the
same interaction as the video hover preview, sharing its dwell / duration /
loop knobs. Opt in per album:

```cpp
cfg.animationHoverPreview   = true;   // off by default
cfg.hoverPreviewDelayMs     = 400;    // shared: cursor dwell before playback
cfg.hoverPreviewDurationSec = 5.0f;   // shared: preview length; 0 = while hovered
cfg.hoverPreviewLoop        = false;  // shared: true overrides a finite file loop count
```

Frame timing comes from the file itself (per-frame delays stepped by
`UCImageAnimationController`), still images are unaffected, and the full frame
decode is deferred until the dwell delay elapses so a cursor merely crossing
the grid never pays for it. The animation frame is fitted exactly like the
thumbnail (`imageDisplay`, focus point, hover zoom) so nothing jumps when the
preview starts or ends; when it ends (duration elapsed, finite loop count
exhausted, or the cursor leaves) the static first frame returns. Unlike the
video preview no extra backend is required — any build that decodes the image
format can play it.

### Actions & modes

```cpp
struct AlbumAction {
    std::string id, label, iconPath;
    bool inDisplay = true, inUserEdit = true, inAdmin = true;  // per-mode gating
    std::function<void(size_t index)> onTrigger;
};

AlbumAction del;
del.id = "delete"; del.label = "Delete"; del.iconPath = "media/icons/trash.png";
del.inDisplay = false;                 // hidden from visitors
del.onTrigger = [album](size_t i){ album->RemoveItem(i); };
album->AddAction(del);
```

`AlbumMode` selects which actions are offered and whether tiles can be reordered:

- `Display` — visitor: view only, click opens / plays an item.
- `UserEdit` — owner: drag tiles to reorder, owner actions, selection.
- `Admin` — everything in `UserEdit` plus admin-only moderation actions.

`AlbumActionDisplay` controls how the visible actions surface:
`AlwaysVisible` (always painted), `OnHover` (shown while hovered),
`ContextMenu` (right-click popup, with an optional kebab icon via
`showMenuIcon`), or `Hidden`.

`AlbumActionAnchor` (`cfg.actionAnchor`) chooses which corner the kebab / action
buttons hug. Four anchors sit on the **image** and four on the **caption text
block** beneath it; a button row grows horizontally away from the anchored
corner. The text-block anchors fall back to the image when there is no
below-image caption strip (overlay / hidden captions).

| Image | Text block |
| --- | --- |
| `TopLeftImage` · `TopRightImage` | `TopLeftTextBlock` · `TopRightTextBlock` |
| `BottomLeftImage` · `BottomRightImage` | `BottomLeftTextBlock` · `BottomRightTextBlock` |

Each icon's size is `cfg.actionButtonSize` (px). The translucent backing behind
the glyph is set by `cfg.actionIconBackground` — `Round` (circle), `Square`, or
`RoundedSquare` — in `cfg.actionIconBgColor`.

### Image corners

`cfg.cornerRadius` rounds the tile frame; `cfg.imageCornerRadius` rounds the
image independently: `< 0` follows the tile radius (default), `0` gives **square**
image corners, `> 0` sets an explicit radius. When a caption strip sits below the
image, only the image's top corners are rounded so the curve is not cut into the
middle of the tile. The frame is the outer bound, so for fully square images set
`cornerRadius = 0` as well (the demo's "Square" option flattens both).

### Subtitle links

Give an item a `link` and its subtitle row is drawn as a clickable link
(`linkColor`, underlined when `linkUnderline`). Clicking the link fires
`onLinkClicked(index)` instead of selecting the tile, and the cursor turns into a
hand over it. An optional `linkIconPath` paints an icon (e.g. a YouTube badge)
before the link text; the icon is part of the clickable hit area.

```cpp
AlbumItem it;
it.title    = "Mountain Dawn";
it.subtitle = "naturepix.example";                 // shown as a link…
it.link     = "https://naturepix.example/dawn";    // …because link is set
album->AddItem(it);

// A video linking to YouTube, with a YouTube badge before the link text:
AlbumItem yt;
yt.title        = "Lola Lexy - No kings";
yt.subtitle     = "youtube.com";
yt.mediaType    = AlbumMediaType::Video;
yt.mediaPath    = "media/videos/Lola Lexy - No kings.mp4";
yt.link         = "https://www.youtube.com/watch?v=Tl15Os47lG0";
yt.linkIconPath = "media/icons/youtube.svg";

// No thumbnailPath: the album extracts the tile's cover from the clip itself
// (see "Automatic video poster frames" above).
album->AddItem(yt);

album->onLinkClicked = [album](size_t i){
    OpenURL(album->GetItems()[i].link);    // UltraCanvasUtils.h
};
```

### Events

```cpp
std::function<void(size_t)> onItemClicked;       // single click / tap
std::function<void(size_t)> onItemPressed;       // the left button down on a tile, before anything is decided
std::function<void(size_t)> onItemActivated;     // double click: open / play
std::function<void(size_t,size_t)> onItemsReordered;  // (from, to) — edit modes
std::function<void(size_t)> onItemRemoved;       // after RemoveItem
std::function<void(const std::vector<size_t>&)> onSelectionChanged;
std::function<void(bool)> onSelectingChanged;     // the selecting state began / ended
std::function<void(int)> onItemsPerRowPinched;   // a pinch changed the items per row to this many
std::function<void(size_t)> onThumbnailNeeded;   // a tile in view has no thumbnail (called while painting)
std::function<void(size_t, int)> onSharperThumbnailNeeded;   // ... or one too small for how large it is drawn: the side needed
std::function<std::string(size_t)> fastScrollLabel;  // what the handle's label reads for the item at the top
```

## Interaction

- **Click** a tile → `onItemClicked` (and toggles selection in edit/admin when `allowSelection`).
- **Double-click** → `onItemActivated` (open / play).
- **Right-click** (or the kebab icon) → per-item action menu.
- **Drag** a tile (edit / admin) → reorder; fires `onItemsReordered`.
- **Press** a tile → `onItemPressed(index)`, before a click or a reorder
  is decided, in every mode. An app that carries the tile's drag itself -
  a media bin whose tiles land on a timeline, the way the app carries a
  drag from a button's press - arms it here and, once its drag has
  started, calls `ReleaseDrag()`: the album forgets the press, so neither
  a click nor a reorder follows it. (The album's own hand-over,
  `onItemDraggedOut`, went in 1.11.0: it needed an edit mode and the
  album's reorder to run first.)

  ```cpp
  size_t pressedTile = 0;   // the app's own drag is armed from here
  album->onItemPressed = [&](size_t index) { pressedTile = index; };
  // ... and where the app's drag starts, after the pointer moved away:
  album->ReleaseDrag();
  ```
- **Mouse wheel** → scroll (vertical for grids, horizontal for the filmstrip).
- **Finger drag** (a touch screen) → scroll, the content following the
  finger along the album's own axis (down for the grids, across for the
  filmstrip); a fast release flings it on, and a press stops the fling. A
  drag that starts on the album's scrollbar moves the thumb instead, and in
  the edit modes a drag that starts on a tile reorders it, as a mouse's drag
  does. A tap still clicks. The album answers the application's finger-drag
  scrolling itself (`CanScrollByTouch`, `ScrollByTouch`, `ClaimsTouchDrag`),
  because it keeps its own scroll position rather than a container's
  scrollbars; `GetScrollPosition()` reads that position (x for the
  filmstrip, y for the other layouts).
- **Pinch** (two fingers on a touch screen, with `pinchItemsPerRow` on) →
  fingers apart for fewer, larger tiles, together for more, smaller ones,
  between `pinchMinItemsPerRow` and `pinchMaxItemsPerRow`. The item between
  the fingers stays between them. It works in the layouts built from columns
  (Uniform Grid, Cards, Masonry, Mosaic); over a Justified album or a
  Filmstrip the pinch goes on to the parent. With
  `AlbumSizingMode::ImageSize` it goes on from the columns that size gives
  and switches to `ItemsPerRow`. The second finger landing ends the first
  one's press, so the photo under it is not clicked. The pinch is off by
  default, because it changes a setting the app may show or store -
  `onItemsPerRowPinched` hands over each new count:

  ```cpp
  AlbumConfig pinchable = album->GetConfig();
  pinchable.pinchItemsPerRow = true;
  album->SetConfig(pinchable);
  int savedColumns = pinchable.itemsPerRow;
  album->onItemsPerRowPinched = [&](int perRow) { savedColumns = perRow; };
  ```
- **Fast-scroll handle** (with `fastScrollHandle` on, in the layouts that
  scroll down) → it shows while the album scrolls; dragged, it runs through
  the whole album, and a label beside it says where: what `fastScrollLabel`
  answers for the item at the top, or else that item's section. It hides
  `fastScrollHideMs` after the last scroll, and a hidden handle takes no press.
- **Hold** a tile (a touch screen, with `holdToSelect` on) → selects it and
  starts the selecting state, in every mode and in place of the item menu; the
  finger dragged on selects the tiles in between, gives them up again when it
  goes back, and scrolls the album near its edges. Begun on a selected tile,
  the drag takes tiles out. While selecting, every tile shows a check mark and
  a tap checks or unchecks it instead of clicking. An app begins and ends the
  same state itself with `BeginSelecting()` and `EndSelecting()`, which clears
  the selection; `SelectAll()` selects every item:

  ```cpp
  AlbumConfig phone = album->GetConfig();
  phone.fastScrollHandle = true;
  phone.holdToSelect     = true;
  album->SetConfig(phone);
  album->fastScrollLabel = [&](size_t index) { return album->GetItems()[index].section; };
  bool selectionBar = false;   // the app's Share / Delete bar
  album->onSelectingChanged = [&](bool on) { selectionBar = on; };
  ```

## Demo

The demo page (`Apps/DemoApp/UltraCanvasAlbumExamples.cpp`, Widgets → Album)
shows a mixed photo/video/music album with button rows to switch the layout
design, image-fit mode, viewer mode, action-icon display, items-per-row and
caption placement at runtime. "Phone view" groups the items by kind under
headers and turns on the fast-scroll handle and hold-to-select.
