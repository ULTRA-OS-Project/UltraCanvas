- **The wiki's element reference is regenerated on main.** Its pages
  (`Docs/Wiki/Elements/`, `Groups/`, the element and callback indexes, the
  sidebar and the counts on Home) are read from the headers by
  `scripts/generate_wiki.py`, but only a pull request whose author reran the
  script updated them: 56 had fallen behind, and five elements had no page.
  `llms-regenerate.yml` now also runs the wiki generator, on a change to
  `Docs/` or to a header under `UltraCanvas/include`, `Plugins`, `dialogs` or
  `SmartHome`, and commits the pages with `llms.txt`. Its first run, on this
  change, brings them up to date. A branch need not carry them;
  `check_pr_overlap.py` reports a conflict in a generated page as generated,
  not as a real one.
