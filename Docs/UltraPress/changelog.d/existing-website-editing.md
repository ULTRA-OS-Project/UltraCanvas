- **An existing website opens, and its text is edited where it stands.** A
  folder of HTML files - `UltraPress <folder>`, one of its `.html` files, or
  *Open a site folder…* in the start window - opens in the new website
  editor: the page is shown as a visitor sees it, with the site's own style
  sheets and pictures (no scripts), and the folder's pages are listed at the
  left.
  - **The site is walked by its own links.** A click on a link - the menu -
    shows the page it leads to; Back and Forward (Alt+Left, Alt+Right) work
    as in a browser; `#fragments` scroll; a link out of the folder goes to
    the system, a link to nothing is said in the status line.
  - **A click on text edits it in place.** Enter keeps the change,
    Shift+Enter starts a new line, Escape drops it. *A click on a link:
    Edits its text* makes the menu's words editable too; the page's title is
    a field in the side column.
  - **Save writes only what changed.** The words go into the file's source
    where they stand; the markup, attributes, indentation, entities,
    comments, scripts and line ends are byte for byte what they were. Undo
    and Redo per page (Ctrl+Z, Ctrl+Y), Save for all changed pages (Ctrl+S),
    a question before closing over unsaved changes, and a file changed by
    another program since it was opened is not overwritten.
  - **Charsets.** UTF-8 as it is; Windows-1252 and ISO-8859-1 pages keep
    their bytes and take new non-ASCII characters as numeric references;
    pages in other charsets are shown but not edited.
