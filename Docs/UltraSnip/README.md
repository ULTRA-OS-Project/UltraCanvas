# UltraSnip

The screenshot and screen-recording tool of ULTRA OS: a picture or a video
of an area you drag out, of a window you click, or of the whole screen -
what the Snipping Tool is on Windows. A picture goes to the clipboard and to
your Pictures folder as it is taken; a video goes to your Videos folder
while it is recorded.

Source: [`Apps/UltraSnip/`](../../Apps/UltraSnip/). Changelog:
[`CHANGELOG.md`](CHANGELOG.md). The screen comes through
[UltraCanvasDesktopShell](../UltraCanvas/UltraCanvasDesktopShell.md)
(`CaptureScreenImage`, `CaptureScreenArea`), the video through
[VideoFX](../Modules/VideoFX/README.md)'s `VideoFXFrameRecorder`.

## Taking a snip

**From the desktop.** Click the screenshot button on UltraDesktop's right
bar, or press `Super+Shift+S` in any window: the screen freezes and you drag
out the area. The button's right-click menu has the other shapes and the
recordings.

**With the Print Screen key.** While UltraSnip runs, Print Screen brings its
bar up at the top centre of the screen, over the screen frozen and dimmed -
what starting UltraSnip gives you (see *From the window*): drag out the area
at once, or click a window, with the shape last chosen; or choose another
shape, a video or a delay on the bar first. Escape or a right click puts
everything back as it was - the bar goes again where UltraSnip's window was
hidden, and a snip that was on show is on show again. The selection lies
over every window, the one you were working in too, and Escape and Enter
reach it whichever window had the keyboard. With a delay chosen on the bar
the delay passes before the screen is frozen, so a menu can be opened
first. With *Full screen* as the shape the bar comes up as well: *Start* takes
the whole screen (with more than one monitor it asks which - see *More than
one monitor*), Enter over the dimmed screen takes all of it, and a drag still
takes an area. The key is taken from the system for it: on
Windows it no longer opens the Snipping Tool then (a low-level keyboard hook
swallows it), and Alt+Print Screen and Win+Print Screen stay the system's.
*Settings > Behaviour > After a snip* switches it off. When UltraSnip is not
running, Print Screen is the system's again. Where another program already
holds the key - on many Linux desktops the window manager's or the desktop's
own screenshot shortcut - UltraSnip cannot take it, and that page says so in
red under the box: remove Print from that program's keyboard shortcuts, then
click *Try again* there.

With more than one monitor the selection keeps to one at a time: the hint
line lies under the bar, on the bar's monitor; the magnification glass in a
corner of the monitor the pointer is on; and a dragged area stops at the
edges of the monitor it began on, its size label on that monitor too.

**In the background.** UltraDesktop starts `UltraSnip --background` with
the desktop (ticked by default in its *Start with the desktop* menu): no
window, the Print Screen key held, and the screenshot button and
Super+Shift+S answered at once by the copy that runs. Its window, once a
snip has shown it, hides when closed instead of ending UltraSnip. A second
`--background` start reaches the running copy and changes nothing. Starting
UltraSnip from the applications while it runs in the background brings its
bar up at once, over the dimmed screen; should the running copy not answer
(a build without the UltraMessage bus), the new start opens a window of its
own instead of saying that UltraSnip is already running.

**From the window.** Start UltraSnip from the applications: its bar opens
at the top centre of the screen the mouse pointer is on, over the screen
already dimmed. On Wayland, which does not say where the pointer is, that is
the primary screen. On a Mac one display is dimmed and chosen from - the one
the mouse pointer is on, a second display as well as the main one - and the
bar opens on it; to snip another display, move the pointer there first.
Until there is a snip its window is just its bar. Choose the shape and the kind (icons;
each names itself in its tooltip) and the delay, and click *Start*
(Ctrl+N):

