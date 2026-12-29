# ArtCreator

A vector drawing editor of the Xara Designer / ArtWorks class, built on the
UltraCanvas framework's vector editing layer. The application is the tools,
panels, dialogs and commands; everything it edits through is framework
code, so an icon editor or a diagram designer can reuse the same parts.

| Layer | What | Where |
|---|---|---|
| Model | `VectorStorage::VectorDocument` — layers, groups, shapes, paths, text, styles, gradients | `UltraCanvas/include/DataFormats/UltraCanvasVectorStorage.h` |
| Editing | `VectorEdit` — selection, history, hit testing, transform / arrange / group / align / convert | `UltraCanvas/include/DataFormats/UltraCanvasVectorEdit.h` |
| Nodes | `UltraCanvasBezierPath` — the shape editor's node model | `UltraCanvas/include/UltraCanvasBezierPath.h` |
| View | `UltraCanvasVectorCanvas` — page, rulers, guides, grid, snapping, handles, tool hooks | `UltraCanvas/include/UltraCanvasVectorCanvas.h` |
| Ramp | `UltraCanvasGradientEditor` | `UltraCanvas/include/UltraCanvasGradientEditor.h` |
| Files | the Vector plugin's converters (`ULTRACANVAS_PLUGIN_VECTOR`) | `UltraCanvas/Plugins/Vector/` |

Docs: [`Docs/UltraCanvas/UltraCanvasVectorCanvas.md`](../../Docs/UltraCanvas/UltraCanvasVectorCanvas.md)
(the layer), [`Docs/Research/ArtCreatorVectorCanvasProposal.md`](../../Docs/Research/ArtCreatorVectorCanvasProposal.md)
(the investigation and the phases still to come), [`Docs/ArtCreator/CHANGELOG.md`](../../Docs/ArtCreator/CHANGELOG.md)
(the version - its first line is the version, per `AGENTS.md`).

## Layout

```
┌ menu bar ─────────────────────────────────────────────────────────────┐
├ toolbar: new open save | undo redo | group … | mirror | quality        ┤
├ option bar: the options of the tool in use, two rows high               ┤
├──────┬────────────────────────────────────────────┬────────────────────┤
│ tool │  rulers                                     │ Icon (icon mode)   │
│ pal- │ ┌──────────────────────────────────────┐    │ Colour (fill/line) │
│ ette │ │                                       │    │   + palettes       │
│      │ │ pasteboard, page, grid, guides,       │    │ Gradient (Fill)    │
│      │ │ the drawing, selection handles        │    │ Layers             │
│      │ │                                       │    │ Pages              │
│      │ └──────────────────────────────────────┘    │                    │
├──────┴────────────────────────────────────────────┴────────────────────┤
│ status: pointer | page N of M | selection | hint   zoom- 100 % zoom+ | page width 1:1 │
└────────────────────────────────────────────────────────────────────────┘
```

The right-hand panel is a column of cards that scrolls. A click on a card's
title folds it to its title bar or opens it again, so the cards under it move
up - fold the colours and the pages have the room; which cards are folded is
kept between starts (`panels.folded` in the settings file). The last card,
*Pages*, is the page manager (see *Pages*; *View > Page Manager* hides it).

The **option bar** under the toolbar shows the options of the tool picked
in the palette on the left, and only that tool's - two rows of them, a
caption and its field to a cell, two cells to a column:

