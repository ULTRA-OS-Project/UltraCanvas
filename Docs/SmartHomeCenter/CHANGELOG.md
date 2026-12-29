#### 2026-12-25 *0.1.5*
- **A door lock speaks of doors.** Its Lock / Unlock buttons and its
  "Locked" state no longer borrow the wording UltraCanvas uses for locking a
  screen or a file (German "Gesperrt", Spanish "Bloquear", Russian
  "Заблокировать"): they are texts of their own, and in Catalan, Hungarian,
  Italian, Polish, Portuguese, Romanian, Russian, Spanish and Ukrainian the
  lock's words now say lock and unlock a door ("Trancar", "Запереть",
  "Încuiere"), in the scene actions and the Home page's door count too.

#### 2026-12-17 *0.1.4*
- **The demo home speaks your language.** Its devices, rooms, scenes and
  automations take the names of the language SmartHome Center is in (in
  German: Deckenleuchte, Wohnzimmer, Gute Nacht ...), and switch with it. A
  name you gave one yourself stays. The English names still find them, so
  `--select "Hallway motion"` and `--scene "Good night"` work in any language.
- **Long words are no longer cut off.**
  - The figures across the top of Home ("Alle verriegelt") take a second
    line when the card is narrow.
  - In a device's details, the captions' column is as wide as its longest
    caption ("Zuletzt gesehen"), and long values ("Simuliert (Demo-Zuhause)")
    wrap. The details list no longer loses its last row.
  - A device's history title, and the sentence under "No history yet", wrap.
  - Scene cards grow with their summary, and Edit sits beside Delete as an
    icon, so Run, Edit and Delete fit the card in any language.
  - On Rooms, the "Move selected to" row wraps instead of running off the
    edge.
- **A device's page has tabs.** Beside History, a device shows the tabs that
  apply to it: **Linked devices** (link a sensor or switch to a light, plug or
  switch so it switches it directly, with no hub in between, and unlink it),
  **Shared with** (the other apps and hubs that control the device too, each
  with a Remove button) and **Device settings** (read the settings the device
  keeps itself, and change one within its range; a setting the device does
  not list is read by its number).
- **Replace a device that stopped answering.** A device that no longer answers
  shows a banner with "Replace with a new device": the new one, put in pairing
  mode, takes the old one's place and keeps its name, room, scenes and
  automations.
- **SmartHome Center speaks every language UltraCanvas has.** Its texts now
  come in 28 more languages beside English and German (Arabic to
  Traditional Chinese; Brazilian Portuguese takes the Portuguese one). They
  are machine drafts, marked so in each catalogue, and want a reader who
  speaks the language.
- **Words that meant something else are fixed.** A smoke or CO alarm with
  nothing to report said "Clear" as in *erase* (German "Leeren"); a door
  lock's kind was "Lock" as in *to lock*; a person at home showed the Home
  page's name (German "Start"); the Home page itself was called "home folder"
  in eight languages; and the blind's Open button and its Open state shared
  one word, so one of them read wrong (German "Öffnen" for the state). Each
  has a text of its own now.
- **The demo home's getting-started guide has three steps, not four.** The
  rooms step offered the demo's own rooms ticked and greyed out, with nothing
  to do but wonder why they would not untick: the demo home's rooms are the
  demo's. In the demo home the guide now goes welcome, where, radios.
- **A room the home has already says why it stays ticked.** On the rooms step
  of a real home, the greyed-out box of an existing room has the tooltip
  "Already in the home: remove it on the Rooms page."
- **Getting started has a stepper.** The steps are named across the top of
  the card (Welcome, Location, Rooms, Radios), the current one marked and
  those done ticked, in place of "STEP 1 OF 4". Click a step already done to
  go back to it; going forward still checks the location typed.
- **A number typed with something after it is refused**, not read as the
  number at its front: a latitude or longitude ("52.52x") on Getting started
  and in Settings, and the phones' port in Settings ("8765abc"). A comma for
  the dot still works.
