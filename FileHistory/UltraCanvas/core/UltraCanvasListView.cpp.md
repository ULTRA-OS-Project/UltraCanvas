# UltraCanvas/core/UltraCanvasListView.cpp

- **1.14.2** (2027-01-01) SetOpenedLook, a row's highlight with corners (rowCornerRadius)
- **1.14.1** (2026-12-30) Super+Space, Ctrl+Space and Alt+Space do not activate the row
- **1.14.0** the room beside a scrollbar is ScrollbarStyle::Gutter(); the corner between two bars stays empty
- **1.13.1** the second of two quick clicks on a column heading counts, as a click and as a border's drag
- **1.13.0** OnWheelTravel: a wheel event's measured travel scrolls the rows (ScrollByTravel)
- **1.12.1** a finger resting on a cell whose drag is the owner's (claimsTouchDragInCell) asks for no context menu, and its drag goes on being the owner's
- **1.12.0** a press in a cell the owner keeps (onCellPressed): its moves and release are the owner's (onCellDragged, onCellReleased); claimsTouchDragInCell keeps a finger's drag
- **1.11.0** ForgetDestroyedWindow reaches its scrollbars, which SetWindow reaches too
- **1.10.0** a finger's drag scrolls the rows, either way; one on a scrollbar is the bar's
- **1.9.0** the focused row carries a dashed focus ring while the list holds the focus
- **1.8.0** the theme reaches the delegate (IItemDelegate::ApplyTheme), also one set after construction
- **1.7.0** SetSelectsOnContextMenu(false): a right press leaves the selection as it is
- **1.6.0** SetColumnFitting
- **1.5.0** a horizontal scrollbar when the columns are wider than the view
- **1.4.0** onCellDoubleClicked, GetCellRect
- **1.3.0** the hover follows the rows when they scroll under a still pointer
- **1.2.0** model callbacks inert once the view is destroyed; OnModelChanged
- **1.1.0** MeasureHeaderWidth / MeasureColumnTextWidth
