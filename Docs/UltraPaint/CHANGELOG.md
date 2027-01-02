#### 2027-01-02 *0.2.62*
- **Unsaved images survive a crash, a power cut and a logout.** UltraPaint
  keeps a copy of every image changed since its last copy, every three minutes
  while the work goes on, and offers the copies at the next start: Open, Delete
  or Not now. A copy has the image's layers, text and password protection, and
  is removed once the image has been saved or let go.
  - Told to quit when nobody can be asked - a logout, restart or shutdown on
    Linux, Windows and macOS, a newer UltraPaint taking over, an installer on
    Windows - it brings the copies up to date first.
- **A `.ucd` is saved much faster:** a 24-megapixel photo takes about two
  seconds instead of fourteen. The file is about a fifth larger.
- **UltraPaint quits in the usual order when the system tells it to (Linux),** at a
  logout for example. It left from inside the signal's handler, where a program
  can crash or hang.

#### 2027-01-01 *0.2.61*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-30 *0.2.60*
- **Another edition of UltraPaint can add to its menus.** `UltraPaintExtension.h`:
  a feature in a source file of its own is shown each window once it is built.
  UltraPaint itself has none and is unchanged.

#### 2026-12-30 *0.2.59*
- **An image can be tinted with a colour.** The *Adjust* panel has a *Tint*
  section: a strength and a colour picker, shown on the image while they move.
  Every pixel takes the hue of the colour and keeps its own lightness, so black
  and white stay as they are; 100 % leaves shades of the one colour, less a cast
  over the image's own colours. Transparency and the selection are respected, and
  *Apply* is one undo step.
  - The colour starts as the foreground colour - or a warm orange where that is
    black, white or a grey, which have no hue to tint with.
  - Together with *Grey*, *Sepia* or *Invert* the tint comes after them, so the
    colour picked is the colour the image gets.

#### 2026-12-28 *0.2.58*
- **The magnification glass enlarges five times by default,** two more than
  before. Settings that still hold the old default of three move to five; any
  other factor stays as it was chosen (*Edit > Settings > Display > Mouse pointer
  magnification glass*).
- **Its diagonals run up to the pixel under the pointer.** They stopped a fixed
  distance from the centre, several pixels short of it. Now that whole pixel is at
  the centre of the glass, the four lines end at its corners at every zoom, and
  none of them covers it.
- **The + beside the tabs shows the start page.** It asked for the size of a new
  image at once. It now opens a *New Image* tab with the start page's buttons -
  *Create new bitmap*, *Paste image*, *Clipboard history* - and the image made,
  pasted or opened there takes that tab. Clicking another tab, or the tab's X,
  leaves it with nothing made.
- **Adjustments not applied yet stay out of an image whose tab is left.** Going
  to another tab with the *Adjust* panel's preview on the picture kept the
  previewed colours in it, with no undo. The image now gets its own colours
  back, and the preview goes on with the image shown next.
- **You can see which image is open.** The tabs were all drawn on the same white,
  the open one black where the others were grey. The open image's tab is now a
  filled capsule in the accent colour.
- **Settings > Display > Tab style:** six looks for the image tabs, each shown
  by an example - filled capsule, outlined capsule, boxes, a line below or above
  the open tab, rounded tabs. A pick shows at once in every UltraPaint window
  and is kept. The settings window is a little taller, so that all six are in
  view.
- **The dot for unsaved changes is brighter in a dark look.**
- **The toolbar shows the commands that go with the tool in use.** With a
  selection tool: *Crop to Selection*, mirror horizontally and vertically, cut,
  copy, delete, fill, select all / none / inverse, feather, grow and shrink. The
  Crop tool brings mirror, rotate, *Scale Image* and *Canvas Size*, Move the
  layer commands, and the painting, fill, retouching, shading and text tools
  theirs. What has nothing to work on is greyed, and in a narrow window the last
  ones move into the menu of an arrow.
- **The zoom buttons moved from the toolbar to the right end of the status bar,**
  with the zoom in percent between them. A click there leaves the keys with the
  canvas, so Space+drag pans at once instead of pressing the button again.
- **A selection can be mirrored in place.** The toolbar's mirror buttons turn
  the selected pixels, and the selection with them, when something is selected,
  and the whole image otherwise. One undo step takes it back.
- **Enter and Escape answer UltraPaint's windows.** *New Image*, *Scale Image*,
  *Canvas Size*, *Layer Properties*, *Password Protection*, the window for a
  dropped image and every filter's settings ignored both keys, or all but one of
  their fields did. Enter now accepts, with the number still being typed, and
  Escape cancels.
- **The Adjust panel scrolls to the section asked for.** `Ctrl+M` unfolded
  *Curves* below the visible part of the panel, which looked as if nothing had
  happened.

#### 2026-12-26 *0.2.57*
- ***Export with Options* writes a copy.** The exported file became the open
  image's own: the next *Save* wrote over the export instead of the original,
  and unsaved changes no longer counted as unsaved, so closing the image did
  not ask. The image now keeps its file, its layers and its unsaved changes.
  - A layered image's export is proposed as `work.png`, not as `work.ucd.png`.

#### 2026-12-24 *0.2.56*
- **Export and Save as show the settings and a preview after the system's save
  window.** *Export with Options* had an export window of its own, without a
  preview; it now opens the same window as every other program - quality,
  compression, transparency, size, and what the file will look like - and *Save
  as* opens it too when a picture type is chosen. Cancel there writes nothing.
  - The old window's *Preserve metadata*, *Multi-page* and colour depth for TIFF
    and TGA are gone: none of them changed the file.

#### 2026-12-23 *0.2.55*
- **Save as shows what the file will look like.** The dialog's *Settings* have a
  preview: a square part of the picture, enlarged, as the file will show it;
  left of it a small picture of the whole with a frame that chooses the part,
  and a *Zoom* list from 1 to 5 times; and about how large the file will be.

#### 2026-12-17 *0.2.54*
- **The browser build fills the browser window.** UltraPaint's page opened
  a 1280 x 840 window in the corner of the page. Its window is now
  maximized to the browser window, and it follows when that is resized or
  zoomed.

#### 2026-12-16 *0.2.53*
- **Adjust is a panel beside the picture, not a menu of fourteen windows.**
  Choosing *Adjust* in the menu bar puts every adjustment in the place of the
  colour, tool option and layer cards; choosing it again, or *Back to Tools*,
  brings the cards back.
  - **One column, everything in reach:** one-click buttons for Auto
    Contrast, Equalize, Desaturate, Sepia and Invert, then foldable sections
    - *Light* (Brightness, Contrast, Gamma), *Colour* (Hue, Saturation,
    Lightness), *Levels*, *Curves* (the curve editor, RGB or one channel),
    *Effects* (Posterize, Threshold, Solarize, each with its switch) and
    *Colour to Alpha*.
  - **The picture follows the controls**, while a slider is dragged too, and
    several adjustments are shown together. *Apply* makes them one step to
    undo; *Reset* drops them, and each section has a Reset of its own.
  - **A histogram of all channels above the controls:** red, green and blue
    over the overall lightness - or one of the four alone - counted from the
    picture as it is shown, so it moves with the sliders.
  - A changed value is written in the accent colour, its section says
    *changed*, and the foot of the panel counts the adjustments. Leaving the
    panel with adjustments not applied asks first; saving applies them.
  - The sliders' tracks show what they do where that can be drawn: dark to
    light, round the colour circle, grey to colour.
  - The panel opens the way it was left: the sections that were unfolded
    are unfolded again at the next start (`adjust.sections` in the settings
    file; *Light* and *Colour* the first time).
  - Its texts come in all thirty languages.
  - The one-click buttons are half the panel each, and *Reset* and *Apply*
    the same width, in every language; a word that needs more than half
    ("Automatisch") keeps its width.
  - The Adjust submenu and the separate Curves and Colour to Alpha windows
    are gone; `Ctrl+M` opens the panel at Curves. Colour to Alpha keys out
    white, black, the foreground or the background colour.
  - The adjustments are applied in one fixed order whatever order they were
    set in (README, *The Adjust panel*). The stack behind the panel is
    tested without a window (`UltraPaintAdjustStackTest`, 33 checks).