- **Selector**: the selection's place, size, scale and angles (the
  *transform fields*, below), then the *handles* switch - three icons:
  Scale | Crop | Rotate (the rotate handles' edges skew) - with the rotation
  handle's (Dial | Stem, kept as `handles.rotation` in the settings file)
  under it, and flat icon buttons with tooltips: arrange (to front, forward,
  backward, to back) over distribute (centres evenly | equal gaps), and
  align across (left, centre, right | centre on page) over align down (top,
  middle, bottom). Each row of buttons is greyed until the selection holds
  enough objects for it - one, two, three.
  - **A click on the selected object steps to the next handles**: Scale,
    then Crop where it is a picture, then Rotate, and round again. The
    switch follows, and does the same from the bar.
  - **Crop** is for one picture (greyed otherwise): the part of it that
    shows is made smaller, the picture itself not scaled. Its handles are
    crop marks - an angle at each corner, a bar on each side - not the
    squares of Scale. It is the Crop tool (X), which shows the same switch,
    so Scale and Rotate are one click back.
- **Every other tool**: its own options - what the *Tool Options* card on
  the right held before. Zoom and Push have none, and the bar is empty.
- **A line's options** - arrowheads, their size, a width profile and a
  brush - follow the tool's own with Pen, Freehand and Straight Line, and
  with the Selector or the Shape Editor while a line (a straight line, a
  polyline or an open path) is selected; there they start with the width.
- **Text**: the text bar, in the option bar's place.

Where the options are wider than the window - a narrow window, a language
of long words, a line selected with the Selector - an arrow shows at each
end of the bar and moves them along; so does the wheel over the bar.

**An option shows what it does, where it can.** A choice is named only
where no picture tells it:

- **A line's lists are samples of the line**: each arrowhead on a line's
  end, each width profile as the line thinning or bulging, each brush
  stamped along it, and each *style* - solid, dotted, dashed, dash-dot, long
  dashes - as that line. The samples are rendered by the drawing's own
  renderer from what the choice puts into the drawing; the name is the row's
  tooltip.
- **A choice of a few is a switch of icons**: the fill type (flat, linear,
  radial, bitmap, fractal cloud), the transparency's shape, the shadow's
  kind, the wave's form, polygon or star, the spiral's spacing and
  direction, the mould's kind, the speech bubble's body and tail. Each
  icon's tooltip names it.
- **A yes-or-no is an icon that stays pressed**: fill with the fill colour,
  line with the line colour, an oscillating wave, an outer bevel.
- **A bevel's profile** is a list of small bevelled slabs beside their
  names, and **a contour's or a blend's colours** a list of the colour runs.
- Sliders and length fields stay as they are, and the transparency's mix
  (Stained glass, Bleach ...) stays a list of names.

The right side is the colours and the layers. Each section there is a card
- the framework's SectionCard group box on the section page, as
UltraPaint's - with a small caption. The *Gradient* card (the fill's ramp)
shows with the Fill tool only.

The colour picker has a list of designs in its corner - colour circle,
slider and square, colour rectangle, or colour and brightness sliders - and
folds its channels (the HSV / HSL / RGB tabs and sliders) away under
*Channels*. It is as tall as what it shows, so the panels below move up and
down with it, and it opens with the design and the channels it was left
with: `picker.design` and `picker.channels` in
`~/.config/UltraCanvas/ArtCreator/config.ini` (the platform's settings folder
elsewhere).

Under the picker are the colour palettes, one row of swatches each, as in
UltraPaint. A click on a swatch sets the fill; a right click opens a small
picker that changes that one entry (*Revert* puts it back). The **+** at the
end of the last row opens a gallery of colour schemes, and a scheme's own
**+** adds it as another row; with several rows each one ends in a **−** that
takes it away. The rows are kept in the same file (`picker.palettes`).

## Tools

The palette groups its 19 tools as UltraPaint's does: tools of a kind share
one button, which shows the tool last picked from its group. Resting the
pointer on it folds out a bar with the whole group, and a click there picks
a tool; a small triangle in a button's corner marks a group. A tool's key
picks it as before and shows it in its group's button. The groups, top to
bottom: *Select* (Selector, Shape Editor, Crop), *Draw* (Pen, Freehand, Straight
Line), *Shapes* (Rectangle, Ellipse, Quick Shape, Spiral, Wave, Speech
Bubble), Text, *Fill* (Fill,
Transparency), *Effects* (Shadow, Feather, Contour, Bevel), *Blend and
Mould*, *View* (Zoom, Push).

