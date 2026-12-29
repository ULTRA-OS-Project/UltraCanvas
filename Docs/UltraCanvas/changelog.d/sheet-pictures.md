- **Pictures in spreadsheets.** A sheet holds pictures (PNG, JPEG, GIF, BMP,
  TIFF, WebP, SVG, EMF, WMF) anchored to its cells, above them and under its
  charts: `SpreadsheetPicture` in the new `UltraCanvasSpreadsheetPicture.h`,
  kept by `SpreadsheetSheet::GetPictures`. The grid inserts one at the active
  cell at its own size (`InsertPictureFromData`, `InsertPicture`), draws it,
  and selects, moves, resizes (a corner keeps the proportions), deletes,
  copies, cuts and pastes it - each an undo step
  (`UndoActionType::PictureChange`); `onPictureSelectionChange` and
  `onPicturesChange` tell the host. Pictures move with inserted rows and
  columns, keep their size when columns are fitted under them after a load,
  and print and export to PDF where they stand.
- **.xlsx and .ods keep a sheet's pictures, with their alt text.** .xlsx
  writes an `xdr:pic` in the drawing the sheet's charts share, the bytes in
  `xl/media` with an image relationship and a `Default` content type; .ods a
  `draw:frame` with a `draw:image` of `Pictures/`, listed in the manifest.
  Excel's one-cell anchors and LibreOffice's frames anchored in a cell are
  read too. LibreOffice opens both and shows the pictures where they stand.
