# UltraCanvas/core/UltraCanvasTextArea_Markdown.cpp

- **2.11.1** (2026-12-27) tables are sized again with every other line when the width changes (lineLayoutsWidth)
- **2.11.0** task lists show checkboxes, ticked with a click (ToggleMarkdownCheckbox); bold, italic, strike-through, super- and subscript nest, and `_` inside a word or a lone `*` between spaces is text; ToggleMarkdownInlineFormat, HasMarkdownInlineFormat, ToggleMarkdownCodeBlock, InsertTextAroundSelection; links are found where they are drawn when the view is scrolled sideways
- **2.10.0** ToggleMarkdownLineFormat / HasMarkdownLineFormat: list, quote and heading markers of the selected lines switched on, off or for one another
- **2.9.0** StyleMarkdownCaretLine: the caret's line is formatted like the rendered lines over its source, its markup dimmed, a table row's cells under their columns
- **2.8.5** each table cell maps its text back to the source line (cpMap), so a selection or a search match can be painted inside it
- **2.8.4** a table is sized to the visible width once it is known: without word wrap the first layout ran before the visible area was measured, so tables kept their 100 px floor and broke header words ("Quar-ter") with room to spare
- **2.8.3** a backslash escape inside bold, italic or strike-through is resolved, as outside ("*\\[Picture]*" shows "[Picture]"), and an escaped marker does not close the run
- **2.8.2** a table's separator row is only a small gap when there is no line-number gutter (the rule under the header is drawn at its top)
- **2.8.1** footnote, abbreviation and anchor tooltips are placed at the pointer in the window, not offset by the text area's position in it
- **2.8.0** GitHub-style heading anchors: [Section](#section) jumps without {#id}
- **2.7.1** MarkdownHybridStyle::linkUnderline is honoured (links were always underlined)
- **2.7.0**