#### 2026-12-16 *0.2.52*
- **UltraPaint on the threaded browser runtime has its filters and bitmap
  types.** On the UltraCanvas runtime built threaded, with libvips, Filters,
  Curves, Colour to Alpha, Export with Options and Save to PNG, JPEG and the
  other bitmap types work as on UltraPaint's own page. On the
  single-threaded runtime they still say they need libvips.
- **Save As proposes a name in a type the build writes.** It proposed the
  picture's own name, or `untitled.png`, whatever the build could write, and
  where it could not the dialog added a type it could to it
  (`untitled.png.ucd` in a browser without libvips). A name in a type not
  written (an imported drawing's `.svg`) now takes `.png`, or `.ucd` where
  PNG is not written either; layered `.ucd` and bitmap names stay.

#### 2026-12-16 *0.2.51*
- **The two texts that were English in every language are translated.**

#### 2026-12-15 *0.2.50*
- **A pasted picture is sharp at 100 %**: depending on the window's size a
  picture - a pasted screenshot most visibly - was drawn half a pixel off and
  looked soft at 100 %, though every pixel of it was there. It is drawn on
  whole pixels now (the framework's paint surface, see
  `Docs/UltraCanvas/CHANGELOG.md`: "A picture in the paint surface was soft
  at 100 %").

#### 2026-12-15 *0.2.49*
- UltraPaint builds as a web page: `UltraPaint.html` from an Emscripten build with `-DBUILD_ULTRAPAINT_APP=ON` (README, *In the browser*). One window with a new image, the tool icons through the Vector plugin, no single-instance lock. Open is the browser's file picker; Save asks the file name and the browser downloads the file.
- UltraPaint also runs on the UltraCanvas runtime for browsers, as a side module of its own code with the icons as its file package: `UltraPaint.html` on the runtime's site (README, *In the browser*). There it is single-threaded and without libvips: Filters, Curves, Colour to Alpha and Export say they need libvips, 3D models do not import (the runtime has no Models plugin), and Save writes UltraPaint's own `.ucd` only, since the bitmap writers are libvips's.

#### 2026-12-14 *0.2.48*
- The image picker (templates, stickers and the like) keeps its rows of
  tiles together at the top when its window is taller than they are; the
  rows used to spread apart over the window.

#### 2026-12-13 *0.2.47*
- **The magnification glass enlarges up to six times.** *Settings > Display
  > Mouse pointer magnification glass* stopped at 4x; it now offers 5x and
  6x as well, as UltraSnip's glass does. The settings window is taller for
  the two choices, which are in all 31 languages.
- **The note on the pixel grid fits every magnification.** It gave the
  view's zoom at which the grid appears in the glass for 4x only. It now
  says the rule - the magnification times the view's zoom, from 8x - with
  2x, 4x and 6x as examples. The settings window is taller again, so the
  note is not cut off in a longer language.

#### 2026-12-12 *0.2.46*
- **A dark look.** Under a dark desktop, or with Edit > Settings > Display >
  Theme set to Dark, UltraPaint was half dark and half light: the toolbar,
  the tool palette's slots, the desk behind the image, the status line, the
  colour picker, the start page's buttons and the settings window kept their
  light colours next to dark menus and cards. They now take the theme's
  colours under a dark look - the start page's buttons the same hues as dark
  tiles, their icons in light ink - and the whole window changes at once
  when the look does, without a restart. The light look is unchanged.

#### 2026-12-12 *0.2.45*
- **A theme of its own: System, Light or Dark.** Edit > Settings > Display > Theme; Restore defaults on that page goes back to System. System follows the desktop, Light and Dark hold for UltraPaint alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-03 *0.2.44*
- **Help > Report a problem** opens UltraFeedback's error report with UltraPaint
  and its version filled in.

#### 2026-12-01 *0.2.43*
- The active tool's wash is the desktop's accent colour, not a fixed blue.

#### 2026-12-01 *0.2.42*
- **A program that starts UltraPaint with a picture can ask whether it was
  read.** `UltraPaintWindow::ImageSizeOf` gives the size of the image opened
  from a file, or says that no tab holds it - what MobilePC logs after
  handing UltraPaint a picture. Nothing changes in UltraPaint itself.

#### 2026-11-27 *0.2.41*
- **The text bar's font list is the framework's font picker.** It lists the
  fonts the image's text layers use under *In this document*, the fonts chosen
  last under *Recent* (kept in UltraPaint's settings, `text.recentfonts`), then
  every installed font, each drawn in itself with its format's icon; a family
  with Light, Condensed or Black styles opens them beside it, and the one
  chosen sets the font with Bold and Italic. One Escape closes one list
  (framework, *One Escape closed two menus*).

#### 2026-11-23 *0.2.40*
- **Closing a tab that is not on show brings it to the front first.** The
  tab's **×** now shows the image it closes and asks "Close *name*?" before
  it goes, so a click on the wrong tab's cross loses nothing. The tab on
  show, without changes, still closes at once, as does *File ▸ Close Tab*
  (`Ctrl+W`) on it.
- **Closing an image with unsaved changes offers to save it.** The question
  is now *Save the changes to name before closing it?* with **Save**, **Don't
  save** and **Cancel**, where it used to offer only to discard them. Save
  writes the image to its file - or asks where, through *Save As*, for an
  untitled one - and closes the tab once it is saved; a save cancelled or
  failed leaves the tab open.
- **Closing the window or quitting asks about each unsaved image.** Instead
  of "N images have unsaved changes. Close anyway?", each image with unsaved
  changes is brought to the front in turn and asks **Save**, **Don't save**
  or **Cancel**. Save writes it (Save As for an untitled one) and goes on to
  the next; Cancel - or a save cancelled or failed - keeps the window open,
  with every image as it was. *File ▸ Quit* does this window by window.
- **Files dropped on the start page open.** While no image is open, a file
  dropped anywhere on the window opens as a drop on the canvas does; it used
  to be ignored.
- **The start page, the clipboard history picker and the save question are
  translated** into the 30 languages UltraPaint ships.
- **A start page instead of a blank canvas.** A window started without files,
  and one whose last tab has closed, shows three buttons one under the other
  in the middle of the canvas area, each in a pastel of its own: **Create new
  bitmap** (the New Image dialog), **Paste image** (the clipboard's picture as
  a new image) and **Clipboard history**, which shows the 20 images copied
  last as thumbnails - a click opens one as a new image. `Ctrl+V` on the start
  page pastes as a new image. The commands that need an image do nothing
  until one is open.

#### 2026-11-19 *0.2.39*
- **Scale Image lets you choose how the pixels are worked out.** A new
  *Resampling* list offers Lanczos 3 (the sharpest, still the default),
  Lanczos 2, Mitchell (clean edges with hardly any halo), Bicubic, Bilinear
  and Nearest (hard pixels: pixel art, icons and screenshots at 200 %, 300 %
  or 400 %, every pixel copied exactly). Its tooltip says which to pick for
  what.
- **Sharpen after scaling.** A checkbox runs an unsharp mask after the scale,
  sized to the enlargement, to win back some of the crispness an enlarged
  picture loses. It sharpens the colour only, so an edge against
  transparency gets no fringe, and it is greyed out for Nearest.
- **Scale Image remembers** the method and the sharpening you chose last, for
  as long as the window is open.
- **The settings window's choices wrap.** "Show the magnification glass", the
  three magnifications and the two toolbar kinds break onto a second line
  when a translation is longer than the page is wide, instead of being cut
  off.
- **The blend mode has a row of its own** in the Layers panel, under the
  opacity, with a "Blend mode" caption and a list as wide as the panel, so a
  long mode name (Negativ multiplizieren, Superposition ...) shows whole and
  the opacity slider keeps its length.
- **Undo, Redo and the colour picker in your language.** The steps the
  framework names (Rename Layer, Scale Image, Layer Opacity, Hide Layer ...)
  and the colour picker's Channels line, design names and tooltips are now
  translated too.
- **The start-up error box on Windows** is in your language and shows any
  script correctly: it goes through the framework's native error dialog
  (Unicode), not the ANSI message box. An error before the translations are
  loaded still reads in English.
- **Layer names and file errors in your language.** A new image's
  background layer, new layers ("Ebene 2"), a pasted layer and the last
  copied image are named in your language, and so are the messages when an
  image or a project cannot be opened or saved.
- **UltraPaint speaks your language.** Every text it shows - the menus, the
  toolbar and layer buttons' tooltips, the tool names, hints and options, the
  filters and adjustments, the dialogs, the settings window and the status
  line - now goes through the framework's translation, and the catalogues of
  all 30 languages UltraCanvas ships (Arabic to Vietnamese) translate them.
  They are machine drafts, marked so in each file, for a native speaker to
  review. A message with a number in it is one whole sentence, so a language
  can put the number where it belongs, and a count takes the plural form the
  language needs.
- **Undo and Redo name the step in your language** for UltraPaint's own steps
  (the tools, the selections, the filters, the text); the few steps the
  framework itself names, such as renaming a layer, still read in English.
- **Longer words fit.** The captions of the tool options, the Opacity label
  beside the layers, the picture's size in the status line, the Colour to
  Alpha captions and the settings window's "Window size" grow to a longer
  translation instead of cutting it off; the buttons of the Colour to Alpha
  and settings windows grow to their text.

#### 2026-11-14 *0.2.38*
- **The side panel's page follows the look**: dark under a dark theme, under the framework's section cards that now are dark there too.

#### 2026-11-12 *0.2.37*
- **File ▸ Close Tab has an icon** (`media/icons/ultrapaint/16/close-tab.svg`, a tab with a cross, in the line style of the rest of the menu).

#### 2026-11-11 *0.2.36*
- **Auto contrast counts with the framework's histogram model.** The stretch
  comes from `UltraCanvasHistogramModel` (`ClippedRange`, 0.2 % off each end per
  channel), the counting the Curves backdrop uses. Opaque pictures are
  stretched exactly as before; fully transparent pixels no longer count, so
  the colour hidden under a transparent area no longer sets the stretch.

#### 2026-11-10 *0.2.35*
- **Curves shows the same histogram as the image viewer.** The backdrop is
  counted by the framework's `UltraCanvasHistogramModel`, as the viewer's Curves
  dialog counts it. The RGB backdrop now adds the red, green and blue values
  level by level - the values the RGB curve maps - instead of counting each
  pixel's average of the three. Transparent pixels are still left out.

#### 2026-11-09 *0.2.34*
- **Images in tabs.** A window holds several images, one tab each, in a strip
  over the canvas (`UltraCanvasTabbedContainer`); each tab has its own paint
  surface and keeps its zoom and scroll. *File ▸ New*, *Open*, *Paste as New
  Image*, the strip's **+** and *Open in new tab* on a dropped image (in place
  of *Open new window*) add a tab instead of replacing the image or opening a
  window, so none of them asks to discard changes any more; the blank canvas a
  window starts with is replaced by the first image opened while nobody has
  touched it. Several files on the command line, and the files a second start
  hands over, open as tabs of the window used last. A dot marks a tab with
  unsaved changes; *File ▸ Close Tab* (`Ctrl+W`) and the tab's **×** ask before
  closing one, closing the window asks once about all of them, and
  `Ctrl+Tab` / `Ctrl+Shift+Tab` move between tabs. *File ▸ New Window* still
  opens a second window.

#### 2026-11-05 *0.2.33*
- **UltraPaint takes the Image base set.** Its catalogue names `Image` under
  `@bases`, as the localisation proposal's Appendix B assigns it, so a text
  of image editing it shows comes in the shared Image vocabulary of every
  language - the same words as ArtCreator and UltraViewer.

#### 2026-11-05 *0.2.32*
- **The Text tool in every language.** UltraPaint's own catalogue
  (`media/locale/<lang>/UltraPaint.json`) now exists in all thirty
  languages: the Text tool's status-line hint and its undo steps showed in
  English whatever the language. They read the same as ArtCreator's.

#### 2026-11-04 *0.2.31*
- **Selected words take a letter spacing of their own.** The text bar's letter
  spacing goes to the selected words while a text is typed (it spread the
  whole text); with nothing selected it still sets the whole text's.
- **A size typed into the text bar no longer changes the whole text.** Typing
  in the size field (or Ctrl+A in it) ran the window's shortcuts, which
  finished the text first. The keys now stay in the field, and Escape there
  gives them back to the text.

#### 2026-11-03 *0.2.30*
- **The text bar.** While the Text tool is active, a bar under the toolbar -
  the framework's `UltraCanvasTextFormatBar`, the one ArtCreator shows - sets
  the font (every installed font, each shown in itself in the list), size,
  bold, italic, underline, **strikethrough**, alignment, **line spacing** and
  **letter spacing**. It replaces the Text card in the right panel and shows
  what is at the caret. While a text is typed, the character attributes go to
  the selection or what is typed next, alignment to the selected paragraphs
  and the spacings to the whole text; otherwise the bar changes the active
  text layer as one undo step.
- Line spacing is a percentage of each line's largest letters, set exactly, so
  a word made larger opens its line up instead of running into the next. A
  text layer from before keeps the font's own spacing until it is given one.
- Letter spacing is kept in the project and in a *.ucd (a version 2 text
  frame, written only for a text that has some).

#### 2026-10-25 *0.2.29*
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

#### 2026-10-21 *0.2.28*
- **An open adjustment follows the image it works on.** An adjustment or
  filter dialog (Levels, Curves, Colour to Alpha, Blur and the rest) took a
  copy of the layer when it opened and put that copy back on every change in
  the dialog: an image pasted while it was open - as a new layer or as a new
  image - was replaced by the picture from before as soon as a slider moved,
  and *OK* applied the adjustment to the old pixels. The preview now works on
  the active layer as it is: a paste moves it to the pasted layer (the layer
  it leaves gets its own pixels back), *Paste as New Image* or opening an
  image moves it to the new picture, and a stroke or an undo on the layer is
  kept and adjusted rather than undone. It refreshes on its own as soon as
  the image changes, Curves redraws its histogram for the new pixels, and on
  a locked or text layer the preview waits and says why.
- **Curves says why on a locked layer.** *Adjust > Curves...* on a locked
  layer did nothing at all; it now says the active layer is locked, as every
  other adjustment does.
#### 2026-10-20 *0.2.27*
- **Password-protected images.** *File > Password Protection...* gives the
  image a password; saved as an UltraCanvas layered image (`.ucd`) it is then
  encrypted - an Argon2id key, every section sealed with XChaCha20-Poly1305 -
  and opens only with that password, which cannot be recovered. *Hide the
  preview too* leaves the thumbnail out as well. The dialog also changes the
  password or removes the protection. Opening a protected `.ucd` - from Open,
  a drop or the command line - asks for its password, again after a wrong
  one, and *Save* keeps it protected; *Save* or *Save As* to another format
  says first that the file goes without the protection (framework
  changelog, pending entry `ucd-password-protection`).
- **A password-protected PDF imports.** Opening or dropping one only ever
  failed: the PDF reader UltraPaint draws pages with had no way to be given
  a password. It now asks for the password first - again when it is not
  right - then for the raster size as for any drawing, and renders the page
  with it (framework changelog, pending entry `vector-raster-pdf-password`).
- **Every protected file is asked for, not only the first.** Of several
  files dropped together, only the first could ask for a password; a
  protected one among the rest was left out with a message. Each now asks in
  turn - the next waiting for the answer, once the one before is on the
  canvas - and Cancel leaves out just that file. A protected file copied in a
  file manager and pasted (*Paste as New Layer*, *Paste as New Image*) asks
  for its password too, where it used to stop at "needs its password"; a
  `.ucd` pasted as a new image keeps its protection, as when it is opened.
- **A password is typed once for a drop, not once per file.** Files dropped
  together often share a password, or a few: every password given in the
  drop (up to eight) is tried on the next protected file - the one that last
  opened a file first - which then comes in without a question, so a drop
  that alternates between two passwords asks for each once. Only a file none
  of them opens asks, saying so. They are held zeroed-on-free and forgotten
  when the drop has been read - or as soon as the screen locks, so a drop
  left half-answered while you step away asks again for what comes after
  (framework changelog, pending entry `session-lock`).
- **Paste as New Image says what it pasted.** It left the previous status
  message showing; it now reads *Pasted photo.png as a new image, 800 x 600
  pixels* (or *Pasted as a new image* for a copied picture), as Paste as New
  Layer does.

#### 2026-10-19 *0.2.26*
- **Colour palettes under the picker.** The row of swatches in the Colour
  card is a palette manager now (the framework's
  `UltraCanvasColorPaletteManager`). A small **+** at the end of the row
  opens a gallery of colour schemes - basics, moods, design systems, retro
  machines and indexed palettes up to a whole 256-colour GIF palette - and
  each scheme's own **+** adds it as another row under the picker. With
  several rows every row ends in a **−** that takes it away, and the **+**
  moves to the last row. Large palettes wrap into a block of small swatches.
- **A right click on a palette swatch edits it.** A small colour picker with
  only the foreground colour opens next to the swatch and sets that entry
  of the palette as it is dragged; *Revert* puts it back. (A right click on
  a swatch used to set the background colour; the picker's own background
  swatch still does that.)
- The rows - with their edited colours - are kept in the settings file
  (`picker.palettes`), so the palettes are there the next time.

#### 2026-10-16 *0.2.25*
- **The colour panel takes less room, and stays as it was left.** The
  picker in the Colour card folds its channels away: the HSV / HSL / RGB
  tabs and the channel sliders sit under a *Channels* row that opens them,
  so the panel starts with the hue ring, the swatches and the hex field, and
  the active tool's options card moves up into view. A list top right
  switches the picker between the colour circle, the slider and square, the
  colour rectangle and the two sliders (hue and brightness); the picker is
  as tall as what it shows, so the card and the cards below move up and down
  with it. UltraPaint opens the picker with the design and the channels it
  was left with: the settings file keeps them as `picker.design` and
  `picker.channels` (framework changelog: `colour-picker-toolbox`).

#### 2026-10-16 *0.2.24*
- **Layered images in the UCD format.** *Save As* offers *UltraCanvas layered
  image (.ucd)* beside the *UltraPaint project*: an UltraCanvas Document
  (UCD 2.1) that keeps every layer - its pixels, name, visibility, lock,
  opacity and blend mode - and a text layer's words as text, so it opens as
  text again, with a thumbnail of the picture straight after its header that
  UltraFiler and UltraViewer show without opening the layers. Open takes it
  too, and a `.ucd` dropped on UltraPaint's icon opens (MIME type
  `image/x-ultracanvas-bitmap`, told from other UltraCanvas documents by its
  signature). The two layered formats now come from the framework's format
  inventory (*Layered images*) instead of a list of UltraPaint's own
  (framework changelog, pending entry `ucd-layered-images`).
- **Escape in the Text tool's lists leaves you typing.** Opening the *Font*
  or *Align* list while typing a text and closing it with Escape - or with
  the entry it already had - left the keyboard on the list's button, so what
  was typed next went nowhere until the text was clicked again. The keys now
  go back to the text, as they do after picking a font; Tab or a click
  elsewhere still moves them where they were sent.
- **The text being typed stays on its box when the document changes before
  the window has redrawn.** A change to the document (a layer added, the
  canvas resized) between a window resize and the next redraw moved the view
  without telling the window, so the editor could sit off its text until the
  next redraw (framework changelog, pending entry
  `paint-surface-reports-document-moves`).

#### 2026-10-15 *0.2.23*
- **Text is typed on the image, and stays text.** The Text tool no longer
  asks for its words in a window and stamps them into the active layer: a
  click on the canvas starts a text there (a drag, a box its lines wrap in)
  and the words appear as they are typed - in their font, size and colour,
  at the view's zoom, where they will be. The editor is the framework's
  WYSIWYG element laid over the canvas, and the same element draws the text
  into its layer, so what is typed is exactly what the layer gets, at any
  zoom. Escape, Ctrl+Enter or a click outside finishes it.
  - **Rich text:** bold, italic, underline, size, font and colour apply to the
    selection or to what is typed next, so one text can mix them; alignment
    (left, centre, right) per paragraph; Ctrl+B / I / U while typing.
  - **Every installed font** is offered, not Sans / Serif / Monospace: the
    *Font* list holds every scalable family on the system (with the bundled
    ones), and typing the start of a name in the open list jumps to it,
    spaces and all (*"liberation s"* for Liberation Serif).
  - **A text layer** ("T" in the Layers panel) keeps the words until it is
    merged: click it with the Text tool, or *Layer > Edit Text*, to change
    them; with the Text tool active the options and the colour change a
    whole text layer; the Move tool moves it as text. *Merge Down*,
    *Flatten*, scaling, flipping and rotating make it pixels; painting,
    filling or filtering it asks first whether to rasterize it (*Layer >
    Rasterize Layer*), and Undo makes it text again.
  - **Projects keep it:** a `.ucraster` stores a text layer's words as an
    OpenDocument text beside its PNG, so it opens as text again (a missing
    font on another machine changes nothing until the text is edited).
  Framework: text layers, `RenderTextLayer`, `GetInstalledFontFamilies`,
  dropdown type-ahead (framework changelog, pending entry `text-layers`).
- **The canvas re-centres when the window is resized.** Growing the window
  left the image where it was, off to one side of the new space, until the
  next change to the document snapped it to the middle. It is now centred
  again as the window changes size, at the same zoom; an image larger than
  the view keeps the spot that was in the middle of it, and text being typed
  stays on its box (framework changelog, pending entry
  `paint-surface-follows-resize`).

#### 2026-10-15 *0.2.22*
- **The right-hand panel in UltraMail's look.** Colour, the active tool's
  options and Layers were bold headings over loose controls on a grey strip,
  with the colour picker a dark block with a red accent in the middle of it.
  Each is now a white card - a group box with a quiet grey caption over a
  hairline, rounded corners and a hairline border - on a light page, the same
  colours and metrics UltraMail's folder, message list and message cards use.
  The picker takes the card's white, hairline fields and the accent blue; the
  layer list reads as a list (no box around each name, a soft grey under the
  pointer and the active layer on the light blue); the seven layer buttons are
  flat, like the main toolbar's, and fit the panel - the last one, *Layer
  properties*, was cut off at its edge, and the panel grew a horizontal
  scrollbar for it; the tool card is captioned with the tool's name, and Zoom
  and Pan, which have nothing to set, say so instead of showing an empty card;
  and the hints under a tool's options (*"[ and ] change the size"*) are quiet
  grey rather than one more bold line. The cards, the layer rows' tints and
  the picker's style are the framework's (`GroupBoxVisualStyle::SectionCard()`,
  `Colors::ListRowHover` / `ListRowSelected`, `ColorPickerStyle::Light()`;
  framework changelog:
  `section-card-and-light-picker`), shared with UltraMail and UltraFiler
  rather than copied, and the picker in *Adjust > Colour to Alpha* takes the
  same light style, so the two pickers read as one control.

#### 2026-10-14 *0.2.21*
- **One UltraPaint at a time.** Opening a file while UltraPaint is already
  running opens it in the running copy (in a new window) instead of starting a
  second one; starting it without a file brings the open window forward. Two
  starts at the same moment cannot both stay, and a copy that does not answer
  is reported with *"UltraPaint is already running"*. Framework:
  `UltraCanvasSingleInstance` (framework changelog: `instance-lock`).

#### 2026-10-13 *0.2.20*
- **Open, Save As and Export offer every format this build has.** The
  editor kept lists of its own: Save As offered PNG, JPEG, WebP, TIFF, AVIF
  and BMP, Export one "Images" entry, and Open a fixed set of extensions. They
  are now the framework's FileLoader lists - every bitmap type this build
  reads for Open, Import and a drop, and every type it writes, each named,
  for Save As and Export (beside the UltraPaint project) - so GIF, HEIC,
  QOI, icons and whatever a libvips build or plugin adds are offered, and a
  type this build cannot write (an AVIF without libheif's encoder) is not
  (framework changelog, pending entry `save-size-for-drawings-and-the-viewer`).

#### 2026-10-12 *0.2.19*
- **Sharp toolbar and layer-panel icons.** Fit to Window, Actual Pixels, New
  Layer and Export in the toolbar, and the seven buttons above the layer list,
  were still the old 24-unit drawings with 1.8-unit strokes, shown at 20 px:
  every line blurred, Actual Pixels read "100", and New Layer, Delete Layer
  and Merge Down were a plus, a bin and an arrow with nothing of a layer about
  them. They are redrawn like the tools, with 2 px strokes on whole pixels:
  the layer buttons show a layer with a plus, a minus, an arrow up or down, a
  copy, a merge or its settings, Actual Pixels reads "1:1", and the toolbars
  draw them at the 24 px they are drawn for (framework changelog:
  `toolbar-icon-size`).

#### 2026-10-12 *0.2.18*
- **Export opens on what was chosen.** The image export dialog after Export's
  file dialog now opens on the format of the name given there (it opened on
  PNG whatever the name, and "photo.jpg" was written as a PNG under a .jpg
  name), with that format's save settings - the ones the Save dialog's
  Settings button edits, and which Export's Save stores back - and at the
  size chosen in those Settings, since Export now tells the Save dialog the
  picture's size too (framework, pending changelog entry
  "save-settings-followups").

#### 2026-10-12 *0.2.17*
- **Save As can write the picture at another size.** The Save dialog is told
  the picture's size, so the Settings button on the type row - new in the
  framework's Save dialog - opens a bitmap type's settings with a Size
  row first: width x height in pixels, opened on the picture's own size, with
  Keep proportions. The file is written at the size chosen there; the open
  picture keeps its own size, and the next Save As starts on it again. The
  rest of the type's settings (JPEG quality, PNG compression ...) are the
  framework's per-format save settings, which a plain Save already follows
  (framework, pending changelog entry "save-dialog-file-icon-and-settings").

#### 2026-10-12 *0.2.16*
- **The tool palette groups its tools.** Tools of a kind share one button,
  so the palette shows 13 buttons for its 26 tools, where it showed 23 for
  23, and fits a shorter window without scrolling. Resting the pointer on a button folds out a bar beside it with
  the whole group, and a click there picks a tool; a click on the button
  itself still picks the tool it shows. A small triangle in a button's
  corner marks a group. The groups, top to bottom:
  - *Select* - Rectangle Select, Ellipse Select, Lasso, Magic Wand
  - *Pen* - Paintbrush, Pencil, Airbrush
  - *Lines* - Line, Polyline, Arrow, Curve
  - *Shapes* - Rectangle, Ellipse
  - *Morph* - Smudge, Clone Stamp (they reshape the pixels already there)
  - *Shading* - Dodge, Burn

  then Move, Crop, Eyedropper, Eraser, *Fill* (Fill, Gradient), Text and
  *View* (Zoom, Pan). A tool's shortcut key picks it as before and shows it
  in its group's button.
- **Three new line tools: Polyline, Arrow and Curve**, in the Lines group
  beside Line, all in the foreground colour at the shared line width.
  - *Polyline* (`Y`): click to add corners; double-click or Enter ends the
    line, a click on the first corner closes it into a shape (filled in the
    background colour with *Fill a closed shape*). Backspace takes the last
    corner back, Escape cancels, Shift constrains a segment to 45°. The
    first press can be dragged to pull out the first segment, as with Line.
  - *Arrow* (`V`): drag from the tail to the tip; a filled head at the tip,
    or at both ends. *Head size* in pixels, never less than three times the
    line width.
  - *Curve* (`J`): drag a straight line, then drag or click twice to bend
    it - the first bend pulls the whole curve, the second its far half.
    Enter keeps it as it is, Escape cancels.

  A line in progress is kept when another tool is picked. Each is drawn in
  one pass, so a translucent colour is no darker where a polyline turns or
  where an arrow's shaft meets its head (framework changelog:
  `raster-paint-curves-arrows`).
