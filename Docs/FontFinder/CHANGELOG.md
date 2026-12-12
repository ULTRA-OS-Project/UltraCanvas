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
