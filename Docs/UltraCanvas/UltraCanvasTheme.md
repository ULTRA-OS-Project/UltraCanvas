# UltraCanvas Theme

<!-- doc-check: std::shared_ptr<UltraCanvasVideoTimeline> timeline; std::shared_ptr<UltraCanvasTimecodeField> field; std::shared_ptr<UltraCanvasButton> button; std::shared_ptr<UltraCanvasTextInput> input; std::shared_ptr<UltraCanvasMenu> menu; std::shared_ptr<UltraCanvasContainer> panel; -->

`UltraCanvasTheme` — the framework's **colour roles**: the object a window's
light or dark look lives in, which an element reads when its style is
built, so an application fills the roles from its own design once and every
element that reads the theme follows. A role is named for what it is for
(the panel, the ink, the accent, the focus ring), never for what it looks
like.

**Namespace:** `UltraCanvas`
**Header:** `include/UltraCanvasTheme.h`
**Source:** `core/UltraCanvasTheme.cpp`
**Readers:** `FromTheme` on `ButtonStyle`, `LabelStyle`, `DropdownStyle`,
`SliderVisualStyle`, `SwitchVisualStyle`, `TextInputStyle`,
`ToolbarAppearance`, `SplitPaneStyle`, `AlbumConfig`, `MenuStyle`,
`TooltipStyle`, `VideoTimelineStyle`, `TimecodeFieldStyle`,
`SpreadsheetStyle`; `ApplyTheme` on
those elements, the tabbed container and the text area
(`include/UltraCanvasUIElement.h`)
**Tests:** `Tests/UltraCanvasThemeTest.cpp` (without a display)
**Design:** `Docs/Research/UltraVideoDesignProposal.md` §5.8
**Version:** 1.18.0 - the shape: one scrollbar for every element, three settings for it, TakeHostShape; 1.17.0 - the spreadsheet follows the theme; AdaptDocumentColorToPage is the theme's; 1.16.0 - Dark's ink is white; Appearance.conf's lighttext; 1.15.0 - TakeHostFonts for an Own provider; the four Own applications on the policy (T6)
**Last Modified:** 2026-12-30
**Author:** UltraCanvas Framework

## Contents