- **Shift+X picks the Eraser.** The README promised it, but the Eraser had
  no working shortcut at all: plain `X` is the colour swap, and the tool
  keys ignored any letter pressed with Shift. A tool's key can now ask for
  Shift, and the Eraser's tooltip says *Shift+X*.
- **Settings > Display > Tool palette: an adaptive or a static toolbar.**
  Adaptive (the default): a group's button shows the tool last picked from
  it. Static: it always shows the group's main tool, stays highlighted while
  any tool of the group is in use, and the bar marks which one. The choice
  applies at once and is saved (`palette.toolbar = adaptive | static` in
  `config.ini`). *Restore defaults* restores the page shown. The fold-out
  is the framework's new tool group (framework changelog:
  `toolbar-tool-groups`).

#### 2026-10-12 *0.2.15*
- **A magnifying glass for the rectangle selection.** While the Rectangle
  Select tool is active a small view sits in a corner of the canvas and shows
  the pixels around the pointer at two, three or four times the view's own
  zoom, with a translucent diagonal crosshair that leaves the centre pixel -
  the one under the pointer - clear, so a selection can be started and ended
  on the exact pixel. The rubber band and the selection outline show in it
  too, and the pixel grid from 8x. It keeps out of the way: when the pointer
  comes within 48 px of it, it moves to the corner farthest from the pointer.
  It takes no clicks, so a drag can pass under it. The framework's paint
  surface grew a loupe mode for it, and the raster document takes several
  observers now - the editing view, the glass and the window's panels each
  listen on their own instead of chaining behind one another's slot
  (framework changelog: `paint-surface-loupe-mode`,
  `raster-document-listeners`).