- **Getting started: a room added there shows as in the home** when you go
  back to the rooms step, like the rooms the home had already.
- **A fuller application icon.** The blue plate left a 12 px margin on every
  side of its 256 px square and the house sat small inside it, so on a taskbar
  SmartHome Center's icon looked smaller than its neighbours'. The plate now
  fills the square and the house and its signal arcs are drawn about a seventh
  larger (`media/appicon/SmartHomeCenter.svg`, and the PNG rendered from it,
  which the window, the taskbar, the Windows executable and the Linux desktop
  entry all use).
- German translation (`media/locale/de/SmartHomeCenter.json`): a machine-made first draft of all 359 SmartHome Center strings, marked as not yet reviewed. The words the app shares with other programs were already German; the app's own pages now are too.
- "Power" in the Energy table and chart is now its own string ("reading|Power"), so it can be translated differently from the Power switch on a device.
- **A KNX installation can be imported.** Settings has a KNX block under
  Radios: the gateway's address, for one the search does not find, and
  "Import group addresses…" for the ETS export (CSV, XML or `.knxproj`). The
  installation's lights, blinds, thermostats and sensors then appear in their
  rooms. Hidden in the demo home.
- **"1 rooms" reads "1 room".** Each count on the Devices page has its own
  plural.
- **Matter devices can be added.** *Add device* asks for a Matter device's
  setup code (the 11 or 21 digits on it or its box, or the text under its QR
  code); leaving it empty searches with the radios as before. Added from the
  demo home, the device goes into this computer's own Matter fabric and
  SmartHome Center opens the real home with it the next time it starts.
- **Matter and Thread rows say what they are waiting for.** In the radio
  list on the first run and in Settings, Matter reads "No devices yet" until
  one is added and Thread "No border router found" until one answers on the
  network, instead of "Needs the Matter SDK" and "Needs OpenThread".
- **The demo home still opens when nothing real is there.** Matter needs no
  adapter, so it would always start; it counts as the home's radio only once
  it has a device.
- **Texts that wrap no longer lose their last line.** A paragraph was given
  a fixed height of its line count times a line that was too short, so on the
  first-run card "No radio adapter was found…" and the note under *Where is
  the home?* stopped halfway through their last line. A paragraph is now as
  tall as its wrapped text, on the first-run steps, the device and scene
  pages and Settings alike.
- **The first-run card grows with its step.** It was a fixed 640 × 520, so a
  step whose texts took more room than that (now that they are as tall as
  they need) would have spilled out of it. It keeps 520 as its least height,
  so the buttons do not jump between short steps, and grows when a step
  needs more.
- **Zigbee and KNX are part of SmartHome Center.** The radio list on the
  first run and in Settings said "Not in this build" for every protocol: the
  backends were left out of the build. Zigbee (through a USB stick) and KNX
  (through an IP gateway) are in now and read "No adapter found" until a stick
  is plugged in or a gateway answers on the network, then "On" - and the home
  is then the real one, not the demo. Matter, Thread and Z-Wave still read
  "Not in this build". A start with no gateway on the network takes up to
  0.8 s longer, the time the gateway search waits for an answer.
- **Arrivals and departures show in Activity** as "Presence" (someone came
  home or left, from whatever reports it to the home).
- **"—" until a device reports.** A thermostat that has not reported its
  temperature or a blind that has not said where it is shows "—" on its
  tile, in the inspector and on the Device page, not 0.0 °C or 0 %.
- **The Network page shows the mesh as the routers measured it.** Each
  device hangs under its parent, with this computer's adapter at the root;
  each link carries how well the two hear each other (0-255), coloured
  strong, fair or weak. *Measure links* asks again. A radio that keeps no
  tables keeps the guessed links, in grey.
- **Settings: Who is home.** A home / away switch per person, with since
  when, and adding and removing people.
