- **Names with accents are sorted with their letter.** "Übersetzer" came after
  "Zoom" in every sorted list: names were compared by the codes of their
  characters. They are now in the order of the interface's language - ü with u
  in German, å ä ö after z in Swedish, ł after l in Polish - in
  `UltraCanvasListSortFilterProxy`, `UltraCanvasTreeView`,
  `UltraCanvasFilerWidget`, the folders of the file dialog, the alphabetical
  list of tabs, the installed applications, the removable drives, the Wi-Fi
  networks and Bluetooth devices, the message centre's messengers and Zulip's
  contacts. Names without accents keep the order they had.
- **`UltraLocalisation::CompareText` and `CompareNatural`** compare two names for
  such a list; the second takes a number for what it is ("Part 2" before
  "Part 10").
