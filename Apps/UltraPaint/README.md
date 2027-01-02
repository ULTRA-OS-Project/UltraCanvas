# UltraPaint

Bitmap editor built on the UltraCanvas framework: layers, selections,
brushes and shapes on the framework's raster-editing layer
([`UltraCanvasPaintSurface.md`](../../Docs/UltraCanvas/UltraCanvasPaintSurface.md)),
adjustments and filters through
[PixelFX](../../Docs/Modules/PixelFX/README.md) (libvips).

This app versions itself: [`Docs/UltraPaint/CHANGELOG.md`](../../Docs/UltraPaint/CHANGELOG.md).
The investigation of what the framework lacked before it could host an
editor is [`Docs/UltraPaint/FeatureGapAnalysis.md`](../../Docs/UltraPaint/FeatureGapAnalysis.md).

## Layout

```
 menu bar:  File  Edit  Image  Layer  Select  Adjust  Filter  View  Help
 toolbar:   new open save | undo redo | new layer export | the active tool's commands
 ┌────┬──────────────────────────────────────┬──────────────────┐
 │    │ [photo.jpg ×] [Untitled 2 •×] [+]    │ Colour           │
 │tool│                                      │                  │
 │pal-│         paint surface                │  picker, palettes│
 │ette│   (zoom, pan, grid, marching ants)   │ Tool Options     │
 │    │                                      │ Layers           │
 └────┴──────────────────────────────────────┴──────────────────┘
 status: pointer x,y | size, layers | hint                 zoom- 100 % zoom+ | fit 1:1
```

### Images in tabs

A window holds several images, one tab each, in the strip over the canvas
(`UltraCanvasTabbedContainer` with its pages in the canvas area). Each tab
has its own paint surface, so it keeps its zoom and scroll; the panels, the
title and the tools follow the tab on show. *File ▸ New*, *Open*, *Paste as
New Image* and *Open in new tab* on a dropped image each add a tab - nothing
open is replaced, so none of them asks to discard changes. The **+** at the
end of the strip shows the start page in a tab of its own.

### The start page

While no image is open - when a window starts without files, and once its
last tab has closed - the canvas area shows the start page instead of a blank
canvas: three buttons, one under the other in the middle, each in a pastel of
its own.

- **Create new bitmap** - the *New Image* dialog (size, background).
- **Paste image** - the picture on the clipboard (or an image file copied in a
  file manager) as a new image; with nothing to paste it offers the image
  copied last. `Ctrl+V` does the same while the start page shows.
- **Clipboard history** - the 20 images copied last, from the ULTRA OS
  clipboard history (`UltraCanvasClipboardHistory`, kept by UltraDesktop and
  UltraClipboard), as thumbnails with their size; the tooltip says when each
  was copied. A click opens that image as a new image. Builds without the
  clipboard history have no such button.

The first image made, pasted or opened takes the start page's place; the
commands that work on an image do nothing until then. Files dropped anywhere
on the window while the start page shows open as a drop on the canvas does.

With images open, the **+** at the end of the tab strip shows the same page in
a tab named *New Image*. The image made, pasted or opened there takes that
tab; another tab, or its **×**, leaves it with nothing made. There is one such
tab at most - **+** goes back to it - and it goes with the last image.