- **Settings: phones can say who is home.** Turn on *Let phones say who is
  home*, then give each phone the shortcut address (or set up OwnTracks with
  the address and token shown). Arrivals and departures then reach the home
  over your home network; the last request is shown under it.
- **Text sizes follow the theme.** Every text had a size of its own design
  (13, 14, 22, 24 points ...), larger than the desktop's interface font and
  deaf to its text scaling. Texts now take the theme's text roles - small,
  caption, body, heading, title - from the desktop's interface font size and
  its text scale (Windows "Text size", GNOME's text scaling), and change with
  them at once. On Linux with the bundled Ubuntu 12 the window's text is
  about a fifth smaller; labels, cards and setting rows are as tall and as
  wide as their text, so a larger scale or a longer translation fits.
- **SmartHome Center speaks the reader's language.** Its 358 own texts go
  through the translation catalogue (`media/locale/en/SmartHomeCenter.json`)
  and its everyday words come from the standard set, so they are translated
  wherever the standard set is (*Geräte*, *Helligkeit* ...). Dates, times and
  numbers are in the person's regional settings (*Montag, 14. Dezember 2026*,
  *19,4 °C*, *2:05 PM*). Sentences with a number are whole sentences per
  language, with plural forms. The application's own catalogue has no
  translations yet. Left in English on purpose: the demo home's device,
  room and scene names (they are data, and looked up by name), the command
  line (it runs before the language is loaded), and `--csv` output.
- **The radio list says "No adapter found" in the demo home too** for a
  backend the build carries: it said "Not in this build" when the program
  was started with `--demo`, since no backend had been built.
- The main window now fits the screen it opens on: on a 1280×800 display it opens at 1240×710, centred, instead of 1360×860 with the inspector cut off. The minimum height is now 680.
- On a narrow window the four home stat cards and the two energy stat cards wrap into two rows, and the scene buttons wrap onto a second line instead of being squeezed.
- **Z-Wave is in the standard build.** Its row in Settings and in the
  getting-started guide reads "No adapter found" until a Z-Wave USB stick is
  plugged in, then "On".
- **Z-Wave door locks can be added with their keys.** When a lock (or an
  alarm keypad) joins with S2 security, SmartHome Center asks for the 5-digit
  PIN printed on it and shows the rest of its key, to check against the label
  before typing. With the right PIN the lock gets the home's keys and can be
  locked and unlocked; Cancel adds it without them, and the activity log says
  its secure functions will not work. Older S0 locks need no PIN.

#### 2026-12-13 *0.1.3*
- **A dark look.** Under a dark desktop, or with Settings > Theme set to
  Dark, SmartHome Center kept its light canvas, white cards and pale tiles.
  The window, the sidebar, the device tiles and their tints (lit, heating,
  open, alarm), the stats, the inspector, the scene cards and the editor,
  the tables, the two charts (ground, grid, axes and labels), the switches,
  sliders, fields and buttons now take the theme's colours under a dark
  look, and the whole window changes at once when the look does - also back
  to light, which no longer loses the design's colours after a change. On
  the Network page the map's ground, its legend, the layout selector and
  the count follow as well; the device cards the map shows when zoomed in
  are the SmartHome module's and stay white. The light look is unchanged.

#### 2026-12-12 *0.1.2*
- **A theme of its own: System, Light or Dark.** A Theme card on the Settings page. System follows the desktop, Light and Dark hold for SmartHome Center alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-10-22 *0.1.1*
- **A Network page.** The navigation gains *Network*: the module's map of
  the radios (`SmartHomeNetworkTopology`), every device a card with its
  icon, name and room, linked to a router of its radio - in its own room
  where there is one. Force, radial and tree layouts, a filter by radio,
  no card on another; zoomed far out the devices show as their icons, named
  on hover. Double-click a device, or choose it and *Open device*, for its
  page. `--page network` opens on it.