- **Edit > Settings...** opens UltraPaint's settings window: a tree of pages
  on the left, so far *Display > Mouse pointer magnification glass* - on or
  off, the magnification (2x / 3x / 4x) and the window size (100-400 px). A
  change applies at once and is saved to
  `UltraCanvasSettingsFolder()/UltraPaint/config.ini`
  (`~/.config/UltraCanvas/UltraPaint/config.ini` on Linux); *Restore
  defaults* puts the three back. The menu entry has a 16 px icon like the
  rest (`media/icons/ultrapaint/16/settings.svg`).

#### 2026-10-11 *0.2.14*
- **Sharp, clearer tool icons.** The palette's icons were drawn on a 24-unit
  grid with thin 1.8-unit strokes and shown at 22 px, half a pixel off: every
  line fell between two pixels, the selection icons' dashes ran together and
  several tools looked alike. All 23 are redrawn with 2 px strokes whose
  straight edges sit on whole pixels, in two sets - `media/icons/ultrapaint/28/`
  for the palette, shown at 28 px in 36 px buttons, and the 24-unit set for
  24 px and smaller (menus). The rectangle, ellipse and lasso selections are
  marching ants with gaps of 3 px or more, so they stay apart at 16 px; the
  eyedropper, pencil, brush, airbrush (a spray can), clone stamp (a stamp),
  smudge (a fingertip on a smear), dodge, burn, fill (the bucket with a
  solid drop), gradient (a real gradient), line and text icons are each
  their own shape. The framework now draws a button's icon on whole pixels
  (framework changelog: `button-icon-pixel-grid`). Where the window is too
  short for every tool's button, the palette scrolls instead of squeezing
  them.
