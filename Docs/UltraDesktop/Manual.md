# UltraDesktop — user manual

How to use UltraDesktop day to day, make it your Windows desktop beside
Explorer or instead of it, get the Windows desktop back, and what to do when
something goes wrong.

Day to day means starting programs, switching between windows and virtual
desktops, the clipboard history, screenshots, notes, the Sticker board and
the info panel.

This manual describes UltraDesktop 0.4. Companion documents:
[`README.md`](README.md) (the reference: every button, the settings file, how
it works), [`CHANGELOG.md`](CHANGELOG.md), and the developer notes in
[`Apps/UltraDesktop/README.md`](../../Apps/UltraDesktop/README.md).

## 1. What UltraDesktop is

UltraDesktop is a desktop: one window the size of the screen that lies under
every other window. It holds the wallpaper, a **taskbar** with your open
windows, and a **right bar** with your virtual desktops, the tools (notes,
Sticker board, clipboard history, screenshot) and the **info panel**, which
shows what your devices and connections are doing.

| Where | What you get |
|---|---|
| ULTRA OS | The desktop of the session: it starts when you sign in. |
| Linux and the BSDs (X11) | Everything. Run `UltraDesktop` from a terminal or your session's autostart; it needs a window manager, which keeps the window list and the virtual desktops. |
| Windows 10 and 11 | Everything, plus the choice to use it as your Windows desktop — beside Explorer, or on Windows 11 instead of it (section 6). |
| macOS | The Applications window, the notes, the Sticker board and the settings. The taskbar's list of open windows stays empty, and the Task Manager says so. |

## 2. Getting started

### 2.1 On Windows: install

