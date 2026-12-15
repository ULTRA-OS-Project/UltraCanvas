# UltraCanvasGoToLineDialog

A small modal window that asks which line to go to: "Line number:", a field
holding the current line, **Go** and **Cancel**. Enter is Go, Escape or Cancel
closes it. It centres on the window it is opened over. The dialog only reports
the answer; moving the caret is the caller's job.

```cpp
#include "UltraCanvasGoToLineDialog.h"
```

Texter and CoderBox both use it for Edit > Go to Line.

## Example

<!-- doc-check: std::shared_ptr<UltraCanvasTextArea> editor; std::shared_ptr<UltraCanvasGoToLineDialog> goToLine; UltraCanvasWindowBase* window; -->
```cpp
goToLine = CreateGoToLineDialog();          // keep it alive while it shows
const LineColumnIndex at = editor->GetCursorPosition();
goToLine->Initialize(at.lineIndex + 1, editor->GetLineCount(),
                     at.columnIndex + 1);   // leave out for a line alone
goToLine->onGoToLineColumn = [&](int line, int column) {
    // column is 0 when only a line was typed
    editor->SetCursorPosition(LineColumnIndex{line - 1, column > 0 ? column - 1 : 0});
    editor->SetFocus(true);
};
goToLine->ShowModal(window);
```

## API

| Call | Meaning |
|---|---|
| `CreateGoToLineDialog()` | A new dialog; call `Initialize` before showing it. |
| `Initialize(currentLine, totalLines, currentColumn = 0)` | Lines count from 1. The field shows `currentLine`. With a `currentColumn` above 0 it shows `line:column` and takes a column as well; without one it is a number field. |
| `ShowModal(parent)` | Opens the dialog over `parent` with the field's text selected, so typing replaces it. |
| `onGoToLine(line)` | Go or Enter, with the line clamped to `1..totalLines`. |
| `onGoToLineColumn(line, column)` | The same, with the column typed (0 when none was given). Set either callback or both. The caller clamps the column to its line. |
| `onCancel()` | The Cancel button. |
| `GetLineNumber()`, `GetColumn()` | The last answer (the column 0 when none). |
| `SetLineNumber(line)`, `SetMaxLine(max)` | Change the field or the limit after `Initialize`. |
| `ParseLineColumn(text, line, column)` | The field's reading on its own (static): `27`, `27:5`, `27 5` and `27,5`, spaces around allowed. False for anything else, and for a 0. |

An answer that is not a line (letters, an empty field, a column when columns
were not asked for) leaves the dialog open with the text selected.

## Texts

"Go to Line", "Line number:", "Go" and "Cancel" are in the standard
catalogue (`media/locale/<lang>/Standard.json`), so every application has them
translated.
