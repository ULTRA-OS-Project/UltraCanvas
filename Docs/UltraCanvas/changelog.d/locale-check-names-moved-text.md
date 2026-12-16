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
- **`locale_gaps.py merge` keeps a catalogue's order.** The translated
  standard catalogues are not in the extractor's order (other tools append
  to them), and the merge sorted a file whole: about 1,000 moved lines per
  language to add seven texts, for every other branch to merge around. A
  file that is out of order now keeps its order, and each new key goes in
  after the key it sorts behind; a file in order is written in order, as
  before. Writing a file also drops a key it holds twice - 29 standard
  catalogues had "Interlaced" and "RLE compression" twice after two
  branches each added them - keeping the later entry, the one the program
  already read.