| Key | Tool | What it does |
|---|---|---|
| V | Selector | Click / shift-click / marquee; drag to move (ctrl constrains); handles scale (shift: keep aspect, ctrl: about the centre); click a selected shape again for rotate (corners, ctrl: 15° steps) and skew (edges) with a movable centre; arrows nudge (shift: 10 px); double-click a shape to edit its nodes, a picture to crop it |
| F | Shape Editor | Drag nodes and handles; click a line to select it, double-click it to add a node; Delete removes nodes; options: corner / smooth / symmetric, line ⇄ curve, close / open, reverse. A rectangle, ellipse or polygon becomes an editable shape on first edit |
| P | Pen | Click for corner nodes, drag for curves; click the first node to close; Enter or double-click finishes, Escape cancels, Backspace removes the last node |
| N | Freehand | Draw by hand; the stroke is simplified and smoothed on release, and closed when it ends near its start |
| L | Straight Line | Drag; shift constrains to 45° |
| R | Rectangle | Drag; shift for a square, ctrl from the centre. *Rounded corners* (see below) |
| E | Ellipse | Drag; shift for a circle, ctrl from the centre |
| Q | Quick Shape | Drag from the centre. Options: Shape (Polygon — a regular n-gon, 8 corners for an octagon — or Star), Corners (3–24), Depth (how far a star's inner corners are pulled in). Shift stands it upright: a star's point up, an even polygon on a flat side. *Rounded corners* (see below) |
| S | Spiral | Drag from the centre out to the spiral's outer end; shift turns it in steps of 15°. Options: Turns, Spacing (Even or Widening outward), Direction (Clockwise / Anticlockwise), Inner % (where it starts, in % of its radius). *Preset shapes* (see below) |
| A | Wave | Drag a rectangle: the wave fills it, its middle line the axis. Options: Form (Sine, Triangle, Square, Sawtooth), Length (of one full wave), and *Oscillation*: Oscillating height, its Length (one rise and fall) and Lowest % (the lowest height in % of the full). The round grip on a selected wave's axis, where its first full wave ends, sets the length when dragged. *Preset shapes* (see below) |
| U | Speech Bubble | Drag the bubble's body; shift for a square, ctrl from the centre. Its tail points down and to the left at first: drag the round grip at the tail's tip to point it anywhere (into the body for no tail). A curved or swept tail, or a thought bubble's row of dots, shows a second, hollow grip at its middle: drag it to bend the tail (the bend turns with the tail when the tip moves). Options: Fill and line, Body (Rounded, Oval or Cloud - puffs round an oval, meeting in small points, filling the box), Tail (Straight, Curved, Thought dots - dots shrinking towards the tip, the body without a tail -, Swept - the edge on the outside of the bend curved, the other nearly straight, meeting in a sharp point; it starts bent a little, sweeping out under the body - or Flush - one edge running straight on from the body: out of a rounded body's corner, made sharp, along its side (it starts straight down from the left side), or from an oval along a line touching it; out of a cloud, straight), Dots (how many, 1 to 12; on a short tail they all get smaller rather than overlap), Radius (the rounded body's corners, or a cloud's puffs - each about three radii wide, at most half the bubble's height), Tail width (also the largest dot). A tail out of a cloud leaves from between two puffs. *Preset shapes* (see below) |
| X | Crop | Crops a picture without losing any of it. The selected picture shows its crop frame with eight handles: a corner sets the width and the height of the part shown, a side one of them; a drag inside the frame moves it over the picture. While a handle or the frame is dragged, the whole picture shows at 30 % (70 % transparent) around the part that stays, its edge dashed. A turned or skewed picture crops along its own edges. *Show whole picture* undoes the crop; cropped back to the whole picture it is a plain picture again. A double-click on a picture with the Selector, or Bitmap > Crop, picks the tool. The crop is a ClipView of a rectangle and the picture, so XAR, ODG and SVG (a `<clipPath>`) keep it |
| T | Text | Click on the page and type there, in the text's font, size and colour at the canvas's zoom; click a text (or double-click it with the Selector) to edit it where it lies. Enter starts a new line. The **text bar** (the framework's `UltraCanvasTextFormatBar`) replaces the transform bar while the tool is active: Font (the framework's font list: the drawing's fonts under *In this document*, the ones chosen last under *Recent* - kept in ArtCreator's settings - then every installed family, each shown in itself with its format's icon; type to find one; a family with Light, Condensed or Black styles shows them beside it, and one chosen is the family with Bold and Italic), Size, Bold, Italic, Underline, Strikethrough, Align left / centre / right, Line spacing (%) and Letter spacing (pt). While typing, Font to Strikethrough apply to the selected words, or to the whole text with none selected; the rest always to the whole text. With no text being typed, the bar applies to the selected texts. Escape, Ctrl+Enter or a click outside finishes |
| G | Fill | Drag across a shape for a linear (or radial) gradient from the fill colour; drag the gradient's ends to adjust; flat / no fill buttons. *Fractal cloud* fills with a cloud from the fill colour to white (*Graininess*, *New cloud*; the selected clouds follow), laid and handled as a bitmap fill. *Bitmap* fills with a picture (*Choose picture...*): a click covers the shape with one copy, a drag lays the picture's top edge from press to release; the tile's square handle moves it, its two round ones stretch, turn and skew it (shift keeps the picture's shape); *Fit to shape*, *Actual size*. A picture dropped on a shape with this tool fills it |
| Y | Transparency | Click a shape and drag right for a flat level, or drag across it for a linear / radial / conical ramp, a fractal cloud or a picture (its brightness is the transparency, dark opaque); the mix (stained glass, bleach, contrast, ...) and the level are in the options |
| W | Shadow | Click a shape for a wall shadow and drag it into place; kind (wall / floor / glow), blur, darkness and colour in the options |
| K | Feather | Click a shape to fade its edges, drag right for a wider fade; radius in the options |
| C | Contour | Click a shape for a contour; drag right for an outward width, left for inward; steps, the colour run (fade / rainbow / alt rainbow / constant) and the colour (from the line or fill colour) in the options |
| J | Bevel | Click a shape for a bevel, drag right for a wider rim; Xara's fifteen profiles, light angle and tilt, contrast, inner / outer in the options |
| B | Blend | Drag from one shape to another to blend them (from or onto a blend adds the shape to it); steps and the colour run in the options |
| M | Mould | Click a shape (or the selection it belongs to) to put it in an envelope or a perspective; drag the corner squares and an envelope's curve handles; reset shape / remove mould |
| Z | Zoom | Click to zoom in, shift-click out, drag a rectangle to fill the view with it |
| H | Push | Drag the view (space + drag does the same with any tool) |

**Rounded corners.** Rectangle and Quick Shape share a *Rounded corners*
section in their options: the rounded-corners button (it stays pressed while corners
are rounded) and the *Corner radius*, in the page's unit (icon pixels in
icon mode). Both apply to the shapes drawn next and at once to the selected
rectangles, polygons and stars. While one of those tools is active, each
selected rectangle, polygon or star shows two round blue grips on the sides
of its first corner, where the rounding starts (a little way along the side
while the corner is sharp): drag one along its side to round every corner
of the shape, from sharp up to the most its sides allow. A star's inner
corners are rounded too. A rectangle keeps its radius itself; a rounded
polygon or star is a path of straight sides and circular fillets
(`ArtCreatorCorners.h`), and the corners and radius are read back from that
path - so it stays roundable after a save, as does a rounded rectangle
saved as XAR and a plain polygon from any file.

