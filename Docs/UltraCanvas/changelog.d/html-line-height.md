- **HTML line spacing reaches rich documents and comes back out.** The HTML
  importer (`ImportHTMLToRichDocument`) reads `line-height` on paragraphs,
  headings and list items. A length or percentage becomes a set line height;
  a plain number becomes a line spacing, counted as a multiple of CSS's normal
  line of 1.2 font sizes. `UCRichDocument::ToHTML` writes both back, so
  `line-height:2` stays `2`. A Word document's line spacing now goes out as the
  CSS that sets it (1.15 lines as `line-height:1.38`).