- **Flat buttons.** The tool palette and the toolbar no longer draw a box
  around each button: a soft grey rounded highlight marks the button under
  the pointer and a light blue one the active tool.
- **Every menu entry has an icon.** All 80 entries of File, Edit, Image,
  Layer, Select, Adjust, Filter, View and Help - each adjustment and filter
  included, found by its id - show an icon from a new 16 px set
  (`media/icons/ultrapaint/16/`): a 16-unit grid with 1 px lines on whole
  pixels, sharp at the menus' 16 px, in one style instead of Texter's filled
  icons beside UltraPaint's line ones. They are drawn in one shade of grey,
  so the menus paint them in the entry's text colour, greyed when disabled.
- **Double-clicking a layer's name no longer crashes.** Each row's button
  selected its layer and rebuilt the layer list at once, from inside its own
  click - the rebuild destroyed the button while it was still handling the
  click, and the next thing it did crashed UltraPaint (double-clicking
  *Layer 2* after *New Layer* did it every time). The list is now rebuilt
  once the click has been handled (`ScheduleLayerPanelRebuild`), and the
  framework keeps a widget alive while it handles an event (framework
  changelog: `keep-element-alive-during-event`). The side panel no longer
  jumps 16 px when a layer is clicked with the panel scrolled to its end.
