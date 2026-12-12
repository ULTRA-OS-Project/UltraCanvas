- **The Bluetooth panel's device rows show their whole info line.** A
  device's kind and battery ("Headphones · battery 80%") shared the row
  with *Disconnect* and *Remove* and were cut off where the buttons began,
  as the Wi-Fi panel's were. The line now stands under the name and the
  buttons at the row's whole width; both panels build their rows from one
  place (`MakePanelRow`, `UltraDesktopPanelRow`).
- **A Bluetooth change that fails says so in a warning dialog.** A device
  that did not pair or connect, Bluetooth that did not switch, a search that
  did not start: the reason stood only in the small line at the foot of the
  panel. It now comes in a warning dialog over the panel, which stays open
  under it, or over the desktop when the panel has closed meanwhile
  (`UltraDesktopPopupPanel::Warn`, which the Wi-Fi panel uses too). A
  pairing the person refuses in the panel's own prompt raises none.
- **The status line of the Wi-Fi and Bluetooth panels is no longer cut
  after two lines.** It is as tall as its text, from two lines up to five,
  and the list above gives it the room; a text longer still is also the
  line's tooltip.
- **"connecting..." in the Wi-Fi panel is translated** in every language
  the desktop has, not only in German.
