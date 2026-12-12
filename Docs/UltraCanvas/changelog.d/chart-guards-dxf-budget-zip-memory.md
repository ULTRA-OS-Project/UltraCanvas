- **A build without charts passes its tests.** `SpreadsheetChartDrawTest` is
  left out of a build with `-DULTRACANVAS_ENABLE_CHARTS=OFF`, and
  `PresentationPptxTest` and `OfficeClipboardTest` skip the one check each
  that needs the chart engine to have drawn a chart
  (`IsRichChartEngineKind` says whether there is one).
- **DXF: the budget of block references counts what they draw.** It counted
  records, weighted by their length in the file, so a long polyline or hatch
  inside a block used the budget up several times faster than what it adds
  to the drawing. It now counts elements, points and path commands: 250,000
  plain elements as before, or sixteen million points. Past it the import
  reports `INSERT(drawing too large)` as before.
- **The eBook reader and the spreadsheet reader open a zip in memory through
  the framework's read callback** (`UltraCanvasZipMemoryRead.h`,
  `UCZipReadMemory`), as `UCZipPackageReader` does: miniz's own adds an
  offset taken from a damaged directory to the buffer before checking it.
  This is an EPUB opened from memory and a password-protected `.ods`.
- The *Fuzz* workflow's `readers` job runs libvips with one worker
  (`VIPS_CONCURRENCY=1`) for all five reader fuzzers, not the icon one only.
