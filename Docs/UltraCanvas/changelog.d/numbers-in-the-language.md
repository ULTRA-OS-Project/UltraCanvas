- **Numbers, dates, times and sizes as the person writes them.** Phase L6
  of the localisation proposal. `UltraLocalisation` formats text a person
  reads with the operating system's regional settings: `GetLocaleInfoEx` on
  Windows, `CFLocale` / `CFDateFormatter` on macOS and iOS, `nl_langinfo_l`
  on Linux, the browser's `Intl` on WebAssembly. Where the system states none
  (a C locale, Android), or with `formats=language` in `Language.conf`, it
  uses CLDR's formats for the interface language. The new calls are
  `FormatNumber`, `FormatInteger`, `FormatPercent` and `FormatFileSize`
  ("1,5 MB"); `FormatDate` and `FormatTime` in four and two styles,
  `FormatDateTime`, and `FormatDatePattern` (Unicode TR35 patterns); and
  `ParseNumber`, `DecimalSeparator` and `GroupSeparator`. `CurrentFormats`,
  `SystemFormats` and `LanguageFormats` give the formats themselves. Month
  and weekday names are always the interface language's. The standard set
  gains `month-of|` (the month as a date says it: "28 listopada") and
  `weekday-long|` in every language. A `TrF` floating-point argument and an
  `UltraCanvasSpinner` decimal value use the decimal separator; the
  spinner's "." and "," keys both type it. The filer widget's sizes and
  dates follow too. `check_locale_numbers.py` reports these calls in a file
  format writer.