- **Devices look as they do in the module's widgets.** The icon is the
  module's choice (`SmartHomeDeviceIconName`): a plug called "TV" shows a TV,
  the fridge a fridge, the kettle a kettle, a garden gate a gate; it sits
  white on a round disc of the device's category colour on the tiles, in the
  inspector and on the device's page.
- The app links the module's widget library (`SmartHomeUI`) for the two.
- The app hears the module through a listener (`SmartHomeAPI::AddListener`)
  rather than its single callbacks, so a `SmartHomePanel` in the same
  process no longer takes them over.
- **Rooms, a page per device, Scenes, Settings and a first-run guide** -
  proposal phase 1. The navigation gains Rooms, Scenes and Settings.
  - *Rooms*: the home's rooms with their device counts, the chosen room's
    devices; add, rename and delete rooms, move a device to another room.
    Rooms are the module's now (`SmartHomeAPI::GetRooms`), so they and
    every move are kept in the home's data file.
  - *Device*: opens from the inspector ("Open device page"), a double-click
    in Devices or Rooms: its controls, every detail the backend gives, the
    last 24 hours of its readings as a line chart, and its name, room and
    removal.
  - *Scenes*: a card per scene to run, edit or delete; an editor with the
    actions in order and a row to add one (a device, what to do, a value);
    *Capture current state* starts a scene from the devices as they are.
    Home's scene buttons come from the home's scenes.
  - *Settings*: where the home is, with today's sunrise and sunset; the data
    file and *Export a backup*; which radios this build carries.
  - *Getting started*: welcome, location, rooms to tick from a suggested
    list, radios - on the first start of a home (`--first-run` shows it any
    time).
- **The command line acts on the home.** `--set <device> <attribute>=<value>`
  (on, brightness, colorTemp, target, mode, locked, position), `--scene
  <name|id>`, `--history <device> [--since 24h] [--csv]`, `--log [--since
  1h]` and `--list --csv`; each starts the home, does one thing and exits.
  `SmartHomeCenterCliTest` checks them on the demo home with no display, in
  CI.
- `--page` takes rooms, scenes, settings and device (with `--select`).

#### 2026-10-20 *0.1.0*
- **First version: SmartHome Center, the home control window, on the demo
  home.** A navigation column (Home, Devices, Energy, Activity) beside the
  page. *Home* shows the inside temperature, the lights that are on, the
  locks and the power drawn across the top, four scenes (Good morning,
  Evening, Away, Good night), then every room with a tile per device - a
  switch on the tile for whatever switches, the reading for whatever
  measures - and the selected device's controls and details on the right:
  brightness and colour temperature for a light, target and mode for a
  thermostat, position for a blind, lock and unlock. *Devices* is the whole
  home as a table, *Energy* the metered plugs live, *Activity* what
  happened and when. A leak or smoke alarm puts a red banner over Home.
  The Energy page is the framework's bar chart run sideways, one row per
  plug drawing power, biggest at the top, on an axis marked at whole watts;
  idle plugs are left out and counted under the title, and when every plug
  is idle the chart says "Nothing is drawing power" instead of bare axes.
- **The demo home.** With no radio enabled the window opens the simulated
  home of the SmartHome module (30 devices in 8 rooms), says so in a panel
  under the menu and in every device's details, and offers three events to
  stage: motion in the hallway, the patio door opening, water under the
  sink. *Add device* pairs a new simulated device after a few seconds.
- **The home is kept, and automations run.** The window opens the
  module's store (`smarthome.db` in the per-user data directory under
  `ULTRA/SmartHome`, `smarthome-demo.db` for the demo home, so simulated
  devices never mix with a real home): scenes and automations survive a
  restart. The demo home starts with five automations - a water leak switches
  the kettle and towel rail off and says so, smoke turns the hall light on,
  motion lights the hall for two minutes, a patio door open for ten minutes
  is reported, and the Evening scene runs fifteen minutes before sunset. What
  they do shows in Activity with why they ran.
- **Command line.** `--list` prints the home room by room and exits;
  `--page` and `--select` open the window on a page and a device.
