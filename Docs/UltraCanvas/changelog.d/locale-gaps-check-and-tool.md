- **A text that lands brings its translations, in every set.**
  `check_locale_catalogues.py` failed on a missing translation in the
  standard set only, so an application's own texts could land in English
  and stay there: fourteen catalogues had grown about 1,300 such texts that
  all 30 languages showed in English. With `--base <ref>` - as
  `source-checks.yml` now runs it on a pull request - a text the branch
  adds to any set fails when a language can show no translation for it
  (from the set, the sets below it, or its parent language). What was
  missing before the branch is not held against it; the check counts it in
  one note per set.
- **`scripts/locale_gaps.py`: what a language lacks, and the way to fill it
  in.** `list` counts the missing entries per set, `export <folder>` writes
  a work list per language, `check` holds a translated list to the
  catalogues' rules (placeholders, the language's plural forms, a kept
  `...`), `merge` puts it into the catalogues, sorted as they are. A text a
  lower set translates is not counted as missing, and a regional variant
  (pt-BR) lacks only what its parent lacks. Tests in
  `scripts/tests/test_locale_gaps.py`.
