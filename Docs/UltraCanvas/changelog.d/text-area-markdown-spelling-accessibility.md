- **A Markdown text area reads as it is shown, and misspelled words are
  marked.** A screen reader got a Markdown text area's source, markup and
  all. Once drawn, the area's `IAccessibleText` reads each line as rendered:
  no markup, a list item with its bullet or number, a table row's cells
  between tabs, a picture's alt text, a rule or a table's separator row as an
  empty line. The caret, the selection, character boxes and hit-testing map
  back to the source (a point on a table cell is that cell's text), and
  headings and list items are text attributes (`headingLevel`, `listItem`).
  - A word the text area's spell checker flagged is a `misspelled` run:
    AT-SPI's `invalid:spelling` and UI Automation's spelling-error
    annotation, as before for other elements, and now on macOS too - the
    bridge's attributed string marks it, so VoiceOver says it is misspelled.
  - A text area tells a change of text when it is next drawn, before the
    caret or selection change, once a frame (it was told at once): a
    Markdown area's text is then read from layouts built for that frame.
  - `TextAccessibilityWindowTest` covers the Markdown text, its mapping and
    attributes, and the misspelled runs (that part skips itself without a
    spell service and an English dictionary).
