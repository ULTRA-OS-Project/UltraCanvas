#### 2027-01-02 *0.1.25*
- **Recordings have sound.** What the loudspeaker plays is recorded with the
  picture (Windows and Linux), and the microphone too once *Settings > Videos >
  Recording > Microphone* is ticked. Both are mixed into one track, and a pause
  is left out of it. A recording that is to have the microphone does not start
  while none is connected or it is switched off, and says so.
- **The mouse pointer is in the recording**, in the shape it has: Windows, macOS,
  X11 and ULTRA OS's Wayland session. *Settings > Videos > Recording > Mouse
  pointer* switches it off. GNOME and KDE on Wayland do not offer it.

#### 2027-01-01 *0.1.24*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-28 *0.1.23*
- **Which screen? shows the screens as they are.** Each panel is the monitor on
  its stand or the laptop, with what is on it inside, and its number and name
  under it (*2 - DELL U2720Q*); the tooltip adds size and resolution. *All*
  shows them where they stand beside each other.

#### 2026-12-26 *0.1.22*
- **The frame-rate text "{0} fps" is a shared text now.** The media viewer
  shows the same text, so it moved to the standard catalogue with each
  language's translation; nothing changes on screen.

#### 2026-12-26 *0.1.21*
- **A build with `ULTRACANVAS_USE_VIDEOFX=OFF` configures again.** UltraSnip
  stopped the whole configure step with "UltraSnip needs the VideoFX target";
  it is now skipped with a status line, as the other applications skip what
  they cannot build. A default build (VideoFX on, with or without FFmpeg) is
  unchanged.

#### 2026-12-23 *0.1.20*
- **Save as shows what the file will look like**: a part of the picture,
  enlarged 1 to 5 times, and about how large the file will be, in the dialog's
  *Settings*.

#### 2026-12-16 *0.1.19*
- **Print Screen always brings up the bar.** With *Full screen* as the shape
  on the bar, the key skipped the bar and took the screen at once; with two
  or more monitors that put the monitor chooser up over the dimmed screen,
  where a drag takes an area - a selection with no UltraSnip window in
  sight. The key now brings the bar up at the top centre of the screen the
  mouse pointer is on whatever the shape: *Start* takes the whole screen
  (asking which monitor where there are several), Enter takes all of it, a
  drag takes an area, and the shape can be changed on the bar first.
- **The bar stays above the dimmed screen.** Once the window system has
  settled, the bar is raised above the dimmed screen once more and put back
  at the top centre, in case the system placed the selection over it (it
  can take the foreground late after a key that came through a hook).

