- **The Markdown view draws bold, italic, code and links instead of their
  markup.** In `UltraCanvasMarkdownDisplay` a list item "South grew in `Q5`"
  read `South grew in <tt>Q5</tt>`, a link stood there as
  `[source table](https://...)`, and a paragraph with either was cut off with
  an ellipsis. Now, in paragraphs, headings, list items, quotes and a table's
  lines:
  - Bold, italic, strikethrough, super- and subscript are drawn as such, by
    the same reading as the text area's Markdown view
    (`ReadMarkdownInlineSpan`): `2 * 3`, `snake_case` and what stands inside
    backticks are no emphasis. Code in a line has the style's code font,
    colour and ground; a backslash takes a marker's meaning away; `<` and `&`
    show as written, and so does a code block.
  - Paragraphs, headings and long addresses wrap at the view's width, and the
    next block starts below them.
  - A link is drawn in the link colour and can be used: a hand and the hover
    colour over it, the visited colour after a click, and a click calls
    `SetLinkClickCallback` with the address, which nothing did before. The
    view opens nothing itself.
  - `MarkdownElement::text` is the line as it is written, no longer markup;
    `MarkdownInlineConverter::ConvertToPangoMarkup` gives the markup, in a
    style's colours too. Pictures and tables are still not drawn: a picture
    stays as it is written, a table's lines keep their bars.
  - `Tests/MarkdownDisplayTest.cpp` holds every kind of block against the same
    words laid out by hand.