**Preset shapes.** The Spiral and Wave tools (in the Shapes group with
Rectangle, Ellipse and Quick Shape) draw an open line in the line colour and
width, unfilled; the Speech Bubble tool a closed shape in the fill and line
of its options, its body and tail one outline (a thought bubble's dots
are circles in the same path). Each is an ordinary path of
cubic curves and straight lines, so every file format keeps it
(`ArtCreatorShapes.h`). While ArtCreator runs it remembers which numbers
made which path: with the tool active, its options reshape the selected
spirals, waves or bubbles (one undo step), and one selected shows its numbers in the
options - also after it was moved, scaled, turned, copied or brought back by
an undo, but not after its nodes were edited, and not in a drawing opened
again (there it is a plain path).

**Line width.** Every *Line width* field in the option bar is a list and a
field in one: its arrow (or Alt+Down) offers 0, 0.25, 0.5, 0.75, 1, 2, 4, 8,
16, 24 and 36 pt, and any other width up to 400 pt is typed. The drawing
follows every key: the selected objects take the width as it is typed, with
the drawing tools as with the Selector, and new lines are drawn with it. Esc
goes back to the width before; one typed number is one undo step. 0 is no
line - the object keeps its line's colour, dashes and arrowheads for when it
has a width again - and an open line drawn at 0 becomes a hairline, so that
it can be seen. The arrow keys and the wheel step the width by 0.25 pt below
1 pt, 0.5 pt up to 4 pt, then 1, 2 and 5 pt. The sample beside the field is
the line as wide as it shows at the current zoom, in the line colour.

The wheel zooms about the pointer, shift + wheel pans, `+` / `-`, Ctrl+0
fits the page, Ctrl+2 fits the page's width, Ctrl+1 is 100 %. The status bar
has the same as buttons at its right end, with the zoom in percent; a click
there leaves the keys with the canvas, so Space+drag pans at once. (The toolbar
can show them too: its *Zoom* group, off by default.) Zoomed in until the page
no longer fits, a scrollbar along the bottom and one down the right show where the view is on
the page and move it; they go once the whole page is in view. Drag a guide
out of a ruler; alt-drag a guide to move it; drop it back on a ruler to
delete it.

The line's options in the option bar (shown with the line tools) are the line gallery: the width, a
style (solid, dotted, dashed, dash-dot or long dashes - the dashes are in line widths, so they keep
their proportions when the width changes), an
arrowhead for each end (triangle, open arrow, circle, square, diamond,
bar, and Xara's eight stock arrowheads drawn with Xara's own shapes and
sizes) and their size, a width profile (taper to either end, both, bulge)
and a brush (dots, dashes, hearts stamped along the path). It applies to
the selection and to every line drawn afterwards. What a
style is made of, how it is put into a line and how it is read back from one
is `ArtCreatorLineGallery.h` (header-only; `Tests/ArtCreatorLineGalleryTest.cpp`
covers it), so a line shows its style in the lists again after it was saved
and opened.

## Customising the menus and toolbars

Every command - the menu entries, the toolbar's buttons, the tools and the
keys - is registered once, so a command has one label, one icon, one
shortcut and one state wherever it appears: Undo names the step it undoes and
is greyed with nothing to undo, a command that needs a selection is greyed
without one, and the active tool's slot is pressed.

- **Right-click the toolbar or the tool palette** for its groups: tick a
  group to show it (the toolbar offers Zoom, Edit, Align, Distribute,
  Combine, Layer, Line, Guides and Snap besides the five it shows), *Fold* the group
  under the pointer into one button whose others fold out, *Hide* the
  command under it, or *Customise Toolbars*. View > Toolbars offers the same.
