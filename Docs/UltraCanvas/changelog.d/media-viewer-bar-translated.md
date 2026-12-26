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
  with GNOME Fonts, LibreOffice's Character dialog and Qt's font dialog,
  and then with Apple's Font Book help and Microsoft's font pages. 22 of 29
  languages already used a word those do; Swedish, Polish, Greek, Japanese,
  Korean and Norwegian now use their word for a font style ("Stil", "Styl",
  "Στιλ", "スタイル", "스타일", "Stil"), as FontFinder's "Styles" row
  already did. Danish "Snit" is on none of the pages read and stays until a
  Danish reader decides.
- **The video player's placeholder text is centred.** "Buffering..." was
  drawn 50 px left of the stage's middle, which centred the English and
  nothing longer.
- **The whole media viewer reads in the person's language.** After the
  information bar, the rest: the toolbar's tooltips and its dropdowns (the
  slideshow transitions, "Fit"), the adjustment captions, the Details pane
  (its headings, 57 row labels and their values), the mail view's own words
  (From, To, Date, Attachments, Save), every error and note ("Failed to open
  document: ...", "Saved: ...", the unlock and attachment dialogs), the
  file-dialog filters, and the video player's "Buffering..." and "No video
  loaded" - about 300 call sites, 197 new standard texts in all 30
  languages. Sentences that were put together from pieces are one text
  each, so a translator sees the sentence; counts take the language's
  plural forms ("1 frame", not "1 frames"); sizes in the pane use
  `FormatFileSize` like the bar. Format and codec names, units and the
  file's own metadata stay as they are.
  - A dropdown's callback no longer compares the chosen text with an
    English literal: the transition box maps the choice by its position,
    the zoom box compares with the translated "Fit".
  - Words that mean something else elsewhere have their own entries
    (`codec|Profile`, `book|Publisher`, `picture|Dimensions`, `work|Title`,
    `details|Repair`, `size|{0} of {1}`). 27 texts the viewer now shares
    with applications ("Saved: {0}", "Pages", "Gamma", "(no subject)" ...)
    moved into the standard catalogue with each language's translation.
