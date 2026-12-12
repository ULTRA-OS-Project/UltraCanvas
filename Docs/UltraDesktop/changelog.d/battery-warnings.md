- **The desktop warns when the battery runs low.** The battery's icon
  turned red below 25 % and that was all: nothing said so, and UOS-Settings'
  Info bar page promised a warning that did not exist. When the battery, not
  charging, has fallen to 25 % a notification now says "Battery low: 25%"
  with what to do and a *Battery details...* button; at 5 % a second,
  "Battery almost empty: 5%", takes its place with the red stripe of a
  critical notification and stays until it is closed or the battery
  charges. Each comes once in a discharge, also with the battery's icon
  hidden. The battery panel says the same while the battery is at a
  warning level.
- **The two warning levels can be chosen.** UOS-Settings > Desktop has
  *First battery warning* and *Second battery warning*, each at one of a few
  levels or *Off* (`batteryLowPercent`, `batteryCriticalPercent` in
  `desktop.json`); *Battery warnings...* on the battery's right-click menu
  opens the page, and a running desktop follows a change at once. The
  battery's icon is red from the first level down - at 25 % itself, where it
  was red only below it.
