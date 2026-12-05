- **Pictures and crops reach PDF, EPS, EMF and WMF.** The Vector plugin's
  PDF writer used to drop every picture (`VectorImage`) and every crop
  (`VectorClipView`); the EPS, EMF and WMF writers dropped both too.
  - **PDF**: a picture is an image XObject, stored once however often it is
    placed. A JPEG is passed through unchanged (`DCTDecode`); anything else
    is Flate RGB, with its transparency as a soft mask. A crop clips to its
    keyholes' outlines.
  - **EPS**: a picture is an ASCII85 `image` dictionary, with its
    transparency flattened toward white (reported). A crop is a `clip`.
  - **EMF**: an opaque picture is `STRETCHDIBITS`. One with transparency or
    opacity is `ALPHABLEND`. A turned picture is resampled upright with
    clear corners, because LibreOffice ignores a world transform on a bitmap.
    A crop is the keyholes' clip path (`SELECTCLIPPATH`).
  - **WMF**: a picture is `STRETCHDIB`. One with clear pixels is a mask
    ANDed onto the page and then the picture ORed over it, so the page
    shows through. LibreOffice and Windows both draw that pair. A turned
    picture is resampled upright with clear corners. A crop clips to the
    rectangle around its keyholes, because WMF cannot clip to a curve, and
    the export reports it. Partly clear pixels are flattened toward white,
    which is reported too.
  - The shared code is `UltraCanvasVectorPictures.h`: a picture's bytes
    (embedded, a `data:` URI or a file) and pixels, DIBs, ASCII85, keyhole
    outlines and `TurnPicture`. The XAR writer's bitmaps now use it too.
  - Decoding a picture and reading its file need the core, so they live in
    `UltraCanvasVectorPictureDecode.cpp`. UltraFIBU builds the PDF writer
    without the core, so it uses `UltraCanvasVectorPictureDecodeNone.cpp`
    instead: a JPEG logo still goes into an invoice unchanged, and any other
    picture is reported as skipped. UltraFIBU now links zlib, which the
    writer compresses pictures with.
  - `PDFVectorWriterTest`, `EPSWriterTest` and `MetafileWriterTest` each
    export a page of pictures and crops (`Tests/VectorPictureFixture.h`). They
    check it pixel by pixel in poppler or ghostscript and in the EPS
    interpreter, and by area in LibreOffice.
