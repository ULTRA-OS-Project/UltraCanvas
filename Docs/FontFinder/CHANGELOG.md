#### 2027-01-02 *0.1.6*
- **A lost connection is explained in the system's language** when a font
  mirror cannot be reached, no longer in the network library's English.

#### 2026-12-31 *0.1.5*
- The font cards fill the width beside the scrollbar, however wide it is.

#### 2026-12-16 *0.1.4*
- **19 texts that were English in 28 languages are translated** (German
  had them): the file-information rows and the card settings.

#### 2026-12-13 *0.1.3*
- **A font with nothing to see says so.** A family whose preview has no ink
  at all (Adobe Blank, made to draw nothing) shows *This font has no visible
  characters.* on its card instead of an empty space, and its page explains
  why such a font exists and leaves out the empty samples.
- A short list - a search with a few results - keeps its cards together at
  the top: the empty height below was shared out among the rows, opening
  gaps between them.
- A click anywhere on a card opens the family's page, the drawn name
  included: a family not yet on this computer shows its name as a picture
  from the mirror, and that picture kept the click for itself. The same holds
  for the suggestions under *Goes well with*.
- With a family's page open, a lone column of cards no longer runs on under
  the page. The cards are fitted to the width the grid really has once it is
  laid out: less the scrollbar when there is one, the whole width when the
  list is short enough to need none.
- A family not yet on this computer is shown as large as one drawn as text:
  its preview strip is scaled so its letters match the sample size (it was
  fitted into a box about a fifth smaller, and shrunk again when the name was
  long). A name too long for the card is cut at the end, as text is.
- The cards' list, a family's page and the comparison show their scrollbar
  only when there is something to scroll: it was always there, taking its
  width from the cards even for a single family.
- **Shorter cards**: Install (Update, Remove) sits at the card's top right
  beside the name, with the green *Installed* badge before it for a family
  FontFinder installed; the row of its own under the sample is gone, so a
  card is only as tall as its name and its sample. The suggestions under
  *Goes well with* carry *Compare* there too.
- **A family's page shows the figures and signs** under the alphabet, each
  group on a line of its own: `0123456789 ,;_<>=?` and
  `°!"§$%&/(){}[]+-~€@|`.
- **An info button** beside the page's close button: where the family comes
  from (its original project and the google/fonts folder it was published
  in), its designers, licence and date, and each file with its outlines,
  PostScript name, size, original address and SHA-256.
- **Display > Cards show**: your text or the font's name. With the font's
  name the cards keep their names while you type, and the family's page
  shows your text. Kept for the next start.

#### 2026-12-12 *0.1.2*
- **A theme of its own: System, Light or Dark.** Display > Theme under the filters in the left column. System follows the desktop, Light and Dark hold for FontFinder alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-06 *0.1.1*
- **Goes well with**: a family's page suggests up to four families to set
  beside it. A display or handwriting face gets text faces for the body; a
  serif gets sans serifs, a sans serif gets serifs, and either gets one
  display face for headings. A partner must cover the family's writing
  systems. Its sister family comes first (Liberation Serif and Liberation
  Sans, Noto Serif JP and Noto Sans JP), then one by the same designer, then
  text faces with italics and several weights. A click opens the partner's
  page.
- **Side by side**: *Compare* on a family's page puts it in a comparison of
  up to four families. *Compare* on a suggestion puts the two side by side at
  once. The comparison takes the grid's place, one column per family: your
  sample text in each weight and in italic, and the alphabet. Families not
  on this computer are downloaded to draw them, as on their page. A bar
  above names the families, with *Back to all fonts* and *Clear*.
- After a change of the sample size, typing in the sample field updated the
  cards but no longer the family's page; it updates both again.

#### 2026-12-05 *0.1.0*
- **FontFinder: openly licensed fonts that are not on this computer yet.**
  The fonts come from our own font mirror (`Server/FontMirror`), not from
  the sites they were first published on: a preview or an install tells
  only our server, the list is signed, and every file is checked against
  its SHA-256 before it is shown or installed.
- **Browse**: every family as a card with its name drawn in itself, by
  category (serif, sans serif, display, handwriting, monospace) in the side
  bar, by script, variable fonts only, the installed ones hidden; by name
  or the newest first; a search over names and designers.
- **Try it**: type your own sample text and set its size; a family's page
  downloads its regular style into the cache and shows the text in it, in
  every weight, before anything is installed.
- **Install** for you alone, without administrator rights
  (`UltraCanvasUserFonts`): the family is in every program you start next,
  and in FontFinder at once. **Remove** takes away exactly the files
  FontFinder installed, never a font installed another way. **Update**
  replaces a family FontFinder installed when the list has a newer version.
- **The licence** of each family (SIL Open Font License, Apache, Ubuntu
  Font Licence) is on its page, with the full text.
- The list is kept, so the next start shows the fonts at once and works
  without the network; it is refreshed in the background.
