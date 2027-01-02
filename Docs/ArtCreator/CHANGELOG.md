#### 2027-01-01 *0.8.49*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.8.48*
- **A text can be centred from top to bottom.** The height of its frame was a
  guess, 1.2 times the size, and a word put in the middle of a card stood too
  low. The frame now has as much room above the capitals as the font has below the
  line they stand on, so capitals and figures are in its middle in every font.
  *Align*, the height in the option bar, the handles and `centerY`, `y` and
  `height` in a script use it. It is the same for every word of a font: names
  centred side by side stay on one line.

#### 2026-12-31 *0.8.47*
- **A text is as wide as its letters, so centring one puts it in the middle.**
  ArtCreator counted every letter as equally wide: "iiii" had the same frame as
  "WWWW". The frame now follows the letters in the font they are drawn in, and
  with it everything that uses it: *Align*, the width in the option bar, the
  handles round a selected text, clicking one, and `centerX`, `x` and `width`
  in a script.
- **Letters are spaced evenly at every size.** Small letters stood too close
  together or too far apart, because each one was put on a whole point.

#### 2026-12-30 *0.8.46*
- **The Script Editor is the framework's now** (`UltraCanvasScriptWindow`). It
  looks and works as before; the output is emptied when a script starts.

#### 2026-12-30 *0.8.45*
- **Another edition of ArtCreator can add commands.** `ArtCreatorExtension.h`:
  a feature in a source file of its own registers commands for the menus,
  toolbars and shortcuts. ArtCreator itself has none and is unchanged.

#### 2026-12-28 *0.8.44*
- **You can see which drawing is open.** The tabs were all drawn flat on the same
  ground; the open drawing's tab is now a capsule in the accent colour.
- **Edit > Settings**, a settings window, with **Display > Tab style**: six looks
  for the tabs, each shown by an example - filled capsule, outlined capsule,
  boxes, a line below or above the open tab, rounded tabs. A pick shows at once
  in every ArtCreator window and is kept.
- **The zoom buttons moved from the toolbar to the right end of the status bar:**
  zoom out, the zoom in percent, zoom in, *Fit Page*, *Fit Page Width* and *Actual
  Size*. They stay there in a narrow window, and a click on them leaves the keys
  with the canvas, so Space+drag pans at once. The toolbar's *Zoom* group is still
  offered (right-click the toolbar), off by default.

#### 2026-12-25 *0.8.43*
- **Scripts that control other applications** (`Docs/ArtCreator/Scripting.md`,
  *Other applications*). `application("UltraPaint")` opens files, chooses from
  menus, fills in dialogs and presses buttons in any UltraCanvas application
  that runs one copy at a time. One that is not running is started, after
  asking; and each asks, once, whether ArtCreator may control it. *Script >
  Script Permissions* lists what has been allowed and takes it back.
- **Scripts of other applications draw in ArtCreator**, too, once you allow it:
  they find the same `document` as a script of its own, in the window used
  last. One undo step, and nothing left behind when the script fails.

#### 2026-12-24 *0.8.42*
- **Scripts in English sentences** (`Docs/ArtCreator/Scripting.md`, *The three
  syntaxes*). A list in the Script Editor chooses between *Modern*, which reads
  like JavaScript, *Natural* - `set fill of sun to "gold"`, `move sun by 10, 5`
  - and *Classic*, the same in `tell` blocks. The script in the editor is
  written in the one chosen and does the same; recorded scripts come in it, and
  *Reference* shows its words. A script file runs in whichever it is written.

#### 2026-12-24 *0.8.41*
- **Script > Record Script writes a script of what you do**
  (`Docs/ArtCreator/Scripting.md`, *Recording a script*). Draw, move, colour,
  align, group, add layers and pages; *Stop Recording* opens the script in the
  Script Editor. What was selected at the start is `selected` in it, so it
  works on other shapes too; an undone step is not in it; what scripts have no
  word for is noted in a comment. A red *Recording* and a *Stop Recording*
  button stand in the status bar meanwhile.
- **Scripts can say more**: gradients (`linearGradient`, `radialGradient`),
  `shadow`, `feather`, `dash`, arrowheads, line profiles and brushes, a path's
  `data`, a text's `underline`, `align`, `letterSpacing` and `lineSpacing`,
  `scale` about a point, and `document.plainStyle` to draw the same whatever
  the panels show. A line break in a text begins a new line of it.
- **Fixed: Undo after dragging in the colour picker or on the gradient ramp**
  went back to a colour passed on the way, not to the one before.
- *Align > Centre on Page* is one undo step instead of two.
- **A script is one undo step whatever it did**: the shapes on every page and
  the pages it added or moved go together, and a script that fails leaves
  nothing in the undo list and what could be redone before it still can.
- **Fixed: what was done on a page could be lost to Undo and Redo.** A new
  page undone and redone came back without what had been drawn on it, and
  after bringing back a deleted page the steps made on it could no longer be
  undone.
- The Script Editor's text and output go from edge to edge of its window.

#### 2026-12-24 *0.8.40*
- **Page changes are undone with the edits.** A drawing keeps one undo list
  for all its pages, in the order things were done: adding, duplicating,
  deleting, moving and renaming a page are steps on it beside the edits on
  each page, and Undo / Redo walk it, showing the page a step is about
  (*Undo Delete Page* brings the page back with its content and its own
  undo history). Delete no longer asks first.
- **Pages are dragged to their place in the Pages card.** A blue bar marks
  where the page would go; the panel scrolls on near its edges; the move is
  an undo step.