#### 2026-12-15 *0.1.18*
- **An area stays on one monitor.** With several monitors, the rectangle
  you drag stops at the edges of the monitor you began on, however far the
  pointer goes on; it could run across onto the next screen. (The
  framework's `UltraCanvasScreenAreaPicker`, framework changelog.)
- **The size label stays in sight at a monitor's bottom.** Near the bottom
  of the monitor it moves over the rectangle, and just inside the
  rectangle's foot when the rectangle is the monitor's full height. It went
  by the whole desktop's height, so on a monitor shorter than the one beside
  it the label was below the monitor's edge.
- **The hint under the bar, the glass on your monitor.** With several
  monitors the line "Drag an area · Enter · Esc" lay across the gap between
  two screens; it is now under the bar, on the bar's screen. The
  magnification glass sat in a corner of the whole desktop - on another
  screen, or off every screen; it is now in a corner of the screen the
  pointer is on.
- **Settings say when Print Screen is not UltraSnip's.** Where another
  program already holds the key - on many Linux desktops the window
  manager's or the desktop's own screenshot shortcut - UltraSnip could not
  take it and said so only in its log. *Settings > Behaviour > After a snip*
  now says so in red under the box, with what to do, and *Try again* takes
  the key once it is free. The text in all 30 other languages UltraSnip
  ships (machine drafts).
- **Settings: no text cut off.** A checkbox or choice longer than the page
  is wide - "Starts a snip while UltraSnip runs, instead of the system's
  screenshot tool", and more of them in a translation - goes on to a second
  line instead of being cut off. A page taller than the window - in German
  *File type* and *After a snip* - scrolls; their notes were cut off at the
  foot.

#### 2026-12-14 *0.1.17*
- **Full screen with more than one monitor asks which.** With two or more
  monitors connected, *Full screen* (the shape on the bar, the Print Screen
  key with that shape, `UltraSnip --screen`) no longer takes all of them at
  once: the screen freezes, dimmed, and a small window over it shows a panel
  for each monitor - its own part of the screen on it, its number under it
  (1, 2, 3 ...; on Windows the numbers its display settings show) - and
  *All*. Click one, or press its number; A or Enter takes all of them,
  Escape cancels, and a drag on the dimmed screen takes an area instead. A
  video works the same way. With one monitor, and on a Mac (which takes the
  display the pointer is on), the whole screen is taken at once as before.
- **Each monitor's number on the monitor too.** While the panels are up,
  the dimmed screen shows each monitor's number large in its middle, so
  panel 2 is plainly the screen marked 2 (the framework's
  `UltraCanvasScreenAreaPicker::SetScreenMarks`).
- **The choice of monitor in every language.** Its texts have machine
  drafts in the 29 other languages UltraSnip ships.

#### 2026-12-13 *0.1.16*
- **A magnification glass while you choose an area.** A small square in a
  corner of the dimmed screen shows the pixels around the pointer four
  times enlarged, with a crosshair on the pointer's own pixel, as UltraPaint
  does for its rectangle selection - so the corners of a snip can be put on
  a pixel. The rectangle you drag is drawn in it too, and the glass moves
  to another corner when the pointer comes near.
- **Settings > Display > Mouse pointer magnification glass.** Whether the
  glass shows, how much it enlarges - 2x, 3x, 4x, 5x or 6x - and how large
  it is. The settings window is wider for the page's name.
- **The glass lies in the very corner.** With the bar open it sat about
  100 pixels down from the top of the screen. It is now beside the bar, in
  the corner itself, and goes below the bar only where the bar reaches that
  far (a narrow screen, a large display scale); it follows when the bar is
  moved. On Linux the hint line under the bar follows a moved bar too - a
  move was not told to the bar there (the framework's `onWindowMove`, now
  told on X11 as well).
- **The glass's settings page in every language.** Its texts were in
  English and German only; the other 29 languages have machine drafts, as
  the rest of their catalogues. Greek and Danish write pixels the way their
  catalogues do everywhere else.
- **Print Screen showed the selection behind the window in use.** With
  UltraSnip resident on the desktop, the key dimmed the screen around the
  window you were working in: that window stayed bright, a drag began only
  outside it, and Escape did nothing - it went to that window, which still
  had the keyboard. The system does not hand the foreground to a program
  whose key came through a hook, and put the selection under the window in
  use. The selection is now kept above every window, and Escape and Enter
  are held for it while it is open, so it answers wherever the keyboard was
  (the framework's `UltraCanvasScreenAreaPicker`; the same holds for a snip
  from the desktop's button and Super+Shift+S).
- **Print Screen brings up the bar.** The key opened the selection with its
  hint and nothing else; it now gives what starting UltraSnip gives: the bar
  at the top centre of the screen over the dimmed screen. Drag at once with
  the shape last chosen, or choose another shape, a video or a delay first.
  A delay chosen on the bar passes before the screen is frozen; with *Full
  screen* as the shape the whole screen is taken at once, as before.
- **Escape puts everything back.** A selection the key opened and Escape (or
  a right click) cancelled leaves UltraSnip's window as it was: hidden again
  where it was hidden, a snip that was on show on show again, the bar's line
  of news saying what it said. A cancelled selection used to leave "Drag an
  area on the screen now" on the bar.
- **The selection's hint is under the bar, not behind it.** "Drag an area ·
  Enter: the whole screen · Esc: cancel" was placed for a bar without a
  title bar and lay behind the bar the system frames. It is placed below
  where the bar's content really ends.
- **On a Mac the bar is over the dimmed screen, at the top centre.** The
  bar was behind the selection, which lies above the menu bar and the Dock
  there, and it opened where the system put a new window rather than at the
  top centre: macOS listed no screens to the desktop module, and the bar was
  then not placed at all. It is put one level above the selection while the
  screen is dimmed and placed in points, as is the hint under it. The
  desktop module lists the Mac's displays and says where the pointer is
  now, so the bar opens on the display the pointer is on, as on Windows and
  X11.
- **A Mac's second display can be snipped.** Only the main display - the
  one with the menu bar - was ever captured, dimmed and chosen from. The
  display the mouse pointer is on is taken now: move the pointer to the
  display you want before you start (or before the delay runs out), and the
  dimmed picture, the bar and the hint open there. *Full screen* takes that
  display; a recording records the area on it, with its bar beside the
  area. One display at a time, as with the system's own selection.
- **The bar stays with the dimmed screen.** While the screen is dimmed the
  bar opens on a screen the selection covers, also when the pointer has
  moved to another display since.
- **On a Retina Mac the recording bar is beside the area.** It was placed
  from the capture's pixels where macOS places a window in points - at
  twice the distance from the corner, usually off the area. It is placed in
  points there now.
- **The dimmed screen is no longer magnified at 125 %, 150 % or 200 %.**
  With the display scaled (Windows' *Scale*, a HiDPI X11 desktop) the frozen
  screen was shown that much too large and ran off the screen's right and
  bottom edges, so what you dragged over was not what the snip held. It is
  shown at its real size now, pixel for pixel.
- **Recording on a Mac takes less of the processor.** Every frame of a
  recording was a screenshot of the whole display, cut down to the area. A
  recording now reads a stream of the area alone; its first frames, and all
  of them where macOS refuses the stream, are taken as before.

#### 2026-12-12 *0.1.15*
- **A theme of its own: System, Light or Dark.** Settings > Display > Theme. System follows the desktop, Light and Dark hold for UltraSnip alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-25 *0.1.14*
- **Started again from a terminal, UltraSnip answers in your language.**
  "UltraSnip is already running: handed the request to it." and "... is
  already running but did not answer: opening a window here." were English
  whatever the language. They come from the framework's standard set now
  (`UltraCanvasSingleInstance::HandOffMessage`).

#### 2026-11-25 *0.1.13*
- **Starting UltraSnip while it runs in the background no longer says
  "UltraSnip is already running".** When the copy UltraDesktop keeps resident
  could not be reached (a build without the UltraMessage bus), a start from
  the applications showed that message and no window at all. It now opens
  the bar itself, as a start without a running copy does; a `--background`
  start still leaves the resident copy alone and shows nothing.
- **The bar opens on the screen the mouse pointer is on.** At the top
  centre of that monitor, over the dimmed screen, rather than always on the
  primary one - also when a resident UltraSnip's closed window comes back.
  On Wayland and macOS, which do not say where the pointer is, it stays the
  primary screen.

#### 2026-11-24 *0.1.12*
- **The recording bar cut its time in every language.** At 280 px, an hour's
  paused recording read "1:02:05 …" in English and "1:02:…" in German, and
  the red dot shrank to "..". The bar is now as wide as its content at its
  widest - the time with "paused", the longer of Pause and Resume - and is
  placed with that width.

#### 2026-11-23 *0.1.11*
- **The selection over the screen is the framework's now.** UltraSnip's
  overlay - the frozen, dimmed screen with the rectangle or the lit window -
  moved into UltraCanvas (`UltraCanvasScreenAreaPicker`), so ChatCube's
  screenshot button uses the same one. Nothing changes in how a snip is
  taken. On a Mac the selection now opens, above the menu bar, now that the
  framework captures the screen there.

#### 2026-11-19 *0.1.10*
- **The picture zooms and moves.** The mouse wheel zooms the snip shown in
  the window about the cursor, up to forty times; once it is larger than the
  pane, dragging moves it, as far as its edges and no further, and the cursor
  shows four arrows only while there is somewhere to move it to. A
  double-click shows it whole again. A snip smaller than the pane still
  starts at its own size, as before, and its tooltip says how.
- **Zoomed in, the pixels are sharp.** From 200 % on, each pixel of the snip
  is drawn as a hard-edged square instead of being blurred into its
  neighbours, so text and edges can be read pixel by pixel. Below 200 % the
  picture stays smooth.

#### 2026-11-14 *0.1.9*
- **UltraSnip follows the light or dark look.** The bar, the ground under the
  snip, the rules and the status line were fixed light colours; they are now
  the theme's, so a dark desktop gives a dark bar, and a change of look while
  UltraSnip runs is taken at once. An error in the status line uses the
  theme's warning red.
- **The settings window is dark too.** Its buttons were white with a dark
  icon in either look; they now use the theme's colours, and the window is
  built again in the new look, on the page it showed, when the look changes
  while it is open.

#### 2026-11-12 *0.1.8*
- **A new app icon.** UltraSnip's icon is now a dark camera with a blue lens
  inside a red dashed selection frame, on an off-white tile, in place of the
  white frame and lens on indigo. `media/appicon/UltraSnip.png` (the window,
  the taskbar, the Windows `.exe`, the macOS bundle and the 256x256 theme
  icon on Linux) is 256x256 like every other app icon, and
  `media/appicon/UltraSnip.svg` (the scalable theme icon, which Linux desktops
  prefer) is redrawn to match, so no desktop shows the old one.

#### 2026-11-11 *0.1.7*
- **`--background`: UltraSnip waits for the session.** Started so (as
  UltraDesktop does with the desktop), it shows no window and holds the
  Print Screen key, so the key snips while no UltraSnip window is open, and
  the desktop's screenshot button and Super+Shift+S reach a copy that is
  running already. Its window, once a snip has shown it, hides when closed
  instead of ending UltraSnip. A second `--background` start reaches the
  running copy and changes nothing.

#### 2026-11-11 *0.1.6*
- **Print Screen starts a snip.** While UltraSnip runs, the Print Screen key
  starts a snip with the shape, kind and delay chosen on the bar, as Start
  does - taken from the system (`UltraCanvasGlobalShortcut::StartExclusive`),
  so on Windows it no longer opens the Snipping Tool as well. Alt+Print
  Screen and Win+Print Screen stay the system's. A press while a snip is
  under way (the screen dimmed for a choice, the delay, a recording) is
  ignored. *Settings > Behaviour > After a snip* has it, on by default.

#### 2026-11-11 *0.1.5*
- **The Start button is as wide as its word.** It was 72 pixels in every
  language, growing only when a translation needed more ("Démarrer"), so a
  short word ("開始") sat in empty room. It now takes the measured width of
  its icon and its text in the language shown, in its own font, with the
  button's padding.

#### 2026-11-10 *0.1.4*
- **Window mode shows the window it will take, in its own colours.** The
  desktop is darkened further than in Rectangle mode, and the window under
  the pointer is no longer tinted blue: it shows exactly as it will be
  captured, framed, with its title and size beside it. It is lit as soon as
  the selection opens or Window is chosen on the bar, from where the
  pointer rests, rather than at the first movement of the mouse.

#### 2026-11-07 *0.1.3*
- **UltraSnip opens over the screen already dimmed, its bar at the top
  centre.** Started without a shape (from the menu, or a second start), it
  takes the screen first and lays the dimmed picture over it, then puts its
  bar centred across the top of the primary screen: the shape chosen on the
  bar can be dragged out, or a window clicked, at once - no Start needed.
  Changing the shape on the bar changes the selection on the spot. Escape or
  a right click puts the dim away and leaves the bar; Start (with its delay)
  and Settings put it away first and go on as before. The hint line moves
  down below the bar.
- **The delay is a segmented choice like the shape and the kind**: 0, 3, 5
  and 10 seconds, every segment as wide as the widest caption in the
  language shown, each with its own tooltip. It replaces the dropdown.
- **Each segment of the bar says its own name.** The shape, kind and delay
  tooltips all showed the first segment's text (the tooltip was read once,
  when the pointer came into the control); they now follow the segment under
  the pointer - see the framework's `SetSegmentTooltip`.

#### 2026-11-04 *0.1.2*
- **The delay list is exactly as wide as its longest item.** Its width was
  estimated from the number of characters, which counts Thai and
  Devanagari vowel and tone marks as characters of their own, so the list
  ran wide in Thai and Hindi. It is now measured in the list's own font by
  the window (which has its render context before the bar is built), plus
  the room the list's padding and arrow take; the estimate is kept only for
  a window without a render context.

#### 2026-11-04 *0.1.1*
- **One bar at the top, in the settings window's type size.** The window
  had two bars in large type: New and the choices above the picture, Save
  as, Copy, Open folder, Edit in UltraPaint, Settings and the status line
  under it. Everything is now in one bar at the top, at 10 points: *Start*
  (was *New*), the shape (Rectangle, Window, Full screen) and the kind
  (Picture, Video) as icon segments that name themselves in their
  tooltips, the delay, then Save as, Copy, Open folder and Edit in
  UltraPaint as icon buttons, the line saying what was done, and Settings
  (the cog) at the right end. Until there is a snip the window is the bar
  alone; a picture or a recording opens it out below the bar, at the height
  it last had. New icons for the shapes and for video:
  `media/icons/snip-rectangle.svg`, `snip-window.svg`, `snip-screen.svg`,
  `snip-video.svg`.
- **UltraSnip speaks the chosen language.** Every text it shows goes
  through `Tr` / `TrF` (UltraLocalisation): the bar's buttons, tooltips and
  delay list, the status line (its pieces - the size, "saved as", "copied"
  - as whole phrases with `{0}` for the name), the Save as dialogs' titles
  and filters, the error messages of the capture, the recorder and the
  selection overlay, the recording bar, and the whole settings window. Its
  English set is `media/locale/en/UltraSnip.json` (119 entries of its own,
  10 from the *Image* and *Video* base sets and the standard set); the
  language drafts do not carry it yet. *Translate UltraSnip...* on the
  settings window's start page opens the localisation editor on its own set.
  The command line's help stays English.
- **UltraSnip in thirty languages.** Machine drafts of its set
  (`media/locale/<lang>/UltraSnip.json`, marked `machine draft
  2026-11-04, reviewed by -`) for every language the standard set has:
  Arabic, Catalan, Chinese (Simplified and Traditional), Czech, Danish,
  Dutch, Finnish, French, German, Greek, Hebrew, Hindi, Hungarian,
  Indonesian, Italian, Japanese, Korean, Norwegian Bokmål, Polish,
  Portuguese (and Brazilian Portuguese, holding only what Brazil words
  differently), Romanian, Russian, Spanish, Swedish, Thai, Turkish,
  Ukrainian and Vietnamese. The words the standard and base sets already
  have (Settings, Save as, Clipboard, ...) are taken from them. The
  settings page *Saving* is `TrC("settings page", "Saving")`: the standard
  set's "Saving" is the progress word ("Wird gespeichert"), not a page's
  name. The delay list is as wide as its longest item in the language
  shown, and the status line says *saved* rather than *saved as <file>*
  (the whole path is its tooltip), so it fits the bar in every language.
- **The picture type's Settings dialog matches the settings window.**
  *Pictures > File type > Settings* opened the type's settings (JPEG
  quality, Progressive ...) in larger type than the window it came from,
  wider than its controls, with a cramped Defaults button. It now opens in
  the settings window's own 10-point type, sized to its content.

#### 2026-11-01 *0.1.0*
- **UltraSnip, the screenshot and screen-recording tool of ULTRA OS.** New
  takes a *Rectangle* you drag out over the frozen screen, a *Window* you
  click (the one under the pointer is outlined as you move), or the *Full
  screen*, after *No delay* or 3, 5 or 10 seconds; the window hides itself
  meanwhile, so it is never in the picture. A *Picture* goes to the
  clipboard and to `Pictures/Screenshots/Screenshot <date> <time>.png` as it
  is taken (both can be switched off), and shows in the window with *Save
  as* (every picture type this build writes, through the framework's Save
  dialog and its type settings), *Copy*, *Open folder* and *Edit in
  UltraPaint*. A *Video* records the chosen area to
  `Videos/Screen Recordings/Screen recording <date> <time>.mp4` at 10, 15,
  20 or 30 frames a second through VideoFX's frame recorder, with a small
  bar beside the area - the elapsed time, *Pause* / *Resume* (the pause is
  left out of the recording) and *Stop* - placed outside the area where
  there is room; the recording then plays in the window, with *Save as* and
  *Open folder*. No sound yet, and the pointer is not in the recording.
  `UltraSnip --rectangle | --window | --screen [--video] [--delay N]` takes
  that snip at once; a second start hands its request to the running copy,
  which is how UltraDesktop's screenshot button and `Super+Shift+S` reach
  it. The shape, kind, delay, options and the Save-as folder are kept
  between starts.
- **Settings, laid out like UltraFiler's.** The *Settings* button opens a
  window with the sections on the left and the page on the right: *Pictures
  > File type* - the type a picture is written as, PNG, JPEG XL, AVIF, HEIC,
  WebP or JPEG first (each greyed when this build cannot write it) and every
  other type this build writes under *Another type*, with the type's own
  quality settings (the framework's, shared with the other applications);
  *Pictures > Saving* - the automatic save, the clipboard copy and the
  folder; *Videos > Recording* - MP4 / Matroska / WebM, the frame rate from
  5 to 60 and the folder; *Behaviour > After a snip* - whether the window
  appears after a snip taken from the desktop, or the picture is saved and
  copied with nothing shown. Every change applies at once; each page has
  *Restore defaults*.
