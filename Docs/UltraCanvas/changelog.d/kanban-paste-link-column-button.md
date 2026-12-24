- **Kanban board: an application can bring its own card dialog.** `onAddCard`
  and `onEditCard` decide what "+ Add card" and a double click on a card do;
  answering false keeps the built-in editor.
  - `GetColumnCaption` and `GetColumnButtonStyle` make an `UltraCanvasButton`
    look like a column's header, for a dialog that asks for a column.
  - `KanbanCard::link` keeps the file or the address a card stands for beside
    its description (`SetCardLink`, saved in the JSON).
  - The paste key works in the built-in editor and in a column's name;
    `IsTyping` says whether one of them has the keyboard.
- **`RenderFileThumbnail` gives a text page without empty sides.** A
  spreadsheet, a Markdown or a plain text file came back as a page in the
  middle of a box as wide as asked for, so a caller fitting it into another
  box drew it smaller than a PDF's page.
