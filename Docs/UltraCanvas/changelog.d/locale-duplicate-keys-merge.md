- **`locale_gaps.py merge` no longer loses a translation to a key the
  catalogue holds twice.** It rewrote the catalogue from its parsed form,
  which keeps only the later of two entries with one key: adding one text to
  the German standard catalogue replaced "Zeilensprung" with the
  untranslated "Interlaced" the file held twice. `check` and `merge` now
  refuse a language whose catalogue holds a key twice, name both entries and
  leave the file untouched; after `locale_gaps.py dedupe` (or removing one
  entry by hand) the merge goes through.