| Shape | What happens |
|---|---|
| *Rectangle* | The screen freezes, dimmed; drag out the area. Its size in pixels is shown beside it. Enter takes the whole screen, Escape or a right click cancels. |
| *Window* | The window under the pointer is outlined with its title; click it. A drag takes an area instead. Enter takes the outlined window. |
| *Full screen* | Everything, at once - with one monitor. With two or more, see *More than one monitor* below. |

A *delay* of 3, 5 or 10 seconds lets you open a menu or a tooltip first.
UltraSnip's own window hides itself while the snip is taken, so it is never
in the picture, and comes back with the result.

**From a prompt.** `UltraSnip --rectangle`, `--window` or `--screen` takes
that snip at once; add `--video` for a recording and `--delay 3` (5, 10) for
a wait. When UltraSnip is already running the request goes to it.

## More than one monitor

With two or more monitors connected, *Full screen* asks which (from *Start*,
`UltraSnip --screen` or the desktop's *Snip the whole screen*; the Print
Screen key brings the bar up first, and its *Start* asks): the screen
freezes, dimmed, and a small window at the centre of the monitor the
pointer is on shows one panel a monitor - drawn as what it is, a monitor on
its stand or a laptop, with its part of the frozen screen in it, its number
and its name under it (*2 - DELL U2720Q*), its size and resolution in the
tooltip - and *All*, the monitors where they stand beside each other. Each monitor's number
is also drawn large in its middle on the dimmed screen, as display
settings show them, so the panels and the screens match:

| | |
|---|---|
| A panel, or its number key (1, 2, 3 ...; the number pad too) | that monitor alone |
| *All*, A or Enter | every monitor, as one picture |
| A drag on the dimmed screen | that area instead |
| Escape, a right click, or closing the window | nothing is taken |

The monitors are numbered left to right; on Windows they carry the numbers
its display settings show. A mirrored monitor counts once. A video asks in
the same way, and records the monitor chosen. On a Mac, where the capture
is the display the pointer is on, there is nothing to choose.

## The magnification glass

While you choose an area, a small square in a corner of the dimmed screen
shows the pixels around the pointer four times enlarged, with a crosshair on
the pointer's own pixel - the glass UltraPaint shows for its rectangle
selection. It lies in the very corner: beside the bar, or below it where the
bar reaches that far. Put the pointer where the area is to begin by looking at the
glass, press, and drag: the rectangle is drawn in the glass too, so you see
exactly which pixels the snip takes at the corner you are placing. When the
pointer comes near the glass it moves to another corner; a drag passes
beneath it. It shows for *Rectangle*, and while you drag an area with
*Window* as the shape.

*Settings > Display > Mouse pointer magnification glass* sets how much it
enlarges (2x to 6x), how large it is, and whether it shows at all.

## Pictures

A picture is put on the clipboard and written to
`Pictures/Screenshots/Screenshot <date> <time>.<type>` the moment it is
taken, in the type chosen in the settings (PNG unless changed); either can
be switched off there. The window opens out below its bar to show it, and
the bar gains four icon buttons after the delay, with a line saying what
was done (the whole path in its tooltip):

| Button | Key | |
|---|---|---|
| Save as | Ctrl+S | under another name, in another folder, or as another picture type - every type this build writes, through the framework's Save dialog; the type's *Settings* there give the quality, and a size other than the picture's own |
| Copy | Ctrl+C | onto the clipboard, again |
| Open folder | | the saved file's folder in the file manager |
| Edit in UltraPaint | | the saved picture in UltraPaint (saved first when it was not) |

The picture is shown whole, and never larger than it was taken. The mouse
wheel zooms it about the cursor; once it is larger than the window, drag it
to move it - as far as its edges, no further. A double-click shows it whole
again. From 200 % on, each pixel is drawn as a sharp square, so a
snip can be read pixel by pixel.

## Videos

With *Video* chosen, the area you pick is recorded instead:
`Videos/Screen Recordings/Screen recording <date> <time>.mp4` (H.264; or
Matroska, or WebM with VP9, as the settings say), at the frame rate set
there (5 to 60 a second; more is smoother and larger). A small bar
appears beside the area - above it, else below, else at the top of the
screen - with the elapsed time, a button each for the computer's sound and the
microphone, *Pause* / *Resume* and *Stop*. The pause is left out of the
recording. After *Stop* the recording plays in the window,
with *Save as* (a copy under another name) and *Open folder*. The file is
written as it goes, so a recording cut short by a crash or a power cut still
plays up to its last seconds.

