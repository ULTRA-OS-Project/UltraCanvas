- **A tree row's text was always parsed as Pango markup.**
  `UltraCanvasTreeView` and `UltraCanvasColumnsTreeView` laid out every
  node's text, cell text and column title as markup, which nothing
  documented: a name that happens to be markup was shown changed (a file
  named `Q&amp;A.txt` as `Q&A.txt`, `<b>draft</b>.txt` in bold), and every
  row with a bare `<`, `>` or `&` (`std::vector<int>`, `Order&`) was parsed
  as markup first. The text is now plain unless the new
  `SetTextIsMarkup(true)` says it is markup (the convention
  `UltraCanvasLabel` already follows). Under markup, `GetRequiredWidth`
  measures a row as what it shows and `SetFilterText` matches what it shows:
  searching "b" no longer finds every `<b>` row. That text is made once per
  row and kept until the row's text changes, not parsed again on every
  keystroke. `Tests/TreeViewFilterTest.cpp` covers the markup filter. The demo app's navigation
  tree, whose entries use `&amp;`, turns markup on.
- **`TreeNodeData::tooltip` is shown.** It was stored and never drawn; now
  the row under the pointer shows its own tooltip in place of the tree's
  (plain text, or markup under `SetTextIsMarkup(true)`), and a row without
  one shows the tree's.
