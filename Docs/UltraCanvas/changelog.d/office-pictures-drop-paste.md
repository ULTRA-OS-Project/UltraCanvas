- **Pictures pasted and dropped into documents and slides.** A document
  (`UltraCanvasRichTextEdit`) took a dropped picture file by its extension
  only and no pasted picture at all; a slide (`UltraCanvasSlideEdit`) took a
  pasted image and no file. Both now take pictures the same three ways,
  through one new seam in `UltraCanvasOfficeClipboard.h`:
  - `OfficePicture`, `IsOfficePictureFile`, `MakeOfficePicture`,
    `LoadOfficePicture`, `GetClipboardPictures`. A picture is kept in its
    type when an office file holds it (PNG, JPEG, GIF, BMP, TIFF, SVG, EMF,
    WMF; WebP in a document) and stored as PNG otherwise (HEIC, AVIF, TGA,
    QOI, a camera's raw file ...; WebP on a slide), no larger than 4096
    pixels on its longer side. The bytes decide, not the name: a text file
    named `.png` is refused, a PNG named `.jpg` is stored as PNG.
  - **Paste** (`Paste()`, Ctrl+V) in both elements: picture files copied in
    a file manager come in as the pictures - they pasted as their paths - and
    an image with no text beside it (a screenshot, *Copy image*) as a
    picture. `UltraCanvasRichTextEdit::Paste` returned without looking when
    the clipboard held no text, so an image never reached it. Text with a
    picture of it beside it still pastes as the text.
  - **Drop** on a slide: `UltraCanvasSlideEdit` answers `DragEnter` /
    `DragOver` / `Drop`. Picture files land with their middle where they
    were let go (beside the slide: in its middle), several a quarter of an
    inch apart and all selected, the file's name their alternative text;
    `onFilesDropped` asks the host first. `UCSlideDeckEditor::InsertPictureAt`
    places a picture's middle on a point and keeps it on the slide.
  - **Drop** on a document: every picture type the build reads, not a
    fixed list of extensions. A drop that holds no picture now returns `false` and leaves
    the caret alone, so it reaches the window (a host opens a dropped
    document); it was swallowed and moved the caret.
  - `InsertImageFromFile` / `InsertInlineImageFromFile` read through
    `LoadOfficePicture`: they stored any file's bytes as a picture, a text
    file included, and a HEIC or TGA as bytes no word processor shows.
  Covered in `OfficeClipboardTest`, `SlideEditElementTest` and
  `RichTextEditElementTest`.
- **X11: a clipboard that holds only a picture pasted as pages of garbage
  text.** A program that answers every conversion request with its one
  flavour (xclip given a PNG does) handed the picture's bytes to
  `GetClipboardText`, `GetClipboardHtml` and `GetClipboardFiles`, typed
  `image/png`; the backend took the bytes without looking at the type.
  `UltraCanvasLinuxClipboard::ReadClipboardData` now refuses an `image/*`
  answer to a request for anything else, so the text flavours say "no text"
  and the picture is read as the picture. `ClipboardTargetsTest` holds it.
