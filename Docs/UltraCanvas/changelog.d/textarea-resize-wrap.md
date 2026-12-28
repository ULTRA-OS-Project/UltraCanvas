- **Text in a text area was cut off on the right after the window was made
  smaller.** The area learned its new width but kept the line breaks of the
  old one whenever a container resized it through `SetBounds`, as the tabs do;
  only tables were sized again. Every line is now laid out again when the area
  has another width than it was laid out for - a smaller or larger window, a
  scrollbar that comes or goes, a wider line-number gutter - in plain text and
  in Markdown, and the line at the top of the view stays there.
  `TextAreaResizeWrapTest`.
  - A new area whose text needed the scrollbar no longer runs its first frame's
    lines underneath it.
