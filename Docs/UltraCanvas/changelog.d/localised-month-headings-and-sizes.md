- **A month on its own and a day without its year, in the person's
  formats.** `UltraLocalisation::FormatMonthYear` and `FormatMonthDay` write
  a chart's or a calendar's heading - `Nov 2026` and `Nov 28` in English,
  `11.2026` and `28.11.` in German, `M. yyyy` / `d. M.` in Czech - from the
  formats' medium date with the day or the year taken out
  (`MonthYearPattern`, `MonthDayPattern`), the separator and a year mark
  (`г.`) going with the field.
- **The sizes still written by hand are `FormatFileSize`:** the hardware
  information, the progress window, the media viewer, the clipboard history
  and the DemoApp's pages. A byte count below a kilobyte is grouped
  (`1,023 B`), and a whole number of units has no decimal (`16 GB`).