- **View > Customise Menus and Toolbars** opens the editor for the menu bar,
  the toolbar and the palette together: add any command to a menu or a
  toolbar group, remove, reorder, make groups and submenus of your own, fold
  groups, choose the toolbar's icon size and labels; Apply shows the result,
  Save keeps it, Reset goes back to ArtCreator's arrangement. The palette
  takes tools only.
- What you change is kept in the settings folder: the menus in `menus.txt`,
  the toolbars in `settings.json` (only what differs from ArtCreator's, so a
  command a new version adds to a group still appears). A toolbar wider than
  the window puts what does not fit into a chevron's menu at its end.

## Drawings in tabs

A window holds several drawings, one per tab of the strip over the canvas.
Each tab has its own page, view (zoom, guides, grid), selection, undo
history, icon mode and file. *New*, *New Icon*, the tab strip's **+**,
*Open*, a file dropped on the canvas and more files on the command line each
open a tab rather than a window - *Open* puts the file in place of an
untouched new drawing, and a drawing open already just comes forward. The
tab's dot marks unsaved changes; its tooltip is the file's path.

How the tabs look is set in **Edit > Settings > Display > Tab style**: six
designs, each shown by an example - filled capsule (the default), outlined
capsule, boxes, a line below or above the open tab, rounded tabs. One picked
shows at once in every ArtCreator window and is kept as `display.tabs.design`
in the settings file.

