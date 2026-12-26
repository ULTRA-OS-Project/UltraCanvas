- **The media viewer's information bar reads in the person's language.** Its
  line was built from English literals: what the file is (VIDEO, FONT,
  PRESENTATION, DRAWING, SHEET ... - 13 tags), "password-protected",
  "unlocked", "page 3 / 12", "25 fps", "24-bit", "Mono" / "Stereo" / "4
  channels", "no audio", "DAMAGED: cut short" with its four reasons, "cannot
  decode - ...". They go through `Tr`, `TrC`, `TrN` and `TrF`, translated in
  all 30 languages, and file sizes use `UltraLocalisation::FormatFileSize`
  ("7,5 Mo" in French). "PDF" and "HTML" stay as they are. The Details pane
  is unchanged.
  - The sound-channel words have their own entries (`sound channels|Mono`):
    the demo's "Mono" names a one-colour palette. "{0} fps", which UltraSnip
    had alone, is a standard text now and its translations moved with it.
- **The word for a font's face, checked against other software.** "Face 2"
  for an unnamed face of a collection was compared, language by language,
  with GNOME Fonts, LibreOffice's Character dialog and Qt's font dialog. 22
  of 29 languages use the word those do; Swedish, Polish, Greek, Japanese
  and Korean now use their word for a font style ("Stil", "Styl", "Στιλ",
  "スタイル", "스타일"), as FontFinder's "Styles" row already did.
