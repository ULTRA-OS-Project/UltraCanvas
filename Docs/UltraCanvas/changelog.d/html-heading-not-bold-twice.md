- **A heading written as HTML wrapped its text in a `<b>` of its own.**
  `UCRichDocument::ToHTML` wrote a heading's bold runs - a heading style's
  bold, or the bold the HTML importer reads from `<hN>` itself - as
  `<h2><b>Title</b></h2>`, and every UltraPress text edit added it to the
  page. A heading's text now goes out without it (`<hN>` is bold already), as
  the Markdown writer already did; a bold word in a paragraph keeps its `<b>`.
