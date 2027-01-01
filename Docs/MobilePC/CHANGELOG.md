#### 2026-12-31 *0.1.9*
- **The emulator test presses a window's title-bar buttons.** With the
  desktop on the phone's own screen a finger taps maximize (twice: there and
  back), minimize, and close on the window that then has the focus; each must
  do what it says. The framework's desktop mode logs what a window became and
  where the buttons are - see the framework's changelog.
- **Windows can be closed on the phone's own screen.** With the desktop on
  the phone, a window's title-bar buttons were squeezed to a few points under
  a long title, and windows opened on the TV lay half past the phone's right
  edge when the display was unplugged. Both are fixed in the framework: the
  buttons keep their size, and every window is brought onto the screen - one
  too big for it (UltraPaint, ArtCreator) with its title bar's buttons on it.
- **A dialog can be closed by its close button, and moved.** A modal dialog
  (a question, a message) blocked presses on its own title bar. Fixed in the
  framework.

#### 2026-12-28 *0.1.8*
- **MobilePC for Android can be downloaded from the GitHub releases**, without
  signing in, and a newer version installs over the old one and keeps its
  data. A test build installed before has to be uninstalled once.
- **The control pad and the desktop's apps follow the phone's dark mode and text
  size**, also when they are switched while MobilePC runs.

#### 2026-12-16 *0.1.7*
- **The emulator test checks UltraViewer and Texter too.** UltraViewer shows a
  PNG and Texter opens a JSON file from the media MobilePC carries, and the
  test fails unless UltraViewer reports the picture on show at its size
  (256 x 256) and Texter its lines - so every application MobilePC carries
  now has to show it did its job on every run. MobilePC logs the same for
  anything handed to them with `--open`.

#### 2026-12-06 *0.1.6*
- **A window's close, minimize and maximize buttons work.** A press on one of
  them was taken for a press on the title: the window began to move and the
  button did nothing. The fault was in the framework's title bar
  (`UltraCanvasEmbeddedWindowFrame`), fixed there - see the framework's
  changelog.

#### 2026-12-05 *0.1.5*
- **A system monitor and air quality on the widget board**, from UltraDesktop:
  processor, memory and disk rings with the processor's load as a graph, and
  the air quality index, fine dust, ozone, UV and pollen at the weather's
  place.

#### 2026-12-04 *0.1.4*
- **The weather on the bar and the widget board**, from UltraDesktop: the
  weather beside the clock with its seven-day panel, and a board of weather,
  news, stock and clock cards. MobilePC now links UltraNet for them when the
  build has it.

#### 2026-12-01 *0.1.3*
- **Each application the emulator test starts has to show it did its job.**
  UltraPaint opens a JPEG, UltraFiler a folder and ArtCreator an SVG, all
  from the media MobilePC carries, and the test fails unless each says what
  it made of it: the picture's size (1000 x 563), the folder's entries, the
  drawing's shapes. Starting was all it checked for UltraPaint and UltraFiler
  before. MobilePC logs the same for anything handed to them with `--open`.

#### 2026-11-28 *0.1.2*
- **`--open <id> <file>`: start an application with a file.** Like
  `--launch`, with a file for the application to open; a relative path is
  taken from the app's own folder, where the media MobilePC carries are
  unpacked. ArtCreator says in the log whether it read the file and how many
  objects the drawing has, and the emulator test now opens an SVG in
  ArtCreator on the second display and fails unless it was read - so
  drawings opening on Android is checked on every run, not assumed.

#### 2026-11-25 *0.1.1*
- **Edit a picture in UltraPaint, a drawing in ArtCreator, from UltraFiler.**
  Right-click a picture in UltraFiler on the TV and choose *Edit in
  UltraPaint*, or a drawing and choose *Edit in ArtCreator*: the editor opens
  it in a window beside it.
- **ArtCreator opens and saves drawings.** SVG, Illustrator, DXF and DWG,
  EMF and WMF, and OpenDocument drawings - before, ArtCreator in MobilePC
  could draw but said on Open and Save that it had no file formats.
- **UltraFiler on the TV.** The file manager is now one of MobilePC's
  applications: the taskbar's UltraFiler button, the RAM disc button and the
  Apps window start it, in a window on the desktop like the others. It opens
  the phone's storage - Download, Pictures, DCIM, Documents - and the first
  time it starts it asks whether it may show all of the phone's files; the
  switch itself is Android's, on the phone's screen. Starting it again while
  it is open opens the folder in a new tab of that window, as on a computer.
  Remote drives and RAM discs are not in this version.
- **Applications start each other.** A double-click on a picture, a video or
  a song in UltraFiler opens it in UltraViewer, and the desktop's buttons that
  start a program by name start the application inside MobilePC instead of
  looking for a program that is not there.

#### 2026-11-24 *0.1.0*
- **MobilePC: UltraDesktop on a TV or monitor, run by an Android phone.** The
  first version. Connected to an external display - a USB-C cable or dock, or
  a wireless display the phone offers for a second screen - the desktop is
  drawn there in full size: UltraDesktop with its taskbar, its Apps window and
  the applications it starts, each in a window that can be moved, resized,
  minimised and maximised. The phone becomes the control pad: a touchpad (one
  finger moves the pointer, a tap clicks, two fingers scroll, a tap with two
  fingers is the right button), left and right buttons, and a keyboard button
  that brings up the phone's keyboard to type into the window in front. A
  Bluetooth or USB mouse and keyboard work too. With no display connected the
  desktop is on the phone's own screen.
- **The applications it carries:** UltraTexter, UltraViewer, UltraPaint and
  ArtCreator, started from UltraDesktop's Apps window, all in the one program.
  UltraFiler follows.
