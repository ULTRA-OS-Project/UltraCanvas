- **`check_locale_catalogues.py` names a text that moved into a shared set.**
  When a second program comes to use a text one application had alone, the
  extractor moves it to the standard set (or a base set) and lists it under
  the application's `@inherited`; the application's translated entries are
  then keys nobody reads. The check reported them as `not in the English
  source catalogue`, the same words as for a text the source dropped - and
  that is how `main` went red on 2026-12-16 with 30 findings for "Pinned"
  after two pull requests that were each green. The finding now reads `is
  now a text of the standard set, shared with other programs` and names the
  two repairs: remove the entry, or give the application's text its own
  `TrC` entry and rename the key in every language. `AGENTS.md` and the
  localisation proposal describe the case.
