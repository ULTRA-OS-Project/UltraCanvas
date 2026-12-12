- **Pictures can be dropped on and pasted into documents and slides.**
  Picture files dragged from a file manager land where they are let go - in
  the line of a document, on the slide of a presentation - and Ctrl+V takes
  picture files copied in a file manager (they pasted as their paths) and a
  picture on the clipboard: a screenshot, *Copy image* in a browser, a
  selection in a drawing program. A document took no pasted picture, and
  by drop only the types on a fixed list; a slide took no dropped file at
  all.
- **Files dropped on the window open.** A document, spreadsheet or
  presentation dragged from a file manager onto the window - the Start tab,
  the tabs, a toolbar, an open file - opens in a tab of its kind, a template
  as a new untitled one. Nothing happened before.
- **Insert > Picture takes every picture type the build reads** in documents
  and presentations: what an office file does not keep (HEIC, AVIF, TGA, a
  camera's raw file; WebP on a slide) is stored as PNG, so Word, PowerPoint
  and LibreOffice show it. A presentation stored such a file's bytes under
  its own extension, which no other program read; a document stored any
  file chosen, a text file included.
- On X11, pasting while the clipboard held only a picture could fill the
  document with pages of garbage characters (the picture's bytes as text);
  it pastes the picture.
