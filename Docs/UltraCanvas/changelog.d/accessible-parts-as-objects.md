- **A screen reader moves from cell to cell.** The spreadsheet's rows and
  cells and the slide editor's slides and shapes (`IAccessibleParts`) were
  described, but no bridge published them, so a screen reader heard only
  the grid's value text. Every bridge now makes each part an object of its
  own, after the element's child elements, with its role, name,
  description, box and selected and focused states, and the part with the
  focus is followed as the active cell moves.
  - Linux (AT-SPI): parts are objects with `Accessible` and `Component`; a
    grid answers `Table` and its cells `TableCell`; the focused part is the
    grid's active descendant, so Orca reads each new active cell.
  - Windows (UI Automation): parts are fragments; a grid offers the Grid and
    Table patterns and its cells GridItem, TableItem and SelectionItem;
    hit-testing and the focused element reach the part.
  - macOS (NSAccessibility): parts are accessibility elements; a grid
    answers its rows, its counts, its selected cells and the cell at a row
    and column.
  - The shared bridge layer names parts (`PartIdMap`) and finds them
    (`Part`, `PartCount`, `PartAt`, `PartScreenBounds`).
  - `AtspiBridgeTest` walks a spreadsheet as Orca does - the Table
    interface, the rows and cells, the cell under a point - and hears the
    new active cell: 53/53 against a real AT-SPI registry. The Windows and
    macOS bridges are compile-checked, not run against a screen reader.
