- **The Wi-Fi panel asks for a password under the network's name.** *Connect*
  on a new network that needs a password opened the password field at the
  foot of the panel, under the whole list and away from the network it was
  for. The field now opens in the list, directly under that network's name,
  in one frame with it, with *Join* and *Cancel* beside it; the list
  scrolls so that it shows, and stands still while a password is typed.
- **A Wi-Fi change that fails says so in a warning dialog.** A wrong
  password, a network out of reach, Wi-Fi that did not switch on or off, a
  network that was not left or forgotten: the reason stood only in the small
  line at the foot of the panel, easy to miss, and was lost when the panel
  had been closed while the network was still being joined. It now comes in
  a warning dialog over the panel, which stays open under it
  (`UltraDesktopPopupPanel::HoldOpen`), or over the desktop when the panel
  has closed. After a wrong password the field is back under the network
  for another try.
- **A network's signal and state are no longer cut off beside its
  buttons.** The line under a network's name ("82% signal · WPA2 ·
  connected") shared the row with *Disconnect* and *Forget* and ended in
  "co…" where they began. It now has a line of its own under the name and
  the buttons, at the row's whole width, and the network being joined says
  "connecting..." there until it is joined or has failed.
