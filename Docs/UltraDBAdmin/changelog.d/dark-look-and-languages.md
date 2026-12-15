- **A dark look.** UltraDBAdmin follows the desktop's light or dark look -
  or the one chosen in `Appearance.conf`, or for UltraDBAdmin alone in
  `Appearance.UltraDBAdmin.conf` - and changes with it while open, without a
  restart. The dark look is the framework's dark greys with the app's blue
  for the accent; the cards, the tree, the lists, the splitters, the SQL
  editor, the Relations diagram (its dark theme), the Server tab's charts,
  a production connection's red and every status and error line change
  with it. The light look is as it was, except that the tree's selected row
  now has dark text on its pale blue, where it had white that could hardly
  be read.
- **In the person's language.** Every text the window, its dialogs and the
  engine's messages show goes through UltraLocalisation (`Tr`), in the
  language the desktop is set to (or `Language.conf`'s), with plurals by the
  language's rules. The English catalogue is `media/locale/en/UltraDBAdmin.json`;
  machine drafts in 29 other languages are beside it, marked as not yet
  reviewed. SQL, names from the database, what a server says, and the content
  of the files the app writes (dumps, exports) stay as they are.
- **Button bars that fit any language.** A bar's buttons that do not fit on
  its line go on to a second one, where they ran past the edge before: at the
  default window width German, French, Russian, Hungarian, Greek, Dutch and
  Ukrainian put Browse's Commit button out of reach. English, which fits, is
  laid out as it was.