*Settings > Videos > Recording* says what is in the recording besides the
picture, each with a tick of its own:

- **Computer's sound** - what the loudspeaker plays, every program together.
  On at first. Windows (WASAPI loopback) and Linux (PulseAudio, or PipeWire
  through its PulseAudio service). macOS has no such source, so the tick is
  grey there, as it is on a computer without a sound server.
- **Microphone** - the system's default one. Off at first, because a recording
  that listens without being asked to would be a surprise. With it on, a
  recording does not start while no microphone is connected or the microphone
  is switched off (UltraDesktop's microphone icon), and the message says which
  it is and where to switch it off: an explanation recorded without its voice
  would be noticed only afterwards.
- **Mouse pointer** - drawn where it is, in the shape it has. On at first.
  Windows, macOS, X11 with the XFixes extension, and Wayland compositors with
  `wlr-screencopy` (labwc, Sway, Hyprland - ULTRA OS's own session is labwc).
  GNOME and KDE on Wayland do not offer it, so the tick is grey there.

The **loudspeaker and the microphone button on the recording bar** are the same
two choices, for the recording that is running: a click switches the sound on
or off from that moment, and the symbol is struck out while it is off. The
choice is kept for the next recording, so the settings need not be opened for
it. Off closes the device, so the system no longer shows UltraSnip as listening.
A microphone that is not connected or is switched off cannot be switched on;
a hint at the button says which it is, and the recording goes on. The
loudspeaker button is missing where the system does not let the computer's
sound be recorded, and both are where no sound can be recorded.

Both sounds are mixed into one track (48 kHz stereo; AAC in MP4 and Matroska,
Opus in WebM), and a pause is left out of the sound as it is of the picture.
When the computer's sound cannot be opened the recording is made without it,
and when the microphone goes away in the middle the picture goes on; the status
line says so after *Stop*. A file says at its beginning whether it has a sound
track, and either sound may be switched on later, so with both off the track is
there and silent.

Not yet: a recording on a build whose VideoFX has no FFmpeg - *Start* says so
then, and pictures still work.

## Settings

The *Settings* button at the right end of the bar (the cog) opens a window laid out like
UltraFiler's: the sections on the left, the page on the right, the page's
*Restore defaults* and *Close* at the foot. Every change applies at once and
is saved.

| Page | What it sets |
|---|---|
| Pictures > File type | The type a picture is written as. The useful ones come first - PNG, JPEG XL, AVIF, HEIC, WebP, JPEG - each greyed when this build cannot write it, and *Another type* lists every other picture type this build writes. *Settings for .type* opens the type's own quality and compression settings, the same ones the framework's Save dialog keeps for every application. The clipboard always gets a PNG. A type the build cannot write falls back to PNG and says so. |
| Pictures > Saving | Whether every picture is written as it is taken, whether it goes to the clipboard, and the folder it is written to (*Choose folder*, or back to Pictures/Screenshots). |
| Videos > Recording | The recording's container - MP4 with H.264, Matroska with H.264, WebM with VP9, each greyed when the build's FFmpeg lacks the encoder - the frame rate (5 to 60 a second), what is in the recording besides the picture (*Computer's sound*, *Microphone*, *Mouse pointer*; see *Videos*) and the folder. |
| Display > Mouse pointer magnification glass | The glass that shows the pixels around the pointer enlarged while you choose an area (see *The magnification glass*): whether it shows, how much it enlarges - 2x, 3x, 4x, 5x or 6x; 4x unless you change it - and how large it is (100 to 400 pixels, 180 at first). |
| Behaviour > After a snip | Whether the UltraSnip window appears with the result after a snip started from the desktop's button, the shortcut or the command line, or stays out of the way: the picture is saved and copied and nothing appears (a recording still shows its bar). A snip taken from the window always returns to it. |

## Languages

UltraSnip shows its texts in the language UltraCanvas runs in, from its own
set (`media/locale/<lang>/UltraSnip.json`, machine drafts in thirty languages) over the *Image* and
*Video* base sets and the standard set. *Translate UltraSnip...* on the
settings window's start page opens the localisation editor on that set; a
change is kept in the settings folder and shows at the next start.

## Where things are kept

| What | Linux | Windows |
|---|---|---|
| Pictures | `~/Pictures/Screenshots/` | `Pictures\Screenshots\` in your user folder |
| Recordings | `~/Videos/Screen Recordings/` | `Videos\Screen Recordings\` in your user folder |
| Settings (shape, kind, delay, the types, folders and options, the Save-as folder) | `~/.config/UltraCanvas/UltraSnip/settings.json` | `%APPDATA%\UltraCanvas\UltraSnip\settings.json` |

## How it is built

| Path | What is in it |
|---|---|
| `ui/UltraSnipTypes.h` | The request: shape, kind, delay, as JSON between starts |
| `ui/UltraSnipCapture.*` | No UI: the monitors a whole-screen capture shows and their pictures made small (`ScreensInShot`, `ShrinkToFit`), where the recording bar goes, files written and copied; the rectangle from a drag, the crop of a capture into RGBA and the topmost window under a point are the framework's `ScreenArea` (`UltraCanvasScreenAreaPicker.h`), named here as before |
| `ui/UltraSnipSettings.*` | The settings file, through `UltraCanvasAppSettings`: the picture and video types and folders, the frame rate, the sound and the pointer of a recording, the after-snip behaviour, the magnification glass; the paths of a new snip |
| `ui/UltraSnipSettingsDialog.*` | The settings window: `UltraCanvasTreeView` of pages on the left, a page of `UltraCanvasRadio` / `UltraCanvasCheckbox` / `UltraCanvasSlider` / `UltraCanvasDropdown` controls on the right, the notes block at the foot - UltraFiler's settings window's skeleton |
| *(framework)* `UltraCanvasScreenAreaPicker` | The selection: a borderless window the size of the screen showing the frozen capture (`UltraCanvasImageElement`) under the marquee element (the dimming, the rectangle and its size, the crosshair, the outlined window, the hint). It was `ui/UltraSnipOverlay.*`; it moved to the framework so ChatCube's screenshot button uses the same one - `Docs/UltraCanvas/UltraCanvasScreenAreaPicker.md` |
| `ui/UltraSnipRecorder.*` | The recording thread: `CaptureScreenArea` at the frame rate, with the pointer where asked, into `VideoFXFrameRecorder`; the clock that leaves pauses out |
| `ui/UltraSnipSound.*` | The recording's sound: `SoundMixer` lays what each source delivers on the recording's clock, fills in silence where nothing plays and mixes them (no device in it, so `Tests/UltraSnipSoundTest.cpp` runs it); `UltraSnipSound` opens the computer's sound and the microphone through `UltraCanvasAudioRecorder` in live mode |
| `ui/UltraSnipScreenChooser.*` | Which monitor a whole-screen snip takes: a window kept above the dimmed screen with an `UltraCanvasButton` a monitor (its part of the capture as the icon, its number as the text) and *All*; the monitors and their pictures come from `ScreensInShot` and `ShrinkToFit` in `ui/UltraSnipCapture.*` |
| `ui/UltraSnipRecordingBar.*` | The floating bar: a notification-type window (above everything, never taking the keyboard) with the time, the two sound buttons, Pause / Resume and Stop |
| `ui/UltraSnipWindow.*` | The window: the bar (`UltraCanvasButton`, two `UltraCanvasSegmentedControl`s, an `UltraCanvasDropdown`), the result (`UltraCanvasImageElement` / `UltraCanvasMediaViewer`), the actions and the Settings button, and the capture step by step |
| `main.cpp` | The command line and the single instance |
