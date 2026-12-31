- **The spreadsheet follows the theme.** `UltraCanvasSpreadsheet` was white in
  dark mode. Its colours are now a `SpreadsheetStyle` with `FromTheme`; the
  sheet, headers, formula bar, tabs, selection and hints follow a theme change,
  and a theme can name the sheet's page (`spreadsheet.page`).
  - What a cell states itself is fitted to a dark sheet so it stays readable:
    black text in the ink, a white fill as the sheet, pale fills darker. The
    file, printing and PDF export keep the document's own colours.
  - `AdaptDocumentColorToPage` moved from `UltraCanvasRichTextEdit.h` to
    `UltraCanvasTheme.h`; the rich text edit's header still brings it in.
