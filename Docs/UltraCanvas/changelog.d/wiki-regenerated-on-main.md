- **The wiki's element reference is regenerated on main.** Its pages
  (`Docs/Wiki/Elements/`, `Groups/`, the element and callback indexes, the
  sidebar and the counts on Home) are read from the headers by
  `scripts/generate_wiki.py`, but only a pull request whose author reran the
  script updated them: 56 had fallen behind, and five elements had no page.
  `llms-regenerate.yml` now also runs the wiki generator, on a change to
  `Docs/` or to a header under `UltraCanvas/include`, `Plugins`, `dialogs` or
  `SmartHome`, and commits the pages with `llms.txt`. A branch need not
  carry them; `check_pr_overlap.py` reports a conflict in a generated page
  as generated, not as a real one.
  - The job's first run stopped at once, and with it the regeneration of
    `llms.txt`: `generate_wiki.py` had a backslash inside an f-string's
    expression, which Python 3.12 accepts and the runner's Python 3.10
    refuses. The line is rewritten, and `scripts/tests/test_scripts_compile.py`
    compiles every script under `scripts/` in the source checks, which run
    on the same Python.