- **Rename a layer by double-clicking its name.** The first click selects
  the layer as before; the double-click puts a text field with the name,
  selected, in its place. Enter or a click anywhere else keeps the new name,
  Escape the old one, and an empty name is ignored. A rename is one undo step
  ("Rename Layer"), as from Layer > Properties. The name buttons' tooltip
  says *Double-click to rename*. Built on the button's new `onDoubleClick`
  (framework changelog: `button-on-double-click`).

#### 2026-10-10 *0.2.13*
- **`--help` and `--version` print again.** Both wrote to the framework's
  debug log, which a Release build keeps off, so `UltraPaint --help` printed
  nothing at all - on Linux and macOS as much as on Windows. They now write
  to stdout, and an unknown argument is reported on stderr. On Windows the
  text reaches the prompt as well: the framework attaches a GUI program to
  the prompt's console before `main()` now (framework changelog, pending
  entry `windows-gui-apps-print-help`).

#### 2026-10-09 *0.2.12*
- **The Fill tool can make an area transparent.** Filling with a colour
  whose alpha is 0 did nothing at all: the fill only ever painted over the
  pixels, and a colour with no alpha adds nothing, so the layer never became
  transparent and the checkerboard never showed through. The Fill options
  have a *Mode* now: *Normal* paints over as before, *Replace* puts the
  colour in the pixels' place, alpha included - alpha 0 clears the area,
  alpha 128 leaves it half transparent in that colour. In Normal mode a
  fully transparent colour no longer looks like an ignored click: the status
  bar says nothing was filled and points at Replace. The framework side is
  in `Docs/UltraCanvas/changelog.d/raster-fill-replace.md`.

#### 2026-10-08 *0.2.11*
- **Paste offers the last picture copied when the clipboard holds none.**
  Copy a picture, then a line of text, and Paste said "Nothing to paste".
  Now Paste - and Paste as New Image - asks: "There is no picture on the
  clipboard. Paste the image copied 5 min ago (1920 x 1080 pixels)?", the
  newest image of the clipboard history UltraDesktop keeps. It is pasted
  only when asked. Without a clipboard history Paste is as before; UltraPaint
  never starts one.
