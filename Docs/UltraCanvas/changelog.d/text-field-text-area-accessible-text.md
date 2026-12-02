- **Screen readers read a text field's and a text area's text, caret and
  selection.** `UltraCanvasTextInput` and `UltraCanvasTextArea` now have an
  `IAccessibleText`, counted in characters over `GetText()`. It gives the text,
  the caret and the selection (settable), words, sentences and paragraphs,
  each character's box in window coordinates, the character under a point,
  and read-only. The text area also gives the lines as drawn, so a wrapped
  paragraph is several lines. Before, a text field offered only its value
  text: a screen reader put the caret at the end and heard of no caret move.
  A text area offered nothing; it is now a `TextArea` named by its
  placeholder.
  - Both announce `TextChanged` and then `CaretMoved` or `SelectionChanged`.
    A text field announces as it changes, and nothing in password mode, where
    it still has no text interface. A text area announces its caret and
    selection when it is next drawn, once a frame. In hex mode it has no text
    interface.
  - The text area finds words, sentences and paragraphs in the caret's
    paragraph alone, so a long document costs no more than a short one.
  - Windows: a text field with its own text interface is no longer sent a
    second UI Automation text-changed event for each value change.
  - iOS: the keyboard's context and its caret rectangle come from these
    interfaces. The stand-ins for the two widgets are gone, and a text field's
    caret rectangle is now the caret's own instead of the whole field.
  - `TextInputAccessibilityTest` covers both widgets and their events
    headless. The new `TextAccessibilityWindowTest` covers, in a window,
    character boxes, hit-testing, wrapped lines and the text area's
    once-a-frame caret announcement.