1. Download the installer, `UltraCanvas-Setup-Windows-<version>-<arch>.exe`,
   from the [release page](https://github.com/ULTRA-OS-Project/UltraCanvas/releases)
   (under **Assets**) and run it: the one ending in `x86_64` for an Intel or AMD processor, in `arm64` for an ARM
   one (Snapdragon). With the wrong one it says so and installs nothing. It
   installs for your account only, into
   `%LOCALAPPDATA%\Programs\UltraCanvas`, and needs no administrator rights.
2. On the page **Desktop Layout**, choose how UltraDesktop is arranged when it
   starts: **Taskbar and toolbar**, **Top strip and dock** or **One panel with
   labels** (section 3). Where UltraDesktop has been used before, **Keep the
   layout I have** is chosen. You can change it at any time in UOS-Settings.
3. On the last page, **Use UltraDesktop as my Windows desktop** is not ticked.
   Tick it if you want UltraDesktop at every sign-in, beside Explorer
   (section 6.2). You can change your mind at any time in UOS-Settings.
4. The installer adds Start-menu entries for the applications. UltraDesktop is
   among them.

### 2.2 Trying it without changing anything

Start **UltraDesktop** from the Start menu. It covers your main screen under
all your windows. Explorer keeps running: its taskbar stays along the bottom,
over the foot of UltraDesktop's right bar, and nothing changes at the next
sign-in.

To end the trial, right-click the **ULTRA OS settings** button (the top
button of the taskbar) and choose **Close UltraDesktop**.

### 2.3 On Linux

Start `UltraDesktop` from a terminal, or add it to your session's autostart.
On ULTRA OS the session starts it for you. To try the taskbar along another
edge for one run, start it with `UltraDesktop --edge top`, `--edge bottom` or
`--edge right`.

## 3. The screen at a glance

```
┌────┬──────────────────────────────────────────────────────────────┬────┐
│ ⚙  │                                                              │ 🕒 │  clock and date
│ ⋮⋮ │                                                              │30Oct│
│╲   │                                                              │ 1  │  virtual desktops
│ ╲  │                                                              │ 2  │
│ ▣  │                                                              │ 3  │
│ ▣  │                     wallpaper                                │ 📌 │  Sticker board
│ ▣  │              (your windows float above it)                   │ 🗒 │  notes
│ ▣  │                                                              │ 📋 │  clipboard history
│  ╲ │                                                              │ 📷 │  screenshot
│   ╲│                                                              │╱   │
│ ▤  │                                                              │ ✉14│  info panel
│ 📁 │                                                              │ 📶 │
│ 🎨 │                                                              │ 🔊 │
└────┴──────────────────────────────────────────────────────────────┴────┘
 taskbar                                                               right bar
```

**The taskbar** (left by default; any other edge in the settings) has three
groups:

1. **ULTRA OS settings** (⚙) opens UOS-Settings on its *Desktop* section, and
   **Applications** (⋮⋮) opens the list of installed programs.
2. **Your open windows** on the current desktop, one button each.
   The program you used last is on top - on the right when the taskbar
   lies along the top or bottom (section 4.2). UltraFiler's windows are not
   here: they are on its pinned button.
3. **Pinned**: the **RAM disc** (on Linux, `/dev/shm`; on Windows only if you
   set a folder), **UltraFiler**, and the programs you pin yourself (section
   4.1). The UltraFiler button stands for its open windows: a click starts
   UltraFiler when none is open, brings its window up (or minimises it) when
   one is, and lists them when there are several. It is highlighted while an
   UltraFiler window has the focus and shows how many are open when there
   are several. Right-click it for **New window**, the open windows,
   **Minimize all** and **Close**.

**The right bar** - the **toolbar** in the settings, which also move it to
another edge - has the clock at the top with the weather under it, then
the virtual desktops and the tools, and the info panel at the bottom. The
tools sort themselves: the ones you use most move to the top (section 5,
*Tool order*).

Maximised windows stop beside the bars instead of covering them. The taskbar
can also hide and leave them its place: right-click it and choose **Hide when
a window needs the space** or **Hide until the pointer is at the edge**
(section 5).

This is the **Taskbar and toolbar** layout, the one UltraDesktop starts
with. There are two more, with the same buttons in other places:

- **Top strip and dock**: the ULTRA OS settings, the desktops, the tools,
  the service icons and the clock on a strip along the top; **Applications**,
  the running applications and your pins on a dock at the foot of the
  screen, which grows and shrinks with what is running. Its icons are small
  and grow as the pointer comes to them, with the program's name over the
  one you point at. When a window comes down to the dock, the dock lies down
  on the screen's edge; it floats again when the window is gone. With many
  programs its icons get smaller, so that all of them fit. Right-click
  it and choose **Dock** for larger icons, icons that keep their size, no
  names, or a dock that hides (section 5).
- **One panel with labels**: everything in one panel on the left, with
  words - each running application as a row with its window's title, and
  Wi-Fi, Bluetooth, the loudspeaker and the battery as rows that say their
  state.

**With more than one screen**, each has its own layout, and its own choice of
whether the taskbar and the toolbar show there and on which edge. At first
only the main screen has bars. Choose them in the settings (section 5), or
right-click the other screen's wallpaper and pick a **Desktop layout**. Every
taskbar shows all your open windows, unless you choose that each shows only
those on its own screen (section 4.2); what you click opens on the screen you
clicked.

Choose one under **Layout** in the settings (section 5), or right-click the
wallpaper or a bar and open **Desktop layout**. The rest of this manual
describes the first layout; in the others the same buttons do the same
things.

Every button has a tooltip: rest the pointer on it to see what it is, or what
it is showing.

## 4. Everyday use

### 4.1 Starting a program

- Click **Applications** (⋮⋮) on the taskbar. Every installed program is a
  tile; type in **Find an application…** to narrow the list, then click the
  tile. The window closes once the program starts; if it cannot start, the
  window stays open and says why.
- The switch at the window's top left shows the programs three ways:
  - **Group boxes** (the default): *Pinned apps* (your taskbar's pins, when you have any)
    beside *Recently used apps*, the *ULTRA OS app suite* (UltraFiler,
    UltraOffice, UltraPaint, ArtCreator, UltraVideo, UltraClipboard,
    UltraToDo, UltraSnip, UltraStore and UltraAI - those that are installed),
    then the categories two side by side;
  - **Cards**: a card per category;
  - **Tree**: the categories as a tree beside a list of the chosen one's
    programs.
  The window remembers the choice; UOS-Settings > Apps > Apps window >
  **Layout** sets it too. **App icons** on the same page puts each
  icon on a light background plate; without it, the default, the icon
  stands alone.
- A tap of the **Super key** (the Win key) on its own opens the same window
  - on Linux, and on Windows when UltraDesktop runs instead of Explorer,
  where the Start menu would open. Super with another key or a click, such as
  Super+Space for the next keyboard layout, does not open it. Another
  combination, or none, can be chosen (section 5, **Desktop > Keyboard
  shortcuts**).
- **UltraFiler** and the **RAM disc** are one click away at the foot of the
  taskbar.
- **Pin a program** there too: right-click its window's taskbar button, or
  its tile in Applications, and choose **Pin to taskbar**. It joins the
  pinned group with its own icon. Right-click the pinned button for **Open**
  and **Unpin from taskbar**. Pins stay through restarts, and a pinned
  program that is uninstalled comes back to the bar when it is installed
  again.

On Windows the list holds the Start menu's programs, named as the Start menu
names them, and the Microsoft Store apps (Calculator, Photos, Settings …).
On Linux it holds every program with a desktop entry, which is the same list
any other desktop's application menu shows.

### 4.2 Switching between windows

The middle group of the taskbar has a button for each open window on the
current desktop, with the program's icon. The active window's button is
highlighted.

The buttons sort themselves: the program you used last moves to the top, or
to the right when the bar lies along the top or bottom. They stay where they
are while the pointer is on them. UOS-Settings > **Desktop** > **Taskbar**
puts the last one at the other end instead, or sets **App order** to
**Manual**: then the buttons stay where you drag them.

**With a taskbar on more than one screen**, every one shows all your open
programs. Set **Apps shown** on the same settings page to **Only apps on the
same screen**, and each shows only the programs with a window on its screen;
move a window to another screen and its button follows. Windows on a screen
without a taskbar are on the main screen's. In a Wayland session the choice
has no effect, as Wayland does not say which screen a window is on.

- **Click** a button to bring its window to the front; click the active
  window's button to minimise it.
- **Right-click** for **Activate**, **Minimize**, **Move to** (a desktop, or
  **Every desktop**), **Pin to taskbar** (section 4.1) and **Close window**.
- **Rest the pointer** on a button and pictures of that program's windows
  open beside it; click one to bring that window forward, or its **×** to
  close it. On Windows the pictures are live and a minimized window shows
  as it last looked. On Linux a minimized window shows the last picture
  taken of it, or its program's icon until it has been shown once.
- **Drag** a button to put it somewhere else in the row. A new window joins
  its program's other windows.
- When the row is full, scroll it with the mouse wheel.
- **Alt+Tab** shows every open window of the current desktop in the middle
  of the screen, each with a picture of it, its icon and its title, and the
  most recently used first. The tile after the window you are in is chosen.
  Press **Tab** again, with Alt still held, to move on (**Shift+Tab** and the
  arrow keys go back). Let go of **Alt** to bring the chosen window to the
  front. **Enter** or a click on a tile does the same. **Escape** or a click
  elsewhere closes the overview and changes nothing. This works on Linux,
  and on Windows when UltraDesktop runs instead of Explorer. Beside
  Explorer, Alt+Tab stays Windows' own. On Linux, if your window manager
  keeps Alt+Tab for itself, its switcher stays.

### 4.3 Virtual desktops

The numbered buttons under the clock on the right bar are your virtual desktops.
Click one to switch to it. The taskbar then shows that desktop's windows.
Desktop **1** is the wallpaper's: click it while you are on it and its
windows are minimised, so the wallpaper shows.

- To change how many there are, use UOS-Settings → Desktop → Toolbar →
  **Virtual desktops** (section 5). The bar always shows at least that many; where
  the window manager has more, it shows those too.
- To put a window on another desktop, right-click its taskbar button →
  **Move to**.
- A window that is already open on another desktop comes to the one you are
  on when you ask for it again: **Desktop settings...**, the clipboard,
  screenshot and UltraToDo buttons, the Sticker board, the Applications and
  Task Manager windows, and every ULTRA OS application you start a second
  time (Linux, X11). Other programs decide for themselves: some bring their
  window over, some switch to its desktop, some open a second window.
- On Windows, the buttons are Windows' own virtual desktops, which Explorer
  provides: they switch while Explorer runs (beside Explorer). A button for
  a desktop Windows does not have yet adds it in Task View when you click
  it; you remove desktops in Task View (Win+Tab), and **Move to** moves only
  UltraDesktop's own windows.

### 4.4 Clipboard history

UltraDesktop remembers what you copy, so you can paste something you copied
earlier. Copies that a password manager marks as secret are not kept. The
history is stored encrypted on your disk.

**To open it**, click the clipboard button (📋) on the right bar, or press
**Super+V** (Win+V) in any window. The panel shows a search field, your
pinned entries and the ten latest copies. Each entry has a thumbnail and
**Copy**, **Edit** and **Delete**. Typing searches the whole history.

Entries that suit the program you are pasting into come first, under
*For <program>*: the newest images for a paint program, files for a file
manager, code and text for an editor.

| Key | In the clipboard panel |
|---|---|
| Up / Down | choose an entry |
| Enter | copy it, ready to paste |
| Delete | delete it (Undo brings it back for a few seconds) |
| F2 | edit it in UltraClipboard |
| Escape | close the panel |

- The **Recording** switch in the panel pauses the history. While it is
  paused, the clipboard button is crossed out.
- **Open UltraClipboard** shows the whole history.
- **Right-click** the clipboard button for **Pause recording**, **Open
  UltraClipboard** and **Clear history**.
- When a program you copied from quits, UltraDesktop puts that copy back on
  the clipboard, so it can still be pasted.

On Windows, while Explorer runs, Win+V belongs to Windows' own clipboard
history. Use the clipboard button instead. When UltraDesktop runs instead of
Explorer, Win+V opens UltraDesktop's panel.

### 4.5 Screenshots and screen recordings

Click the screenshot button (📷), or press `Super+Shift+S` in any window:
UltraSnip freezes the screen and you drag out the area you want. The picture
goes to the clipboard and to `Pictures/Screenshots/Screenshot <date>
<time>.png` in your home folder, and UltraSnip's window shows it with *Save
as*, *Copy*, *Open folder* and *Edit in UltraPaint*. See the
[UltraSnip manual](../UltraSnip/README.md) for the window and whole-screen
shapes, the delay, and the video recording with its Pause and Stop bar.

Right-click the button for the other shapes - *Snip a window*, *Snip the
whole screen* - and for *Record an area*, *Record a window* and *Record the
whole screen* (a video to `Videos/Screen Recordings`). *Screenshot now, to
Pictures* saves the whole screen at once without opening anything: the
button shows a green dot for three seconds, and its tooltip names the file.
That is also what the click does on a desktop without UltraSnip beside it.

From a prompt, `UltraDesktop --screenshot` takes the whole screen the same
way, and `UltraDesktop --screenshot <file>` saves to the file you name.

### 4.6 Notes on the wallpaper

The notes button (🗒) shows and hides your sticky notes. The notes, the
Sticker board and the widget board show one at a time: opening one closes the
one that was open.

- **+** in the corner adds a note. Type straight into it.
- Drag a note by its top bar; **◐** gives it the next of six paper colours;
  **×** removes it.
- Notes stay where you left them, through restarts.

### 4.7 The Sticker board

The pinboard button (📌) opens the Sticker board: your files and notes sorted
into categories, on a board that fills the space between the bars. It starts
with **Docs**, **Work** and **Home**.

- **Add a file:** drag it from the file manager and drop it on a category. A
  file that is already on the board moves to the category you drop it on.
- **Paste something:** copy files, a picture or a text, then press Ctrl+V on
  the board. Small previews show what you are about to paste; click the
  category it belongs to. **Paste here** on a category's right-click menu
  puts it there at once.
- **Open a file:** double-click its card. It opens with its usual program.
- **Move a card:** drag it to another category.
- **Add a card yourself:** **+ Add card**. Type a title and a text, and drag
  files into the marked area, pick them with **Add file**, or paste them.
  Each file becomes a card of its own. A priority, a due date, a person and
  tags are optional.
- **Change a card:** double-click a note, or right-click a card and choose
  **Edit**.
- **Add a category:** **+ Add category**, then type its name. To rename a
  category later, double-click its title.
- **Change the look:** the picker in the board's bar offers **Sticky notes**,
  **Poster**, **Schematic** and **Dark**.
- **Open, copy or delete a file:** right-click its card. **Copy** puts the
  file on the clipboard, to paste in the file manager; **Delete** moves it to
  the trash after asking; **Remove from the board** only takes the card
  away. **Move to** sends it to another category, as dragging does.
- **Choose how cards look:** right-click anywhere on the board, then
  **Display**: **Text only**, **Thumbnail and text** (the picture with the
  name under it, the usual one) or **Thumbnail and text in a row**.
- **See a file larger:** stop the pointer on its card and a bigger preview
  opens beside it. Its size is **Display ▸ Mouse hover
  preview**: **Small**, **Medium** or **Large**. Both choices are also on
  the **Desktop** page of the settings.
- **Hide the board:** **✕** in its bar, or the pinboard button again.

The board, its look, how cards are shown and the preview size are kept.

### 4.8 The clock

The clock at the top of the right bar shows the time on a small analog face
and the date under it; rest the pointer on it for the whole date and time.

Click it for the clock panel: the time large, on a face and in figures,
today written out, and this month's calendar with today marked. You can page
through other months; nothing is chosen there. Escape, or a click anywhere
else, closes it.

**Right-click the clock** to set it up (**Clock settings...** in the clock
panel opens the same window). On the left you see the clock as it will be on
the bar, only larger; every change shows on the bar at once:

- **Design** - twelve clocks to choose from, each running: a classic dial, a
  station clock, a minimal one, Roman numerals, a pilot's watch, a Bauhaus
  dial, a sky with the sun by day and the moon by night, three rings, two
  flaps, a clock radio's red digits, an LCD watch, and plain figures.
- **Seconds** - on or off. The dial with the Roman numerals never shows them.
- **Hours** - as your region writes the time, or always 24 or 12 hours.
- **Name of the day** - off, short (*Mo*) or in full (*Monday*).
- **Date** - off, *28 Dec*, *28/12* or *28/12/2026*, as your region writes it.

**Restore defaults** brings back the classic dial with the date under it.

### 4.9 The loudspeaker

Click the loudspeaker icon on the info panel for the volume panel: the
output's name, a slider for its volume and a **Mute** switch. The icon's
tooltip names the volume ("Loudspeaker: 63%"), says when something is
playing, and the icon shows a red dot while muted. A change made elsewhere -
the keyboard's volume keys, another program - shows within two seconds.

The icon shows what you hear through:

| Icon | The sound goes to |
|---|---|
| loudspeaker | a loudspeaker or a monitor |
| headset | headphones, a headset or earphones, by cable or by Bluetooth |
| either one in blue | it is connected by Bluetooth |

It changes when the sound moves: plug a headset in, or connect your Bluetooth
earphones, and the icon turns into the headset as soon as the system plays
through it. The tooltip then says "Headphones: 63%", and over Bluetooth the
device's name with it.

On Linux this talks to PulseAudio or PipeWire; on Windows to the default
output. When no sound server answers, the panel says so and the slider is
greyed out. Whether it is a headset is what the device says about itself, and
where it says nothing, its name. Some laptops play through the headphone jack
under the loudspeaker's name on Windows; the icon then stays a loudspeaker.

### 4.10 The info panel

The icons at the foot of the right bar show your devices and connections:
Email, Internet/LAN, VPN, Bluetooth, Wi-Fi, USB, Keyboard,
Webcam, Microphone, Loudspeaker, Battery and Task Manager.

| Marker | Means | For example |
|---|---|---|
| red dot | a device is on, or a link is down | the webcam is in use, the microphone is recording, Bluetooth is on; no network link; Wi-Fi present but not joined |
| yellow dot | activity | the loudspeaker is playing, the VPN is up |
| struck-through symbol | switched off | the microphones or the cameras are switched off for every program |
| grey pill | a count or a value | unread mail, attached USB devices, the battery level (green while charging, red at 15 % and below), the keyboard layout |

The tooltips say it in words, such as "Wi-Fi: HomeNet" or
"Battery: 84%, charging".

A click opens the program for that icon:

| Icon | Opens |
|---|---|
| Email | UltraMail |
| Internet/LAN, VPN, Wi-Fi | UltraNetMonitor |
| USB, Keyboard | DeviceExplorer |
| Webcam, Microphone | a panel that says what is connected and in use, with a switch (below) |
| Loudspeaker | the volume panel (section 4.9) |
| Bluetooth, Battery, Task Manager | the Task Manager |

**Switching the microphone or the camera off.** Click the icon; the panel
begins with *All microphones* or *All cameras* and the button *Switch off*.
The icon is then struck through, and the same button switches them on again.

- With the microphones off, every program hears silence. A call goes on, but
  nobody hears you.
- With the cameras off, no program can use one. On Linux the camera disappears
  from the system until you switch it on again; a camera's built-in microphone
  goes with it. ULTRA OS switches at once; other Linux systems ask for the
  administrator's password first, and so does ULTRA OS for an account that is
  not in the group `video` (the one made by the installer is). Only cameras connected by USB can be switched, which most built-in ones are.
  On Windows a program that is already filming may keep its picture until you
  close it.

When there are many virtual desktops on a small screen, the panel scrolls: a
chevron marks where more icons are, and a click on it or the mouse wheel
scrolls.

On Linux, and on Windows when UltraDesktop runs instead of Explorer, the
programs' **tray icons** (a chat program, a cloud drive, a VPN client)
are reached from here too. They are not all put on the bar: the **Other**
button, above the services, opens a list of them. A click on a program
there is a click on its icon, a right-click opens its menu, and its switch
**On the bar** gives the icon a place of its own on the info panel - switch
it on for the programs you look at often, and leave the rest in the list.
On the bar, a click opens the program, and a right-click opens its menu. On Linux UltraDesktop is then the tray every
such program registers with, so another desktop's tray must not be running
at the same time; the icons' menus are drawn by UltraDesktop, submenus and
check marks included.

### 4.11 Notifications

On ULTRA OS, notifications from every program appear in the top-right
corner, beside the right bar. At most four show at a time, newest on top.

- Click the text to do what the notification offers. For example, UltraMail
  opens the mail.
- Click one of its buttons to do what the button says, or **×** to dismiss it.
- A notification goes by itself after 8 seconds, or 5 for a minor one, but not
  while the pointer rests on it. A critical one, such as a low battery, stays
  until you close it.

On a Linux desktop that has its own notification server (GNOME, Plasma,
dunst …), that server shows them instead. On Windows beside Explorer, Windows
shows them as before. Instead of Explorer, UltraDesktop shows the tray icons'
balloons.

### 4.12 The Task Manager

The Task Manager icon at the foot of the info panel opens it.

- **Windows** lists the open windows, each with **Show**, **Close** and **Kill
  task**.
- **Memory** shows how much memory each application holds, the largest first,
  with all its processes counted together. Above the list you see how much of
  the computer's memory is in use. The list is read again every two seconds.
  Click a column's title to sort by it - by name, by the number of processes or
  by memory - and again to turn the order round; the small triangle shows which
  column it is and which way.
- **Hardware** shows the machine: CPU load and temperature, memory, storage
  and the network interfaces. Under *Memory*, **Installed** is what is in the
  computer, **Usable** what programs can have of it, and **Reserved for
  hardware** what built-in graphics and the firmware keep for themselves.

### 4.13 The desktop's menus

Right-click the **wallpaper** for the desktop's menu:

- **Change wallpaper...** picks a picture; **Default wallpaper** goes back
  to ULTRA OS's own picture. Any picture will do: a photo in every usual
  format, a moving GIF, a drawing (SVG, PDF, DXF, CorelDRAW and more) or a 3D
  model (STL, OBJ, STEP and more). A drawing or a model is made into a picture
  as sharp as your screen, which can take a few seconds the first time.
- **Live Earth** puts a picture of the Earth from space behind the desktop, and
  keeps it new. Choose the picture: the ones of the **Earth** widget (section
  4.14), or **Off**.
  - **New picture** is how often the desktop looks for one: from every 10
    minutes to once a day.
  - **High resolution** loads a picture as sharp as your screen. It is a larger
    download; with a slow connection choose a longer time between pictures, or
    switch it off.
  - **Look for a new one now** does not wait.
  - The small line in the corner says when the picture was taken and by whom;
    **About the picture...** says more.
    With no network the last one stays.
- **Wallpaper size**: **Fill the screen, edges cut off**, **Show the whole
  picture** or **Stretch to the screen** - for your own pictures and for the live
  Earth. The two round ones, **Europe and Africa as a globe** and **Asia and
  Australia as a globe**, are always shown whole, in the middle of a black
  screen.
- **Theme**: **Dark** (light icons on dark grey bars) or **Light** (dark
  icons on light grey bars). The panels the bars open - the clock, the
  loudspeaker, Wi-Fi, Bluetooth, the devices, the clipboard and the window
  pictures - follow it.
- **Desktop layout**: **Taskbar and toolbar**, **Top strip and dock** or
  **One panel with labels** (section 3).
- **Dock** (with the top strip and dock layout): when the dock is seen, the
  size of its icons, how far they grow under the pointer, and the names over
  them (section 5). Also on the dock's own right-click menu.
- **Taskbar** (with the taskbar and toolbar layout): on the left, at the top,
  at the bottom or on the right, and whether it is always visible or hides
  (section 5). With several screens, the edge and the layout are the choice of
  the screen you right-clicked; hiding is the same on all.
- **Drop files**: where files you drag onto the wallpaper go.
  - **Drop on sticker board** (the default): they join the Sticker board's
    **Unsorted** category, which is added when the board has none, and the
    board opens to show them.
  - **Drop on desktop**: they are moved into your Desktop folder (copied,
    when they come from another drive) and appear where you dropped them as
    icons on the wallpaper. The wallpaper shows the Desktop folder's files as
    icons while this is chosen: click one to select it, **Ctrl+click** to add
    or remove one, **Shift+click** to add one, or draw a box on the
    wallpaper around several (with Ctrl held, they are added). Double-click
    to open, drag to move the selected icons together (they stay there), or
    drag them onto another program's window - a file manager, a mail, an
    editor - to hand the files to it. Right-click for **Open**, **Show in
    the file manager**, **Delete**, **Select all** and **Arrange icons**,
    for all the selected icons. Once you have clicked an icon or the
    wallpaper, the keyboard works on them too: **Delete** deletes the
    selected icons (after asking), **Ctrl+A** selects them all, **Enter**
    opens them, **F2** renames the selected icon (its name becomes a text
    field with the name before the extension chosen; **Enter** or a click
    elsewhere renames the file, **Escape** keeps the old name - also
    **Rename** on its menu), and **Escape** clears the selection (or, during
    a drag or while drawing a box, puts things back as they were). A file saved to the Desktop
    folder by another program appears within two seconds.
- **Arrange icons** (with **Drop on desktop**) puts the icons back on the
  grid, in name order.
- **Notes on the wallpaper** shows or hides the notes.
- **Widget board** shows or hides the widget board, and **Weather beside the
  clock** the weather on the bar (section 4.14).
- **Tool applications on the taskbar too** lists the windows of
  UltraClipboard, UltraSnip and UltraToDo on the taskbar as well, and
  **Tools ordered by use** lets the tools under the desktop numbers sort
  themselves, the most used first (section 5, *Tool order*).
- **Display settings...** opens the system's own display settings - the
  resolution, how the monitors are arranged, which one is the main one.
  On Linux it is your desktop's display tool (GNOME's or Plasma's settings,
  xfce4-display-settings, wdisplays, arandr, ...); where none is installed,
  the entry is left out.
- **Desktop settings...** opens UOS-Settings.

Right-click the **taskbar or the right bar** where a button has no menu of
its own - between the buttons, on the Applications button, a virtual
desktop or a service icon - to move the taskbar to another edge, have it hide,
or change the theme. The ⚙ button's menu has **Taskbar** and **Theme** too.

### 4.14 The weather and the widget board

**The weather on the bar.** Next to the clock - under it on the right bar,
before it on the top strip and in the panel - a small picture and the
temperature show the weather where you are. Rest the pointer on it for the
place and the words ("Berlin: Overcast"). Click it for the **weather panel**:

- the place, and **Change** to choose another: type a town's name, press
  **Enter** or **Search**, then click the right match in the list;
- the weather now - the picture, the temperature large, what it is like, and
  how it feels, the wind and the humidity;
- the next seven days, each with its picture, the chance of rain or snow and
  the day's high and low;
- **°C / °F** to switch the units, **On the bar** to show or hide the item
  next to the clock, and **Widget board** to open the board.

Right-click the item for the same choices. To bring the item back once it is
hidden, right-click the wallpaper and tick **Weather beside the clock**. Until
you choose a place, the item shows a question mark and the panel asks you to
choose one.

The weather comes from [Open-Meteo](https://open-meteo.com), which needs no
account or key. It is fetched every 30 minutes; when the network is down, the
last reading stays and the desktop tries again two minutes later.

**The widget board** is a page of cards over the wallpaper. Open it with the
widgets button (four tiles) in the desktop organiser, beside the Sticker
board's pinboard, or with **Widget board** in the wallpaper's menu; the same
button, the cross in the board's bar or Escape close it.

The first time you open it, the board is already filled for your screen: a
clock, the weather, the news, CO₂ in the air, the memory, the air quality,
exchange rates, the Earth over Asia and Australia, five shares and ULTRA OS News
- and on a large screen stock indexes, commodities and the system monitor too.
The news are from a feed in your language, one from your country where there is
one, and the exchange rates start from your region's currency. Change what you
like; a board you have used before stays as you made it.

The four buttons in the board's bar are pictures; rest the pointer on one for
its name. The round green **+** is **Add widget**, then come **Refresh**,
**Arrange** and **Close**. The cards:

- **Weather** - the place's weather now and the week ahead, as on the panel.
  - The **map pin** opens a field for another place: type a town's name and press
    **Enter**; where several places have that name, choose yours from the list.
    This is the desktop's place, the one the bar and the air quality show too.
  - The round **+** adds another place, on a weather card of its own. Its map pin
    changes only that card, so you can have home, work and a holiday side by side.
- **News** - the latest headlines of a news feed, under the logo and the name of
  the website they come from. Click a headline to read the article in your
  browser.
  - **Add widget ▸ News** lists the feeds you can choose from: over 850, from
    every country. Your own country and language are at the top. Under **By
    country or region** choose the part of the world, then the country; **By
    language** lists what there is in one language, whichever country it is from.
  - The three icons at the bottom choose how the headlines are shown: **short**,
    two lines at most; **whole**, on as many lines as they need; or **whole with
    the text under them**, as a new card does. Each card keeps its own.
  - The round **+** opens the same list and puts the feed you choose on a card of
    its own beside this one.
  - The pencil opens it to show another feed on the card you are on.
  - **Other address...** at the end of the list is for a feed that is not on it:
    paste the address of any RSS or Atom feed and press **Apply**.
- **Stocks** - each share or index with its price and the day's change, green
  when it rose and red when it fell. **Symbols** takes the symbols as Yahoo
  Finance writes them, separated by commas or spaces: `AAPL, SAP.DE, ^GSPC`.
  Prices are delayed. They come from Yahoo Finance, which needs no key but
  does not promise its service to other programs: it may stop answering. For
  a source that does, get a free key at [finnhub.io](https://finnhub.io),
  paste it on the **Widgets** page of the settings and choose **Finnhub**
  (it covers US shares; Yahoo still stands in for the others). The card's
  foot says which source its prices came from.
- **Stock indexes** - how the markets are doing: S&P 500, Nasdaq Composite,
  DAX, FTSE 100 and Nikkei 225 at first. Two buttons at the top of the card
  choose how they are shown:
  - **Values** - each index's level, the day it is of, and the day's change,
    green when it rose and red when it fell;
  - **Graphs** - the same, with the last month as a line under each and how
    much the index changed over that month. Point anywhere on a graph to read
    a day's close. The scale starts near the month's lowest close, not at
    zero, so that a change of a few percent can be seen.

  **Indexes** opens a list by region - Americas, Europe, Asia and Pacific:
  tick the ones to show, untick the ones to leave out. **Other symbols...**
  in it takes any other index as Yahoo Finance writes it (`^HSCE, ^OSEAX`),
  and is also where you put them in another order. Make the card wider to see
  the indexes side by side. The levels are delayed and come from Yahoo
  Finance, whichever source you chose for share prices: Finnhub's free
  service has no indexes.
- **Commodities** - what raw materials cost: gold, silver, platinum, copper
  and the two kinds of crude oil (WTI and Brent) at first. It works as the
  stock indexes card does, with **Values** and **Graphs** at the top, and says
  under each name what the price is for: a troy ounce of gold (31.1 g), a pound
  of copper (454 g), a barrel of oil (159 litres). **Commodities** opens the
  list - metals, energy, crops - to tick the ones to show. These are futures
  prices, the ones the markets trade at, in US dollars or US cents; a shop or a
  filling station asks another price. They are delayed and come from Yahoo
  Finance.
- **Exchange rates** - what your currency is worth in others, and a converter.
  At first it shows the currency of your region against the US dollar, the euro,
  the British pound, the Swiss franc, the Japanese yen and the Chinese yuan.
  - **To convert an amount,** type it in the field at the top: every line shows it
    in its currency as you type, with the rate it was reckoned with under the name.
    With 1 in the field, or nothing, the lines show the rates themselves, and
    under each name the rate the other way round.
  - **To convert from another currency,** choose it with the button beside the
    field. The one you had until then takes its place among the others.
  - **Values** shows the rate and its change since the day before, **Graphs** the
    last month under each currency as well. For about thirty currencies its past
    days are the European Central Bank's official rates, for the others what
    other central banks publish, put together by Frankfurter (frankfurter.dev).
    The foot of the card says whose they are.
  - **Cryptocurrencies** - Bitcoin, Ethereum and eighteen others - are in the same
    lists, so an amount can be converted into them and out of them. Their change is
    the one of the last 24 hours. They are traded at weekends too; the others then
    stand at Friday's rate.
  - **Currencies** opens a list by region to tick the ones to show; **Other
    currencies...** in it takes any other by its three-letter code (`KWD, BHD`), or a
    cryptocurrency of the list by its own (`BTC, DOGE`), and is also where you put
    them in another order.

  These are the rates banks trade at, delayed, from Yahoo Finance. Your bank or
  card uses a rate of its own and may charge a fee, so what you pay in the end
  differs a little.
- **Earth** - our planet from space. **Pictures** chooses which picture:
  - **Sea temperature against normal** - red where the sea is warmer than usual
    for the time of the year, blue and violet where it is colder. A red band
    along the equator west of South America is El Niño, a blue one La Niña;
  - **Rain and snow** - how hard it rained over a day, over the oceans too,
    from green for light rain to dark red for heavy rain. Snow is blue;
  - **The whole Earth** - its clouds, seas and lands as a satellite saw them
    yesterday. The far north is black in winter, the far south in the northern
    summer: the sun does not rise there;
  - **The Americas** - from a weather satellite, about an hour old, with a new
    picture every ten minutes. City lights show where it is night;
  - **Europe and Africa** - the same from the European weather satellite, about
    half an hour old. Low clouds are blue where it is night;
  - **Europe and Africa as a globe** - the same as the satellite sees it: the
    round Earth in black space;
  - **Europe** - a closer look from the same satellite. White coastlines show
    where the land is, which clouds often hide in winter;
  - **India and the Middle East** - from Turkey to Burma, from the European
    satellite over the Indian Ocean, with coastlines. A picture by daylight:
    the card keeps the one of 9:00 UTC until the next morning;
  - **Asia and Australia** - a map from India to New Zealand, in the colours an
    eye would see, from the Japanese weather satellite. There is a new picture
    every ten minutes from 1:00 to 4:00 UTC, while it is day there; the last one
    stays until the next morning;
  - **Asia and Australia as a globe** - the half of the Earth the Japanese
    weather satellite sees, from India to Hawaii, in the colours an eye would
    see. It is dark there at night, so the card keeps the last picture taken by
    daylight, at 6:00 UTC, until the next morning.

  **Click the picture** to look at it in large in UltraViewer; **Pictures ▸
  Open the large picture** does the same. Without a connection UltraViewer shows
  the picture as the card has it.

  The line under the picture says when it was taken. It also names who the
  picture is from: NASA, EUMETSAT or the Japan Meteorological Agency (JMA) with
  its partners. For two pictures side by side, add the card twice.

  The card keeps every picture it fetches, also while the board is hidden, so
  you can look back:
  - the **slider** under the picture shows a past one: drag it to the left, or
    click it and use the arrow keys. At its right end the card shows the newest
    picture again, and goes on to the next when it comes;
  - the **play button** beside it shows them one after the other, as a film;
  - **Pictures ▸ Past pictures** chooses how far back both go: the last day, the
    last week or the last month. Pictures that come once a day have no last day;
  - the **film button** saves them as a movie, a WebM file unless you give the
    name another ending such as `.mp4`. A line under each picture says when it
    was taken and by whom. The card shows how far it is, and **Open** plays it.

  There is nothing to look back at before the card has fetched its second
  picture, and it cannot show a time the desktop was not running. From a satellite, every
  picture is kept for a week, and one in three hours for a month; older ones are
  deleted by themselves. A view takes up to about 80 MB, in the folder
  `UltraDesktop/Earth` of your local data (`~/.local/share` on Linux). You can
  delete that folder at any time.
- **CO₂ in the air** - how much carbon dioxide the air holds, averaged over the
  whole world, in parts per million (ppm): 430 ppm means 430 of every million
  molecules of dry air. Under it, how much it rose in one and in ten years,
  since 1880, and since the time before industry, when it was about 280 ppm. Two
  buttons at the top of the card choose the graph:
  - **1880–2026** - one level for every year. Up to 1958 (green) it is known
    from air that was enclosed in the ice of Antarctica as the snow fell; from
    1959 on (blue) it was measured in the air, first on Mauna Loa in Hawaii and
    from 1979 all over the world. The last point is the running year so far.
  - **2016–2026** - the last ten years, week by week. The blue line goes up and
    down each year, as the plants of the north take up CO₂ in summer and give it
    back in winter; the orange line leaves that out and shows where the level is
    heading.

  Point at the graph to read a year or a day. The figures come from the US
  weather and ocean agency NOAA, new each day; those from the ice were put
  together for climate research by Meinshausen and others (2017).
- **Radio** - internet radio. The list shows the stations of your country, the
  most listened to first; click one and it plays. Its name is at the top of the
  card, and under it the song or the programme, where the station sends it.
  - The round button stops the station and starts it again. The slider at the
    bottom is for the radio alone; the volume of the computer stays as it is.
  - The **magnifier** looks for a station by a part of its name, all over the
    world. You can also paste the address of a stream there, and it plays.
  - The **globe** lists the stations of another country, or the ones in a
    language.
  - With a country chosen, the same menu has its languages: *Switzerland*, then
    *Deutsch*, lists the Swiss stations in German. The languages its most
    listened-to stations use are there at once, every other one is under
    **Other languages**, and **All languages** shows all of them again.
  - The radio goes on playing when you close the board. It stops when you
    press the button or remove the card. It does not start by itself when you
    turn the computer on.
  - Make the card taller to see more stations: up to a hundred, with a scrollbar.

  The stations come from [Radio Browser](https://www.radio-browser.info), a free
  directory its users keep up to date. Only stations that send MP3 are listed.
  The directory is told which station is played - its order by popularity is
  made from that - without an account or your name. Most stations use about
  60 MB of data an hour.
- **Clock** - the time, with today's date written out. The palette on the card
  chooses its design; the list stays open, so you can look at one after the other:
  - **Classic** - a dial with twelve figures and a second hand;
  - **Station clock** - a white dial with bold strokes and a red second hand;
  - **Minimal** - four marks and two hands, with a dot on the rim for the seconds;
  - **Roman numerals** - a cream dial in a brass ring;
  - **Pilot's watch** - a black dial with glowing numbers and an orange second hand;
  - **Bauhaus** - a red disc for the hour, a blue bar for the minute, a yellow
    triangle for the second;
  - **Day and night** - the sky at that hour, with the sun or the moon crossing it;
  - **Rings** - the hour, the minute and the second as three rings that fill up,
    with the time in the middle;
  - **Digital** - the hour and the minute on two flaps, the seconds as a bar under
    them, with 12 or 24 hours as your region writes them;
  - **Clock radio** - red digits on black;
  - **LCD watch** - dark digits on a grey-green display, as on a digital watch;
  - **Plain figures** - the time as large as it fits, and nothing else.

  **Show the seconds**, at the end of the list, turns them off.
- **System monitor** - how busy the processor is, how much of the memory is
  in use and how full the disk with your home folder is, as three rings that
  turn orange above 70 % and red above 90 %; under them the processor's load
  over the last two minutes as a graph, the memory and the disk in figures,
  and the network's speed in each direction. It updates every three seconds.
  The processor shows a dash for its first three seconds - it needs two
  readings to tell how busy it was in between.
- **Memory** - what the memory is used for, as three lines over the last two
  minutes, each a share of all the memory in the machine:
  - **Applications** (blue) - held by programs, those running in the
    background too;
  - **System** (orange) - held by the operating system itself;
  - **Cache** (teal) - files kept in memory so that they open faster. It is
    given back when a program needs the room, so a large cache is no sign of
    too little memory.

  Under the graph each has its amount and its share, and **Unused** what is
  left. The line under the card's title adds applications and system up:
  that is the memory in use. It updates every three seconds.
- **Air quality** - the air at the weather's place: the air quality index
  large, in its band's colour, with what it means (*Good*, *Fair*,
  *Moderate*, ...); fine dust (PM2.5 and PM10), ozone and nitrogen dioxide
  in µg/m³; the UV index; and the pollen in the air now, each kind with how
  much there is. With °C the index is the European one (0 to 100 and more,
  lower is better), with °F the US one (0 to 500). Pollen is forecast for
  Europe only; elsewhere the card says so. The **map pin** chooses another
  place, the same as the weather's. The figures come from Open-Meteo's air quality
  service (Copernicus CAMS data), with no key.

**Add widget** adds a card of any kind, the wastebasket on a card takes it away,
**Refresh** fetches everything again at once (the system monitor and the
memory need no refreshing). **Add widget ▸ Widget
settings...** (also on the weather's right-click menu) opens the **Widgets**
page of the settings: the place, the units, how often everything is read
again, and where share prices come from. You can have several weather, news or
stocks cards, each with its own place, feed or symbols, and several index,
commodities, exchange rates, Earth and clock cards. The board and its cards are
kept, and if the board was open when you signed out it opens again.

**Moving and sizing the cards.** Drag a card by its title - or anywhere on it that is not
a button, a headline or a field - to put it where you want it; from then on
every card stays where it is. A card you add goes to the first free
place on the screen that it fits in; a card with a list (news, radio, prices) is made a
little lower for a smaller one. Only when there is no such place does it go further
down, and the board scrolls to it.
Drag the grip in a card's bottom-right corner, where the pointer becomes a
diagonal arrow, to make it wider, narrower, taller or shorter: what it shows is laid out again for the new
width, and a card you gave a height scrolls what does not fit - a taller news
card lists up to 30 headlines, a taller weather card the whole week, a taller
clock is larger. A double click on the grip gives the card its standard size
back. A card follows the mouse as you drag it, and when you let go it settles
on a grid of 16 pixels - the gap between the cards in rows - so cards line up
with each other and keep even gaps; a card twice as wide as the standard one
is as wide as two side by side. Hold **Shift** as you let go to leave a card
exactly where you dropped it, or at exactly the size you dragged. **Arrange** in the board's bar puts the cards in rows, as many to a row as
the screen is wide, at the sizes they have. Places and sizes are kept with the board.

## 5. Settings

UltraDesktop's settings are pages of **UOS-Settings**. Click the **ULTRA OS
settings** button (⚙), or right-click it and choose **ULTRA OS settings**: it
opens on **Desktop > Screens and layout**. Whatever can be shown is chosen by
its picture.

**Desktop > Screens and layout**

| Setting | What it does |
|---|---|
| **Screens** | With more than one screen: a picture of them all, each with its bars, its number and the monitor's own name (a laptop's screen shows the laptop's). Click one, and **Layout**, **Taskbar** and **Toolbar** below are that screen's own. |
| **Layout** | Three pictures: **Taskbar and toolbar**, **Top strip and dock**, **One panel with labels**. Click one and the desktop changes at once (section 3). |
| **Taskbar** | The **Left**, **Right**, **Top** or **Bottom** edge, or **Not shown**. The dock is always at the bottom, the panel on the left or the right. |
| **Toolbar** | The same for the bar with the clock, the desktops, the tools and the info icons. The strip above the dock is always at the top; the panel is one with the taskbar. |

**Desktop > Taskbar**

| Setting | What it does |
|---|---|
| **Visibility** | For the layout **Taskbar and toolbar**, the same on every screen. **Always visible** (the default): windows end at the taskbar. **Hide when a window needs the space**: the taskbar goes out of the way of a window that would lie under it. **Hide until the pointer is at the edge**: it comes when you move the pointer to the edge of the screen it is on. With the last two, windows have the whole screen but for the toolbar. Also on the taskbar's right-click menu. |
| **App order** | **Automatic**, the program used last first, or **Manual**, the order you drag the buttons into. |
| **Horizontal bar**, **Vertical bar** | Where the one used last goes under **Automatic**: on the right or the left of a horizontal bar, on top or at the bottom of a vertical one. |
| **Apps shown** | **All apps** on every taskbar, or on each **Only apps on the same screen**. |
| **Tool applications** | *Only on the tool group* (the default): UltraClipboard, UltraSnip and UltraToDo keep their windows off the taskbar and show only on their buttons under the desktop numbers. *On the taskbar too*: their windows are listed on the taskbar as well. Also on the wallpaper's right-click menu. |

**Desktop > Dock**

For the dock of the layout **Top strip and dock**, on every screen that has
one. The desktop takes a choice over at once.

| Setting | What it does |
|---|---|
| **Visibility** | **Always visible** (the default): windows end above the dock. **Hide when a window needs the space**: the dock goes out of the way of a window that would lie under it. **Hide until the pointer is at the edge**: it comes when you move the pointer to the foot of the screen, where the dock is. With the last two, windows have the whole height. |
| **Icon size** | **Small icons** (the default), **Medium icons** or **Large icons**. The small dock takes 44 pixels of the screen's height, the medium one 56, the large one 80. |
| **Icons under the pointer** | They grow to twice their size (the default) or to one and a half times, the ones beside them a little less, or keep their size. |
| **Names** | The program's name over the icon you point at (the default), or none - its tooltip says it then, a moment later. |

**Desktop > Toolbar**

| Setting | What it does |
|---|---|
| **Tool order** | *Most used first* (the default): the tools under the desktop numbers - Sticker board, notes, widgets, clipboard, Snip, UltraToDo - move up as you use them more often. A tool passes the one above it only once you have used it clearly more often, so two tools you use about as often do not keep swapping, and the buttons change places only after the pointer has left them. *Fixed*: they keep their usual order. Also on the wallpaper's right-click menu, as **Tools ordered by use**. |
| **Battery** | The percentage beside the battery's icon, or the icon only. |
| **Virtual desktops** | 1 to 9. The bar shows at least this many; on Windows a missing one is added when its button is clicked. |
| **Info bar** | Which icons are at the foot of the toolbar. |

**Desktop > Keyboard shortcuts**

The key combinations that open something of the desktop from any program:

| For | As the desktop comes |
|---|---|
| **Applications** | Super (the Win key by itself) |
| **Switch between open windows** | Alt+Tab |
| **Clipboard history** | Super+V |
| **Snip an area** | Super+Shift+S |
| **Lock screen** | Super+L |

Click a combination, then press the new one; the desktop takes it over at
once. While the field waits, **Backspace** takes the shortcut away and
**Escape** leaves it as it was. **Reset** goes back to the one in the table.

- A shortcut has Super, Ctrl or Alt in it, or is a function key, Print or
  Pause by itself. The Super key alone counts too.
- One combination opens one thing: one that is used already is refused, and
  the page says by what.
- A combination your window manager or another program holds stays theirs.
  The field does not notice when you press it; if one is held although you
  could choose it, the page says so under the list.
- Beside Explorer, on Windows, the Win key by itself, Alt+Tab and Win+L are
  Windows' own: **Applications**, **Switch between open windows** and **Lock
  screen** have no shortcut there until you choose one.
- In a Wayland session the compositor gives out the shortcuts. It may ask you
  before a change works. ULTRA OS's own session, and others on labwc or sway,
  have their keys in the compositor's configuration instead; this page does
  not change those (section 9, `--command`).

**The other pages**

| Setting | What it does |
|---|---|
| **Appearance > Look** | **Light**, **Dark** or the computer's own look, for the bars and every program. |
| **Appearance > Wallpaper** | One of ULTRA OS's pictures or your own (**Browse...**), how it fits the screen, or the newest picture of the Earth in its place. |
| **Desktop > Sticker board** | How its cards and the picture beside them look; **Dropped files**: **Sticker board (Unsorted)** or **Desktop (as icons)**, where files dragged onto the wallpaper go (section 4.13). |
| **Apps > Apps window** | How the list of installed programs looks. |
| **Apps > Startup** | The programs that start with the desktop. On Windows also **At sign-in**: **The Windows desktop**, **UltraDesktop beside Explorer** or - on Windows 11 - **UltraDesktop instead of Explorer**. See section 6. |
| **Files > File manager** | The program the folder buttons start (UltraFiler unless you change it). **RAM disc**: The folder the RAM disc button opens. Empty: no button. On Linux it is `/dev/shm` unless you change it; on Windows it is empty unless you set one. |
| **Power** | When a low battery is announced; when the screen is dimmed and the computer suspended while nobody is at it. |

Changes are saved at once: a choice when you make it, a text field when you
leave it or press Return. A running UltraDesktop takes them over within a
second; there is no need to restart it. The foot of a page names the file they
are saved in, and a line over it says why, should one not be saved.

The ⚙ button's **right-click menu** also has **Lock screen** (or press
Super+L), and - on Linux, and on Windows instead of Explorer - **Sign out**,
**Restart** and **Shut down**, each of which asks first. On Linux these go
through the system's logind, the same way the other desktops' menus do; if
it is not there, the menu leaves them out.

## 6. UltraDesktop as your Windows desktop

On Windows there are three ways to start a session. The switch is for your
account only and needs no administrator rights. **Instead of Explorer needs
Windows 11**; on Windows 10 the choice is between the Windows desktop and
UltraDesktop beside Explorer (section 6.3 says why).

| | **The Windows desktop** | **UltraDesktop beside Explorer** | **UltraDesktop instead of Explorer** |
|---|---|---|---|
| At sign-in | Explorer, as Windows has it | Explorer, then UltraDesktop | UltraDesktop only |
| Takes effect | at once | at once | at the next sign-in |
| Explorer's taskbar | as you had it | hidden; slides in at the bottom edge | not there |
| Start menu, quick settings, notification centre | yes | yes | no |
| Win key alone | Start menu | Start menu | UltraDesktop's Applications |
| Win+V | Windows' clipboard | Windows' clipboard | UltraDesktop's clipboard |
| Tray icons | Explorer's taskbar | Explorer's taskbar | UltraDesktop's info panel |
| Other monitors | Explorer's desktop | Explorer's desktop | UltraDesktop's wallpaper |
| Bars on other monitors | - | the ones you choose in the settings | the ones you choose in the settings |
| Sign out, restart, shut down | Start menu | Start menu | UltraDesktop's ⚙ menu |

**If you are not sure, choose beside Explorer.** Everything in Windows keeps
working, and UltraDesktop is your desktop at once.

### 6.1 Where to switch

You can switch in any of three places, and each can undo the others:

- **UOS-Settings → Apps → Startup → At sign-in**;
- the **right-click menu of the ULTRA OS settings button** (⚙) on
  UltraDesktop's taskbar;
- a command at a prompt: `UltraDesktop --use-as-desktop`,
  `UltraDesktop --use-instead-of-explorer` or `UltraDesktop --restore-desktop`.

On Windows 10 each of them offers beside Explorer only: UOS-Settings says why
under the list, the ⚙ menu's **Use instead of Explorer...** says it when
chosen, and the command prints it.

### 6.2 Beside Explorer

Choose **UltraDesktop beside Explorer** in UOS-Settings, or **Use as the
Windows desktop (beside Explorer)** on the ⚙ menu. Ticking the installer's
last page does the same.

- UltraDesktop starts now, if it is not already running, and at every
  sign-in. It is listed as **UltraCanvas Desktop** among Task Manager's
  startup apps.
- Explorer's taskbar hides itself. Move the pointer to the bottom edge of the
  screen and it slides in, with the Start menu, the tray icons and the clock.
- Explorer keeps running, so its notifications, its Start menu and the
  programs that rely on it all work as before.

### 6.3 Instead of Explorer

**Windows 11 only.** Windows' own Settings, Windows Security, the Microsoft
Store, Calculator and Photos are Microsoft Store apps, and those need a part
of Windows that Explorer normally brings up. Windows 11 has a stand-in for it
that runs without Explorer; Windows 10 has none, so without Explorer these
apps would not open there at all. UltraDesktop therefore does not offer this
choice on Windows 10. Use **UltraDesktop beside Explorer** there: everything
in Windows keeps working.

On Windows 11, choose **UltraDesktop instead of Explorer** in UOS-Settings, or
**Use instead of Explorer (from the next sign-in)** on the ⚙ menu. Then **sign
out and sign in again**.

From then on, UltraDesktop is the whole desktop:

- the programs' **tray icons** are behind the info panel's **Other**
  button (and on the bar, for those switched *On the bar* there), and their
  balloons appear as notifications;
- a tap of the **Win key** opens **Applications**;
- **Win+V** opens UltraDesktop's clipboard history;
- the **wallpaper** covers every monitor, and a monitor you plug in is covered
  within a few seconds;
- **minimized windows** go to their taskbar buttons only, as with Explorer,
  never to small title bars along the bottom of the screen;
- the **⚙ right-click menu** offers **Sign out...**, **Restart...** and **Shut
  down...**. Each asks first, and open programs are asked to close.

**What you give up:** without Explorer there is no Start menu, no quick
settings (Wi-Fi, volume, brightness), no notification centre, and no
Explorer shortcuts such as Win+E, Win+R and Win+X. In their place:

| You want | Do this |
|---|---|
| a program from the Start menu | Win key, or Applications on the taskbar |
| Windows Settings (Wi-Fi, sound, display) | Applications → **Settings** |
| a File Explorer window | Applications → **File Explorer** (it opens *This PC*), or UltraFiler |
| Task Manager or Run | Ctrl+Shift+Esc; **Run new task** there replaces Win+R |
| to lock the screen | Win+L, or Ctrl+Alt+Del |

**Microsoft Store apps: Settings, Calculator, Photos.** The guard starts
Windows' own stand-in for Explorer's part in them (*ShellAppRuntime*) before
UltraDesktop, so these apps open, Windows Settings among them. They look
plainer than usual: the translucent background is a flat colour, and the
wallpaper previews in Settings can stay empty.

**If you switched on Windows 10 with an earlier version,** UltraDesktop keeps
running instead of Explorer until you change it, and UOS-Settings still shows
that choice. Store apps do not open in that state: UltraDesktop leaves out
**Display settings...** on the wallpaper's menu and **System settings** on the
Wi-Fi and Bluetooth panels, and a Store app chosen in **Applications** tells
you why it could not start. Choose **UltraDesktop beside Explorer** (or **Keep
Explorer running beside UltraDesktop** on the ⚙ menu) to get them back; once
you have switched away, instead of Explorer is no longer offered.

**The safety net.** At sign-in Windows starts *UltraCanvasShellGuard*, which
then starts UltraDesktop. It makes sure your screen is never left empty:

- If UltraDesktop crashes, the guard starts it again.
- After the third crash within a minute, or if UltraDesktop cannot start at
  all, the guard starts the Windows desktop for that session and tells you
  why. UltraDesktop is tried again at the next sign-in.
- The programs that start with Windows start as usual, a little after
  sign-in (ShellAppRuntime starts them, as Explorer would). The ones you
  switched off in Task Manager stay off.
- It writes what it did to `%LOCALAPPDATA%\UltraCanvas\ShellGuard.log`.

To keep Explorer after all, choose **Keep Explorer running beside
UltraDesktop** on the ⚙ menu, or **UltraDesktop beside Explorer** in
UOS-Settings.

### 6.4 Getting the Windows desktop back

Any of these works, whichever mode you are in:

- UOS-Settings → Apps → Startup → At sign-in → **The Windows desktop**;
- ⚙ right-click menu → **Switch back to the Windows desktop**;
- `UltraDesktop --restore-desktop` at a prompt;
- **when nothing responds:** press **Ctrl+Shift+Esc**, choose **Run new
  task**, type `UltraDesktop --restore-desktop` and press Enter. The
  installer registered the name, so no folder is needed.

The start at sign-in is removed, and Explorer's taskbar comes back as you had
it, auto-hide or not.

- **Beside Explorer:** UltraDesktop closes within a second.
- **Instead of Explorer:** Explorer starts in its place at once. If
  UltraDesktop no longer responds, the guard ends it after five seconds and
  starts Explorer all the same.

### 6.5 Uninstalling

Uninstall **UltraCanvas** from **Settings → Apps → Installed apps** (*Apps &
features* on Windows 10). The uninstaller gives you the Windows desktop back
first, then removes exactly the files it installed. Nothing is left starting
at sign-in.

## 7. Keyboard and mouse

The combinations for *any window* are the ones the desktop comes with; choose
others under **Desktop > Keyboard shortcuts** (section 5).

| Where | Action | Does |
|---|---|---|
| Any window | Super+V (Win+V) | opens the clipboard history (on Windows only instead of Explorer) |
| Any window | Super key (Win key) alone | opens Applications (on Linux; on Windows only instead of Explorer) |
| Any window, Linux | Super+L | locks the screen (on Windows Win+L is Windows' own) |
| Any window | Super+Shift+S (Win+Shift+S) | UltraSnip snips an area (on Windows only instead of Explorer; Win+Shift+S is Windows' own beside it) |
| Any window | Alt+Tab / Alt+Shift+Tab | the overview of the open windows: Tab on, Shift+Tab or the arrows back, let go of Alt to switch, Escape to cancel (on Linux; on Windows only instead of Explorer) |
| Clock | click / right-click | the clock panel / the clock's settings: design, seconds, name of the day, date |
| Wallpaper | right-click / drop files | wallpaper, theme, taskbar position, drop files, notes, display settings, desktop settings / onto the Sticker board's Unsorted category, or onto the desktop |
| Desktop icon | click / Ctrl+click / Shift+click / double-click / drag / right-click | select / add or remove / add / open / move, or onto another program's window to give it the files / Open, Show in the file manager, Delete, Select all, Arrange icons |
| Wallpaper, with desktop icons | drag / Ctrl+drag | select the icons in the box / add them |
| Desktop icons (after a click on them or the wallpaper) | Delete / Ctrl+A / Enter / F2 / Escape | delete the selected (asked first) / select all / open the selected / rename the selected icon / clear the selection, or cancel a drag or a box |
| The bars, between the buttons | right-click | taskbar position, theme |
| Loudspeaker icon | click | the volume panel |
| Pinned program | click / right-click | start it / open, unpin |
| UltraFiler button | click / right-click | start it, or bring up or minimise its window (several: the list of them) / new window, its windows, minimise all, close |
| Applications tile | click / right-click | start it / pin or unpin |
| Taskbar window button | click / right-click / drag / wheel | activate or minimise / window menu / reorder (with **App order** on **Manual**) / scroll the row |
| ⚙ button | click / right-click | UOS-Settings / desktop menu (switching, sign out …) |
| Clipboard button | click / right-click | the panel / pause, open UltraClipboard, clear |
| UltraToDo button | click | shows UltraToDo, the task list, as a board between the bars; again, its cross or Escape hides it |
| Screenshot button | click / right-click | UltraSnip snips an area / a window, the whole screen, a recording, the plain screenshot, open UltraSnip |
| Clipboard panel | Up, Down, Enter, Delete, F2, Escape | choose, copy, delete, edit, close |
| Sticker board | drop files / double-click a card / double-click a category title | add / open / rename |
| Sticker board | Ctrl+V | add what is on the clipboard to the category you choose |
| Sticker board | right-click a card / rest the pointer on it / Delete | Open, Copy, Delete, Move to, Display / a larger preview / the selected card's file to the trash, or the note deleted (asked first) |
| A notification | click / × | its default action / dismiss |

## 8. Troubleshooting

**A keyboard shortcut does nothing, or does something else.** Another program
or your window manager holds it. Choose another under **UOS-Settings >
Desktop > Keyboard shortcuts**, or free it in the other program's settings:
the desktop takes it at the next change of its own settings, or when it
starts again.

**Two desktops seem to take turns, with slightly different bars.** Only
one UltraDesktop runs for each user. A second start quits, and a newer
build takes over from an older one. A copy older than this rule did not
check for this: sign out and back in once after updating.

**The screen stays empty after signing in (Windows).** Press
**Ctrl+Shift+Esc**, choose **Run new task**, and run
`UltraDesktop --restore-desktop`. If even that does not help, run
`explorer.exe` there to get the Windows desktop for this session. If that
opens a folder window and no desktop, end **ShellAppRuntime.exe** on Task
Manager's **Details** page and run `explorer.exe` again. Then look at
`%LOCALAPPDATA%\UltraCanvas\ShellGuard.log`.

**Windows Settings, or another Microsoft Store app, does not open (Windows,
instead of Explorer).** On Windows 10 that is expected, and the reason the
choice is no longer offered there: switch to **UltraDesktop beside Explorer**
(section 6.3). On Windows 11, look for *ShellAppRuntime* in
`%LOCALAPPDATA%\UltraCanvas\ShellGuard.log`: it says whether the guard
started it at sign-in and whether it came up. Sign out and in again; if it
stays that way, choose **UltraDesktop beside Explorer**.

**I chose "instead of Explorer" but got the Windows desktop, with a message.**
UltraDesktop crashed three times within a minute, or could not start. The
message and `%LOCALAPPDATA%\UltraCanvas\ShellGuard.log` say which. The next
sign-in tries UltraDesktop again. Reinstalling UltraCanvas usually helps; to
stop trying, switch back to the Windows desktop (section 6.4).

**"UltraDesktop instead of Explorer" is missing, or refused.** On Windows 10
it is not offered: Windows' Settings and the other Store apps would not open
without Explorer there (section 6.3). On Windows 11 the switch is made only
when `UltraCanvasShellGuard.exe` is installed beside `UltraDesktop.exe`,
because it is what brings Explorer back if UltraDesktop fails. Reinstall
UltraCanvas.

**Explorer's taskbar has disappeared.** UltraDesktop runs beside Explorer,
which hides Explorer's taskbar. Move the pointer to the bottom edge of the
screen and it slides in. To have it back for good, switch back to the Windows
desktop.

**Win+V opens Windows' clipboard, not UltraDesktop's.** That is expected while
Explorer runs. Use the clipboard button on the right bar.

**The Win key opens the Start menu.** That is expected beside Explorer. Only
instead of Explorer does the Win key open Applications.

**The loudspeaker panel says there is no sound server.** On Linux UltraDesktop
talks to PulseAudio, or to PipeWire's PulseAudio service
(`pipewire-pulse`); install or start one. The icon still shows when
something is playing, which comes from the sound cards directly.

**Sign out, Restart and Shut down are missing from the ⚙ menu.** On Linux
they need logind (systemd) on the system bus; on Windows they appear only
when UltraDesktop runs instead of Explorer - beside Explorer the Start menu
has them.

**Tray icons are missing on Linux, or appear twice.** Only one tray can run
on a session. UltraDesktop hosts the icons when no other desktop's tray
(KDE's, GNOME's AppIndicator extension …) holds the name
`org.kde.StatusNotifierWatcher` when it starts; otherwise that one keeps
them.

**My other monitor shows Explorer's desktop, or the wallpaper is missing
there.** Beside Explorer, the other monitors show Explorer's desktop, unless
you give them bars (section 5). Instead
of Explorer, and on Linux, UltraDesktop covers them with its wallpaper; a
monitor whose wallpaper was closed is covered again within a few seconds.

**The bars are on the wrong monitor.** UOS-Settings > **Desktop** > **Screens and layout** has a
picture of your screens: click one and choose which bars it shows (section
5). At first only the primary monitor has bars: on Linux `xrandr --output <name> --primary` chooses it (your desktop's
display settings do the same), and UltraDesktop moves there within a few
seconds. With the primary on the left of another monitor,
maximised windows may cover the right bar, which lies between the two
monitors: put the toolbar on another edge, or make the right-hand monitor
the primary. The same goes for any bar between two monitors on Linux.

**I can't find the tray icons.** Beside Explorer they are in Explorer's
taskbar; move the pointer to the bottom edge. Instead of Explorer they are
behind the **Other** button of UltraDesktop's info panel; a program's icon
is on the bar itself once its switch *On the bar* is on in that list.

**The taskbar shows no windows.** On macOS that is expected. On Linux, a window
manager has to be running.

**A setting does not seem to take effect.** Settings are saved when you leave
the field or press Return. A page of UOS-Settings says so when a
change could not be saved, and why; its foot names the file. A running UltraDesktop picks them up within a
second.

**Something else.** `UltraDesktop --windows`, `--apps` and `--devices`
(section 9) print what UltraDesktop sees, which helps tell a desktop problem
from a system one.

## 9. Command line

```
UltraDesktop                       open the desktop
UltraDesktop --edge left|top|bottom|right  the taskbar on that edge, for this run only
UltraDesktop --set-layout bars|dock|panel  keep this layout in the settings and exit; a
                                   running desktop changes to it
UltraDesktop --settings <file>     use another settings file
UltraDesktop --windows             print the open windows and exit
UltraDesktop --apps                print the installed applications and exit
UltraDesktop --devices             print what the info panel sees and exit
UltraDesktop --screenshot [file]   capture the screen (default: Pictures/Screenshots)
UltraDesktop --command <name>      ask the running desktop for: applications, clipboard,
                                   snip, lock, tasks or settings
UltraDesktop --use-as-desktop      Windows: beside Explorer from now on, and open it
UltraDesktop --use-instead-of-explorer
                                   Windows 11: instead of Explorer from the next sign-in
UltraDesktop --restore-desktop     Windows: back to the Windows desktop
UltraDesktop --version | --help
```

With `--command` you can put what the desktop does on a key of your own in a
Wayland session, where only the compositor hears the keys: in sway,
`bindsym --release Super_L exec UltraDesktop --command applications`. ULTRA OS's
own session has these keys already.

`--session` and `--shell` are what the sign-in starts UltraDesktop with; you
do not need them yourself.

On Windows, run these at a command prompt in the UltraCanvas folder
(`%LOCALAPPDATA%\Programs\UltraCanvas`), or with that folder on `PATH`. Typed
without an extension, `UltraDesktop …` runs `UltraDesktop.com`, which waits
for UltraDesktop and prints its output. `UltraDesktop.exe …` starts it
without waiting. Task Manager's **Run new task** finds `UltraDesktop` from
anywhere.

## 10. Where UltraDesktop keeps your data

| What | Linux | Windows |
|---|---|---|
| Settings, notes, Sticker board, widgets | `~/.config/ultraos/desktop.json` | `%APPDATA%\ultraos\desktop.json` |
| Pictures pasted onto the Sticker board | `~/.local/share/UltraDesktop/stickerboard/` | `%APPDATA%\UltraDesktop\stickerboard\` |
| The Finnhub key (encrypted) | `~/.config/ultraos/Widgets/` | `%APPDATA%\ultraos\Widgets\` |
| Clipboard history (encrypted) | `~/.local/share/ultraos/clipboard/` | `%LOCALAPPDATA%\ultraos\clipboard\` |
| Screenshots | `~/Pictures/Screenshots/` | `Pictures\Screenshots\` in your user folder |
| The guard's log | — | `%LOCALAPPDATA%\UltraCanvas\ShellGuard.log` |

On macOS the settings are in `~/Library/Application Support/ultraos/`. Where
`XDG_CONFIG_HOME` or `XDG_DATA_HOME` is set, the settings or the clipboard
history are under it.