- **Edit > Paste Last Copied Image (Ctrl+Alt+V)** takes that picture without
  asking, whatever the clipboard holds.

#### 2026-10-07 *0.2.10*
- **Save as keeps the file type you chose.** Save as added `.png` to a name
  typed without an extension, whatever type was chosen: "photo" with JPEG
  chosen was saved as a PNG called `photo.png`, after the dialog had asked
  about replacing "photo" rather than that file. The save dialog now gives
  the name the chosen type's extension itself (UltraCanvas 0.9.176, PR #694),
  so UltraPaint saves the name it hands back as it is. A name without an
  extension saved under "All files" is refused with a message saying it
  needs one, instead of quietly becoming a PNG.

#### 2026-10-06 *0.2.9*
- **Paste takes an image file copied in a file manager.** Copying a picture
  file in UltraFiler, Explorer, Finder or Files and pressing Ctrl+V in
  UltraPaint did nothing - "Nothing to paste": the clipboard held a file
  list, and paste only ever asked it for pixels. *Paste as New Layer* now
  adds the file as a layer named after it, centred; *Paste as New Image*
  opens it as a new, unsaved image with its own layers, so Save asks where
  to put it instead of writing over the file that was copied. A drawing
  comes in at its natural size and a 3D model at the viewer's opening view.
- **Pictures copied in other programs paste on Windows, and pictures copied
  here paste in them.** A copy in Paint Shop Pro pasted nothing in
  UltraPaint, and a copy in UltraPaint pasted nothing in Paint Shop Pro: the
  framework's Windows clipboard wrote and read images in a form no other
  program used. Fixed in the framework - see
  `Docs/UltraCanvas/changelog.d/windows-clipboard-images.md`.
- **A picture of the same size copied elsewhere is the one that pastes.**
  Paste decided whether the clipboard still held UltraPaint's own copy by
  comparing sizes, so copying a different 400 x 300 picture in another
  program after copying a 400 x 300 selection here pasted the old
  selection. It now compares the PNG it put there byte for byte.