- **A PDF's text opens as lines to edit as sentences.** Its words, which
  many PDFs set one by one, are joined into one text per line (see the
  framework's entry).

#### 2026-12-24 *0.8.39*
- **Scripts: ArtCreator can be automated with UltraScript**
  (`Docs/ArtCreator/Scripting.md`). The new *Script* menu has a *Script
  Editor* - a script to type, run (F5), open and save, what it writes and an
  error's line below it, and a reference of everything it can say - and *Run
  Script...* for one from a file.
  - A script draws shapes, texts and paths, finds shapes by name, changes
    their place, size, angle, colours, line and text, works with layers,
    groups, pages and the selection, and runs the menus' commands
    (`app.run("align.left")`).
  - It is one undo step. One that fails changes nothing.
  - It reaches the drawing shown, not files, other programs or the network,
    and is stopped after 30 seconds or 200,000 new shapes.
- **Fixed: after opening a saved drawing, a copied or newly drawn shape could
  share its internal name with one already there**, and an undo could then
  select the wrong one of the two.

#### 2026-12-23 *0.8.38*
- **Export shows what the file will look like.** The settings of a picture type
  have a preview: a square part of the drawing, enlarged, as the file will show
  it; left of it a small picture of the page with a frame that chooses the part,
  and a *Zoom* list from 1 to 5 times; and about how large the file will be. It
  follows the settings and the size chosen.
- **The line width has a list of widths, and follows what is typed.** The
  *Line width* field in the option bar was a number with two small step
  arrows. Its arrow now opens a list - 0, 0.25, 0.5, 0.75, 1, 2, 4, 8, 16, 24
  and 36 pt - and any other width is typed into the field. The drawing changes
  with every key, not only on Return; Esc goes back to the width before, and
  one typed number is one undo step. The arrow keys and the wheel still step
  the width.
  - **With the drawing tools the width changes the selected object too**, as
    the line's style, arrowheads and brush did already: a rectangle just drawn
    takes a new width without a change to the Selector.
  - **0 is no line.** The object keeps the line's colour, dashes and
    arrowheads for when it has a width again. An open line drawn at 0 becomes
    a hairline, so that it can be seen.
  - Stepping a selected line's width with the Selector no longer stops after
    one step: the field was rebuilt under the key that was held.

#### 2026-12-17 *0.8.37*
- **The browser build fills the browser window.** ArtCreator's page opened
  a 1280 x 840 window in the corner of the page. Its window is now
  maximized to the browser window, and it follows when that is resized or
  zoomed.

#### 2026-12-17 *0.8.36*
- **A click that selects no longer marks the drawing changed.** The Selector
  begins an edit on every press and gives it up when nothing moved; the
  window took that for a change, so clicking an object put the unsaved dot on
  the tab and Close asked to save an untouched drawing. A cancelled edit now
  leaves the drawing as it was; a drag, a nudge and every real edit still
  mark it.
- **Pages, with a page manager.** A drawing can have several pages, each with
  its own size, layers and undo history. The page manager, the *Pages*
  card at the foot of the right-hand panel, shows every page small, two to a
  row, with its number and name, the one being
  edited marked: a click shows a page, a double click names it, and *New
  page*, *Duplicate*, *Delete* and *Help...* sit above the list. The new
  *Page* menu moves pages up and down and steps between them (Page Up /
  Page Down go to the previous / next page); *View > Page Manager* hides or
  shows the card (kept as `view.pages`). The status bar shows *Page 3 of
  12* after the zoom.
- **A multi-page XAR, PDF, DOCX, ODT or DOC opens with all its pages**, and
  Save keeps every page in XAR and PDF. Saving a drawing of several pages to a
  format with one page saves the page shown as a copy, and the status bar
  says so; Save of a drawing opened from a word-processing document offers
  XAR.
- **Text cut into lines keeps its line breaks and line spacing in XAR.**
- **The right-hand cards fold.** A click on the title of Colour, Gradient,
  Layers, Pages or Icon folds the card to its title bar or opens it, and the
  cards under it move up; which are folded is kept between starts
  (`panels.folded`).

#### 2026-12-16 *0.8.35*
- **The Wave tool's forms "Triangle" and "Square" have their own
  translations.** They shared the catalogue entries of the arrowhead shapes
  of the same English names, so a square wave read as the geometric square
  (German "Quadrat" where a wave is a "Rechteck"). They are their own
  entries now (`TrC("wave", ...)`), translated in all 30 languages in the
  form of "Sine" and "Sawtooth" beside them.

#### 2026-12-16 *0.8.34*
- **In a browser, a drawing saved as `.xar` opens again.** The browser
  builds - the page and the app on the UltraCanvas runtime - read Xara
  drawings, as the desktop does: the XAR plugin's reader is in them now.

#### 2026-12-16 *0.8.33*
- **The option bar's new texts are translated** in the 28 languages that
  lacked them: the Crop, Rotate and Scale tooltips, the rotation handle's
  two looks, *Line Style* with *Dash-dot* and *Long dashes*, the scroll
  buttons of a long option bar, and the export status lines. Each read a
  second time by an independent reader.

#### 2026-12-16 *0.8.32*
- **The speech bubble, spiral and wave options and 50 other texts are
  translated** in all 30 languages; they were English in every one. Drafted
  per language and read a second time by an independent reader, who looked
  the tail kinds up in the source (*Swept*: curved along one edge to a
  sharp point; *Flush*: one edge running straight on from the body).

#### 2026-12-16 *0.8.31*
- **Scrollbars on the drawing**: zoomed in until the page no longer fits the
  window, the drawing shows a scrollbar along the bottom and one down the
  right, to see where the view is on the page and to move it - drag the
  thumb, click the track, or turn the wheel over a bar. They go again once
  the whole page is in view (the framework's vector canvas, see
  `Docs/UltraCanvas/CHANGELOG.md`: "The vector canvas has scrollbars").
- **Crop is the Selector's middle set of handles**: a click on the selected
  object steps to the next handles - Scale, then Crop where it is a picture,
  then Rotate, and round again. Until now a second click went from Scale to
  Rotate, and cropping was a tool of its own, reached from the palette or by
  a double click.
  - The handles switch in the option bar is three icons - Scale | Crop |
    Rotate, each with its tooltip - no wider than the two words it was. Crop
    is greyed unless one picture is selected.
  - While cropping, the same switch stands in the bar, so Scale and Rotate
    are one click back; *Show whole picture* is under it.
  - The crop handles are crop marks - a heavy angle at each corner of the
    frame and a bar on the middle of each side - not the squares of Scale,
    so the frame says what a drag does.
  - The Bitmap menu's Crop item has a 16 px drawing of its own.
- **Icon mode: the Icon card's checkboxes are no longer cut off.** Grid, Snap
  and Mark soft had widths fixed for the English words, so the German ones
  read "Raste", "Ausric", "Weiche mar". Each box is now as wide as its text,
  and the row goes onto a second line where the three do not fit.
- The system's Save and Open windows now take ArtCreator's own look, the
  export settings window is in the reader's language, and the number fields'
  arrows are in proportion to the text on Windows: three framework changes,
  described in the framework's changelog.
- **The line gallery is tested**: what a line's style is made of - the
  width profiles, the brushes, the dash patterns - and how a style is put
  into a line and read back from one moved out of the window's code into a
  header of its own (`ArtCreatorLineGallery.h`), where a test reaches it.
  `ArtCreatorLineGalleryTest` holds it to this: every profile, brush and
  dash style reads back as itself at any line width; the dashes keep their
  proportions when the width changes; a dash pattern an imported drawing
  brought is left alone; a line without arrowheads leaves the arrow size as
  it was. Nothing changes in what is drawn.
- **Sharper Mirror icons**: Mirror Horizontally and Mirror Vertically show
  UltraPaint's flip icons in the menus - the two triangles a clear pixel
  either side of a finely dashed axis, where the old drawing's four dashes
  ran into them. The toolbar's 24 px pair is drawn the same way: the
  triangles two pixels from a one-pixel dashed axis.
- **Options show what they do**: in the option bar a choice is a picture of
  its result wherever one tells it, and is named only where none does.
  - **A line's lists are samples of the line**: each arrowhead on the end
    of a line, each width profile as the line thinning or bulging (start
    thick and go thin, and the others), each brush stamped along it. The
    samples are rendered by the drawing's own renderer from what the choice
    puts into the drawing, so the sample is the result; its name is the
    row's tooltip.
  - **Line style is new**: solid, dotted, dashed, dash-dot or long dashes,
    picked from samples too. The dashes are measured in line widths, so a
    line keeps its pattern's proportions when its width is changed; a dash
    pattern an imported drawing brought, which is none of the five, is left
    as it is.
  - **A choice of a few is a switch of icons**: fill type, transparency
    shape, shadow kind, wave form, polygon or star, spiral spacing and
    direction, mould kind, the speech bubble's body and tail - each icon
    named by its tooltip. They were lists of words.
  - **A yes-or-no is an icon that stays pressed**: fill with the fill
    colour, line with the line colour, fill a closed stroke, an oscillating
    wave, an outer bevel - checkboxes with a sentence each before.
  - **A bevel's profile** is a list of small bevelled slabs beside their
    names; **a contour's and a blend's colours** are the colour runs
    themselves.
  - Most bars are narrower for it, so they scroll less often.
  - Sliders, length fields and the transparency's mix stay as they were.
- **New Drawing / Document Setup: Portrait and Landscape are a page upright
  and a page on its side, each above its name.** The two choices of the
  orientation switch carry a small drawing of the page over the word
  (`opt-page-portrait.svg`, `opt-page-landscape.svg`, drawn in the text's
  colour), so the row is taller than the others and the window a little
  taller with it.
- The window's unit and orientation switches keep the look's colours and
  follow a change of look while the window is open. On Windows they were
  white on the dark window: the framework fix is *Windows: controls built by
  a program ignored the dark look* in the framework's changelog.
- **A pasted or placed picture is sharp at every zoom**: a picture larger
  than the page is fitted to it when pasted, and was then drawn from a copy
  of that reduced size - soft as soon as the page was zoomed in, though the
  drawing held the picture at its full quality all along. It is drawn from
  its own pixels now (the framework's vector renderer, see
  `Docs/UltraCanvas/CHANGELOG.md`: "A picture in a drawing was drawn from a
  copy the size of its box").
- **Export asks a bitmap type's size and settings.** ArtCreator uses the
  system's save window, which has no Settings button, so a drawing exported
  as PNG, JPEG, WebP ... was always written at the page's size at 96 DPI
  with whatever settings were stored. Once the system's window has the name
  of a bitmap type, FileLoader's settings window now follows: the size (the
  page's to begin with, an icon's its own; a drawing is sharp at any) and
  the format's settings - JPEG quality, PNG compression. Cancel there writes
  nothing.
- **An export is a copy.** Exporting to a type ArtCreator can also open -
  the proposed PDF, an SVG - made that file the drawing's own: the tab took
  its name and the next Save wrote the PDF again instead of the drawing.
  The drawing now stays the file it was; the status bar says what was
  exported.
- **Export opens on the proposed name's type.** The name (`drawing.pdf`, an
  icon's `.png`) was set after the types were added, so the type list began
  with the alphabet's first vector type and not the one the name ends in.
- **Open and Save As take their file types from FileLoader alone.** Save As
  kept a list of its own (XAR, SVG, DXF, EMF, WMF) and Open two extra filters
  (SVG, Xara) beside the one FileLoader fills: a writer added by a plugin was
  not offered. Save As now lists every vector type this build writes, each
  under FileLoader's name for it, the proposed name's type first.
- **The tool palette's fold-out bars follow the dark look**: the bar of a
  tool group - the zoom and hand tools, the shapes - stayed white under the
  dark look, with its icons in white on it. It is dark there now (the
  framework's tool group, see `Docs/UltraCanvas/CHANGELOG.md`: "A tool
  group's fold-out bar was white under a dark look").
- **The option bar shows the options of the tool in use**: the bar under the
  toolbar - two rows high - now holds the options of the tool picked in the
  palette on the left, and only that tool's. The *Tool Options* and *Line*
  cards on the right are gone: that side is the colours and the layers (and
  the Gradient card with the Fill tool).
  - **Selector**: the selection's place, size, scale and angles as before,
    then the handles switch (Scale | Rotate) over the rotation handle's
    (Dial | Stem), arrange over distribute, and align across over align
    down - all of which were on the right.
  - **Pen, Freehand, Straight Line**: fill and line, the line width, and the
    line's arrowheads, arrow size, profile and brush beside them.
  - **Every other tool** - Shape Editor, Rectangle, Ellipse, Quick Shape,
    Spiral, Wave, Speech Bubble, Crop, Fill, Transparency, Shadow, Feather,
    Contour, Bevel, Blend, Mould - its own options in the bar. Zoom and Push
    have none; the Text tool keeps its text bar there.
  - With the Selector or the Shape Editor, a selected line's width,
    arrowheads, profile and brush follow the tool's own options.
  - Where the options are wider than the window, an arrow at each end of the
    bar moves them along, and so does the wheel over the bar.
  - The transform fields show with the Selector only; with another tool the
    bar is that tool's.
- **The Selector's bar in the dark look**: the aspect lock, the rotation and
  shear marks beside their fields and the rotation centre's button are drawn
  in the look's ink on a dark bar - they were dark grey drawings on dark
  grey, and the two buttons kept a light button's colours. A lock that is on
  is the accent, as a pressed option is. The light look is as it was.

#### 2026-12-15 *0.8.30*
- ArtCreator builds as a web page: `ArtCreator.html` from an Emscripten build with `-DBUILD_ARTCREATOR_APP=ON` (README, *In the browser*). One window with a new drawing, no single-instance lock. Open is the browser's file picker; Save asks the file name and the browser downloads the file.
- ArtCreator also runs on the UltraCanvas runtime for browsers, as a side module of its own code with the icons as its file package: `ArtCreator.html` on the runtime's site (README, *In the browser*).

#### 2026-12-06 *0.8.29*
- **Swept and flush bubble tails**: the Speech Bubble's Tail option adds
  Swept and Flush. A swept tail curves along its outer edge and runs nearly
  straight along the other, so the two meet in a sharp point; it starts
  bent a little, sweeping out under the body, and its hollow grip bends it.
  A flush tail runs straight on from the body. On a rounded body it leaves
  from a corner, which is made sharp, and continues that side out to the
  tip; it starts straight down from the left side, a quarter of the body's
  height. On an oval, one edge follows the line that touches the oval. A
  cloud's flush tail is a straight one.

#### 2026-12-05 *0.8.28*
- **Cloud bubbles and the number of dots**: the Speech Bubble tool's Body
  can be a Cloud - puffs round an oval, meeting in small points, filling the
  dragged box; Radius sets how big the puffs are (no wider than half the
  bubble's height). A straight or curved tail leaves from between two
  puffs; thought dots start clear of the puffs. A Dots option sets how many
  dots a thought bubble has (1 to 12), spaced by their sizes and all
  smaller on a short tail.
- **Option text size**: the tool options' dropdowns and checkboxes are drawn in the
  labels' 11 pt, no longer the theme's larger 12 pt, and the length and
  transform fields keep their 11 pt when the theme changes.
- **Speech bubble tails**: a Tail option - Straight, Curved or Thought dots.
  A curved tail has a second, hollow grip at its middle that bends it; the
  bend turns and stretches with the tail when its tip is dragged. Thought
  dots are three circles shrinking from the body to the tip (the largest as
  wide as the Tail width), along the same bend, with the body left whole.
  The option reshapes the selected bubbles.
- **Shapes keep their shadow, feather, contour and bevel when they become
  paths**: Convert to Editable Shapes, editing a rectangle, ellipse or
  polygon in the Shape Editor, and rounding a polygon's or star's corners
  used to drop them.
- **Crop tool** (X, in the Select group; also Bitmap > Crop, or a
  double-click on a picture with the Selector): crops a picture without
  losing any of it. Eight handles round the part shown - a corner sets its
  width and height, a side one of them - and a drag inside the frame moves
  it over the picture. While dragging, the whole picture shows at 30 % (70 %
  transparent) around the part that stays. A turned picture crops along its
  own edges; *Show whole picture* undoes the crop. The crop is a ClipView of
  a rectangle and the picture, so XAR, ODG and SVG keep it, and PDF, EPS,
  EMF and WMF exports show it cropped; the status bar
  calls it "1 cropped picture".
- **Pictures and cropped pictures in PDF, AI, EPS, EMF and WMF exports.**
  A placed picture and a picture cropped with the Crop tool used to be
  missing from a PDF or AI export, and the crop was lost in EPS, EMF and
  WMF. They now export as they look on the page:
  - PDF and AI keep the picture's transparency.
  - EPS lays the picture on white.
  - WMF shows the page through a picture's clear parts and turns a
    turned picture; it clips a crop to the rectangle around it and says so.
- **The line width field starts at a 0.25 pt hairline** and steps finely
  where widths are fine: 0.25 pt below 1 pt, 0.5 pt up to 4 pt, then 1, 2
  and 5 pt. Beside it, in every tool's options and in the *Line* card, a
  sample of the line as wide as it shows at the current zoom, in the line
  colour; it follows the zoom, the width and the colour as they change.
- **Rounded corners for rectangles, polygons and stars.** The Rectangle and
  Quick Shape tools have a *Rounded corners* section: a button that switches rounded
  corners on (it stays pressed while they are) and the *Corner radius*, typed
  or stepped in the page's unit. Both apply to the shapes drawn next and, at
  once, to the selected rectangles, polygons and stars (one undo step; a
  held arrow is one step too). A selected one of those shows two round blue
  grips on the sides of its first corner, where the rounding starts:
  dragging a grip along its side rounds every corner of the shape, and the
  status bar shows the radius. Selecting a shape shows its radius in the
  section.
- A rounded polygon or star is a path of straight sides and circular
  corners, so every file format keeps it; ArtCreator reads the corners and
  the radius back from that path, so it can still be rounded more or less
  after it was saved and opened again - as can a rounded rectangle saved as
  XAR, and a plain polygon from any file.
- **Speech Bubble tool** (U), in the Shapes group: drag the bubble's body (a
  rounded rectangle or an oval), its tail pointing down and to the left. A
  selected bubble shows a round grip at the tail's tip: drag it to point the
  tail anywhere - the tail leaves the side the tip lies beyond, slanting
  towards it - or into the body for no tail. Options: Body (Rounded or
  Oval), Radius, Tail width; they reshape the selected bubbles. Body and
  tail are one outline, so a fill, a line or an effect covers both.
- **Spiral and Wave tools**, in the Shapes group. Spiral (S): drag from the
  centre out to the outer end; Turns, Spacing (even or widening outward),
  Direction and where it starts (Inner %). Wave (A): drag a rectangle for a
  sine, triangle, square or sawtooth wave across it; the *Length* of one full
  wave, and an *Oscillation* - its height rising and falling over a length
  of its own, down to a lowest height in %. A selected wave shows a round
  grip on its middle line where its first full wave ends: dragging it sets
  the wave's length. With the tool active, its options reshape the selected
  spirals or waves (one undo step) and one selected shows its numbers. Both
  are ordinary paths, so every file format keeps them; the numbers are
  remembered while ArtCreator runs (a drawing opened again holds plain
  paths).

#### 2026-12-03 *0.8.27*
- **Typing into a text no longer pushes its lines apart.** A line in a larger
  font, or in two fonts (a bold stencil word beside a monospaced one), sat
  lower in the text editor than in the drawing, and clicking in the text could
  move the lines further apart. Each line in the editor now has the height
  that keeps its baseline one line spacing below the line above, as in the
  drawing.

#### 2026-12-03 *0.8.26*
- **Help > Report a problem** opens UltraFeedback's error report with ArtCreator
  and its version filled in.

#### 2026-12-01 *0.8.25*
- The active tool's wash is the desktop's accent colour, not a fixed blue.

#### 2026-11-29 *0.8.24*
- **Fractal cloud fills.** The Fill tool's *Fill type* has *Fractal cloud*: a
  click fills a shape with a cloud from the fill colour to white, one square
  tile covering it; a drag lays the tile, and its handles move, stretch and
  turn it like a bitmap fill's. *Graininess* (0 to 10) makes it softer or
  grainier and *New cloud* draws another; the selected shapes' clouds follow
  at once. Saved as XAR, the cloud is Xara's own fractal fill (its seed,
  graininess and colours), so Xara makes it again.
- **Fractal and picture transparency.** The Transparency tool's *Shape* has
  *Fractal cloud* and *Picture*: a cloud, or a chosen picture, whose
  brightness is the transparency - dark opaque, light at the tool's level. A
  click covers the shape, a drag lays the tile.
- **Bitmap > Picture Effects...** Brightness, contrast, saturation, blur,
  sharpen, greyscale, invert and sepia for the selected pictures, shown on
  them while the dialog is open; *Apply* keeps them as one undo step,
  *Cancel* puts the pictures back. A picture's transparency is kept.
- **Bitmap > Crop Picture to Shape.** With a picture and a shape selected,
  the picture is cut to the shape's outline at its own resolution, and the
  shape goes.
- **Xara files** with fractal or noise fills, or with bitmap, fractal or noise
  transparency, now show them (framework, *Fractal clouds and picture
  transparency*).

#### 2026-11-29 *0.8.23*
- **ArtCreator speaks every language the suite does.** The menus, the tool
  palette and its groups, the tools' names and hints, every option panel,
  the page dialog, the transform bar's tooltips, the colour, line, layer
  and icon cards, the status bar and the undo steps were English whatever
  the language; they now go through the translations, and all 29 languages
  have them (machine drafts, reviewed by -). Sentences that were built from
  pieces ("Opened ...", "Snapped 3 shapes ...", the selection summary) are
  whole sentences with their plural forms, and the toolbar's *Quality*
  caption and value are as wide as they read.
- **View > Look: as the desktop, light or dark.** ArtCreator follows the
  desktop's light or dark look, or keeps the one chosen here (`look` in the
  settings file). Its own colours - the window, the toolbars and the tool
  palette (their icons drawn in the look's ink), the transform, text and
  status bars, the right panel and its cards, the colour picker, the option
  panels, the rulers and the pasteboard - follow, and change with the look
  while it runs. The drawing's page stays white.

#### 2026-11-28 *0.8.22*
- **Pictures dropped on the page go into the drawing, where they were
  dropped.** A PNG, JPEG or any other picture this build reads is placed at a
  pixel a point (shrunk to the page when larger), centred on the drop point;
  several dropped at once step down and to the right. A drawing dropped still
  opens in a tab of its own. With the Fill tool, a picture dropped on a shape
  fills it instead (Xara's drop onto an object).
- **File > Import... (Ctrl+Shift+I) brings a picture or a drawing into the
  drawing open now,** in the middle of the page - Open still gives a drawing a
  tab of its own. It is in the new **Bitmap** menu too.
- **Bitmap fills.** The Fill tool's *Fill type* has *Bitmap*: *Choose
  picture...* picks the picture (the selection takes it at once), a click on a
  shape fills it with one copy covering the shape, and a drag across a shape
  lays the picture's top edge from the press to the release, its shape kept.
  The selected shape's tile shows as a frame with three handles: the square
  moves the tile, the two circles stretch, turn and skew it (shift keeps the
  picture's shape). *Fit to shape* and *Actual size* lay it again. Selecting a
  bitmap-filled shape makes its picture the one the tool paints with. The fill
  repeats beyond the tile, follows the shape when it is moved, scaled or
  turned, and is kept by XAR and SVG (framework, *Bitmap fills*).
- **The Bitmap menu.** *Fill with Picture...* fills the selected shapes with a
  chosen picture; *Replace Picture...* swaps the selected picture for another
  (same width and place); *Save Picture As...* writes the selected picture's
  own bytes to a file; *Trace Bitmap* and *Trace Bitmap in Black and White*
  turn the selected picture into shapes with the Vectorizer plug-in (VTracer),
  laid exactly over it as a group; *Convert to Bitmap* and *Convert to Bitmap
  at 300 dpi* draw the selection into one picture that takes its place.
- **The status bar gives a selected picture's pixels and resolution** - "(480
  x 480 px, 172 dpi)" - beside its size on the page.
- **Pictures and bitmap fills survive a save as XAR,** ArtCreator's own
  format: they were dropped, and a bitmap fill saved as flat black
  (framework, *XAR writes pictures and bitmap fills*).

#### 2026-11-28 *0.8.21*
- **ArtCreator opens PDF files, on the PDF's page format.** File > Open, a
  file dropped on the window and the command line take a `.pdf` (in a build
  with MuPDF): the page becomes the drawing's page - its size and orientation
  as a PDF viewer shows it - and its shapes, text and pictures become objects
  to edit. A PDF of several pages opens its first, and the status bar names
  what could not be carried over (framework, *A PDF opens as an editable
  drawing, on its own page format*).

#### 2026-11-28 *0.8.20*
- **A program that starts ArtCreator with a file can ask whether it was
  read.** `ArtCreatorWindow::ObjectCountOf` gives the number of objects in
  the drawing opened from a file, or says that no tab holds it - what
  MobilePC logs after handing ArtCreator a drawing. Nothing changes in
  ArtCreator itself.

#### 2026-11-27 *0.8.19*
- **The text bar's font list is the framework's font picker.** It lists the
  fonts the drawing's texts use under *In this document*, the fonts chosen last
  under *Recent* (kept in ArtCreator's settings, `text.recentfonts`), then every
  installed font, each drawn in itself with its format's icon; a family with
  Light, Condensed or Black styles opens them beside it, and the one chosen
  sets the font with Bold and Italic. One Escape closes one list or submenu
  (framework, *One Escape closed two menus*).

#### 2026-11-26 *0.8.18*
- **The newer texts in every language.** Entries added since the
  catalogue was last translated showed in English; all 29 languages now
  have them (machine drafts, reviewed by -).

#### 2026-11-14 *0.8.17*
- **The side panel's page follows the look**: dark under a dark theme, under the framework's section cards that now are dark there too.

#### 2026-11-12 *0.8.16*
- **File ▸ Close Tab has an icon**, at 16 px for the menu (`media/icons/artcreator/16/close-tab.svg`) and 24 px for the toolbar (`media/icons/artcreator/close-tab.svg`): a tab with a cross, in the line style of the rest of the set.

#### 2026-11-09 *0.8.15*
- **Several drawings in one window, in tabs.** A tab strip over the canvas
  holds one drawing per tab, each with its own page, view, selection, undo
  history, icon mode and file. New, New Icon, the strip's **+**, Open, a
  file dropped on the canvas, more files on the command line and the files a
  second start hands over all open a tab instead of a window; Open takes the
  place of an untouched new drawing, and a drawing open already comes
  forward. File > Close Tab (Ctrl+W, or the tab's x) asks first for an
  unsaved drawing, Ctrl+Tab / Ctrl+Shift+Tab move between tabs, a dot on a
  tab marks unsaved changes, and closing the window or quitting asks once for
  all of them. New and Open no longer ask to discard the drawing shown, since
  it stays open. File > New Window still opens another window.

#### 2026-11-05 *0.8.14*
- **ArtCreator takes the Image base set.** Its catalogue names `Image` under
  `@bases`, as the localisation proposal's Appendix B assigns it, so a text
  of image editing it shows comes in the shared Image vocabulary of every
  language rather than a wording of its own.

#### 2026-11-05 *0.8.13*
- **The Text tool in every language.** ArtCreator's own catalogue
  (`media/locale/<lang>/ArtCreator.json`) now exists in all thirty
  languages: the Text tool's status-line hints and its undo steps ("Undo
  Text Bold", "Undo Letter Spacing" ...) showed in English whatever the
  language.

#### 2026-11-04 *0.8.12*
- **Selected words take a letter spacing and a colour of their own.** While a
  text is typed on the page, the text bar's letter spacing and the fill colour
  (picked in the colour panel) go to the selected words only, as the font, the
  size and bold already did; with nothing selected they still change the whole
  text. The drawing keeps both per word, and the colour panel shows the colour
  of the words at the caret.
- **A size typed into the text bar no longer changes the whole text.** Typing
  in the size field (or Ctrl+A in it) ran the window's shortcuts, which
  finished the text first, so the size went to all of it. The keys now stay in
  the field, Escape there gives them back to the text, and the selected words
  take the size.

#### 2026-11-03 *0.8.11*
- **Text is typed on the page, not in a window.** The Text tool's click
  puts a caret where the text starts, and the words appear there as they
  are typed - in the text's font, size, style, fill colour, alignment and
  spacing, at the canvas's zoom, following it as the view zooms or scrolls -
  inside a dashed frame. Enter starts a new line (each line is a span on its
  own baseline, so the drawing and its SVG keep them). Escape, Ctrl+Enter, a
  click outside, another tool or any command that changes the drawing
  finishes it, as one undo step (*Text*, or *Edit Text*); the editor's own
  Ctrl+Z takes back typing until then. The Text dialog is gone.
- **Click a text to edit it in place** with the Text tool, or double-click it
  with the Selector (which used to do nothing on a text). The text is left
  out of the drawing while its words are typed over it; emptied, it is
  deleted. A text looked at and not changed adds no undo step.
- **The text bar.** While the Text tool is active, the bar under the toolbar
  sets a text's **font** (every family installed, not three; type its first
  letters to find one), **size**, **bold**, **italic**, **underline**,
  **strikethrough**, **alignment** (the lines start at, centre on or end at
  the text's point), **line spacing** (% of the size) and **letter spacing**
  (points between letters, below 0 closer). While a text is typed, the
  first six go to the selected words - spans of their own - or, with none
  selected, to the whole text; the others always to the whole text. With no
  text being typed they go to the selected texts, as one undo step, and are
  what the next new text starts in. The bar shows what is at the caret.
  It replaces the Text tool's card in the right panel.
- A colour picked while a text is typed colours that text. Zooming while
  typing (Ctrl+wheel over the words, or the View commands) keeps the keys
  with the text.
- The text bar is the framework's `UltraCanvasTextFormatBar`, shared with
  UltraPaint and UltraVideo, and its **Font list shows each font in itself**.

#### 2026-11-03 *0.8.10*
- **Fit Page Width** on the toolbar's Zoom group, between Fit Page and
  Actual Size, in the View menu and on Ctrl+2: the page's width fills the
  window, and the part of the page in the middle of the view stays there,
  so a tall page can be worked on at a readable size. A new icon,
  `zoom-width.svg`, drawn on the 24 px and 16 px grids. A toolbar the user
  customised gets the button too, after Fit Page.

#### 2026-11-02 *0.8.9*
- **Customise the menus and toolbars.** Every command is registered once
  (`ArtCreatorCommands.cpp`) and the menu bar, the toolbar, the tool palette
  and the keyboard are built from it, so a command has one label, icon,
  shortcut and state everywhere. Undo / Redo name their step and are greyed
  with nothing to undo - in the menu too, which never was - and what needs a
  selection is greyed without one.
- **Right-click the toolbar or the palette** to show or hide its groups -
  the toolbar offers Edit, Align, Distribute, Combine, Layer, Line, Guides
  and Snap besides the six it shows - to fold a group into one button, or to
  hide a command; View > Toolbars offers the same. **View > Customise Menus
  and Toolbars** edits the menu bar, the toolbar and the palette in one
  editor. The arrangement is kept in the settings folder (`menus.txt`,
  `settings.json`). A toolbar wider than the window puts what does not fit
  into a chevron's menu.
- **24 more toolbar icons**, drawn on the 24 px grid: Save As, Export,
  Document Setup, New Icon, Quit, About, Rulers, Guides, Clear Guides, the
  four snaps and Snap to Pixels, Show / Hide Layer, Remove ClipView, and the
  line widths. A command's icon on the toolbar was its 16 px menu drawing
  scaled up, which blurs.
- A version that adds a menu command shows it to a user who customised the
  menus too: `menus.txt` records ArtCreator's commands and is merged with the
  next version's menus.

#### 2026-10-30 *0.8.8*
- **Ctrl+Shift+S showed *Convert to Editable Shapes* in the Arrange menu but
  ran *Save As*.** Save As keeps Ctrl+Shift+S, as the File menu says;
  Convert to Editable Shapes is Ctrl+Shift+C now, in the menu and on the
  keyboard (Inkscape's key for Object to Path).
- The panels' icon bars space their groups with the toolbar's new
  `groupSpacing` instead of spacers around each divider; they look as before.

#### 2026-10-29 *0.8.7*
- **A rotation handle.** The Selector's Rotate handles (a second click on the
  selection) now show where the selection turns about and how far it is
  turned: a handle starts at the rotation centre and points along the
  object's angle. Drag its knob to turn the selection; Ctrl holds it to 15°
  angles. The *Handles* section of the Selector's options chooses its look -
  a **dial** of degree ticks round the centre (the default) or a **stem** to
  just beyond the frame - and keeps it (`handles.rotation` in `config.ini`).
- **One object's own turned frame.** In Rotate mode a single object's frame
  and handles turn with it instead of standing upright around it. While the
  selection turns, the frame and the other handles disappear and only the
  object, the centre and the rotation handle show; the status line reads the
  angle and the turn so far.
- **The rotation centre in the transform bar.** While the Rotate handles show,
  the bar's right end holds the centre's X and Y and a reference point picker:
  its nine points put the centre on a corner, the middle of an edge or the
  middle of the frame, and a centre dragged anywhere else shows as a ring
  pointing its way. The button in front of the fields switches them between
  the centre's place on the page and how far it lies from the middle of the
  selection (`transform.centre` in `config.ini`). Typed rotation and shear
  turn about that centre while the Rotate handles show.
- **The skew handles lean along the object's own edges.** The diamond
  handles of the Rotate frame used to skew along the page's horizontal and
  vertical, whatever the object's angle. Now the top and bottom handles slide
  along the object's top edge and the side handles along its sides, about the
  rotation centre, and the dragged handle stays under the pointer.
- A moved rotation centre now goes with the selection when it is dragged or
  moved from the bar, and stays after a typed change to the same objects.
- Every field of the transform bar is one width, top and bottom row, and a
  held arrow steps the value again and again - 1° or 1 mm (1 px in icon mode)
  at a time - as one undo step.
- **An object's size includes its line.** The selection's box ran down the
  middle of a line, so a thick line stood out past the handles, and the
  transform bar's W and H, the handles' scaling, Align and Distribute measured
  the object without it. They now measure what is drawn: a 160 x 90 pt
  rectangle with a 14 pt line is 174 x 104 pt.
- **The marquee measures lines by their width.** Dragging a box round a thick
  line used to select it as soon as the box held the line's middle, even when
  it cut through the line itself; it now has to hold all of the line, as it
  is drawn.
- **Copying a selection as a picture keeps wide lines and far shadows.** A
  line much wider than its object, or a shadow cast far from it, was cut off
  at the picture's edge (framework: `RasterizeVectorElements`).
- **Two windows no longer undo each other's settings.** Each window kept the
  settings it read when it opened and wrote all of them back on any change,
  so changing the colour picker in one window put back, say, the rotation
  handle another window had just changed. A change is now made to the file as
  it is at that moment (`ArtCreatorSettings::Update`), whether the other
  window is in the same ArtCreator or another one, and the file is written
  through a temporary file and a rename, so it is never read half-written.

#### 2026-10-27 *0.8.6*
- **The toolbar's *Quality* slider sat below its caption and value.** It now
  sits on their line, with the framework's slider centring a bar that shows
  no value.

#### 2026-10-25 *0.8.5*
- **The Palette manager.** The "+" under the colour palettes opens a window
  with a title bar to drag it by; *Add palette* at its foot makes a palette
  of your own - a name and the colours picked for it - kept under *My
  palettes* between starts (`picker.userpalettes`) and added as a row.
- **A palette swatch under the pointer floods the colour picker and the
  palette rows with its colour**, as the picker's own foreground and
  background swatches do.
- The small palettes have more colours, so each fills its row; a 256-colour
  one is eight full lines. Game Boy, PICO-8 and VGA 16 are gone from the
  list.

#### 2026-10-23 *0.8.4*
- **The Selector's sections in boxes of their own**: Handles, Arrange,
  Align and Distribute are each a rounded, lightly filled frame with a
  small, regular-weight grey caption in its top line at the right, in place
  of the bold captions over bare rows.
- **Handles: Scale and Rotate with icons**, white on the lit segment; the
  switch reads *Rotate* (its edge handles still skew).
- The icon bars (and the Layers card's) have 2 px less above and below the
  buttons.

#### 2026-10-22 *0.8.3*
- **The Selector's panel, redrawn.** *Handles* is a Scale | Rotate / skew
  switch that shows which handles are up and follows a second click on the
  selection. *Arrange* (front, forward, backward, back), *Align* (left,
  centre, right | top, middle, bottom | centre on page) and the new
  *Distribute* (centres evenly | equal gaps) are rows of flat icon buttons
  with tooltips, the menu's icons, instead of two rows of text buttons
  each; each is greyed until the selection has enough objects (one, two,
  three). The panel's Arrange and Align now keep the selection afterwards,
  as the menu's do.
- **Quieter section captions and even button rows in every tool's
  options**: a caption is the card caption's grey with a little space above
  it, and the text buttons of a row (Shape Editor's node types, the effect
  tools' Remove / Apply ...) are equally wide and rounded.
- The Layers card's buttons are the same icon bar.
- **New Drawing, Document Setup and Text look like the right panel**: their
  fields sit on a white card over the light section page, in one column of
  equal width, with the buttons at the foot. New Drawing / Document Setup
  puts width x height on one line, makes the unit (mm cm in pt px) and the
  orientation segmented switches, and opens on the preset the page matches
  (an A4 page used to show *Custom*). The Text dialog puts Bold and Italic
  side by side and previews the text in the chosen font, weight and slant.
- **The Text dialog opens ready to type**: its text field has the keyboard
  (and the previous text, if any, selected), where it used to need a click
  first.

#### 2026-10-19 *0.8.2*
- **Colour palettes under the picker**, as UltraPaint's: the row of swatches
  in the Colour card ends in a small **+** that opens a gallery of colour
  schemes (basics, moods, design systems, retro machines, indexed palettes
  up to 256 colours for a GIF); each scheme's **+** adds it as another row,
  and with several rows each row ends in a **−** that takes it away while
  the **+** moves to the last row. A left click on a swatch sets the fill.
- **A right click on a palette swatch edits it** in a small foreground-only
  colour picker next to it; *Revert* puts it back. (It used to set the line
  colour; the picker's own background swatch still does that.)
- The rows are kept in the settings file (`picker.palettes`).

#### 2026-10-19 *0.8.1*
- **The right panel in cards, as UltraPaint's.** Icon, colour, tool options,
  gradient, line and layers are each a white card (the framework's SectionCard
  group box) on the panel's light page, as in UltraPaint - with a smaller,
  quieter caption than UltraPaint's, as the caption only names the section.
  The layer buttons are flat, as UltraPaint's.
- **A tool's cards only while it is active.** *Tool Options* shows the
  active tool's options and is gone for a tool without any (Zoom, Push);
  the *Gradient* card (the fill's ramp, captioned *Fill* before - the Fill
  tool's options carry that name already) shows under them with the Fill
  tool, and the
  *Line* card (width, arrowheads, profile, brush) with the tools that draw
  lines - Pen, Freehand and Straight Line - and with the Selector or the
  Shape Editor while a line (a straight line, polyline or open path) is
  selected, so its arrowheads, profile and brush are set without changing
  tools.
- **Transform bar fixes.**
  - The *lock* button now also holds when the selection is scaled with the
    mouse: a corner handle scales width and height alike (shift frees it for
    that drag), and an edge handle scales the other way by as much, about
    the middle of its edge. Without the lock, shift on a corner keeps the
    ratio as before.
  - The two *%* fields have no up / down arrows any more: a percentage is
    typed (the arrow keys and the wheel still step it by 1).
  - Every field steps by 1: one unit of the page's unit (centimetres and
    inches too, which stepped by a tenth), 1 % and 1 deg for rotation and
    shear (were 15 and 5 deg).

#### 2026-10-17 *0.8.0*
- **A transform bar for the selection.** A bar under the toolbar shows and
  sets the selected objects' position, size, scale, rotation and shear, as
  Xara's selector bar does:
  - a *reference point* picker on the left - nine points for the corners,
    edge midpoints and centre of the selection - says which point stays put
    when the selection is resized, rotated or sheared, and which point X and
    Y give the place of;
  - *X* / *Y* move that point to the position typed; *W* / *H* make the
    selection that wide or high; the two *%* fields scale it by a
    percentage and go back to 100;
  - the *lock* button keeps the aspect ratio: with it down, changing the
    width changes the height in proportion, and the other way round;
  - *rotation* and *shear* show one object's own angles (counter-clockwise,
    and how far its top leans to the right) and set them; with several
    objects selected they show 0 and turn or shear by what is typed. The
    rotation counts on past 180 deg while the same objects stay selected -
    holding the up arrow from 165 shows 180, 195, ... 345, not -165 - and a
    typed angle turns the shortest way to it.

  Lengths are in the page's unit (*File > Document Setup*), or in icon
  pixels in icon mode, and follow a drag as it happens. Every change is one
  step of undo - a held arrow key, the arrow buttons clicked or the wheel
  turned in one go too: the drawing follows each step, and *Undo* takes the
  whole run back (framework: `UltraCanvasSpinner::onStepsFinished`). The reference point picker is a new framework element
  (framework changelog: `reference-point-picker`).

#### 2026-10-17 *0.7.3*
- **The colour picker stays as it was left.** ArtCreator opens the picker
  with the design chosen in its list and the channels open or folded as they
  were when it was last used. It keeps them in a settings file of its own,
  `config.ini` in the UltraCanvas settings folder
  (`~/.config/UltraCanvas/ArtCreator/` on Linux), as `picker.design`
  (`circle`, `square`, `rectangle` or `sliders`) and `picker.channels`
  (`open` or `folded`) - the names UltraPaint's settings use - saved as the
  picker changes (framework changelog: `colour-picker-design-names`).

#### 2026-10-16 *0.7.2*
- **The colour panel takes less room.** The picker in the right-hand panel
  folds its channels away: the HSV / HSL / RGB tabs and the channel sliders
  sit under a *Channels* row that opens them, so the panel starts with the
  hue ring, the swatches and the hex field, and the active tool's options
  move up into view. A list top right switches the picker between the colour
  circle, the slider and square, the colour rectangle and the two sliders
  (hue and brightness); the picker is as tall as what it shows, so the
  panels below move up and down with it (framework changelog:
  `colour-picker-toolbox`).

#### 2026-10-15 *0.7.1*
- **The colour picker is light, like the panel it sits in.** The picker in
  the right-hand panel was the framework's default dark one - a charcoal
  block with a red accent in the middle of the light grey panel. It now takes
  the framework's `ColorPickerStyle::Light()` on the panel's own grey: white
  fields with grey hairline outlines, near-black text and a blue accent, the
  same picker UltraPaint and UltraFiler show (framework changelog:
  `section-card-and-light-picker`).

#### 2026-10-14 *0.7.0*
- **Icon mode: draw an icon for the size it is shown at.** An icon shown at
  24 px is sharp only where its straight edges land on whole pixels; drawn
  by eye, a line half a pixel off turns into a grey two-pixel smear. Icon
  mode puts the pixels of the target size on the page:
  - *File > New Icon* makes a square page of 16, 20, 24, 28, 32, 40, 48,
    64, 96, 128 or 256 px - up to a macOS Dock or taskbar icon - one
    document unit a pixel, so it saves as an SVG of `viewBox="0 0 24 24"`
    like the framework's icons. Opening a square SVG of one of those sizes
    starts icon mode at its size; *View > Icon Size* and the panel's Size
    check any drawing at an icon size.
  - A pixel grid: a line every pixel once the view is close enough, a
    darker one every 4 px (8 from 40 px, 16 from 128 px). Rulers and the
    status bar count in the icon's pixels; the arrow keys nudge by one.
  - Snapping that knows the line width: lines an odd number of pixels wide
    are drawn on pixel centres, even ones and fills on pixel edges, and new
    lines are a whole number of pixels wide.
  - *Arrange > Snap to Pixels* (Ctrl+Shift+P) does the same to shapes
    already drawn - the selection, or everything - through the framework's
    new `VectorEdit::SnapToPixels` (framework changelog, pending entry
    `vector-snap-to-pixels`).
  - An *Icon* panel at the top of the right panel, shown in icon mode: the
    page drawn at the icon's size on a light and a dark ground, enlarged up
    to eight times with every soft pixel - one the drawing only partly
    covers - outlined in red, and a count of them. *Mark soft* tints the
    same pixels on the page when zoomed in.
  - *Export* writes the icon at its size unless another is chosen, its file
    name starting as a `.png`.
  - *Object* has line widths in pixels beside those in points: 1, 2, 3 and
    4 px, the icon's own pixels in icon mode - so a line covers whole pixel
    rows - and 96 DPI pixels (0.75 pt) otherwise.
- **The tool palette groups its tools, as UltraPaint's does.** Tools of a
  kind share one button, so the palette shows 8 buttons for its 19 tools
  and fits a short window without scrolling. The button shows the tool last
  picked from its group; resting the pointer on it folds out a bar with the
  whole group, and a click there picks a tool. A small triangle in a
  button's corner marks a group. The groups, top to bottom:
  - *Select* - Selector, Shape Editor
  - *Draw* - Pen, Freehand, Straight Line
  - *Shapes* - Rectangle, Ellipse, Quick Shape
  - Text
  - *Fill* - Fill, Transparency
  - *Effects* - Shadow, Feather, Contour, Bevel (drawn around a shape)
  - *Blend and Mould* (shapes made into new ones)
  - *View* - Zoom, Push

  A tool's key picks it as before and shows it in its group's button (the
  framework's `AddToolGroup`, as in UltraPaint 0.2.16).

#### 2026-10-14 *0.6.12*
- **One ArtCreator at a time.** Opening a file while ArtCreator is already
  running opens it in the running copy (in a new window) instead of starting a
  second one; starting it without a file brings the open window forward. Two
  starts at the same moment cannot both stay, and a copy that does not answer
  is reported with *"ArtCreator is already running"*. Framework:
  `UltraCanvasSingleInstance` (framework changelog: `instance-lock`).

#### 2026-10-13 *0.6.11*
- **Export as a bitmap, at any size.** File > Export offers PNG, JPEG, WebP,
  AVIF, HEIC, TIFF, GIF, QOI and Windows icons beside the vector formats -
  each one this build can write: the Export dialog's types and the save are
  the framework's FileLoader (`AddVectorDocumentSaveTypes`,
  `SaveVectorDocument` with a size), so a format a plugin adds appears here
  too (AVIF and HEIC need libheif's encoders; ICO and QOI are the
  framework's own). A drawing has no pixel size of its own, so the
  Export dialog's Settings for them open on the page at 96 DPI (an A4 page at
  794 x 1123 pixels) and take any other size, Keep proportions keeping the
  page's shape; the page is then drawn at that size, not drawn small and
  stretched, so it is as sharp at 8000 pixels as at 800. The format's save
  settings apply (JPEG quality, PNG compression ...). A PNG keeps what the
  page leaves transparent; a JPEG is laid on white; an icon holds the page
  fitted into 16, 32, 48 and 256 pixel squares. The status bar says the
  size written (framework changelog, pending entry
  `save-size-for-drawings-and-the-viewer`: `SetDrawingSize`,
  `RasterizeVectorDocument`, the ICO and QOI savers).

#### 2026-10-12 *0.6.10*
- **Sharp icons, drawn for the size they are shown at.** The icons were drawn
  on a 24-unit grid with 1.8-unit strokes and shown at 22 px in the tool
  palette, 20 px in the toolbar and 16 px in the menus. At none of those
  sizes did a line land on whole pixels, so every edge was resampled into a
  two-pixel grey smear: the marching ants, alignment bars and arrange arrows
  ran together, and "1:1" was unreadable in a menu. They are redrawn, as
  UltraPaint's were, in three sets with 2 px (1 px in the menus) strokes on
  whole pixels:
  - the 19 tools at 28 px in 36 px palette buttons (`media/icons/artcreator/28/`).
    Blend is now a stepped series of circles, Transparency a checkerboard,
    Shape Editor an outline pointer with a node, Pen a nib, Quick Shape a star.
    Line, Rectangle, Ellipse, Text, Fill, Zoom and Push are UltraPaint's
    drawings;
  - the 60 toolbar and panel icons at 24 px (`media/icons/artcreator/`), shown
    at 24 px now: every toolbar drew its icons at 20 (framework changelog:
    `toolbar-icon-size`), and so does the DemoApp's vector example, which uses
    this set;
  - a 16 px set for every menu entry (`media/icons/artcreator/16/`), 72 icons
    in one style. It replaces the mix of the shared menu set and the 24 px
    icons shrunk to 16, and adds icons where entries had none: the line widths
    show their thickness, and Rulers, Grid, Guides, the four Snap options and
    Clear Guides have their own.
- **Flat palette and toolbar buttons**, as in UltraPaint: no box around a
  button, a soft grey under the pointer and the active tool on light blue.
  Where the window is too short for every tool, the palette scrolls instead of
  squeezing the buttons.

#### 2026-10-11 *0.6.9*
- **One flat icon style throughout.** Every icon is now a one-tone line
  drawing in the style of the rest of the app:
  - New, Open, Save, Quit, Undo, Redo, Cut, Copy, Paste and the zoom
    buttons use the framework's flat menu icons instead of the heavier black
    set borrowed from Texter.
  - The Fill, Transparency, Shadow, Feather, Contour, Bevel, Blend, Mould
    and Shape Editor tools are redrawn: they were grey tones, gradients and
    white fills, and Fill showed as a black block. Fill is now a paint pail,
    Transparency a checkerboard, Feather a feather, Mould a bent grid.
  - Actual size reads "1:1" in a frame, where "100" looked like "(00".
- **Icons on the menu items.** New Window, Save As, Export, Document Setup,
  Duplicate, Delete, Select All / None, the four stacking orders, Group,
  Ungroup, both mirrors, the six alignments, Centre on Page, the four
  distribute modes, the four ways to combine shapes, ClipView, Convert to
  Editable Shapes, No Fill, No Line, every Layer command, the zoom commands
  and About each have one. 25 of them are new
  (`media/icons/artcreator/`).
- **The Shape Editor's "Line ⇄ curve" button reads "Line / curve".** The
  UI font has no "⇄", which showed as a box of hex digits on Windows.
- **The Arrange menu opens.** It closed again at once: taller than the
  window, it was placed over the menu bar, and the release of the click that
  opened it picked one of its rows. It now opens under the bar and scrolls
  (UltraCanvas 0.9.249 anchors a menu bar's drop-downs to their item).

#### 2026-10-07 *0.6.8*
- **Save as and Export keep the file type you chose.** Both added an
  extension of their own to a name typed without one - `.xar` on Save as,
  `.pdf` on Export - whatever type was chosen, so "drawing" with SVG chosen
  was saved as Xara, after the dialog had asked about replacing "drawing"
  rather than that file. The save dialog now gives the name the chosen
  type's extension itself (UltraCanvas 0.9.176, PR #694), so ArtCreator saves
  the name it hands back as it is. A name without an extension saved under
  "All files" is refused with a message saying it needs one.

#### 2026-10-07 *0.6.7*
- **Arrowheads are saved in SVG files.** An arrow drawn with the line
  gallery's arrowheads lost them when saved as SVG: every other program, and
  ArtCreator itself on reopening, showed a bare line. They are now saved as
  SVG markers, so browsers, Inkscape and UltraFiler's thumbnails draw them,
  and reopening the file in ArtCreator gives back the arrowheads you chose,
  still editable in the line panel. The fix is in the framework's SVG writer
  (`Docs/UltraCanvas/changelog.d/svg-export-arrowheads.md`).
- **Tapered lines and brushes are saved in SVG files.** A line with a width
  profile (taper, thick-thin, ...) was saved with an even width, and a
  brushed line as a plain stroke. Both are now saved as the shapes they
  draw, so other programs show them as ArtCreator does, and reopening the
  file in ArtCreator gives back the line with its profile or brush, still
  editable. Also in the framework's SVG writer
  (`Docs/UltraCanvas/changelog.d/svg-export-width-profiles-brushes.md`).

#### 2026-10-06 *0.6.6*
- **SVG files styled with CSS open in their colours.** A drawing that sets
  its fills, strokes, corner radii and text styles from a `<style>` block
  (diagram tools and hand-written SVG do) opened with every such shape black
  and the status bar saying "SVG import: `<style>` is not supported,
  skipped": an architecture diagram's light grey page came in as a black
  one. The style sheet now applies. The fix is in the framework's SVG reader
  (`Docs/UltraCanvas/changelog.d/svg-import-style-sheets.md`).
- **Arrowheads on imported SVG lines.** Lines that end in an SVG marker -
  the arrows connecting the boxes of a diagram - opened as bare lines, with
  "`<marker>` is not supported, skipped" in the status bar. The marker is
  now drawn: each line and its arrowheads come in as one group, so the arrow
  moves as one object, and ungrouping it gives the arrowhead as an editable
  shape. Also in the framework's SVG reader
  (`Docs/UltraCanvas/changelog.d/svg-import-markers.md`).

#### 2026-10-06 *0.6.5*
- **Copy and paste work with other programs.** Copy and Paste only ever
  used ArtCreator's own in-app list of objects: nothing copied here could be
  pasted anywhere else, and a picture or a file copied anywhere else pasted
  nothing here.
  - *Copy* now also puts a picture of the selection on the system clipboard,
    a pixel a point and cropped to what it draws, so UltraPaint, Paint Shop
    Pro, a word processor or a chat can paste it (UltraCanvas
    `RasterizeVectorElements`).
  - *Paste* takes what was copied last. A picture another program put on the
    clipboard becomes an image object in the middle of the page, shrunk to
    the page if it is larger. So does an image file copied in UltraFiler,
    Explorer or Finder, and a drawing file (SVG, CorelDRAW, Xara, ...) comes
    in as one group with its gradients and symbols. ArtCreator's own copy
    still pastes as the editable objects, offset as before - it recognises
    the picture it put on the clipboard byte for byte.
  - On Windows this needs the framework's clipboard fix in the same release
    (`Docs/UltraCanvas/changelog.d/windows-clipboard-images.md`): before it,
    no picture crossed the Windows clipboard in either direction.

#### 2026-10-02 *0.6.4*
- **The selection box fits the selected shape.** Selecting a part of an SVG
  drawn with relative curves (`astronaut.svg`) drew a box much larger than
  the shape and in the wrong place, near the top left of the page; it now
  fits the shape. The fix is in the framework's path bounds (see the
  UltraCanvas changelog), so moving, aligning and snapping use the right
  box too.
- **Display quality slider** in the main toolbar: *Outlines* (every shape as
  a thin line, nothing filled - for finding and picking shapes), *Fills +
  lines* (colours, no antialiasing) and *Antialiased* (full quality, the
  default).

#### 2026-09-29 *0.6.3*
- **Ctrl-C and SIGTERM exit in order.** The signal handler called
  `RequestExit()` (which logs and runs a callback) and then `std::exit`,
  running the static destructors under live threads. It now makes the one
  call a handler may, `UltraCanvasApplicationBase::RequestExitFromSignal()`,
  and the main loop turns it into the same shutdown as a closed window.

#### 2026-09-28 *0.6.2*
- **The version is in the window title** — `ArtCreator 0.6.2` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`). With a drawing open it reads `drawing.svg - ArtCreator x.y.z`.

#### 2026-09-26 *0.6.1*
- **Right click sets the line colour.** A right click on a palette swatch
  under the colour picker now sets the line (background) colour of the
  picker and the selection; it used to do nothing. A right-button drag on
  the colour wheel or sliders with a shape selected no longer leaves the
  background swatch showing the fill colour, and a right-button eyedropper
  sample now reaches the selection's line colour too, and the swap arrow
  swaps the selection's fill and line instead of leaving both swatches the
  old fill colour. The
  framework side is in `Docs/UltraCanvas/changelog.d/colorpicker-right-click-background.md`.
- **The colour wheel fills the panel width.** The picker is sized to the
  height at which its hue ring spans the side panel, as in UltraPaint,
  instead of a fixed 300 px that left a small wheel. It is no longer
  stretched to the panel's content box either, so the hex field and
  channel values sit in the visible part beside the scrollbar instead of
  running under it.
- **SVG files open complete and in place.** Most shapes of an optimised
  SVG went missing, drawings with a transformed top-level group or an
  offset viewBox landed off the page (or not at all), and text was too
  large and hung below its line. The causes were in the framework's shared
  vector code (see
  `Docs/UltraCanvas/changelog.d/svg-import-and-vector-fileloader.md`).
  Text placed with the text tool now sits on the clicked point as its
  baseline, and at the size chosen.
- **Open and Save go through the FileLoader.** ArtCreator no longer calls
  the Vector plugin's converters itself: `UltraCanvasFileLoader::
  LoadVectorDocument` / `SaveVectorDocument` do, with the same formats and
  the same reader and writer notes in the status bar.
- **Ellipses and circles draw again, and no longer blank the window.** The
  first step of every ellipse drag has a zero-size box; drawing its
  preview put the window's Cairo context into a permanent error state, so
  nothing was drawn or created afterwards and the side panel went blank
  (Quick Shape looked broken too when tried next). Fixed in the framework's
  Cairo context (see
  `Docs/UltraCanvas/changelog.d/cairo-flat-ellipse.md`).
- **Quick Shape: polygon or star, and the options in view.** A *Shape*
  dropdown (Polygon / Star) replaces the Star checkbox, *Corners* (3–24)
  sets the number of corners or points - 8 with Polygon is an octagon -
  and *Depth* the star's inner radius. With Shift a star points up and a
  polygon with an even number of corners stands on a flat side. The Tool
  Options now sit directly under the colour swatches, above the Fill ramp,
  so they show without scrolling.
- **CorelDRAW files open, CAD drawings are readable.** Open now lists
  `.cdr` (where the framework's CDR plugin is built - not yet on Windows),
  `.svgz` and Xara's `.web`, from the formats the framework reports rather
  than a list of its own. Thin CAD lines stay one pixel wide at any zoom,
  and a DXF declared in metres (the millennium-falcon sample) no longer
  opens as a black blot. CorelDRAW drop shadows and cut-out overlays keep
  their transparency instead of covering the drawing. See
  `Docs/UltraCanvas/changelog.d/vector-samples-cdr-hairlines-previews.md`.
- **CorelDRAW drawings look like CorelDRAW's own preview.** Drop shadows,
  cut-out overlays and PowerClipped artwork (content clipped into a frame)
  now appear, through the framework's patched libcdr; clip paths in any
  imported drawing are applied on the canvas.

#### 2026-09-22 *0.6.0*
- **Mirror.** Two toolbar buttons after Send to Back, and *Mirror
  Horizontally* / *Mirror Vertically* on the Arrange menu, flip the
  selection about the centre of its bounds: left-right, or top-bottom. It
  is a scale of -1 on one axis through the editing layer, so it composes
  into each element's transform like a drag of the selection handles,
  undoes as one step and keeps the selection where it was. Icons
  `media/icons/artcreator/mirror-h.svg` and `mirror-v.svg`.

#### 2026-09-21 *0.5.1*
- **The app icon needs no font.** `media/appicon/ArtCreator.svg` kept the
  letter as live text in the Salina face, so every renderer without that
  font (GitHub's PNG export, the build environment, most desktops' icon
  themes) drew a different "A" from the one in the artwork. The glyph is
  now an outline path traced from the uploaded 256 px render, which is
  what `media/appicon/ArtCreator.png` (the window icon, the desktop entry
  and the Windows `.exe` icon) holds; the four tiles and their colours are
  unchanged. Rendering the SVG reproduces the PNG to within antialiasing.

#### 2026-09-20 *0.5.0*
- **One version number, one place.** This changelog's first line is now
  the only place ArtCreator's version lives: the build reads it
  (`cmake/UltraCanvasVersion.cmake`) and passes it to the sources as
  `ARTCREATOR_VERSION`. The `"0.0.0"` fallbacks in `main.cpp` and
  `ArtCreatorWindow.cpp` are gone; a build without the definition now
  fails at compile time instead of an About dialog and `--version`
  reporting 0.0.0.
- **`--help` and `--version` answer on stdout.** They wrote to the
  diagnostic stream, which a Release build keeps off unless
  `ULTRACANVAS_DEBUG_LOG` is set, so a shell saw nothing. Unknown arguments
  go to stderr.

#### 2026-09-19 *0.3.0*
- **Depth, phase 5 of the proposal (first slice).** Four tools after
  Feather in the palette and three commands, on the framework's new
  containers, effects and polygon booleans (UltraCanvas 0.9.16):
  - **Contour (C)**: click a shape for a contour; drag right for an
    outward width, left for an inward one; steps, the colour run (fade,
    rainbow, alt rainbow, constant) and the colour - from the line or the
    fill colour - in the options.
  - **Bevel (J)**: click a shape for a bevel and drag right for a wider
    rim; Xara's fifteen profiles, the light's angle and tilt, contrast
    and inner / outer in the options.
  - **Blend (B)**: drag from one shape to another to blend them; dragging
    from or onto a blend adds the shape to it; steps and the colour run
    in the options.
  - **Mould (M)**: click a shape (or the selection it belongs to) to put
    it in an envelope or a perspective, then drag the corner squares and
    an envelope's curve handles; reset the shape or remove the mould.
  - **Arrange > Combine shapes**: Add, Subtract, Intersect and Slice, as
    in Xara (the front shape subtracts from or slices the others and is
    removed; Add and Intersect keep the back shape's style).
  - **Arrange > Apply ClipView (Ctrl+K)**: the front shape of the
    selection becomes the keyhole the others show through; **Remove
    ClipView, Blend or Mould** (and Ungroup) dissolve them again.
- **XAR carries all of it.** Clip views, contours, blends, moulds and
  bevels are saved as Xara's own controller records and read back as
  themselves; a Xara drawing's own ones open as editable objects.
- Not in this release (the rest of phase 5): text on path and text areas,
  pages and spreads, the colour gallery with linked shades, symbols, the
  photo tool, live effects, trace-to-vector, editable brushes.

#### 2026-09-18 *0.2.0*
- **Xara-class effects, phase 4 of the proposal.** Three additions to the
  palette and one panel, all on the framework's new model fields
  (`VectorElement::Effects`, `VectorStyle::Transparency`, the line
  gallery on `StrokeData`) and its raster effect cache:
  - **Shadow (W)**: click a shape for a wall shadow and drag it into
    place; the options set the kind (wall, floor - squashed and sheared
    from the bottom edge - or glow), the penumbra, the darkness, the
    colour from the line colour, or remove it.
  - **Feather (K)**: click a shape to fade its edges, drag right for a
    wider fade; radius in the options.
  - **Transparency (Y)** grew shapes and mixes: drag across a shape for a
    linear, radial or conical ramp (its ends are shown and the far level
    is the slider), and pick the mix - stained glass, bleach, contrast,
    saturation, darken, lighten, brightness, luminosity, hue - which the
    renderer paints as the matching blend mode. Flat transparency with
    the normal mix stays plain opacity.
  - **Line panel**: width, an arrowhead for each end (triangle, open
    arrow, circle, square, diamond, bar, and Xara's eight stock
    arrowheads - straight, angled, rounded, spot, diamond, feather,
    feather 2, hollow diamond - drawn with Xara's own shapes and sizes)
    and their size, a width profile
    (taper to either end, both, bulge) and a brush (dots, dashes, hearts
    stamped along the path, in the line colour). It applies to the
    selection and to every line, rectangle, ellipse and path drawn
    afterwards.
- **XAR is the native format.** Save As offers XAR first and names new
  drawings `untitled.xar`: shadows, feathers, transparency ramps with
  their mixes and gradients with every stop round trip through it (the
  framework's XAR converter now reads through the XAR plugin's parser,
  so compressed Xara files open too). SVG remains for shapes, fills and
  text without the effects. The line gallery round-trips as well:
  Xara's stock arrowheads are saved as Xara arrowheads with their size
  (and a Xara drawing's arrowheads open as the same kinds at the same
  size, at either end); the other arrowheads,
  width profiles and brushes are saved as plain shapes - the brush as its
  stamped copies - marked with a Xara user value, so Xara shows them as
  drawn and ArtCreator reads them back as the stroke they were.
- **The app icon is the uploaded artwork.** `media/appicon/ArtCreator.svg`
  is the four-tile "A"; the PNG the window icon, the desktop entry and
  the Windows `.exe` icon are made from is re-rendered from it.
- Not in this release (phase 5 of the proposal): bevel, contour, blend,
  mould, ClipView, path booleans, text on path, pages, editable brushes,
  a live-effects gallery.

#### 2026-09-15 *0.1.0*
- **First release of ArtCreator, a vector drawing editor of the Xara
  Designer / ArtWorks class on the UltraCanvas framework's vector editing
  layer** (`VectorStorage::VectorDocument`, `VectorEdit`,
  `UltraCanvasVectorCanvas`, `UltraCanvasBezierPath`,
  `UltraCanvasGradientEditor` - framework 0.8.51 - and the Vector plugin's
  converters for the file formats). The investigation behind it is
  `Docs/Research/ArtCreatorVectorCanvasProposal.md`; the application is
  the tools, panels, dialogs and commands over that layer.
- **Tools** (the palette, with single-letter keys): Selector (V - click,
  shift-click, marquee; drag to move; handles scale, shift keeps the
  aspect, ctrl scales about the centre; a second click on the selection
  shows rotate and skew handles with a movable centre; arrows nudge;
  double-click a shape to edit its nodes), Shape Editor (F - nodes and
  handles, drag a line, double-click to add a node, Delete removes,
  corner / smooth / symmetric, line ⇄ curve, close / open, reverse; a
  rectangle, ellipse or polygon is converted to an editable shape on
  first edit), Pen (P - click for corners, drag for curves, click the
  first node to close), Freehand (N - smoothed on release, closes when
  ended near its start), Straight Line (L), Rectangle (R - corner
  radius), Ellipse (E), Quick Shape (Q - polygon or star, sides, inner
  radius), Text (T - dialog: font, size, bold, italic), Fill (G - drag a
  linear or radial gradient across a shape from the fill colour, drag its
  ends afterwards; flat and no fill), Transparency (Y - click a shape and
  drag, or the slider), Zoom (Z - click, shift-click, drag a rectangle),
  Push (H).
- **Panels**: colour picker (foreground = fill, background = line; with a
  selection, changes apply to it and are undoable), swatch bar, the fill's
  gradient ramp (stops added, moved and removed on the strip; a flat fill
  becomes a linear gradient), tool options, layers (visible, locked,
  active; add, delete, move up / down).
- **Menus**: File (New with page presets and units, New Window, Open, Save,
  Save As, Export, Document Setup, Quit), Edit (undo / redo, cut / copy /
  paste / duplicate / delete, select all / none), Arrange (z-order, group
  / ungroup, align to selection or page, distribute, convert to editable
  shapes), Object (no fill / no line, line widths), Layer, View (zoom,
  rulers, grid, guides, snapping to grid / guides / objects / page), Help.
- **Files**: opens SVG, XAR, EMF, WMF, DXF and DWG; saves SVG (the format
  that keeps everything), XAR, DXF, EMF and WMF; exports PDF, AI, EPS and
  CDR as well. Reader and writer notes appear in the status bar. A build
  without `ULTRACANVAS_PLUGIN_VECTOR` still draws but says so on Open and
  Save.
- Multi-window: File > New Window, and every extra path on the command
  line, gets a window of its own; the application exits with the last.
- Not yet: pages, text on a path, Xara's feather / shadow / bevel / contour
  / blend / mould effects, arrowheads and brushes, the system clipboard,
  bitmap export - see the proposal's phases 4 and 5.
