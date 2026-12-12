- **The whole program is translatable.** The block editor, the start window,
  the media library and the messages the engine reports (a site that cannot
  be opened, saved, published or uploaded; what a check finds; an import's
  warnings) go through `Tr` like the website editor's: 255 texts in the
  English catalogue `media/locale/en/UltraPress.json`, on the base sets
  *Web* and *Text*, so that 44 of them - Publish, Draft, Hero, Bulleted
  list, Cancel - are already translated in every language. A block type's
  title and description, a page's status and a new block's sample text are
  shown in the program's language; the names in the site's files (`hero`,
  `draft`) stay as they are.
  - The command line, the console's diagnostics, the starter site and
    everything written into a published page stay as written: they are a
    terminal's and the site's, not the window's.
- **Fixed: UltraPress never found its catalogue.** The application started
  its localisation under the path it was run by (`argv[0]`) where a name is
  expected, so `media/locale/<language>/UltraPress.json` was looked for
  under a name no file has. It starts as `UltraPress` now.