- **Close Tab** (Ctrl+W, or the tab's x) asks first when the drawing has
  unsaved changes; closing the last tab leaves a new drawing in its place.
- **Ctrl+Tab** / **Ctrl+Shift+Tab** go to the next / previous tab; a tab is
  dragged along the strip to reorder.
- Closing the window asks once for all of its unsaved drawings, and Quit
  once for every window's.
- *File > New Window* (Ctrl+Alt+N) still opens another window, with a new
  drawing in it.

## Pages

A drawing can have several pages, each its own document - its own page
size, layers, selection and undo history. The **page manager**, the *Pages*
card at the foot of the right-hand panel, lists them:

- every page drawn small on white, two to a row, with its number and name under it
  (`3. Cover`, or `Page 3` without a name); the page being edited is marked
  in blue;
- a click shows that page on the canvas (zoomed to fit, as pages may differ
  in size), a double click asks for its name - kept in the page's document,
  so a duplicated or moved page keeps it;
- a page dragged to another place in the list goes there: a blue bar marks
  where it would go while it is dragged, and the panel scrolls on near its
  top and bottom edges;
- **New page** adds an empty page of the same size after the one shown,
  **Duplicate** a copy of it, **Delete** removes it at once (a drawing
  keeps at least one page; Undo brings it back), **Help...** explains the
  above.

The *Page* menu has the same and Move Page Up / Down, Previous / Next Page
(Page Up / Page Down). The status bar shows *Page 3 of 12* after the pointer's place.
A drawing has one undo list for all its pages, in the order things were
done: an edit on a page (undone by that page's own history, the page shown
first) or a page added, duplicated, deleted, moved or renamed - so *Undo
Delete Page* brings a page back with what was on it and its own history,
and Undo after editing page 2 and moving page 5 takes back the move, then
the edit on page 2. *View >
Page Manager* hides or shows the card (`view.pages` in the settings file); a
click on its title folds it, as every card there. The panel scrolls to the
page shown when it changes.

A XAR keeps every page (a spread each), and so does a PDF. A multi-page XAR
or PDF opens with all its pages, and a word-processing document - DOCX, ODT,
DOC and their templates - is laid out as it prints and opens with a page for
each printed page, its text as text objects where the page put them (MuPDF
builds). Saving a drawing of several pages to a format with one page (SVG,
DXF, EMF, WMF, a bitmap) saves the page shown, as a copy, and the status bar
says so; Save of a drawing opened from a word-processing document goes to
Save As with a `.xar` name, as it cannot be written back.

## Menus and shortcuts

- **File**: New (Ctrl+N; page presets - opening on the one the page
  matches - width x height, mm / cm / in / pt / px, and the orientation as
  a page upright or on its side above its name),
  New Window (Ctrl+Alt+N), New Icon (16 to 256 px, see *Icon mode*), Open (Ctrl+O),
  Close Tab (Ctrl+W), Import (Ctrl+Shift+I: a picture or a drawing into
  the drawing open now, in the middle of the page), Save (Ctrl+S), Save As
  (Ctrl+Shift+S), Export (Ctrl+E), Document Setup, Quit (Ctrl+Q).
- **Edit**: Undo / Redo (Ctrl+Z / Ctrl+Y), Cut / Copy / Paste (in-app
  clipboard, pastes offset), Duplicate (Ctrl+D), Delete, Select All / None,
  Settings (how the tabs look, see *Drawings in tabs*).
- **Arrange**: Bring to Front (Ctrl+F), Forward, Backward, Send to Back
  (Ctrl+B), Group (Ctrl+G), Ungroup (Ctrl+U; dissolves clip views,
  blends and moulds too), Mirror Horizontally / Vertically (also the two
  toolbar buttons: the selection flips about the centre of its bounds),
  align to selection / page, distribute, Combine
  Shapes (Add, Subtract, Intersect, Slice - the front shape cuts the
  others and is removed; Add and Intersect keep the back shape's style),
  Apply ClipView (Ctrl+K: the front shape becomes the keyhole the others
  show through), Remove ClipView, Blend or Mould, Convert to Editable
  Shapes (Ctrl+Shift+C), Snap to Pixels (Ctrl+Shift+P, in icon mode).
- **Transform fields** (the Selector's, at the start of the option bar):
  the selection's X / Y, W / H, scale in percent, rotation and shear, typed
  or stepped. The 3 x 3
  *reference point* picker on its left says which point of the selection
  the position is that of and stays put while it is resized, rotated or
  sheared; the lock button keeps the aspect ratio, for the fields and for
  the selector's handles alike (shift frees a corner handle). The
  percentage fields have no arrows; every field steps by 1. One object shows its own
  angles; several show 0 and turn or shear by what is typed. Lengths are in
  the page's unit, or icon pixels in icon mode. Every field is the same
  width. A held arrow button repeats its step; a held arrow button or key,
  or a turn of the wheel, is one undo step.
  While the Selector shows its Rotate handles the bar ends in the *rotation
  centre*: its X / Y, a second reference point picker that puts it on a
  corner, the middle of an edge or the middle of the frame (a centre dragged
  anywhere else shows as a ring pointing its way), and a button in front
  that switches the fields between the centre's place on the page and how
  far it lies from the middle of the selection (`transform.centre`). Typed
  rotation and shear turn about that centre then.
- **Rotate handles** (a second click on the selection): one object's frame
  turns with it; round corner handles rotate, diamond edge handles skew
  along the object's own edges (top and bottom along its top, the sides
  along its sides, about the centre), the
  cross-hair centre can be dragged, and the rotation handle starts at the
  centre and points along the object's angle - a dial of 15° ticks (default)
  or a stem to just beyond the frame. Dragging its knob turns the selection
  to where the pointer is (Ctrl: 15° angles); while it turns, the frame and
  the other handles are hidden and the status line shows the angle.
- **Object**: No Fill, No Line, line widths in points (hairline to 8 pt)
  and in pixels (1 to 4 px: the icon's pixels in icon mode, 96 DPI pixels
  otherwise).
- **Bitmap**: Import; Fill with Picture (the selected shapes, one copy
  covering each), Replace Picture (keeps the width and place), Save Picture
  As (the picture's own bytes); Trace Bitmap and Trace Bitmap in Black and
  White (the Vectorizer plug-in turns the selected picture into shapes, a
  group laid exactly over it; greyed in a build without the plug-in);
  Picture Effects (brightness, contrast, saturation, blur, sharpen,
  greyscale, invert, sepia - shown while the dialog is open, one undo step);
  Crop Picture to Shape (a picture and a shape selected: the picture cut to
  the shape at its own resolution);
  Convert to Bitmap (96 dpi) and at 300 dpi (the selection drawn into one
  picture that takes its place). A selected picture's pixels and resolution
  show in the status bar.
- **Layer**: New (Ctrl+Shift+N), Delete, Move Up / Down, Show / Hide; the
  layers panel toggles visible / locked and picks the active layer.
- **Page**: New Page, Duplicate Page, Delete Page, Rename Page, Move Page
  Up / Down, Previous / Next Page (Page Up / Page Down), About Pages (see
  *Pages*).
- **View**: zoom, rulers, grid, guides, snap to grid / guides / objects /
  page, clear guides, Icon Size (icon mode for any drawing, or off), Look
  (as the desktop, light or dark - kept as `look` in the settings file; the
  window, bars, palette, panels, rulers and pasteboard follow it, the page
  stays white).
- **Display quality** (the *Quality* slider at the end of the toolbar):
  *Outlines* - every shape as a thin line, nothing filled, clips and effects
  off, for finding and picking shapes in a dense drawing; *Fills + lines* -
  the colours without antialiasing; *Antialiased* - full quality (default).

## Scripts

*Script > Script Editor* opens a window to write, run (F5), open and save an
UltraScript that works on the drawing; *Script > Run Script...* runs one from
a file; *Script > Record Script* writes one of what you do until *Stop
Recording*. A script is one undo step, and one that fails changes nothing. What a
script can use, with examples:
[`Docs/ArtCreator/Scripting.md`](../../Docs/ArtCreator/Scripting.md).

`ArtCreatorScriptHost` (`ArtCreatorScript.cpp`) is what a script sees of the
application. A new command of the menus is refused by `app.run()` until it is
named in `RefusalOf`: only what asks the user nothing and touches no file
belongs there.

## Icon mode

An icon is drawn for the size it is shown at - 16 px in a menu, 24 px on a
toolbar, up to the 256 px of a macOS Dock or taskbar icon - and is sharp
there only where its straight edges land on whole pixels. Icon mode is for
drawing it so.

- **Starting**: File > New Icon makes a square page of 16, 20, 24, 28, 32,
  40, 48, 64, 96, 128 or 256 px with one document unit a pixel, as icons
  are saved (an SVG of `width="24" viewBox="0 0 24 24"`). Opening a square
  SVG of one of those sizes starts icon mode at that size; View > Icon Size
  (or the Icon panel's Size) checks any drawing at an icon size, a pixel
  then being the page's width divided by it.
- **The grid**: a line every pixel once the view is close enough to tell
  them apart, and a darker one every 4 px (8 from 40 px, 16 from 128 px).
  The rulers and the status bar count in the icon's pixels, and the arrow
  keys nudge by one.
- **Snapping** (the panel's *Snap*): the pointer goes to the pixel grid,
  onto pixel centres while the line being drawn - or, for the selector and
  the shape editor, the selection's line - is an odd number of pixels
  wide, onto pixel edges otherwise. A 1 px line on a pixel centre covers
  one row of pixels fully; on an edge it would cover two half grey. New
  lines are made a whole number of pixels wide; Object > 1 px to 4 px set
  a width in the icon's pixels.
- **Snap to Pixels** (Arrange, Ctrl+Shift+P, or the panel's button) does
  the same to what is already drawn - the selection, or everything on the
  visible, unlocked layers: line widths become whole pixels, points go to
  pixel centres or edges by that rule, circles and ellipses by the edges of
  their bounds, and a curve too small to show as one (the round end of a
  bar a pixel wide) becomes straight. Text, pictures and rotated shapes are
  left as they are. It is `VectorEdit::SnapToPixels`, a framework operation.
- **The preview** (the top of the right panel): the page drawn at the
  icon's size, as Export writes it, on a light and a dark ground, and
  enlarged up to eight times with every *soft* pixel - one the drawing
  covers by more than 10 % and less than 90 % - outlined in red; the
  caption counts them. Curves and slants always leave some; a straight
  edge should leave none. *Mark soft* tints the same pixels on the page
  once they are 4 screen pixels wide.
- **Export** writes a bitmap at the icon's size unless another is chosen;
  its file name starts as a `.png`.

## Files

Opens SVG, XAR (compressed too, through the XAR plugin's reader), EMF,
WMF, DXF and DWG, and PDF in a build with MuPDF: a PDF opens on its own page
format (its crop box, turned and scaled as a viewer shows it - an 80 x 200
inch banner opens on a 2032 x 5080 mm page), with its shapes, text and
pictures as objects to edit; a PDF of several pages opens with all of them
(see *Pages*), and so do a XAR of several spreads and a DOCX, ODT or DOC. Saves XAR (the native format: shapes, fills with every
stop, text, transparency ramps and mixes, shadows and feathers, clip
views, contours, blends, moulds and bevels all round trip as Xara's own
records; Xara's own arrowheads as Xara arrowheads, the rest of the line
gallery as plain shapes that read back as strokes), SVG (shapes, fills,
text - no effects), DXF, EMF, WMF; exports PDF, AI, EPS and CDR too
(pictures and cropped pictures included in PDF, AI, EPS, EMF and WMF; WMF
clips a crop to the rectangle around it), and the
page as a bitmap at any size - PNG, JPEG, WebP, AVIF, HEIC, TIFF, GIF, QOI
or a Windows icon, each one this build can write (AVIF and HEIC need
libheif's encoders): the Settings for those types, which FileLoader asks
for once the system's save window has the name, open on
the page at 96 DPI and take any other size, and the page is drawn at that
size - as sharp at 8000 pixels as at 800 - with the format's save settings
(JPEG quality, PNG compression ...). An export is a copy: the drawing
stays the file it was, whatever type was exported. Open, Save As and Export
offer exactly the types FileLoader reads and writes in this build - the
program keeps no list of its own. A PNG keeps what the page leaves
transparent; a JPEG is laid on white; an icon holds the page fitted into
16, 32, 48 and 256 pixel squares. What a reader or writer had to
drop is reported in the status bar. Without
the Vector plugin (`-DULTRACANVAS_PLUGIN_VECTOR=ON`) the editor draws but
has no file formats.

A picture file dropped on the page is placed where it was dropped, at a
pixel a point (shrunk to the page when larger); several step down and to
the right. PNG, JPEG, GIF and WebP are kept as they are, any other type
this build reads becomes PNG, so the drawing carries the picture itself.
A drawing file dropped opens in a tab of its own. Pictures and bitmap fills
round trip through XAR and SVG.

One ArtCreator runs per user. `ArtCreator a.svg b.xar` opens one window
with a tab each; starting it again while it runs hands the drawings to the
running copy, which opens each in a tab of the window used last and brings it
to the front (a drawing already open is never replaced), and a start without drawings just
brings ArtCreator forward (`UltraCanvasSingleInstance`). `--help` and
`--version` answer on their own.

## Building

Configured by the root CMakeLists (`BUILD_ARTCREATOR_APP`, default ON); the file
formats need the Vector plugin (`ULTRACANVAS_PLUGIN_VECTOR`, default ON).

### In the browser

ArtCreator builds as a web page too, `ArtCreator.html` with its `.js`, `.wasm` and
`.data`, from an Emscripten build of the repository root (the wasm sysroot
and the commands are in [`UltraCanvas/OS/WASM/README.md`](../../UltraCanvas/OS/WASM/README.md)):

```bash
emcmake cmake -B build-wasm -S . -DCMAKE_BUILD_TYPE=Release -DBUILD_ARTCREATOR_APP=ON
cmake --build build-wasm --target ArtCreator
cd build-wasm && python3 ../UltraCanvas/OS/WASM/demo/serve.py 8080   # open http://127.0.0.1:8080/ArtCreator.html
```

The WebAssembly workflow's baseline variant builds it into the
`wasm-demo-baseline` download and opens it in Chrome. The page is threaded,
so it needs the cross-origin isolation headers `serve.py` sends. It opens
one window with a new drawing; there is no command line and no
single-instance lock. Open and Save are the browser's, through the file
loader (Docs/UltraCanvas/UltraCanvasWebAssembly.md, *Open / Save dialogs*):
*Open* is the browser's file picker, and *Save As* asks the file name, after
which the browser downloads the drawing. A later *Save*, of a drawing saved
or opened this way, downloads it again. A drawing saved as `.xar`, the
first type offered, opens there again: the XAR plugin's reader is in the
browser builds too.

It also runs on the UltraCanvas runtime for browsers
([`Docs/UltraCanvas/UltraCanvasWasmRuntime.md`](../../Docs/UltraCanvas/UltraCanvasWasmRuntime.md)),
which a visitor downloads once for every app on it: `ArtCreator.html` on the
runtime's site is ArtCreator's own code as a side module, `ArtCreator.wasm`, with
the icons and its app icon as its file package. An Emscripten build of the
root with `-DULTRACANVAS_WASM_DYNAMIC=ON` builds it (`UCR_APPS`), on the
single-threaded runtime (`-DULTRACANVAS_WASM_THREADS=OFF`, any host, the
WebAssembly workflow's `ultracanvas-runtime-dynamic` download) or on the
threaded one with libvips (`ON`, a cross-origin-isolated site,
`ultracanvas-runtime-dynamic-threads`); ArtCreator works the same on both.

## Source map

| File | Contents |
|---|---|
| `main.cpp` | Bootstrap, arguments, plugin registration, the first window |
| `ArtCreatorWindow.{h,cpp}` | Window composition, the open-window registry, the drawings' tabs, panels, status bar, file open / save, every command's work |
| `ArtCreatorPages.{h,cpp}` | A drawing's page (document, selection, undo history), the page's name, and the page manager's thumbnail |
| `ArtCreatorCommands.cpp` | Every command registered once (menus, toolbar, palette, keys, live state), the default menu, toolbar and palette layouts, the icon sizes, the user's layouts kept, the Customise editor |
| `ArtCreatorScript.{h,cpp}` | Scripts: the `app`, `document`, layer and shape objects, a run as one undo step, the commands a script may run |
| `ArtCreatorScriptRecorder.{h,cpp}` | Record Script: each undo step as statements, by comparing the page before and after it, or as the menu command it was |
| `ArtCreatorScriptWindow.{h,cpp}` | The Script Editor and the reference beside it |
| `ArtCreatorTools.{h,cpp}` | The `ArtTool` base, the 15 tools, the line gallery's named choices, the option-widget helpers |
| `ArtCreatorDialogs.{h,cpp}` | New Drawing / Document Setup |
| `ArtCreatorIcon.{h,cpp}` | Icon mode's sizes, the page drawn at the icon's size with its soft pixels, and the preview element |
| `ArtCreator.desktop` | The freedesktop launcher |
| `../../media/icons/artcreator/` | Tool and command icons in one shade, each set drawn on the pixel grid of the size it is shown at, so its lines land on whole pixels: the 24 px set (toolbar and panel buttons), `28/` (the tool palette, 28 px icons in 36 px buttons) and `16/` (every menu entry). The toolbar's file and edit buttons use `../../media/icons/menu/`; `../../media/appicon/ArtCreator.{png,svg}` is the app icon |
