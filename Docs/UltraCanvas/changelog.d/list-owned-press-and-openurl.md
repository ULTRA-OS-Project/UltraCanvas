- **A list view's row can keep a press: `onCellPressed`, `onCellDragged`,
  `onCellReleased`.** A row that draws text a person acts on - a link to
  open, words to select with a drag - had only clicks to go by.
  `onCellPressed` is asked before the view handles a left press; true keeps
  it, so the row is neither selected nor clicked, the mouse is captured, and
  the moves and the release go to `onCellDragged` / `onCellReleased` in the
  pressed cell's space. With a finger a drag still scrolls the list, and the
  release the application then sends lands far outside the cell, so a link
  under the finger does not open; `claimsTouchDragInCell` claims the drags
  that should not scroll. `HasOwnedPress()` says whether a press is kept.
  Tested in `ListViewScrollTest` and `TouchScrollTest`.
- **`OpenURL` no longer goes through a shell, and opens links on Android.**
  On Linux and macOS it built `xdg-open "<url>"` / `open "<url>"` and ran it
  with `system()`: inside the double quotes the shell still ran `$(…)` and
  backticks, and a `"` in the address ended the quoting - a link in a
  message could run commands when clicked. The opener is now started with the
  address as one argument (`LaunchDetachedProcess`), no shell in between. An
  address that starts with `-` (an option to the opener) or holds a control
  character is refused on every platform. On Android, where it did nothing,
  `UltraCanvasActivity.openUrl` now starts the browser (`ACTION_VIEW`,
  `BROWSABLE`). `OpenUrlTest` checks a hostile address arrives byte for byte
  and runs nothing.
