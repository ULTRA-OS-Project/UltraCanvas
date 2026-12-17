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
