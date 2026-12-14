- **`ClipboardHistoryPolicy::afterCopy`** (`UltraCanvasClipboardHistory` 1.4.0):
  what UltraClipboard's window does once an entry is copied from its list -
  `ClipboardAfterCopy::KeepOpen` (the default), `Minimize` or `Close`. Kept
  with the rest of the policy in the history's database (`"afterCopy"`:
  `"keepOpen"`, `"minimize"`, `"close"`); a history written before reads as
  `KeepOpen`.
