- **The Bluetooth panel's row says what is being done to its device.** While
  a device is paired, connected, disconnected or removed, its info line reads
  "Keyboard · connecting..." (pairing..., disconnecting..., removing...), as
  the Wi-Fi panel's row of the network being joined does; before, only the
  status line at the foot of the panel said so. Translated in every language
  the desktop has.
- **A failed *Safely remove* says so in a warning dialog.** The USB panel
  wrote the reason only into the small line at its foot, and dropped it when
  the panel had closed before the drive answered - a drive that could not be
  unmounted then looked removed. The reason now comes in a warning dialog
  over the panel, or over the desktop when the panel has closed
  (`UltraDesktopPopupPanel::Warn`, as in the Wi-Fi and Bluetooth panels).
- **The USB panel's drive rows show their whole info line.** A drive's size
  and mount point shared the row with *Safely remove* and were cut off where
  the button began. They now stand under the name and the button at the row's
  whole width (`MakePanelRow`), the status line grows with its text from two
  lines up to five (`MakePanelMessage`), and while one drive is being removed
  the other rows' buttons are grey.
- **Wi-Fi and Bluetooth failures are in the desktop's language.** The reasons
  the panels and their warning dialogs show ("Could not join HomeNet - is the
  password right?") and a Bluetooth device's kind ("Headphones") came from
  the framework in English whatever the language; they are translated now
  (see the framework's changelog).