#### 2026-09-28 *0.2.8*
- **The version is in the window title** — `UltraPaint 0.2.8` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`). With a picture open it reads `picture.png - UltraPaint x.y.z`.

#### 2026-09-26 *0.2.7*
- **Right click on a palette swatch sets the background colour.** It used
  to do nothing; the background swatch and the paint background now follow.
  A right-button eyedropper sample and the swap arrow also update the
  background colour the tools paint with. The framework side is in
  `Docs/UltraCanvas/changelog.d/colorpicker-right-click-background.md`.

#### 2026-09-15 *0.2.6*
- **Save over the image you opened works on Windows, and says something
  usable when it cannot.** Saving an opened JPEG back over itself failed with
  eight lines of libvips internals and no cause a user could act on; the
  editor was still holding the file it had read, and the save truncated it
  before encoding anything. Both are fixed in the framework - see UltraCanvas
  0.8.63, which also makes a failed save leave the previous file untouched.
  The Save and Export dialogs now also shorten what they report the way Open
  always did (the reason, not the log), so a destination that really is in use
  or out of space says so in a line instead of a screenful.

#### 2026-09-15 *0.2.5*
- **The Pan tool pans.** Selecting it (H) showed the Hand cursor, but a
  drag still went nowhere: the framework's `SetPanMode` (fixed in
  UltraCanvas 0.8.52) never recorded the request, so only Space+drag and
  the middle button scrolled the view. Every drag with the Pan tool active
  scrolls now; Space+drag with any other tool is unchanged.

#### 2026-09-13 *0.2.4*
- **UltraPaint has a new icon.** The three overlapping brush strokes replace
  the blue palette everywhere the editor is drawn: the window and the taskbar
  entry that follows it, the launcher in an application menu and in a filer,
  and the icon compiled into the Windows `.exe`. Only
  `media/appicon/UltraPaint.svg` had been redrawn, and that is the *scalable*
  half of a pair - `SetDefaultWindowIcon`, the `.ico` the build generates and
  the `256x256` entry `make install` writes all read
  `media/appicon/UltraPaint.png`, which still held the old artwork, so the new
  icon appeared only where a desktop happened to prefer the SVG. The PNG is
  rendered from the SVG through librsvg, which is what the framework itself
  draws SVG with, so the scalable and the fixed-size icon agree at every size.

#### 2026-09-13 *0.2.3*
- **The Adjust and Filter dialogs are visible again.** Every dialog the editor
  opens is now created as the window's own - transient for it and centred on
  it - instead of as a top-level window of its own. Without that the desktop
  placed them like separate applications: behind the editor, in a screen
  corner, or, on a window manager that maximises plain windows, over the whole
  image. That is what made most of the *Adjust* menu look as though it did
  nothing; the adjustments were being applied to a preview nobody could see.
  The entries with no dialog (Invert, Desaturate, Sepia, Equalize) always
  worked, which is what made the rest look broken rather than missing.
- **The filter parameter dialog was rebuilt on the form grid.** "Brightness"
  came out as "Brightn..." because the caption column was hard-coded to the
  width the tool options panel uses; captions now share one `[auto, 1fr]` grid
  column that is as wide as the longest parameter name in any language, the
  sliders line up under each other, OK reads as the primary button, and the
  window resizes. *Reset* puts the sliders back rather than rebuilding them
  from a catalogue lookup that matched filters by their title text.
- **The toolbar no longer clips its icons.** The buttons were cut off along
  their bottom edge because the bar was 38 px tall and its contents need 44;
  toolbars size themselves now (UltraCanvas 0.8.44), which also gives the
  layer-button row in the Layers panel its missing pixels.
- **Auto Contrast does something.** It stretched between the absolute darkest
  and lightest pixel, which is a no-op on any photograph containing one true
  black and one true white pixel - most of them. It now clips 0.2% off each end
  of each channel's own histogram and stretches what is left, the way the
  adjustment is normally meant.

#### 2026-09-13 *0.2.2*
- **3D models can be imported as images.** Opening, dropping or importing an
  STL - or an OBJ, PLY, 3DS, COLLADA, FBX, X3D/VRML, Alembic, MilkShape, `.x`,
  `.blend` or STEP, which UltraPaint now links the Models plugin for - opens a
  3D import dialog: the model in a viewer (drag to orbit, wheel to zoom), the
  bitmap size and the background. The layer that comes back is exactly the view
  shown there. A model dropped on the canvas offers the same *Merge image* /
  *Open new window* as a bitmap does, and the model extensions are in the Open
  dialog's filter. Framework side:
  [UltraCanvasModelRaster](../UltraCanvas/UltraCanvasModelRaster.md),
  [UltraCanvasModelViewDialog](../UltraCanvas/UltraCanvasModelViewDialog.md).
- **Files can be dropped on the UltraPaint icon.** `UltraPaint.desktop` is the
  shortcut that makes a dock, a taskbar or the desktop offer the drop at all -
  `Exec=UltraPaint %F` with a `MimeType=` list covering the images, drawings,
  models and `.ucraster` projects UltraPaint reads - and `make install` now
  puts it, the `.ucraster` MIME type, the application icon and the binary where
  a desktop looks for them. Dropping on the icon takes the same path as the
  command line, so a drawing or a model still gets its import dialog.
- A command line - or a drop - of several files opens **one window per file**
  instead of only the first. Right-clicking the launcher icon offers *New
  Window*.

#### 2026-09-13 *0.2.1*
- **Every dialog's captions now share one column.** New Image, Scale Image /
  Canvas Size, Text, Layer Properties and the import question were a flex row
  per field, each caption pinned to a hard-coded width - 110 px here, 90 there,
  60 in the Text dialog. They are rows of one two-column grid now
  (`UltraCanvasFormLayout`, UltraCanvas 0.8.42): the controls line up, and a
  caption longer than the old width - which is to say most translations -
  widens the column instead of being cut off. The dialogs resize, so the room
  a longer caption takes can be given back.
- OK / Create / Place / Open buttons size to their own text with a minimum
  width, so "Speichern" fits where "Save" did, and the accepting button reads
  as the primary one.
- *Export with Options* (the framework's save dialog) got the same treatment
  plus section headings, a line describing the chosen format, and - when the
  image carries metadata - a **Show...** button that lists it.

#### 2026-09-12 *0.2.0*
- **Dropping an image asks what to do with it.** A file dragged onto the
  canvas no longer replaces the open image without warning: the drop opens a
  small dialog naming the file and its size with **Merge image** and **Open
  new window** (and Cancel). Merge lands it as a new layer, centred, with the
  Move tool selected so it can be dragged into place; Open new window gives it
  an editor of its own and leaves the current image alone.
- **UltraPaint is multi-window.** *File > New Window* (`Ctrl+Alt+N`), a window
  per "Open new window" drop, and the application exits with the last window
  rather than the first. *Quit* now counts the unsaved images across every
  window instead of asking about the one in front.
- **A bitmap bigger than the canvas offers to fit.** Merging a 4000 px photo
  into an 800 px canvas used to be possible only by cropping it invisibly;
  the drop dialog offers *Scale to fit the canvas when merging*, ticked when
  the image does not fit, and resamples through PixelFX.
- **Vector drawings open as bitmaps.** Dropping or opening an SVG, PDF, EPS
  or - where the application has the Vector plugin - a DXF / DWG / EMF / WMF /
  XAR asks for the raster size first, starting at the drawing's natural size,
  with a page picker for a multi-page PDF. It is rendered at that size rather
  than scaled up from a thumbnail, keeps no file path (so *Save* asks where to
  put it instead of overwriting the drawing with pixels), and merges into the
  open image at whatever size fits the canvas. Backed by the new
  `UltraCanvasVectorRaster` (UltraCanvas 0.8.41).
- **File > Import Image...** does the same as a drop from the file dialog:
  merge into this image, or open it in a new window.
- Dropping several files at once asks once and applies the answer to all of
  them; files UltraPaint cannot read are ignored rather than reported one by
  one. The Open dialog's filter now lists the vector formats too, and a
  loader's error is trimmed to its reason instead of showing libvips' whole
  log.

#### 2026-09-12 *0.1.1*
- **Adjust > Colour to Alpha...** - pick a colour and make it transparent.
  The dialog carries the framework colour picker (whose eyedropper samples the
  colour straight off the canvas, so the colour need not be known in advance),
  a **Tolerance** slider measured the same way the Magic Wand and the Fill
  tool measure it, a **Softness** slider that ramps the edge instead of
  cutting it, **Transparency %** and **Remove colour fringe**.
- **Transparency is a percentage, not just on or off:** at 100% the colour is
  gone, at 40% it keeps 60% of its opacity - the same control fades a colour
  back as well as removing it. Alpha is only ever scaled down, so pixels that
  were already transparent stay transparent, and a layer with no transparency
  gains it.
- It previews live on the canvas, respects the selection and lands as a single
  undo entry, like every other adjustment. Backed by the new
  `PixelFX::Colour::ColourToAlpha` (UltraCanvas 0.8.33).
- The Magic Wand with *Contiguous* off plus `Del` still does the hard-edged
  version; this is the one to reach for on anti-aliased artwork, where that
  route leaves jagged edges and a fringe of the colour it removed.
- **Dragging a slider in any parameter dialog now updates the preview.** The
  value label moved and the canvas did not: the framework slider only reported
  a committed value when it was not being dragged, so Brightness / Contrast,
  Levels, the blurs, Curves and the rest showed the result of the value the
  dialog opened with until it was closed. Fixed in UltraCanvas 0.8.33; every
  dialog in the app picks it up.

#### 2026-09-06 *0.1.0*
- **First release of UltraPaint**, the UltraCanvas bitmap editor, built on the
  new raster-editing layer of the framework (`UCRasterDocument`,
  `UCRasterLayer`, `UCRasterSelection`, the brush engine and
  `UltraCanvasPaintSurface`, all in UltraCanvas 0.3.107) with PixelFX
  (libvips) doing the whole-image work.
- **Tools:** move, rectangle / ellipse / lasso / magic-wand selection with
  add / subtract / intersect and feathering, crop, eyedropper, pencil,
  paintbrush, airbrush, eraser, clone stamp, smudge, dodge, burn, flood fill
  (tolerance, contiguous / global, sample merged), linear / radial / reflected
  gradient, line / rectangle / ellipse (outline and fill, anti-aliased),
  text, zoom and pan. `[` and `]` change the brush size; Space+drag pans with
  any tool.
- **Layers:** add, duplicate, delete, reorder, merge down, flatten; per-layer
  visibility, lock, opacity and eleven blend modes; a layers panel and a
  properties dialog.
- **Adjustments and filters** (Adjust and Filter menus, generated from the
  PixelFX-backed catalogue in `UltraPaintFilters.cpp`, each with a live
  preview dialog): brightness / contrast, hue / saturation / lightness, gamma,
  levels, curves (the framework Curves dialog), posterize, threshold,
  solarize, invert, desaturate, sepia, equalize, auto contrast; gaussian /
  box / motion blur, median, sharpen, unsharp mask; Sobel, Laplacian, Canny,
  emboss, find edges; add noise, despeckle; pixelate, oil paint; erode,
  dilate. Every one respects the selection.
- **Files:** opens every raster format libvips loads (PNG, JPEG, WebP, AVIF,
  HEIC, TIFF, GIF, BMP, JXL, PSD, camera RAW, …), saves through the same
  pipeline (Save As by extension, Export with the framework's format options
  dialog), and keeps layered work in its own `.ucraster` project file (a ZIP
  of `document.json` plus one PNG per layer).
- **Editing:** unlimited undo / redo under a memory budget, cut / copy /
  copy merged / paste as new layer / paste as new image (system clipboard as
  PNG plus an in-app clipboard), fill with foreground / background, scale
  image, canvas size with anchor, crop to selection, flip / rotate, select
  all / none / invert / from layer alpha, feather / grow / shrink.
- Versioned separately from the framework from the start: this file is the
  single source of `ULTRAPAINT_VERSION`.
