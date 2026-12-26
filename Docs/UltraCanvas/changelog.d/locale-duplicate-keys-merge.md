- **A key a locale catalogue holds twice no longer loses a translation
  unseen.** A JSON parser keeps the later of two entries with one key and
  says nothing, and `locale_gaps.py merge` rewrote such a catalogue from its
  parsed form - so adding one text to the German standard catalogue replaced
  "Zeilensprung" with the untranslated "Interlaced", which the file held
  twice.
  - `check_locale_catalogues.py` reports a key held twice, in every language
    and in the English catalogues, with both texts.
  - `locale_gaps.py dedupe` removes the earlier entry of each pair, keeping
    the file otherwise as it was, and prints the pairs that differed.
  - `locale_gaps.py check` and `merge` refuse a language whose catalogue
    holds a key twice, name both entries and leave the file untouched; after
    `dedupe` (or removing one entry by hand) the merge goes through.
