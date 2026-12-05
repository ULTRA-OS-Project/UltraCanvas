- **A tree row with `<`, `>` or `&` in its text was drawn empty.**
  `UltraCanvasTreeView` and `UltraCanvasColumnsTreeView` laid out every
  node's text, cell text and column title as Pango markup, which nothing
  documented, so a C++ type (`std::vector<int>`, `Order&`), GDB's
  `<optimized out>` or a file named `R&D <notes>.txt` failed to parse and
  the row showed nothing. The text is now plain unless the new
  `SetTextIsMarkup(true)` says it is markup (the convention
  `UltraCanvasLabel` already follows), and `GetRequiredWidth` measures a
  markup row as what it shows. The demo app's navigation tree, whose
  entries use `&amp;`, turns markup on.
- **`TreeNodeData::tooltip` is shown.** It was stored and never drawn; now
  the row under the pointer shows its own tooltip in place of the tree's
  (plain text, or markup under `SetTextIsMarkup(true)`), and a row without
  one shows the tree's.
