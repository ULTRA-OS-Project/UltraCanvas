- **The info bar no longer fills up with every program's tray icon.** Where
  the desktop hosts the tray, each program that has an icon got a place on
  the bar by itself. Now only the icons the person puts there are on the
  bar; the others wait behind an **Other** button, the first of the info
  panel's icons, which opens a small panel with a row for each program
  (`UltraDesktopTrayPanel`): a click on the row is a click on the icon, a
  right click opens the program's menu, and the switch *On the bar* gives
  the icon a place of its own on the bar or takes it back (`trayOnBar` in
  `desktop.json`). No icon is on the bar to begin with; the button shows
  only while an icon waits behind it, and carries the marker of a balloon
  such a program shows where no toast draws it.
- **Tray icons on the bar stand above the services again when the Email
  icon is hidden.** A new icon was put "before Email", so without that icon
  it landed under the services, at the bar's foot. It now goes before the
  first service that is shown.
- **The organiser's icons stand closer together.** The desktops, the
  Sticker board, the notes, the widgets, UltraClipboard, Snip and UltraToDo
  were 6 px apart, the info panel's icons under them 2 px; the organiser's
  are 2 px apart too, in every layout.
