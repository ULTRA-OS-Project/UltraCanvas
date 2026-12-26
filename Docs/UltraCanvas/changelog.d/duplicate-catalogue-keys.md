- **`check_locale_catalogues.py` fails on a key a catalogue holds twice.** Two
  branches that each add the same text to a catalogue that is not in sorted
  order merge without a conflict into a file with both lines. A JSON parser
  keeps the later entry and says nothing, and so does `UltraLocalisation`, so
  the earlier line is a translation nobody sees: 29 standard catalogues held
  "Interlaced" and "RLE compression" twice, 9 of them with two different
  translations, and no check said so. The finding names both texts;
  `python3 scripts/locale_gaps.py dedupe` removes the earlier entry of every
  such pair (the file otherwise as it was) and prints the pairs that
  differed. The English catalogues are held to it too.