The tab of the image on show is a filled capsule in the accent colour. Five
other looks are in *Edit > Settings > Display > Tab style*, each shown by an
example: outlined capsule, boxes, a line below or above the open tab, rounded
tabs. A pick shows at once in every UltraPaint window (`display.tabs.design`
in the settings file; the framework's `UltraCanvasTabDesign`).

A dot on a tab marks unsaved changes. Its **×**, or *File ▸ Close Tab*
(`Ctrl+W`), closes it. With unsaved changes it asks **Save**, **Don't save**
or **Cancel**: Save writes the image first (to its file, or through *Save
As* for an untitled one) and closes the tab once it is saved - a save
cancelled or failed keeps the tab. A tab that is not on show is brought to
the front before it closes, and one without changes asked about ("Close
*name*?"), so you see the image going; the last tab closing brings
back the start page. `Ctrl+Tab` / `Ctrl+Shift+Tab` go to the
next and previous tab, and a tab can be dragged to another place in the
strip. Closing the window - or *File ▸ Quit* (`Ctrl+Q`), for every window -
brings each image with unsaved changes to the front in turn and asks
**Save**, **Don't save** or **Cancel** about it; Cancel, or a save that is
cancelled or fails, keeps everything open and as it was.

**When UltraPaint cannot ask.** Every three minutes UltraPaint keeps a copy of
each image changed since its last copy, in every window, so a crash or a power
cut costs the last few minutes at most; the work goes on meanwhile. At a logout,
restart or shutdown nobody is there to answer either: told to quit by the system,
by a newer UltraPaint that takes over, by an installer (Windows), or left without
a display (Linux), it brings the copies up to date first. The next start offers them: **Open** opens
each in a tab, unsaved and with the file it belongs to, **Delete** throws them
away, **Not now** asks again at the next start. A copy has the layers and the text
of the image, not its undo steps, and a password-protected image is protected
in its copy too. The preview of an open filter window is not in it, a text
being typed is. It stays until the image has been saved or closed without
saving. If the image's file has been written in the meantime, the unsaved
version opens as a new image, so *Save* does not put it over the newer file.
The copies are `.ucd` files in `~/.local/share/UltraPaint/Recovery` (on
Windows under `%LOCALAPPDATA%`, on macOS under `~/Library/Application
Support`). When writing them takes Windows more than five seconds, its shutdown
screen shows that UltraPaint is saving; *Shut down anyway* there leaves the last
of the timed copies.

The colour picker has a list of designs in its corner - colour circle,
slider and square, colour rectangle, or colour and brightness sliders - and
folds its channels (the HSV / HSL / RGB tabs and sliders) away under
*Channels*. It is as tall as what it shows, so the panels below move up and
down with it, and it opens with the design and the channels it was left with
(`picker.design` and `picker.channels` in the settings file).

Under the picker are the colour palettes, one row of swatches each. A click
on a swatch picks its colour; a right click opens a small picker that changes
that one entry (*Revert* puts it back). The **+** at the end of the last row
opens a gallery of colour schemes - basics, moods, design systems, retro
machines and indexed palettes up to 256 colours for a GIF - and a scheme's
own **+** adds it as another row. With several rows each one ends in a **−**
that takes it away. The rows, edited colours included, are kept in the
settings file (`picker.palettes`).

## Tools

The palette groups tools of a kind on one button: resting the pointer on it
folds out a bar beside it with the whole group, and a click there picks a
tool; a click on the button itself picks the tool it shows. A small triangle
in a button's corner marks a group. Top to bottom:

| Button | Tools |
|---|---|
| Select | Rectangle Select, Ellipse Select, Lasso, Magic Wand |
| Pen | Paintbrush, Pencil, Airbrush |
| Lines | Line, Polyline, Arrow, Curve |
| Shapes | Rectangle, Ellipse |
| Morph | Smudge, Clone Stamp |
| Shading | Dodge, Burn |
| Move, Crop, Eyedropper, Eraser | one tool each |
| Fill | Fill, Gradient |
| Text | Text |
| View | Zoom, Pan |

With an *adaptive* toolbar (the default) a group's button shows the tool last
picked from it; with a *static* one it always shows the group's main tool -
the first of the row above - and the bar marks the tool in use
(*Edit > Settings > Display > Tool palette*). The groups are `PaletteGroups()`
in `UltraPaintWindow.cpp`; the fold-out is the framework's
[`UltraCanvasToolGroupButton`](../../Docs/UltraCanvas/UltraCanvasToolGroupButton.md).

| Tool | Key | Notes |
|---|---|---|
| Move | M | Drags the selected pixels (or the whole layer) |
| Rectangle / Ellipse Select | R / E | Shift adds, Alt subtracts, Shift+Alt intersects, Ctrl constrains; feather in the options. The rectangle shows the mouse pointer magnification glass (below) |
| Lasso | L | Free-hand outline |
| Magic Wand | W | Tolerance, contiguous / global, sample merged |
| Crop | C | Drag, then Enter, double-click or *Image > Crop to Selection* (Escape cancels) |
| Eyedropper | I | Left = foreground, right = background; point or averaged sample, merged or layer |
| Pencil | N | Hard, aliased pixels |
| Paintbrush | B | Size, hardness, opacity, flow, spacing, round / square, pressure |
| Airbrush | A | Soft, low flow |
| Eraser | Shift+X | To transparency (plain `X` swaps the colours) |
| Clone Stamp | S | Ctrl+click sets the source |
| Smudge | U | Drags colour along |
| Dodge / Burn | O / K | Lighten / darken |
| Fill | F | Flood fill: mode (Normal / Replace), tolerance, contiguous, sample merged, opacity |
| Gradient | G | Foreground → background; linear, radial, reflected |
| Line / Rectangle / Ellipse | D / Q / P | Outline in the foreground colour, fill in the background colour, anti-aliased, Shift constrains |
| Polyline | Y | Click to add corners; double-click or Enter ends it, a click on the first corner closes it (filled in the background colour with *Fill a closed shape*). Backspace takes the last corner back, Escape cancels, Shift constrains each segment to 45° |
| Arrow | V | Drag from the tail to the tip: a filled head at the tip, or at both ends. *Head size* in pixels, never less than three times the line width |
| Curve | J | Drag a straight line, then drag or click twice to bend it - the first bend pulls the whole curve, the second its far half. Enter keeps it as it is, Escape cancels |
| Text | T | Type on the image: a click starts a text, a drag a box its lines wrap in, a click on a text edits it. The **text bar** under the toolbar (the framework's `UltraCanvasTextFormatBar`, as in ArtCreator) sets the font - the framework's font list: the fonts the image's texts use, the ones chosen last (kept in UltraPaint's settings), then every installed font, each shown in itself with its format's icon, and beside a family with Light, Condensed or Black styles those styles (one chosen is the family with Bold and Italic) - size, bold, italic, underline, strikethrough, alignment, line spacing and letter spacing; the colour is the foreground colour. Kept as a **text layer** until merged - see below |
| Zoom | Z | Click in, Alt/right-click out |
| Pan | H | Space+drag works with every tool |

### The toolbar follows the tool

After *Export* the toolbar shows the commands that go with the tool in use, so
they are one click away instead of in a menu:

| Tool | Its commands on the toolbar |
|---|---|
| Rectangle / Ellipse Select, Lasso, Magic Wand | Crop to Selection, Flip Horizontal, Flip Vertical; Cut, Copy, Delete, Fill with Foreground; Select All, Deselect, Invert; Feather, Grow, Shrink |
| Move | Flip Horizontal, Flip Vertical; Duplicate Layer, Move Up, Move Down, Merge Down |
| Crop | Crop to Selection (applies the rectangle being dragged); Flip, Rotate 90° left / right, Rotate 180°, Straighten; Scale Image, Canvas Size |
| Pencil, Paintbrush, Airbrush, Eyedropper, lines and shapes | Swap colours, Default colours |
| Fill, Gradient | Fill with Foreground, Fill with Background; Swap colours, Default colours |
| Eraser | Delete, Colour to Alpha |
| Clone Stamp, Smudge | Gaussian Blur, Sharpen, Despeckle |
| Dodge, Burn | Brightness / Contrast, Levels, Curves (the [Adjust panel](#the-adjust-panel), at that section) |
| Text | Edit Text, Rasterize Layer |
| Zoom, Pan | none of their own: the [zoom buttons](#zoom) are always in the status bar |

A command that has nothing to work on is greyed: Crop, Deselect, Feather, Grow
and Shrink without a selection, the text ones without a text layer, all of them
on the start page. The **mirror buttons** mirror the selected pixels in place
when something is selected (*Flip Selection Horizontally / Vertically*, one undo
step), and the whole image otherwise; *Image > Flip* always turns the whole
image. In a window too narrow for them all, the last ones go into the menu of
the arrow at its end. The lists are `ToolActionIds()` in `UltraPaintWindow.cpp`.

### Zoom

The zoom sits at the right end of the status bar: zoom out, the zoom in
percent, zoom in; then the whole image in the window (`Ctrl+0`) and 1:1, one
image pixel per screen pixel (`Ctrl+1`). A click there leaves the keys with the
canvas, so Space+drag pans at once. The buttons are greyed on the start page.

`[` and `]` change the brush size; `X` swaps the colours, `Shift+D` resets
them; the wheel zooms about the pointer, `Ctrl+0` fits, `Ctrl+1` is 100 %.

The icons are line drawings in sets, each sharp at the size it is drawn
for: `media/icons/ultrapaint/28/` on a 28-unit grid for the palette's flat
36 px buttons, `media/icons/ultrapaint/` on a 24-unit grid for the toolbar's
24 px, and
`media/icons/ultrapaint/16/` on a 16-unit grid with 1 px lines for the menus,
where every entry has one (an adjustment's or a filter's is named by its
id: `16/gaussian-blur.svg`). Straight edges sit on whole pixels, and a
selection's marching ants have gaps of 3 px or more, so they stay apart at
16 px. Where the window is too short for every tool the palette scrolls (the
wheel, or the hints at its ends).

### Filling with a transparent colour

The Fill tool's *Mode* says what the colour does to the pixels it lands on:

| Mode | What a fill does |
|---|---|
| Normal | Paints over them. The colour's alpha only says how much of it shows, so alpha 0 changes nothing - the status bar says so instead of ignoring the click |
| Replace | Puts the colour in their place, alpha included. Alpha 0 makes the area transparent, and the checkerboard shows through; alpha 128 leaves it half transparent in that colour |

For an opaque colour the two are the same. *Opacity* applies to both: at
0.5, Replace takes the area half way to the colour. The colour's alpha is
the *A* slider of the colour panel (the last two digits of *Hex*). A
transparent area is saved as such in a format with alpha (PNG, WebP, TIFF,
`.ucd`, `.ucraster`); a JPEG has none.

### Text layers

The Text tool types **on the canvas**: the words appear where they will be,
in their font, size and colour, at the zoom of the view - the editor is the
framework's WYSIWYG element (`UltraCanvasRichTextEdit`) laid over the image,
and the text layer is drawn by that same element, so what is typed is
exactly what the layer gets.

| Do | How |
|---|---|
| Start a text | Click: the lines wrap at the image's right edge. Drag: a box, and the lines wrap at its width |
| Format it | The tool options: *Font* (the image's fonts, the recent ones and every font installed on the system - type the first letters in the open list to jump to one), *Size* in pixels, *Bold*, *Italic*, *Underline*, *Align* (left, centre, right); the colour is the foreground colour. With text selected they change the selection, otherwise what is typed next - so one text can mix fonts, sizes and colours. Ctrl+B / Ctrl+I / Ctrl+U work while typing |
| Finish it | Escape, Ctrl+Enter, a click outside the text, another tool or any command. The text becomes a text layer, one undo step ("Text"); nothing typed adds nothing |
| Edit it later | With the Text tool, click in its box (the Text tool shows every text's box dashed), or *Layer > Edit Text*. Emptying it removes the layer |
| Change it whole | With the Text tool and a text layer active (not typing), the text bar and the foreground colour apply to all of it |
| Space it | Line spacing is a percentage of each line's largest letters, so a word made larger opens its line up; letter spacing (pixels) is the whole text's. Both are kept in the project and in a *.ucd |
| Move it | The Move tool moves a text layer as text (without a selection): it is drawn again where it lands |

A text layer is marked with a "T" in the Layers panel and **stays editable
until it is merged** - *Merge Down* and *Flatten* make it pixels, as do
*Image > Scale / Flip / Rotate / Straighten*; a canvas resize or a crop moves it along
and keeps it text. Painting on it with a brush, a fill or a shape, or running
a filter, an adjustment, *Fill* or *Delete* on it, asks first whether to
**rasterize** it (*Layer > Rasterize Layer* does that directly); Undo makes it
text again. The two layered formats keep text layers as text - a `.ucd`
UltraCanvas layered image as a text frame, a `.ucraster` project as an
OpenDocument text beside the layer's PNG - while every flat format (PNG,
JPEG, ...) holds the text as the pixels it shows.

## Menus

- **File:** New (presets, background; in a new tab), New Window, Open (in a
  new tab), Import Image (merge into this image or open it in a new tab),
  Save, Save As, Export with Options (see *Files*), Password
  Protection (see *Files*), Close Tab, Next / Previous Tab, Quit.
- **Edit:** Undo / Redo, Cut, Copy, Copy Merged, Paste as New Layer, Paste
  as New Image, Paste Last Copied Image (Ctrl+Alt+V), Delete, Fill with
  Foreground / Background, Settings. When Paste finds no picture on the
  clipboard - text was copied after it - it offers the newest image of the
  clipboard history UltraDesktop keeps, saying when it was copied; Paste
  Last Copied Image takes it without asking. Settings opens the settings
  window: *Display > Mouse pointer magnification glass* - on or off, 2x
  to 6x (5x by default), and the size of the glass (100-400 px) -, *Display >
  Tab style* - how the tabs of the open images look (see *Images in tabs*) -
  and *Display > Tool palette* - an adaptive toolbar (a group's button shows the tool last
  picked) or a static one (always the group's main tool). A change applies
  at once and is saved to `~/.config/UltraCanvas/UltraPaint/config.ini` (the
  platform's settings folder elsewhere); *Restore defaults* restores the
  page shown.
- **Image:** Scale Image, Canvas Size (with anchor), Crop to Selection
  (applies the Crop tool's rectangle when that tool is holding one,
  otherwise crops to the selection),
  Flip, Rotate, Straighten, Flatten. *Straighten* turns a page that was
  scanned or photographed askew upright, by its lines of text, rules and edges
  and up to 15 degrees either way; the status bar says by how much. All layers
  turn together and the image keeps its size; the corners take the colour of
  the paper, or stay transparent on a layer that has transparency. A picture
  without such lines, as most photos, is left as it is.
- **Layer:** New, Duplicate, Delete, Merge Down, Move Up / Down, Edit Text
  (the active text layer, on the canvas), Rasterize Layer (a text layer
  becomes pixels), Properties (name, opacity, blend mode, visibility, lock). In the Layers
  panel a click selects a layer and a double-click on its name renames it in
  place (Enter or a click elsewhere keeps the name, Escape the old one; undo
  takes a rename back).
- **Select:** All, None, Invert, From Layer Alpha, Feather, Grow, Shrink.
- **Adjust:** no list - choosing it puts the [Adjust panel](#the-adjust-panel)
  in the place of the colour, tool option and layer cards (and choosing it
  again, or *Back to Tools*, brings them back). `Ctrl+M` opens it at Curves.
- **Filter:** Gaussian / Box / Motion Blur, Median; Sharpen, Unsharp Mask;
  Sobel, Laplacian, Canny, Emboss, Find Edges; Add Noise, Despeckle;
  Pixelate, Oil Paint; Erode, Dilate.
- **View:** zoom commands, pixel grid, selection outline.

**Enter and Escape in the windows.** In every window that asks for values - New
Image, Scale Image, Canvas Size, Layer Properties, Password Protection, a
dropped image's Open window, a filter's settings - Enter is the button in the
accent colour and Escape is *Cancel*. A number being typed counts: Enter takes
it. With an open list the keys belong to the list, and with *Cancel* focused
Enter is Cancel.

**The mouse pointer magnification glass.** While the Rectangle Select tool
is active, a small square view sits in a corner of the canvas and shows the
pixels around the pointer at two to six times the view's own zoom, five
unless changed in the settings. The pixel under the pointer is the one at its
centre: a translucent diagonal crosshair runs up to that pixel's corners and
leaves the pixel itself clear, so a selection starts and ends on the exact
pixel.
The rubber band, the selection outline and the pixel grid show in it too.
It keeps out of the way: when the pointer comes within 48 px of it, it moves
to the corner farthest from the pointer, and it takes no clicks, so a drag
can pass under it.

Every filter with parameters opens a dialog with sliders, a Preview toggle
and OK / Cancel; the preview runs on the canvas itself and is one undo entry
once accepted. Filters and adjustments respect the selection. The catalogue
is data in `UltraPaintFilters.cpp` — one entry per filter; the Filter menu
and the Adjust panel are generated from it.

### The Adjust panel

Every adjustment of the image in one column beside it, so none has to be
found in a menu and opened in a window of its own:

```
 Adjust                            [ Back to Tools ]
 +------------------------------------------------+
 | histogram: lightness behind red, green, blue    |   stays in view
 | [ All | R | G | B | Lightness ]                 |
 +------------------------------------------------+
 [ Auto ] [ Equalize ]  [ Grey ] [ Sepia ]  [ Invert ]
 v Light      Brightness, Contrast, Gamma
 v Colour     Hue, Saturation, Lightness
 > Tint       Strength, and the colour in a colour picker
 > Levels     input black / white, gamma, output black / white
 > Curves     the curve editor, RGB or one channel
 > Effects    Posterize, Threshold, Solarize - each with its switch
 > Colour to Alpha                                     the sections scroll
 2 adjustments
 [        Reset        ] [        Apply        ]       stays in view
```

- **Move a control and the picture follows**, while a slider is dragged
  too. Several adjustments are shown together: the panel holds a stack of
  them and previews the whole stack.
- **Apply** makes what is shown part of the picture as one step to undo
  (named after the adjustment when it is one, *Adjustments* otherwise) and
  puts the controls back, ready for the next round. **Reset** drops
  everything; a section's own *Reset*, in its header while the section
  changes something, drops that section alone.
- A value off its neutral setting is written in the accent colour, its
  section says *changed*, and the foot of the panel counts the adjustments.
- **The histogram** counts the picture as it is shown, the preview included,
  so it moves with the sliders: red, green and blue over the overall
  lightness, or one of the four alone. A pile-up at pure black or pure white
  is cut off at the top instead of flattening the rest. A large picture is
  counted from a sample (every k-th pixel, about 600,000 of them).
- The one-click buttons (Auto Contrast, Equalize, Desaturate, Sepia, Invert)
  are switches: pressed, they are part of the stack; pressed again, out.
- The adjustments are applied in one fixed order, whatever order they were
  set in: Auto Contrast and Equalize first, then Levels, Brightness /
  Contrast, Gamma, Curves, Hue / Saturation, the effects, Desaturate, Sepia,
  Invert, Tint, and Colour to Alpha last.
- Another tab chosen with adjustments not applied: the image left gets its own
  colours back, and the adjustments show on the image that comes instead.
- Leaving the panel with adjustments not applied asks: apply them, drop
  them, or stay. Saving applies them first - the file holds what is shown.
- The image can still be painted on while the panel is open; the preview
  starts again from the picture as it then is.
- The panel opens the way it was left: the sections that were unfolded are
  unfolded again at the next start (`adjust.sections` in the settings file;
  *Light* and *Colour* until the panel has been used).

The panel's sections come from the catalogue: an adjustment added there
appears under *More* (or among the one-click buttons, when it has no
parameters) without a line in the panel. The stack - order, what counts as
a change, the one composed operation - is `UltraPaintAdjustments.{h,cpp}`,
tested without a window by `Tests/UltraPaintAdjustStackTest.cpp`.

### Tint

The Adjust panel's *Tint* section gives the image the hue of one colour:
shades of that colour alone at 100 %, a cast over the image's own colours
below it. Every pixel keeps its lightness, so black stays black, white stays
white and the panel's lightness histogram does not move; transparency is kept
too.

| Control | What it does |
|---|---|
| Strength % | How much of the tint is mixed in: 0 none, 100 the one colour in all its shades |
| the colour picker | The colour: the wheel, the *Hex* field, the numbers under *Channels*, or the eyedropper. Only its hue and its colourfulness count, not how light it is |

- The colour starts as the foreground colour. Black, white and greys have no
  hue to tint with, so a warm orange stands in for them.
- Picking a colour while the strength is 0 raises it to 50 %.
- *Reset* and *Apply* keep the colour picked, for the next image. It gives way
  to the foreground colour when that has changed since the panel was last
  opened.
- *Grey*, *Sepia* and *Invert* come before the tint, so a greyed or inverted
  image still takes the colour that was picked.

### Colour to Alpha

The Adjust panel's *Colour to Alpha* section turns one colour into
transparency across the layer — knocking a white page out from behind a
scanned logo, dropping a flat backdrop, or just fading a colour back.

| Control | What it does |
|---|---|
| Colour | The colour to key out: white, black, the foreground or the background colour (pick any colour as the foreground first, with the eyedropper straight off the canvas) |
| Tolerance | How far a pixel may be from that colour and still count as it (0–255, the same distance the magic wand and the fill use) |
| Softness | The width of the ramp past the tolerance. A few steps of softness is what keeps an anti-aliased edge smooth instead of jagged |
| Transparency % | How transparent the colour becomes: 100 removes it, 40 takes 40 % of its opacity away and leaves the rest |
| Remove colour fringe | Un-mixes the key colour out of the pixels left partly transparent, so a logo keyed off white keeps no white halo |

Alpha is only ever scaled down, so pixels that were already transparent stay
that way, and a layer with no transparency gains it. Like every other
adjustment it previews live, respects the selection and lands as one undo
entry.

For a hard-edged cut instead, the Magic Wand with *Contiguous* off selects
every pixel of a colour and `Del` erases them.

## Files

Opens and saves the formats the framework's FileLoader lists for this build
(`UltraCanvasFileLoader::GetSupportedLoadExtensions` / `AddImageSaveTypes`:
PNG, JPEG, WebP, AVIF, HEIC, TIFF, GIF, BMP, JXL, TGA, QOI, ICO, camera RAW,
… - whatever libvips and the framework's plugins read and write here), not
a list of its own. *Save* / *Save As* write the flattened image in the
format of the extension. *Save As* and *Export with Options* (Ctrl+E) ask for the
settings of a picture type - its quality, compression, transparency, the size
to write it at - with a preview of the file, in the framework's own window:
after the system's save window, which has no such settings. Cancel there
writes nothing. The settings are kept per format, and *Save* uses them.
*Export* writes a copy: the image stays with the file it has, its layers and
its unsaved changes included, and the next *Save* goes there. *Save As* goes
on with the new file.
Layered work is kept in one of the two **layered images** FileLoader lists:

- **`.ucd`, an UltraCanvas layered image** - the UCD 2.3 container
  (`Docs/UltraCanvas/UCD-FileFormat-v2.md`): every layer's pixels, name,
  visibility, lock, opacity and blend mode, a text layer's words as a text
  frame, the resolution and colour profile, and a thumbnail a file manager shows without opening the layers
  (UltraViewer shows the layers themselves, at full size); it can be
  password-protected (below);
- **`.ucraster`, an UltraPaint project** - a ZIP with `document.json` and one
  PNG per layer, and for a text layer its words as an OpenDocument text
  (`layers/<n>.odt`).

Both open with their layers, and their text layers as text again.

**Password protection.** *File > Password Protection...* gives the image a
password (typed twice): saved as a `.ucd`, the file is then encrypted with
it - UCD 2.2, an Argon2id key and XChaCha20-Poly1305 for every section - and
nothing in it opens without the password, which cannot be recovered. *Hide
the preview too* leaves the thumbnail out as well, so a file manager shows
nothing of the picture. The same dialog changes the password or removes the
protection; either takes effect at the next save. Opening a protected `.ucd`
(Open, a drop, the command line) asks for its password, and again if it is
not right; once open, *Save* keeps it protected. So does every other way a
file comes in: each protected file of a multi-file drop in turn, and a
protected file copied in a file manager and pasted - *Paste as New Layer*
or *Paste as New Image*, which keeps its password like the file opened. *Save* or *Save As* to any
other format says first that the file goes without the protection - only a
`.ucd` carries a password. Needs the framework built with libsodium
(UltraCrypt); without it the dialog says so and nothing is written
unprotected that was meant to be protected.

### Dropping a file on the canvas

A file dragged onto the canvas asks what to do with it rather than replacing
the open image:

| Answer | What happens |
|---|---|
| **Merge image** | it lands as a new layer, centred, with the Move tool selected. A bitmap bigger than the canvas offers *Scale to fit the canvas*, ticked by default — otherwise it would be cropped to the canvas without saying so |
| **Open in new tab** | it gets a tab of its own; the current image is untouched |
| **Cancel** | nothing happens |

Several files dropped together ask once and all follow the same answer.
*File ▸ Import Image…* asks the same question for a file picked from the
file dialog. *File ▸ New Window* (`Ctrl+Alt+N`) still opens a second, empty
window; the application exits when its last window closes.

### Vector drawings

A drawing has no pixels until someone picks a resolution, so opening or
dropping one asks for the raster size — starting at the drawing's natural
size, and at whatever fits the canvas when it is being merged — plus the page
for a multi-page PDF. It is rendered at that size (not scaled up from a
thumbnail) and opens as an unsaved image, so *Save* asks where to put it
rather than overwriting the drawing with pixels.

**SVG**, **SVGZ**, **PDF** and **AI** work out of the box, and **EPS** / **PS**
where libvips was built with a PostScript delegate. The rest arrive with the
graphics plugins the application registers: **DXF**, **DWG**, **EMF** and
**WMF** from the Vector plugin (`-DULTRACANVAS_PLUGIN_VECTOR=ON`), **XAR**,
**CDR** and **EPS** from their own viewer plugins. The framework side is
[`UltraCanvasVectorRaster`](../../Docs/UltraCanvas/UltraCanvasVectorRaster.md);
`GetVectorRasterExtensions()` is what the running build can actually
rasterize, and it is what the Open dialog's filter lists.

A **password-protected PDF** asks for its password first - the page cannot
even be measured without it - and again, saying so, while it is not right;
then the raster-size question comes as for any drawing, and the page is
rendered with the password. Cancel imports nothing. Of several files dropped
together, each protected one asks for its password in turn, once the one
before it is on the canvas; Cancel leaves just that file out and the rest
come in. Files dropped together often share a password, or a few, so every
password given in the drop (up to eight) is tried on the next protected file
- the one that last opened a file first - and a file one of them opens comes
in without a question; only when none fits is the password asked for, saying
so. They are held in buffers that are zeroed when freed, and only until the
drop has been read - or until the screen locks, after which the files still
to come ask for their passwords again.

### 3D models

A model has neither pixels nor a size — and, unlike a drawing, no view either,
so there is nothing to open until somebody says where the camera stands.
Opening or dropping one therefore opens a **3D import dialog**: the model in a
viewer (drag to orbit, wheel to zoom), the bitmap size, and the background
(transparent, white or black). The bitmap that comes back is exactly the view
shown there.

**STL** works in every build. **OBJ**, **PLY**, **3DS**, **COLLADA**, **FBX**,
**X3D/VRML**, **Alembic**, **MilkShape**, **DirectX `.x`**, **`.blend`** and
**STEP** arrive with the Models plugin, which UltraPaint links and registers
when it is built. The framework side is
[`UltraCanvasModelRaster`](../../Docs/UltraCanvas/UltraCanvasModelRaster.md)
and
[`UltraCanvasModelViewDialog`](../../Docs/UltraCanvas/UltraCanvasModelViewDialog.md);
as with drawings, `GetModelRasterExtensions()` is what the running build can
actually read, and it is what the Open dialog's filter lists.

### Dropping a file on the application icon

Dropping files on the UltraPaint icon in a dock, a taskbar or on the desktop
does the same as passing them on the command line: one editor window each,
with a drawing or a model going through its import dialog first. What makes
the desktop offer the drop at all is the shortcut in
`Apps/UltraPaint/UltraPaint.desktop`, whose `MimeType=` lists the types
UltraPaint reads and whose `Exec=UltraPaint %F` is expanded with the dropped
paths.

`make install` puts it, the `.ucraster` and `.ucd` MIME types and the application icon
where the desktop looks:

```bash
cmake --install .            # share/applications, share/mime/packages, share/icons
update-desktop-database ~/.local/share/applications   # or the system-wide path
update-mime-database       ~/.local/share/mime
```

To register a build that was never installed, copy the entry to
`~/.local/share/applications/` and make its `Exec=` the absolute path of the
binary.

## Usage

```
UltraPaint                 # the start page
UltraPaint photo.jpg       # open an image
UltraPaint work.ucraster   # open a layered project
UltraPaint work.ucd        # open an UltraCanvas layered image
UltraPaint logo.svg        # asks for the raster size, then opens it
UltraPaint part.stl        # asks for the view and the size, then opens it
UltraPaint a.png b.png     # a tab each - what a drop on the icon expands to
```

One UltraPaint runs per user. Starting it again while it runs - from a
shell, a file manager or a drop on the icon - hands the images to the running
copy, which opens each in a new tab of the window used last and brings that
window to the front;
an image already open is never replaced. A start without images just brings
UltraPaint forward (`UltraCanvasSingleInstance`). `--help` and `--version`
answer on their own.

## Building

Configured by the root CMakeLists (`BUILD_ULTRAPAINT_APP`, default ON):

```bash
mkdir build && cd build && cmake .. && make UltraPaint
```

Needs libvips for filters and file formats; the editor, layers, selection
and brushes build without it.

### In the browser

UltraPaint builds as a web page too, `UltraPaint.html` with its `.js`, `.wasm` and
`.data`, from an Emscripten build of the repository root (the wasm sysroot
and the commands are in [`UltraCanvas/OS/WASM/README.md`](../../UltraCanvas/OS/WASM/README.md)):

```bash
emcmake cmake -B build-wasm -S . -DCMAKE_BUILD_TYPE=Release -DBUILD_ULTRAPAINT_APP=ON
cmake --build build-wasm --target UltraPaint
cd build-wasm && python3 ../UltraCanvas/OS/WASM/demo/serve.py 8080   # open http://127.0.0.1:8080/UltraPaint.html
```

The WebAssembly workflow's baseline variant builds it into the
`wasm-demo-baseline` download and opens it in Chrome. The page is threaded,
so it needs the cross-origin isolation headers `serve.py` sends. It opens
one window with a new image; there is no command line and no
single-instance lock. Open and Save are the browser's, through the file
loader (Docs/UltraCanvas/UltraCanvasWebAssembly.md, *Open / Save dialogs*):
*Open* is the browser's file picker, and *Save As* asks the file name, after
which the browser downloads the picture. A later *Save*, of a picture saved
or opened this way, downloads it again.

It also runs on the UltraCanvas runtime for browsers
([`Docs/UltraCanvas/UltraCanvasWasmRuntime.md`](../../Docs/UltraCanvas/UltraCanvasWasmRuntime.md)),
which a visitor downloads once for every app on it: `UltraPaint.html` on the
runtime's site is UltraPaint's own code as a side module, `UltraPaint.wasm`, with
the icons and its app icon as its file package. An Emscripten build of the
root with `-DULTRACANVAS_WASM_DYNAMIC=ON` builds it (`UCR_APPS`), on one of
the runtime's two builds:

- **threaded** (`-DULTRACANVAS_WASM_THREADS=ON`, the WebAssembly workflow's
  `dynamic-threads` variant, the `ultracanvas-runtime-dynamic-threads`
  download): the runtime with libvips. Filters, the Adjust panel, Export
  with Options and the bitmap formats (PNG, JPEG, ...) are there, as on the
  baseline page, and *Save As* proposes `untitled.png`. Like that
  page, it needs a site that sends the cross-origin isolation headers
  (`serve.py`, which the download carries);
- **single-threaded** (`-DULTRACANVAS_WASM_THREADS=OFF`, the `dynamic`
  variant, the `ultracanvas-runtime-dynamic` download): any host serves it,
  but it has no libvips. Filters, the Adjust panel and Export say they
  need it, and Save writes UltraPaint's own layered `.ucd` only
  (*Save As* proposes `untitled.ucd`, whatever the picture was opened as).

On both, 3D models do not import: the runtime has no Models plugin.

## Source map

| File | Contents |
|---|---|
| `main.cpp` | Application bootstrap (same shape as UltraViewer) |
| `UltraPaintWindow.{h,cpp}` | Window composition, the open-window registry, menus, panels, every command, import / drop handling, filter preview |
| `UltraPaintTools.{h,cpp}` | The tools and their option panels |
| `UltraPaintFilters.{h,cpp}` | The PixelFX filter catalogue and the parameter dialog |
| `UltraPaintAdjustments.{h,cpp}` | The Adjust panel's stack of adjustments: order, what counts as a change, the composed operation |
| `UltraPaintAdjustPanel.{h,cpp}` | The Adjust panel: histogram, one-click buttons, the sections' controls, Apply and Reset |
| `UltraPaintRecovery.{h,cpp}` | The copies kept of unsaved images, every few minutes and when UltraPaint has to quit without asking: taking, writing, listing, opening, removing |
| `UltraPaintDialogs.{h,cpp}` | New Image, Scale / Canvas Size, Text, Layer Properties, Import (drop / vector raster size) |
| `UltraPaint.desktop`, `UltraPaint-mimetypes.xml` | The freedesktop shortcut the desktop launches and drops files onto, and the MIME types of `.ucraster` and `.ucd` (an UltraCanvas document; a layered image recognised by its `UCBitmap` signature) |