- [Status](#status)
- [The roles](#the-roles)
  - [Readability](#readability)
- [Using it](#using-it)
  - [Following the theme](#following-the-theme)
  - [A document's own colours](#a-documents-own-colours)
  - [Colours chosen for the light look](#colours-chosen-for-the-light-look)
  - [Colours set by hand that follow the look](#colours-set-by-hand-that-follow-the-look)
- [Fonts and text roles](#fonts-and-text-roles)
- [The shape](#the-shape)
  - [Corners](#corners)
  - [The focus line](#the-focus-line)
  - [Rows of an opened list](#rows-of-an-opened-list)
- [The theme from the host](#the-theme-from-the-host)
  - [The stock blue is the accent](#the-stock-blue-is-the-accent)
- [The policy](#the-policy)
- [The setting](#the-setting)
  - [The application's own look](#the-applications-own-look)
- [Related](#related)

## Status

The theme, its two presets, the current theme and its change handlers are
in place. Every panel element reads it: the button, label, dropdown,
slider, switch, text input, toolbar, split pane and album, and the input
elements - checkbox, radio, segmented control, spinner, stepper, rating,
the password checklist and strength meter, the calendar view and the date, date range and time pickers with the
clock view - the lists - the scrollbar, list view, columns tree view and
filer widget - and the containers and pickers - the container's
scrollbars, group box, breadcrumb, pagination, the colour picker, swatch
bar and palette manager, the rich text edit - and the badge, card, chip
and tag input, collapsible panel, sidebar, busy indicator, auto-complete,
new-document dialog and reference point picker - and the media elements
and viewers - the audio and video players and recorders, the video tile,
the slideshow, the font viewer and the curve editor - through a
`FromTheme` on their style struct and an `ApplyTheme` on the element; the tabbed
container, the text area and the tree view through `ApplyTheme` alone;
the spell check's marks and the clipboard history's rows through a
`FromTheme` their host applies; the menu
and the tooltip through `MenuStyle::FromTheme` and `TooltipStyle::FromTheme`,
which put the roles over their own `Dark()` and `Light()` presets, so a
dark menu or tooltip agrees with the rest of a dark window. Under the
policy (`FollowHost`, the default, `Light` or `Dark`) every new element
follows the theme: it is styled from the current theme as it is built and
again on every change. Styled by hand (`SetStyle`) it keeps its look, as
before. The readers set their fonts by role as well as their colours.
Every style struct with colours now reads the theme: T4 of the proposal is
complete.

## The roles

```cpp
struct ThemeRoles {
    Color ground, panel, well, raised, hover, pressed;   // surfaces, back to front
    Color line, lineStrong;                               // hairlines; control borders
    Color ink, inkMuted, inkFaint;                        // text and icons
    Color accent, accentHover, accentSoft, onAccent;      // the one accent
    Color focus, danger;                                  // the focus ring; errors
};
```

| Role | What it is for |
|---|---|
| `ground` | The window ground and the gutters between panels |
| `panel` | A panel's surface: a bin, an inspector, a timeline body |
| `well` | An inset surface: a field, a lane |
| `raised` | A raised surface: headers, a ruler, a menu, a button at rest |
| `hover`, `pressed` | The fills of a row or control under the pointer and pressed |
| `line`, `lineStrong` | Hairline dividers; control borders, grips and strong ticks |
| `ink`, `inkMuted`, `inkFaint` | Primary text and icons; secondary text; placeholders, ruler labels, disabled text |
| `accent`, `accentHover`, `accentSoft`, `onAccent` | Primary fills and selection rings; the accent under the pointer; the tint behind a selected row; text on the accent |
| `focus` | The keyboard focus ring, snap lines, drop outlines |
| `danger` | Destructive actions, errors, an invalid entry's border |

An element with colours of its own beyond these reads them as **element
roles** by name, with a fallback it derives from the shared roles or from
its light or dark palette, so a theme that does not name them still looks
right. The video timeline's are `video-timeline.playhead`,
`video-timeline.clip-video`, `video-timeline.clip-video-edge` and the same
for `image`, `card`, `title` and `audio`, `video-timeline.waveform`,
`video-timeline.transition-fill`, `video-timeline.on-transition`,
`video-timeline.beat`, `video-timeline.trim-overflow`,
`video-timeline.drop-soft`, `video-timeline.range-fill` and
`video-timeline.muted-hatch`. Every scrollbar's are `scrollbar.track` and
`scrollbar.thumb` (the ink at 12 % and the muted ink at 78 % otherwise; the
stronger thumb under the pointer is mixed from the one named). The slider's
are `slider.handle` and `slider.handle-border` (the raised surface and the
control border otherwise), the switch's `switch.thumb` and
`switch.thumb-border`: a design whose handle is ink or whose thumb is the
text-on-accent colour names them and the controls follow the theme too.
The button's variants (`ButtonVariant`: `Standard`, `Ghost`, `Primary`,
`Selected`, set on the element with `SetThemeVariant`) read
`button.ghost-hover`, `button.ghost-pressed`, `button.primary`,
`button.primary-hover`, `button.on-primary`, `button.selected` and
`button.on-selected`, the shared hover, pressed, accent, accent-hover,
on-accent and soft-accent roles otherwise. The label's variants
(`LabelVariant`: `Body`, `Muted`, `Faint`, `Heading`) read `label.muted`,
`label.faint` and `label.heading`, the shared ink roles otherwise. A modal
dialog follows the theme too (`ModalDialogStyle::FromTheme`, the dialog's
`ApplyTheme`): the panel role behind its sections, ink for the message,
its footer buttons by their role.

### Readability

Both presets keep these contrast ratios (WCAG 2 relative luminance), and
`UltraCanvasThemeTest` measures them so they cannot slip:

| Ink | Reaches | On |
|---|---|---|
| `ink` | 4.5:1 | every surface |
| `inkMuted` | 4.5:1 | `ground`, `panel`, `well`, `raised`, `hover` |
| `inkFaint` | 4.5:1 | `panel`, `well`, `raised` - where ruler labels, placeholders and disabled text sit |
| `lineStrong` | 3:1 | `panel`, `raised` - a control border, a grip |
| `focus` | 3:1 | every surface |
| `danger` | 4.5:1 | `panel` |
| `onAccent` | 4.5:1 | `accent` (`Light`'s is the Windows blue on white, 4.4995) |

`Dark`'s greys came from the dark menu, tooltip and text area and hold
these as they are: the faint ink is 4.7:1 on `raised` and 5.6:1 on
`panel`. Its ink is white, as the Windows and GNOME dark looks write their
text (235 until 1.16.0, which read greyer than a native window beside it);
the muted (190) and faint (150) inks keep the steps below it. `Light` differs from the elements' defaults in one colour:
`lineStrong` is a mid grey (128) rather than `ButtonShadow` (160, 2.6:1 on
white), so a border an element draws because it follows the theme reaches
3:1; an element styled by hand keeps its default border. A theme of your
own should hold the same ratios on the surfaces each ink is meant for -
muted text is not for `pressed`, faint text not for `hover`.

A ratio is the colours; the weight of the text is the other half of
reading it. Light text on a dark ground is drawn firmer by the render
context, in every application and without a theme asking - see *Light text
on a dark ground* in
[`UltraCanvasTextRenderingExamples.md`](UltraCanvasTextRenderingExamples.md).

## Using it

The framework starts with `Light`, built from the colours the elements
default to; `Dark` is the greys the dark menu, tooltip and text area already
use. An application sets the theme before it builds its window, and reads
it where it builds a style:

```cpp
UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
timeline->SetStyle(VideoTimelineStyle::FromTheme());       // the current theme
field->SetStyle(TimecodeFieldStyle::FromTheme());
```

An application with a design of its own fills the roles from its tokens and
names the element roles it has colours for:

```cpp
UltraCanvasTheme theme = UltraCanvasTheme::Dark();
theme.name = "My app";
theme.roles.panel = Color(21, 23, 26);
theme.roles.accent = Color(242, 165, 58);
theme.SetRole("video-timeline.playhead", Color(255, 93, 79));
UltraCanvasTheme::SetCurrent(theme);
timeline->SetStyle(VideoTimelineStyle::FromTheme(theme));
bool named = theme.HasRole("video-timeline.playhead");                        // true
Color beat = theme.Role("video-timeline.beat", Color(255, 255, 255, 41));     // the fallback: not named
```

### Following the theme

Every element's style struct that has colours gained a `FromTheme`: the
roles mapped onto its fields, over a **base** style whose shape (sizes,
fonts, flags) stays - the struct's default when none is given, so a
`FromTheme()` with no arguments is a themed default. The menu and the
tooltip start from their `Dark()` or `Light()` preset by the theme's
`dark` flag; the text input from `Default()`.

```cpp
button->SetStyle(ButtonStyle::FromTheme());                 // the current theme over the default shape
TextInputStyle rounded = input->GetStyle();
rounded.borderRadius = 8;
input->SetStyle(TextInputStyle::FromTheme(UltraCanvasTheme::Current(), rounded));   // its own shape kept
menu->SetStyle(MenuStyle::FromTheme());                     // Dark() or Light() by the theme, the roles over it
UltraCanvasTooltipManager::SetStyle(TooltipStyle::FromTheme());
```

An element that **follows the theme** styles itself from the current
theme at once and again whenever it changes: `ApplyTheme` puts the theme's
colours and fonts over the element's own style
(`FromTheme(theme, GetStyle())`), so a radius or a toolbar's icon size set
before survive a switch. A container passes a change on to its children, a
window to its whole tree. A toolbar styles the buttons it holds itself, which
stops their own following, so on a change it puts the theme over each
button's face, pressed fill and border (by its `ButtonVariant`) and then its
appearance over them.

Whether a new element follows is the application-wide default,
`UltraCanvasUIElement::SetFollowThemeByDefault`: the policy turns it on
(`FollowHost`, `Light`, `Dark`) in `Initialize`, so every element built
after it takes the theme at the end of its constructor; an `Own`
application turns it on itself when its theme is in place. A style **set by
hand** (`SetStyle`; `SetConfig` on an album, `SetAppearance`
on a toolbar, `SetVisualStyle` on a switch) stops the following for that
element, so it keeps its look through every change, as before; an element
that should keep both calls `SetStyle` and then `SetFollowTheme(true)`,
which puts the roles over the given style and follows on from there. A
setter that changes one thing (`SetTextColor`, `SetFont`) does not stop
the following: the next theme change puts the theme's colour back, so a
colour an application means to keep goes through `SetStyle`, or is set
again from its own change handler. A **font size set by hand** is the
exception: `SetFontSize` / `SetFont` on a label, a button or a tree view,
and on the list's default delegate, is remembered, and the next theme
change keeps that size (and `SetFont`'s family) while the colours follow -
a caption with a size of its own no longer jumps to the body size when the
look changes, and needs no `SetFollowTheme(false)` for it. A list hands the
theme on to its delegate (`IItemDelegate::ApplyTheme`), also to one set
with `SetDelegate` after the list was made; the default delegate keeps a
text colour or size the application set on it. A modal dialog's `SetStyle`
follows the same rule for its type sizes: a style that changes only sizes
(the message, details and button sizes an application runs its UI at, as
the file display's and the Save settings' dialogs set) keeps the dialog
following, and every theme change after keeps those sizes; a style that
changes the message or details colour stops the following, as any
`SetStyle` by hand does. The password checklist's and strength meter's
`SetConfig` follow it as well: a config that sets the style, the sizes or the
level colours keeps them following, one that chooses a text, an unmet or a
track colour stops it. A dialog left open while the theme changes is
re-styled whole - its surface, message, buttons by their role and the
elements added to it.

```cpp
UltraCanvasUIElement::SetFollowThemeByDefault(true);        // what the policy does; an Own application's own call
input->SetFollowTheme(true);                                // styled now, and on every change
panel->SetFollowTheme(true);
button->SetFollowTheme(false);                              // keeps the look it has
bool follows = input->GetFollowTheme();
bool byDefault = UltraCanvasUIElement::FollowThemeByDefault();
ButtonStyle own = button->GetStyle();
own.cornerRadius = 10;
button->SetStyle(own);                                      // styled by hand: follows no more
button->SetFollowTheme(true);                               // the roles over the hand-set style, following again
button->SetFontSize(15.0f);                                 // kept through every theme change; the colours follow
```

Some defaults are made for one look and change with the theme's `dark`
flag, so a light window looks as it always did and a dark one is not left
with light parts: under a dark theme the split pane's handle and the icons
on its bar take the roles (`SplitPaneStyle::FromTheme`), the scrollbar's
thumb is the track mixed toward the ink rather than the bright control
border, a tree's and the clipboard history's selected row is the soft
accent with ink on it (a coloured icon on it keeps its contrast), the
section card (`GroupBoxVisualStyle::SectionCard(theme)`) is the panel on the
ground, and a button's `SetColors` / `SetTextColors` with fewer than four
colours derive a disabled face and text that sink toward the ground instead
of turning light grey.

`SetCurrent` calls every **change handler** after the switch. The
application installs one at start-up (`UltraCanvasApplicationBase::Initialize`)
that walks its windows - every element that follows re-styles - and sets
the tooltip manager's style from the theme, so an application switches
its look with one call and re-applies by hand only what it styled by hand:

```cpp
int handler = UltraCanvasTheme::AddChangeHandler([](const UltraCanvasTheme& theme) {
    // an application's own panels, drawn from the roles
    (void)theme.roles.panel;
});
UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());     // the handlers run, the windows re-style
UltraCanvasTheme::RemoveChangeHandler(handler);
```

A handler added during a change is not called for that change; one
removed during a change is not called again.

An element with a colour of its own that no shared role fits names an
**element role** with a derived fallback, as the timeline does: the
checkbox's mark and the radio's dot (`checkbox.mark`, `radio.dot`, the
accent), a filled rating symbol with its hover and outline (`rating.on`,
`rating.hover`, `rating.border`, the amber the struct defaults to on any
window), a met and an unmet rule of the password checklist
(`password-rule.met`, its green; `password-rule.unmet`, the danger role) and
the strength meter's empty track (`password-strength.track`, a quiet grey of
the look), a stepper's error glyph (`stepper.on-error`, white), the
calendar's weekends (`calendar.weekend`, its red), the clock's dial
(`time-picker.clock-face`, the pressed fill), a scrollbar's track and
thumb (`scrollbar.track`, `scrollbar.thumb`, the panel and the control
border), a columns tree's section header (`columns-tree.group-header`,
`columns-tree.on-group-header`, its black bar), the filer's overlays
(`filer.icon-menu`, `filer.on-icon-menu`, `filer.icon-menu-done`,
`filer.extension-bar`, `filer.extension-tag`, `filer.on-extension-tag`),
the colour picker's markers (`color-picker.marker`,
`color-picker.marker-outline`, white and black), the rich text edit's
paper and desk (`rich-text.page`, the lighter of the well and the panel;
`rich-text.desk`, the panel a shade darker), the spreadsheet's sheet
(`spreadsheet.page`, chosen as the rich text edit's paper is), the Markdown
display's page (`markdown.page`, the same), the busy indicator's second arc
(`busy-indicator.second-arc`, its orange), the recorder's pulse
(`audio-recorder.pulse`, its red), the video player's, recorder's and
tile's dark stages and bars (`video-player.stage`,
`video-player.control-bar`, `video-recorder.stage`,
`video-recorder.control-bar`, `video-tile.stage`, `video-tile.caption`),
the slideshow's stage (`slideshow.stage`, its black) and the curve
editor's identity line (`curve-editor.diagonal`, its red).

```cpp
UltraCanvasTheme brand = UltraCanvasTheme::Light();
brand.SetRole("rating.on", Color(242, 165, 58));                 // the brand's star
brand.SetRole("calendar.weekend", brand.roles.inkMuted);         // weekends quiet, not red
CheckboxVisualStyle box = CheckboxVisualStyle::FromTheme(brand); // the accent for the mark: not named
RatingStyle stars = RatingStyle::FromTheme(brand, RatingStyle());
```

### A document's own colours

A document states its colours for white paper. `AdaptDocumentColorToPage`
fits one to the page a view draws it on: unchanged on a light page, on a dark
one its lightness turned over and set between the page's and the ink's, the
hue kept. The rich text edit and the spreadsheet draw with it.

```cpp
const ThemeRoles& r = UltraCanvasTheme::Current().roles;
Color shown = AdaptDocumentColorToPage(Color(0, 0, 128), r.panel, r.ink);   // dark blue, light blue in the dark
```

### Colours chosen for the light look

An element (or a page) that draws with colours of its own - a caption's
grey, a pale panel, an unlit segment - can carry them into a dark theme
without a second palette: `ForDarkLook` turns a colour's lightness over
into the dark look's range and keeps its hue, so white lands near the
panel, black near white ink, a pale green panel becomes a dark green one
and grey text light grey. Alpha is kept. `ForThisLook` does it under a dark
theme and returns the colour unchanged under a light one. The gauge draws
its greys through it (`UltraCanvasGaugeDiagramElement`), and the demo app's
pages through `DemoKit::Themed`. Value colours - an accent, a warning red,
a chart's palette - are better left as they are.

```cpp
const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
Color caption = theme.ForThisLook(Color(110, 110, 120));     // grey text, light grey in the dark
Color panel = UltraCanvasTheme::ForDarkLook(Color(232, 245, 233)); // a pale green panel, dark green
```

### Colours set by hand that follow the look

An element that follows the theme takes its own style from it. What it does
not take is what an application put on it from its design: the fill of a
card, the border of a surface, a caption in the danger colour, a button style
of the application's own. Set once from the theme in force, such a colour
stays as it was when the look changes - a white card on a dark window.

`UltraCanvasThemeFollow` (`UltraCanvasThemeFollow.h`) keeps the function that
set it and calls it again after every theme change:

```cpp
// doc-check: std::shared_ptr<UltraCanvasContainer> card; std::shared_ptr<UltraCanvasLabel> note; std::shared_ptr<UltraCanvasButton> button;
UltraCanvasThemeFollow::Fill(card, &ThemeRoles::panel);            // a background from a role
UltraCanvasThemeFollow::Frame(card, 1.0f, &ThemeRoles::line, ThemeRadius::Surface); // a border: width, role, radius
UltraCanvasThemeFollow::Ink(note, &ThemeRoles::inkMuted);           // a text colour
UltraCanvasThemeFollow::Style(button, "style", [](UltraCanvasButton& b, const UltraCanvasTheme& theme) {
    ButtonStyle style = ButtonStyle::FromTheme(theme, b.GetStyle());
    style.cornerRadius = 12.0f;                                      // the application's own shape
    b.SetStyle(style);
});
```

- `Fill`, `Ink` and `Frame` take one of the theme's roles
  (`&ThemeRoles::panel`), or a function of the application's that returns a
  colour (`Color RowStripe()`, reading `UltraCanvasTheme::Current()`): an
  application whose light look is a design of its own returns its constant
  under a light theme and a role under a dark one, so the light look stays
  as it is and the dark one is the theme's.
- `Style(element, slot, apply)` is the general form: `apply(element, theme)`
  runs at once and again on every change. An element holds one function per
  slot (`"fill"`, `"ink"`, `"frame"`, or a name of the caller's); a later one
  for the same slot replaces the earlier - a row selected, then not.
- The functions run after the application's own walk of its windows
  (`ApplyTheme` on every following element), so a colour set here stands over
  the element's themed style, and in the order they were last set.
- An entry holds its element weakly and ends with it: nothing has to be
  removed. `Forget(element.get(), slot)` drops one early; `Reapply()` runs
  them all by hand; `Count()` is the number kept.

A style set by hand (`SetStyle`) stops an element following the theme; inside
`Style` the application can put the theme over the element first
(`element.ApplyTheme(theme)`) and its own sizes or colours after. UltraPaint,
UltraStoreAdmin and UltraAIServerAdmin are built this way: their light look
is their own, their dark look the theme's roles, and a change of look -
the desktop's or the application's own (`SetAppLook`) - reaches every
hand-styled element.

## Fonts and text roles

The font half of a look lives in the theme too: `fonts.ui`, the interface
font at its base size in points; `fonts.mono`, the monospace font; and
`fonts.scale`, the host's text scale over both (the window's DPI is
applied after). A preset carries the bundled Ubuntu 12 and Ubuntu Mono 12;
`FromHost` puts the desktop's in. An element's text plays a role, and the
role has a size: `Body` 1.0 of the base, `Caption` 0.92 (the 11 pt of a
12 pt base), `Small` 0.85, `Heading` 1.25, `Title` 1.5, `Mono` the
monospace font at the body size, each to the quarter point.

```cpp
UltraCanvasTheme theme = UltraCanvasTheme::Current();
double caption = theme.FontSize(ThemeTextRole::Caption);         // 11 for a 12 pt base at scale 1
FontStyle heading = theme.Font(ThemeTextRole::Heading);          // the interface font at 1.25 of the base
FontStyle code = theme.Font(ThemeTextRole::Mono);                // the monospace font
theme.fonts.ui.fontFamily = "Segoe UI";
theme.fonts.ui.fontSize = 9;
theme.fonts.scale = 1.25;                                        // Body is then 11.25
```

Every `FromTheme` reader sets its style's family and size from `Font(role)`
by the role its text plays: the button, label, dropdown, text input, menu,
switch, checkbox, radio, segmented control, spinner, rating, calendar,
the date and time pickers, the list's rows, the tree, the filer, a group
box's caption, the breadcrumb, the pagination, the colour picker, the
chip, the collapsible panel's title, the sidebar's items, the
auto-complete's list and the new-document dialog's types at `Body`, a
stepper's titles too; a heading label, a card's title and the
new-document dialog's title at `Heading`; the tooltip, a slider's value,
a dialog's details, a stepper's descriptions, a list's header, the
filer's small text, the palette manager, the badge, the collapsible
panel's detail, the sidebar's sections and badges, the video tile's
caption and the font viewer's captions at `Caption`, the dialog's message
at `Body`, the tab titles at `Caption`; the rich text edit keeps the
document's fonts, the slideshow its display sizes; the album, the timecode field and
the timeline take the families only (their sizes are pixels of a design).
The style struct's own literal stays the default of an element styled by
hand, as the colour defaults do. The text area keeps its font: it is the
document's, not the window's.

## The shape

`theme.shape` (`ThemeShape`) is what is neither a colour nor a font: the one
scrollbar every element draws, how round the corners are, how wide the line
round what has the keyboard is.

| `shape.scrollbar` | Default | |
|---|---|---|
| `thumb` | 8 | the bar itself; 6 under *Slim*, 12 under *Wide* |
| `inset` | 2 | to the edge, to the content and at its two ends |
| `minThumb` | 30 | the thumb is never shorter |
| `round` | `true` | fully round ends; square where the person asked for square corners |
| `alwaysShown` | `true` | `false`: while the pointer is over the view, while it is held, and for a second after the view moved |
| `Gutter()` | 12 | the room beside the content: `thumb + 2 * inset` |

An element's scrollbar takes the shape each time it is drawn, so a change
reaches bars that exist, under `SetFollowTheme(false)` too. `Modern`,
`Minimal`, `DropDown` and `Default` are the same bar; `ScrollbarStyle::Classic`
(16 px, square, with arrows) and a style that states a `trackSize` of its own
keep theirs. A layout asks `ScrollbarStyle::Gutter()` for the room, never
`trackSize`, which is 0 while the theme decides.

```cpp
const int room = ScrollbarStyle().Gutter();                      // beside the content, whatever was chosen
UltraCanvasTheme theme = UltraCanvasTheme::Current();
theme.shape.scrollbar.thumb = 10;                                // a design's own width
UltraCanvasTheme::SetCurrent(theme);                             // every bar and every layout takes it
```

An element that paints its whole view itself draws its bars with
`PaintedScrollbar` (`UltraCanvasScrollbarPainter.h`; the header shows how),
everything else has an `UltraCanvasScrollbar`. `scripts/check_ui_reuse.py`
refuses a scrollbar drawn any other way, and `Tests/ScrollbarShapeTest.cpp`
measures them all.

### Corners

`shape.corners` is the person's choice. It sets three radii, one for each kind
of thing:

| | *Square* | *Soft* (default) | *Round* | A style says | For |
|---|---|---|---|---|---|
| `controlRadius` | 0 | 4 | 8 | `ThemeRadius::Control` | buttons, fields, dropdowns, spinners, pickers, segments, tag inputs |
| `surfaceRadius` | 0 | 8 | 12 | `ThemeRadius::Surface` | menus, opened lists, tooltips, dialogs, cards |
| `markRadius` | 0 | 3 | 5 | `ThemeRadius::Mark` | checkboxes, swatches, the highlight of a row |

A style's `cornerRadius` or `borderRadius` is one of the three unless it
states a number. The three are looked up each time the element is drawn, so
the *Corners* setting reaches what is on the screen; a number of 0 or more is
kept whatever the person chose. What is round by nature - a chip, a switch, a
slider's track, an avatar - does not change, and neither do charts and
diagrams, whose rounding is part of the picture.

```cpp
ButtonStyle keep;                                   // cornerRadius is ThemeRadius::Control
keep.cornerRadius = 12.0f;                          // a design's own, under every choice
auto panel = std::make_shared<UltraCanvasContainer>("panel");
panel->SetBorders(1, UltraCanvasTheme::Current().roles.line, ThemeRadius::Surface);
const float r = ThemeCorners(ThemeRadius::Control, 120, 28);   // in pixels, at most half the shorter side
```

A style's number may be one of the three: read it through `ThemeCorners`
before calculating with it.

### The focus line

`shape.focusWidth` (2 px) is the width of the line round what has the
keyboard, in the role `focus`, along the control's own corners. An element
that draws a frame draws both with `DrawControlFrame`
(`UltraCanvasControlFrame.h`), one whose face has several parts draws the line
with `DrawFocusLine`. It lies inside the element, so nothing moves when the
focus comes and goes; on a face in the line's own colour, a dialog's main
button, a pixel of the ground keeps the two apart. A field without a border
shows none: it belongs to an element round it, which does.

### Rows of an opened list

`RowHeight()` is the height of a row in a menu, a dropdown's list, an
auto-complete and a font list: the body text's line with 5 px above and below,
28 px at the bundled 12 pt, growing with the text. A style's `itemHeight` of 0
means it. An opened list is a panel like a menu's, `ThemeRadius::Surface`
round (`UltraCanvasListView::SetOpenedLook`), and with the same drop shadow:
`PopupShadow::Opened()` is the one under everything a control opens over the
page, a menu, a list, a calendar or a time panel, stronger in a dark look. An
element of your own that opens as a popup returns it from `GetPopupShadow`.
`Tests/OpenedPanelShadowTest.cpp` opens each of them and compares.

![A Markdown view, an opened list and a spreadsheet with two charts, in the light and the dark look](images/theme-views-light-dark.png)

`Tests/ControlShapeTest.cpp` measures the corners and the focus line of a
form's controls under each choice, and `scripts/check_ui_reuse.py` refuses a
framework style whose corners start at a number and a focus line stroked by
hand.

## The theme from the host

`FromHost` builds the theme a desktop asks for from what
[`UltraCanvasHostAppearance.md`](UltraCanvasHostAppearance.md) read:
`Light()` or `Dark()` by the host's dark flag, `LightHighContrast()` or
`DarkHighContrast()` when it asks for high contrast (black on white or
white on black, every ink at 7:1), the five accent roles derived from the
host's one accent, its fonts and text scale; the name says so (`Host
Dark`, `Host Light High Contrast`).

```cpp
UltraCanvasTheme host = UltraCanvasTheme::FromHost(app->GetHostAppearance());
ThemeRoles derived = UltraCanvasTheme::DeriveAccent(UltraCanvasTheme::Dark().roles, Color(0xe9, 0x54, 0x20), true);
double ratio = UltraCanvasTheme::Contrast(derived.onAccent, derived.accent);   // at least 4.5
```

`DeriveAccent` keeps the readability the test enforces: text on the
accent is white on any accent white already reaches 3:1 on - the blues,
reds, purples, oranges and mid greens a desktop offers - and the dark ink
only on a light accent (yellow, light cyan, a pastel). WCAG 2 contrast
alone would put black on the Windows blue `0,120,215` (4.67:1 against
white's 4.499:1), which is hard to read; so the accent is moved toward
black (white text) or white (dark ink) a step at a time until the text
reaches 4.5:1 (7:1 for high contrast) - that blue becomes `0,113,202`, a
yellow stays itself; `accentHover` is the accent moved 8 % toward the ink;
`accentSoft` the accent at 14 % over the panel when light; when dark at
18 %, and more (to 60 %, the accent lightened first where even that is
not enough - a black accent) until the tint reaches 1.4:1 on the panel,
with `ink` keeping 7:1 and `inkMuted` 4.5:1 on it, so a selected row shows
under a navy, purple or black desktop accent too;
`focus` the accent unless it fails 3:1 on the ground, then `lineStrong`.

### The stock blue is the accent

Before the theme, an element's style defaulted to a fixed blue -
`Colors::Selection` (`0,120,215`), or `0,122,204` in some diagrams - for its
selection, hover outline, rubber band or minimap viewport. Where an element
is not built from the theme (the charts and diagrams, the spreadsheet, the
notification toast, a tree styled by hand), it reads those colours through
`UltraCanvasTheme::Accented` when it draws: the stock blue becomes the
accent of the theme in force with its own alpha, so a selection wash stays
a wash in the desktop's colour, while any colour the application chose is
drawn as it is. The presets that wore the blue - `ButtonStyles::PrimaryStyle`
and `SecondaryStyle`, `SegmentedControlStyle::Modern` and `Flat`,
`BreadcrumbStyle::Pills`, `Arrow` and `Steps` - take the accent (and the
text that reads on it) when they are built.

```cpp
Color wash = UltraCanvasTheme::Accented(Color(0, 120, 215, 40));   // the accent at alpha 40
bool stock = UltraCanvasTheme::IsStockBlue(Colors::Selection);     // true
```

An application that wants the fixed blue whatever the desktop's accent -
UltraFiler's path bar, whose colours are a setting - sets a colour of its
own on the style after the preset.

## The policy

The application decides what the theme follows
(`UltraCanvasApplication::SetThemePolicy`): `FollowHost`, the default,
builds `FromHost(GetHostAppearance())` in `Initialize` before the first
window and again on every host change, so switching the desktop to dark
re-styles every element that follows and every window built with the
default background takes the theme's ground; `Light` and `Dark` take the
framework's preset with the host's fonts; `Own` leaves the theme to the
application, with a provider - a function from the host to the
application's theme, UltraVideo's `ThemeFor` is one - called at start and
on every change when it gave one. An application that calls `SetCurrent`
itself under another policy has taken over: the policy does not put its
theme back over it.

An `Own` provider builds the application's theme and takes the host's
fonts onto it with `TakeHostFonts` - the interface and monospace fonts
where the host names one, the text scale where it is positive, as
`FromHost` does - so the application's colours come with the desktop's
fonts; `TakeHostShape` beside it does the same for the scrollbars the person
chose (*The shape* below). UltraVideo, UltraPress, UltraAlbum, ChatCube and
UltraDBAdmin do this: their `ThemeFor` / `AppTheme` is the provider, the look
picked from their own setting (`system`, which follows the desktop, `light`
or `dark`) where they have one.

```cpp
app->SetThemePolicy(ThemePolicy::Own);
app->SetThemeProvider([](const HostAppearance& host) {
    UltraCanvasTheme theme = host.dark ? UltraCanvasTheme::Dark() : UltraCanvasTheme::Light();
    theme.name = "My app";
    theme.TakeHostFonts(host);
    theme.TakeHostShape(host);
    return theme;
});
ThemePolicy policy = app->GetThemePolicy();
bool fromPolicy = app->ThemeIsFromPolicy();                      // the current theme is the policy's
```

## The setting

A person's choices over the desktop, for every UltraCanvas application at
once: `Appearance.conf` in the UltraCanvas settings folder
(`UltraCanvasSettingsFolder.h`), the `Emoji.conf` pattern - every line
optional, a missing or `system` line meaning "what the host says":

```
look=system          system | light | dark
accent=system        system | #rrggbb
font=system          system | <family>
fontsize=system      system | <points>
scale=1.0            over the host's text scale, 0.5 to 4
contrast=system      system | high | normal
lighttext=firm       firm | plain
scrollbar=normal     slim | normal | wide
scrollbarshow=always always | pointing | system
corners=soft         square | soft | round
```

The last three are the shape (above). Lines this version does not know are
kept when the file is written.

`lighttext` is the one line no host has a word for: `firm`, the default,
draws light text on a dark ground a second time so it keeps its weight
(*Light text on a dark ground* in
[`UltraCanvasTextRenderingExamples.md`](UltraCanvasTextRenderingExamples.md));
`plain` draws every text once.

`AppearanceSettings` (`UltraCanvasAppearanceSettings.h`) is the file:
`Parse` and `Serialize` are the text and back, `ApplyTo` puts the choices
over a `HostAppearance` (the source gains `+settings`), `Load` and `Save`
are the file, written beside and renamed over. The application applies it
on every read of the host, before the `ULTRACANVAS_HOST_APPEARANCE`
override, which still wins for one run; under `FollowHost` the theme is
then built from the result, so `look=dark` on a light desktop is a dark
theme in the desktop's font, and `scale=1.25` makes every text a quarter
larger than the desktop's. UOS-Settings > Appearance > Look writes it
(`Docs/UOSSettings/README.md`); an application may write it too, with
`Save`, when a choice of its own should be a choice for every application.

A change reaches a running application without a restart: the application
base owns one `UltraCanvasSettingsWatcher` (`UltraCanvasSettingsWatcher.h`)
on the settings folder - one `UltraCanvasFolderWatcher` where the build has
a native backend, a five-second poll of the files' modification times where
it has none - and a change to `Appearance.conf` re-reads the host, so the
policy, the elements that follow and the host appearance handlers all hear
it as they hear a change of the desktop. `Watch(fileName, handler)` takes
another file; the handlers run on the UI thread once per burst of changes.

```cpp
AppearanceSettings settings = AppearanceSettings::Load();      // the file, or the defaults
settings.look = "dark";
settings.scale = 1.25;
settings.Save();                                                 // every application follows within a moment
HostAppearance host = app->GetHostAppearance();                  // the host with the file applied
bool fromSettings = host.source.find("+settings") != std::string::npos;
```

### The application's own look

One application may differ from the desktop: its own `look`, kept in
`Appearance.<App>.conf` beside `Appearance.conf` (`<App>` the name the
application gave `Initialize`), read with `AppearanceSettings::LoadFor` and
written with `SaveFor`. The application applies it after `Appearance.conf`
and before the override - the order is the host, `Appearance.conf`,
`Appearance.<App>.conf`, `ULTRACANVAS_HOST_APPEARANCE` - and the source gains
`+app`, so a person who keeps a light desktop reads their mail dark. Nothing
in the application has to read it: under `FollowHost` the theme is built
from the result, an `Own` provider is handed it as the host, and the file is
watched like `Appearance.conf`.

`UltraCanvasApplication::SetAppLook("system" | "light" | "dark")` is the
choice and `GetAppLook()` what is in force; `"system"` removes the file. The
control an application's settings show for it - a dropdown, a menu entry, a
settings page, a dialog - is
[`UltraCanvasAppLookChoice.md`](UltraCanvasAppLookChoice.md).

```cpp
UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
bool saved = app->SetAppLook("dark");                            // this application alone, at once and from the next start
std::string look = app->GetAppLook();                            // "dark"
bool own = app->GetHostAppearance().source.find("+app") != std::string::npos;
```

## Related

- [`UltraCanvasAppLookChoice.md`](UltraCanvasAppLookChoice.md) — the System / Light / Dark control an application's settings show
- `Docs/UltraCanvas/UltraCanvasVideoTimeline.md`, `UltraCanvasTimecodeField.md` — the two readers with element roles of their own
- `Docs/UltraCanvas/UltraCanvasTooltipManager.md` — `TooltipStyle::FromTheme`, the manager's style
- `Apps/UltraVideo/UltraVideoTheme.h` — a design's tokens mapped onto the theme (`ThemeFor`)
- [`UltraCanvasHostAppearance.md`](UltraCanvasHostAppearance.md) — what `FromHost` reads: the desktop's dark flag, contrast, accent, fonts and text scale
- [`UltraCanvasHostThemeProposal.md`](UltraCanvasHostThemeProposal.md) — the whole: every element following by default (T4), the setting and UOS-Settings (T5)
- [`UltraCanvasThemeShapeProposal.md`](UltraCanvasThemeShapeProposal.md) — proposed: the shape in the theme too, one scrollbar and one set of corners
