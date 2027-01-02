# Apps/Texter/UltraCanvasTextEditorInfoFileStatistics.cpp

- **1.4.1** (2026-12-30) the table is wider by ScrollbarStyle::Gutter() when it scrolls
- **1.4.0** sizes, counts, and the created and modified times, in the person's formats; the status column fits "Saved" / "Unsaved" in the person's language; as many rows as fit the monitor (at most 16); more files than fit scroll: the rows sit in a scrolling body under a fixed header
- **1.3.2** Android (MobilePC) builds: no statx there, the creation time is "Not available"
- **1.3.2** the status and the totals go through Tr / TrN
- **1.3.1** a column is as wide as its translated header; the cells fill their columns
- **1.3.0** the dialog's texts go through Tr / TrF / TrN
- **1.2.0** Migrated from the removed legacy layout-manager API (CreateVBoxLayout / CreateGridLayout / GridRowColumnDefinition) to the CSS layout API — the dialog is a flex column and the table is a CSS grid.
