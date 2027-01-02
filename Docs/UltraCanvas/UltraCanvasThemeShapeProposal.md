# UltraCanvasThemeShape — One Scrollbar and One Set of Corners Proposal

Status: **implemented**, the scrollbar (steps S1 to S3 and S5: `theme.shape`,
the painter, every element on it, the three settings, the check and the test)
and the corners, the focus line and the rows of an opened list (S4). How it is
used: [`UltraCanvasTheme.md`](UltraCanvasTheme.md#the-shape). Sections 1 and 2
describe the elements as they were before. The follow-up of
[`UltraCanvasHostThemeProposal.md`](UltraCanvasHostThemeProposal.md): that one
made colours and fonts part of the theme; this one adds the shape - the
scrollbar, the corners, the focus line - and the person's choice of it.

Author: UltraCanvas Framework
Last Modified: 2026-12-31

---

## 1. The answer in short

1. **The theme has no shape.** `UltraCanvasTheme` holds colour roles and
   fonts. `ScrollbarStyle::FromTheme` recolours a bar and keeps "the base's
   sizes, radii" on purpose, so every element keeps the bar it was born with.
2. **Eight elements do not use the shared scrollbar at all.** They paint one
   of their own; four of those in fixed greys no theme reaches, so a dark
   rich text edit has a white scrollbar.
3. **Proposal:** the file view's bar - round, a dark thumb on a faint track -
   becomes the only bar, from a new `theme.shape`, drawn by one painter that
   every element calls. The thumb grows **from 6 to 8 px**.
4. **The person decides** in UOS-Settings > Appearance > Look: the width
   (Slim, Normal, Wide), when bars show, and how round corners are. The
   choice is a line in `Appearance.conf` and reaches every running
   application at once, as the look and the accent already do.
5. **The same gap exists for corners.** The controls of one form row have
   four different corners, and the text field and the dropdown have a radius
   setting that nothing reads: they are always square.

## 2. Where we are

The elements as they are today, rendered by the framework under the light
theme (every element following it):

![Ten elements, each with its own scrollbar, light theme](images/theme-shape-today-light.png)

And under the dark one:

![The same ten elements under the dark theme](images/theme-shape-today-dark.png)

Under the dark theme the rich text edit keeps a white track, the album's bar
is close to invisible and the spreadsheet stays white altogether. (It follows
the theme since, all of it: [`UltraCanvasSpreadsheet.md`](UltraCanvasSpreadsheet.md).)

### The bars

| Where | Width | Shape | Colours | Reacts to the pointer | A click on the track |
|---|---|---|---|---|---|
| File view (`UltraCanvasFilerWidget`) | 6 + 2 px off the edge | round | theme | only while held | jumps there |
| Album | 6 + 2 | round | **fixed** black wash | only while held | jumps there |
| Container, tree view, menu (`ScrollbarStyle::Default`) | 16 | square | theme | yes | one page |
| List view, vector canvas (`Modern`) | 12 | round | theme | yes | one page |
| Dropdown, auto-complete, font picker (`DropDown`) | 10 | round | theme | yes | one page |
| Font viewer, new-document dialog | 14 | square | theme | yes | one page |
| Text area | 15, thumb inset 2 | square | theme | no | **nothing** |
| Rich text edit | 15, inset 2 | radius 3 | **fixed** greys | no | **nothing** |
| Spreadsheet | 16, inset 2 | square, outlined | **fixed** greys, as the whole element | no | jumps there |
| Markdown view | 16 | square | **fixed** greys, as the whole element | yes | one page |
| Calendar, scrolling | 12 | radius 4 | theme, but the track is the blue of a pointed-at button | no | one page |
| Video timeline | 8, inset 2 | radius 2 | theme | no | jumps there |

Seven widths, and three things a click on the track can do.

The applications add to it. Six of them and the message centre set a bar of
their own to get away from the square 16 px one: UltraFiler's folder tree
(6 px, square ends, beside its file view's round ones), UltraCanvasStart (6),
UltraDesktop's widget board (8), the DemoApp (8, through
`SetDefaultScrollbarStyle`, which only it calls), the message centre (8),
UltraMail and UltraDBAdmin (12). That is the clearest sign that the default
is wrong.

### Corners

`cornerRadius` / `borderRadius` as the style structs declare it, for controls
that stand side by side in a form:

| Control | Declared | Drawn |
|---|---|---|
| Text input | 4 | **square** - `TextInputStyle::borderRadius` is never read |
| Dropdown | 2 | **square** - `DropdownStyle::cornerRadius` is never read; its focus frame is square too |
| Button, spinner, time picker, date picker | 3 | 3 |
| Tag input, group box, colour picker | 4 | 4 |
| Segmented control | 5 | 5 |
| Dialog button | 7 | 7 |

![One form row: the corners of eight controls, twice their size](images/theme-shape-form-today.png)

What opens over a window differs as well: a menu is 8, a tooltip 6, a card
10, and the lists a dropdown or an auto-complete opens have none.

## 3. How wide: 6, 7 or 8

![The bar at 6, 7, 8, 10 and 12 px](images/theme-shape-widths.png)

**8 px, two more than today.** The reasons, the strongest first:

- **One pixel is not enough to be noticed.** Side by side, 6 and 7 px can
  hardly be told apart; 8 px reads as a clearer bar and still as a slim one.
  From 10 px on it starts to look like a control beside the text.
- **It is the only one of the three that is whole at every step of display
  scaling.** In device pixels:

  | Thumb | 100 % | 125 % | 150 % | 175 % | 200 % |
  |---|---|---|---|---|---|
  | 6 px | 6 | 7.5 | 9 | 10.5 | 12 |
  | 7 px | 7 | 8.75 | 10.5 | 12.25 | 14 |
  | **8 px** | **8** | **10** | **12** | **14** | **16** |

  Measured in the framework at 125 %: today every one of them has soft edges,
  because 2 px off the edge is 2.5 device pixels. With the bar's place put on
  a whole device pixel (section 4) the 8 px thumb is ten equal pixels, sharp
  on both sides; 6 and 7 px keep a soft edge.
- It is what GNOME settled on for its own scrollbars (from 10 to 8 px, with
  6 px for the fine-tuning state only; see *Related*).
- With 2 px on each side the bar takes **12 px**. That is 4 px *less* than
  the 16 px bar of every scrolled page today, so pages gain room; only the
  file view and the album give 2 px more.

**The colour matters as much as the width.** The file view's bar reads well
because its thumb is dark on a visible track. Its contrast is 2.9 : 1, just
under the 3 : 1 that WCAG 2.1 (1.4.11) asks of a control; the rich text edit
and the spreadsheet are at 1.9 and 1.8. A slightly denser thumb passes in
every theme:

| | Track | Thumb | Pointed at | Held | Thumb on track |
|---|---|---|---|---|---|
| Recipe | `ink` at 12 % | `inkMuted` at 78 % (today 70 %) | `ink` at 67 % | `ink` at 86 % | |
| Light | `#E1E1E1` | `#777777` | `#4B4B4B` | `#1F1F1F` | 3.4 : 1 |
| Dark | `#383838` | `#A1A1A1` | `#BDBDBD` | `#E4E4E4` | 4.5 : 1 |
| High contrast, light / dark | | | | | 5.4 / 8.0 : 1 |

A dark thumb on a light page and a light one on a dark page come from the
same recipe, so the special case for dark themes in
`ScrollbarStyle::FromTheme` goes away.

## 4. The scrollbar, once

| | |
|---|---|
| Thumb | 8 px, ends fully round, never shorter than 30 px |
| Place | 2 px from the edge, 2 px from the content: 12 px in all |
| Pointed at | the thumb gets stronger as soon as the pointer is anywhere on the 12 px: darker on a light page, lighter on a dark one |
| Held | stronger again; the view follows the pointer at once, without gliding |
| Click on the track | one page towards the pointer, everywhere. The file view, album, spreadsheet and timeline jump today; the text area and the rich text edit do nothing |
| Two bars | each stops short of the other's 12 px; the corner between them stays empty |
| Edges | the bar's place is put on a whole device pixel, so it is sharp at 125 % and 175 % too |
| Text area | its marks for search results stay, drawn on the shared track |
| Album | the handle for fast scrolling with a finger stays; it is another control |

## 5. How it is built

### `theme.shape`

```cpp
struct ThemeScrollbar {
    int thumb = 8;               // the bar itself
    int inset = 2;               // to the edge and to the content
    int minThumb = 30;           // never shorter
    bool round = true;           // fully round ends; square under Corners > Square
    bool alwaysShown = true;     // false: only while pointed at or scrolling
    int Gutter() const { return thumb + 2 * inset; }   // what a layout keeps free
};

struct ThemeShape {
    ThemeScrollbar scrollbar;
    CornerStyle corners;         // the person's choice; the three radii follow from it
    float controlRadius, surfaceRadius, markRadius, focusWidth;
};
```

| Field | Value (*Square*, *Round*) | For |
|---|---|---|
| `controlRadius` | 4 px (0, 8) | buttons, fields, dropdowns, spinners, pickers, segments, tag inputs |
| `surfaceRadius` | 8 px (0, 12) | menus, opened lists, tooltips, dialogs, cards |
| `markRadius` | 3 px (0, 5) | checkboxes, swatches, the highlight of a row |
| `focusWidth` | 2 px | the line around what has the keyboard |

`UltraCanvasTheme` gets `ThemeShape shape` beside `roles` and `fonts`.
`FromHost` fills it from the person's settings. An application with a theme
of its own (`ThemePolicy::Own`: UltraVideo, UltraPress, ChatCube,
UltraDBAdmin) takes it with a `TakeHostShape(host)` next to the
`TakeHostFonts(host)` it calls already.

### One painter

`UltraCanvasScrollbarPainter.h`: pure functions for the strip, the geometry
(track and thumb for a view, a content and an offset), the drawing with its
states and the hit test. `UltraCanvasScrollbar` uses them, and so do the
elements that paint their whole view themselves - the file view, album, text
area, rich text edit, spreadsheet, Markdown view, calendar and timeline -
through `PaintedScrollbar`, which keeps for one bar what the pointer does
with it. They keep their scrolling as it is and lose only their drawing and
their numbers, so the risk to scrolling itself is small.
Giving each of them a real `UltraCanvasScrollbar` as a child, as the vector
canvas has, would touch capture, wheel, touch and gliding in eight elements
for the same picture.

### A style follows the shape unless it says otherwise

- The sizes in `ScrollbarStyle` say nothing by themselves (`trackSize = 0`,
  radii `-1`): width and ends come from the theme each time the bar is laid
  out, so a changed setting reaches bars that exist already. A style that
  states a number keeps it; `WithShape` states a whole shape, for a preview.
- `Modern()`, `Minimal()`, `DropDown()` and `Default()` stay for the code
  that names them and all mean the theme's bar. `Classic()`, with arrows,
  is a shape of its own.
- Sizes are read through `ScrollbarStyle::Gutter()`, not `trackSize`, which
  some thirty places in the core read directly today.
- The text area's `scrollbarWidth`, `scrollbarCornerRadius` and
  `scrollbarThumbInset`, the rich text edit's and the Markdown view's
  `scrollbarWidth` go the same way. `PDFViewStyle`'s is read by nobody and is
  removed.

### Room kept free by a number

Layouts that guess the bar's width have to ask for it instead, or the new
width leaves gaps: `UltraCanvasEBookViewer` (16), `UltraCanvasColorPaletteManager`
(14), `UltraCanvasFontViewer` (14), `UltraCanvasNewDocumentDialog` (14),
`UltraCanvasFilerWidget` (10 and 18) and UltraDesktop (12, 8 and 6) ask now.
UOS-Settings (22), UltraPaint (14, and 268 for the panel) and ArtCreator (268)
keep their numbers: they hold a *Wide* bar, and a narrower one leaves a little
more air.

### What keeps it that way

- `scripts/check_ui_reuse.py` has three rules: a function that fills a
  scrollbar's thumb itself, a layout that reads `trackSize` for the room, and
  an own theme that takes the host's fonts and not its shape are findings.
- `Tests/ScrollbarShapeTest.cpp` builds every element that scrolls under
  light, dark and high contrast and at each width, measures the bar in the
  picture, and clicks and drags it.

## 6. The person's choice

UOS-Settings > Appearance > Look gets a group **Shape** under Text:

| Setting | Choices | Line in `Appearance.conf` |
|---|---|---|
| Scrollbars | Slim (6 px), **Normal (8 px)**, Wide (12 px) | `scrollbar=slim\|normal\|wide` |
| Show scrollbars | **Always**, While pointing, As the computer does | `scrollbarshow=always\|pointing\|system` |
| Corners | Square, **Soft**, Round | `corners=square\|soft\|round` |

- *Soft* is 4 px for a control and 8 px for a surface, *Round* 8 and 12,
  *Square* none, for the scrollbar as well.
- *Wide* is for a touch screen or a hand that is not steady.
- The preview strip on that page has a short list with a bar, so the page
  shows the result.
- Nothing new is needed for it to work live: `Appearance.conf` is watched,
  and one application alone can differ with `Appearance.<App>.conf`.
  `ULTRACANVAS_HOST_APPEARANCE` takes the same keys for a test run.
- `AppearanceSettings` dropped lines it did not know when it wrote the file,
  so an older UOS-Settings deletes the new choices. It keeps them from now on.

**Why "Always" and not "As the computer does".** macOS with a trackpad and
Windows 11 hide the bars unless somebody changed the setting. With `system`
as the default, the bar this proposal is about would be missing on most
computers. The choice is there for those who want it. It reads
`NSScroller.preferredScrollerStyle` on macOS, `overlay-scrolling` of
`org.gnome.desktop.interface` on GNOME and *Always show scrollbars*
(`DynamicScrollbars` under `Control Panel\Accessibility`) on Windows.

## 7. The other elements

Under the same `theme.shape`, after the scrollbar:

1. **Corners.** Every control's style takes `controlRadius`, every surface
   `surfaceRadius`. The text input and the dropdown draw their radius at
   last. This is the change people will notice most: fields and dropdowns
   are square in all applications today.
2. **The focus line.** 2 px around a checkbox, switch, slider and button; 1 px
   for the fields and pickers, where only the border's colour changes; a
   second, square frame inside the dropdown. One line, `focusWidth`,
   following the control's corners.
3. **Rows of an opened list.** 24 px in a dropdown and an auto-complete, 28
   in a menu. One height, from the theme's body size, so it also grows with
   the text scale.

Left alone: the charts and diagrams, whose rounding is part of the picture,
and controls that are round by nature - a chip, a switch, a slider.

The form under each choice of corners, light and dark, a list open:

![A form with square, soft and round corners](images/theme-shape-corners.png)

The one line round what has the keyboard, on a field, a spinner, segments, a
checkbox, a dropdown and the main button:

![The focus line on six controls, light and dark](images/theme-shape-focus.png)

## 8. The steps

| Step | What | Where it shows |
|---|---|---|
| **S1** | `ThemeShape`, the painter, `UltraCanvasScrollbar` on it; container, tree, list, menu, dropdown; the room kept by a number | every scrolled page |
| **S2** | The eight elements that paint their own bar | texts, tables, albums, the file view |
| **S3** | The three settings, their page in UOS-Settings, the preview; the applications' own bars removed | the person's choice |
| **S4** | Corners, the focus line, the rows of an opened list | every form |
| **S5** | The check and the test of section 5 | |

S1 to S3 with S5 are one pull request, as its parts make no sense alone:
**done.** S4 is a second one, as it changes how every form looks: **done**,
with a check and a test of its own (`ControlShapeTest`).

## 9. To decide

| | Recommended | Otherwise |
|---|---|---|
| Width of *Normal* (built) | **8 px** | 7 px: hardly seen as a change, and soft on one side at 125, 150 and 175 % |
| Bars by default (built) | **Always shown** | as the computer does: hidden on a Mac with a trackpad and on Windows 11 |
| Default corners (built) | **Soft, 4 px**, so fields and dropdowns become round | Square: nothing changes for fields, buttons become square |

## Related

- [`UltraCanvasTheme.md`](UltraCanvasTheme.md) - the roles and the fonts this is added to
- [`UltraCanvasHostThemeProposal.md`](UltraCanvasHostThemeProposal.md) - colours and fonts from the desktop, `Appearance.conf` and its watcher
- [`UltraCanvasScrollbarExamples.md`](UltraCanvasScrollbarExamples.md) - the shared scrollbar and its presets today
- GNOME's widths: [Adwaita: Scrollbar transitions and size](https://lists.gnome.org/archives/commits-list/2021-February/msg04239.html), [libadwaita: Fix scrollbars inside .osd](https://lists.gnome.org/archives/commits-list/2022-February/msg09396.html)
- [NSScroller.preferredScrollerStyle](https://developer.apple.com/documentation/appkit/nsscroller/preferredscrollerstyle) - what macOS asks an application to follow
