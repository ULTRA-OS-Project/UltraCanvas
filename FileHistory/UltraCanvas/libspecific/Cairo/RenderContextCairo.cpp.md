# UltraCanvas/libspecific/Cairo/RenderContextCairo.cpp

- **1.0.24** (2027-01-02) Text is laid out and drawn under TextEngineLock; FillText and StrokeText leave the context's font as it was
- **1.0.23** (2026-12-31) GetOrCreateDocumentTextLayout: a document's layout out of the layout cache
- **1.0.22** a rounded border in one dash pattern all round goes round its corners; they were left open between the four dashed sides (every drop zone)
- **1.0.21** DrawPartOfPixmap measures the pixmap unrounded and draws the part of a source rectangle on it: at a fractional device scale the whole picture read one pixel past GetWidth() and nothing was drawn (the profile picture cropper stayed black)
- **1.0.20** the list of live contexts (g_Instances) is locked: contexts are made and destroyed on any thread, and two threads growing and shrinking the vector at once corrupted the heap (TextRenderThreadsTest aborted in malloc now and then)
- **1.0.19** the text-layout cache is per thread: a Pango layout is never used by a thread other than the one that made it (UltraFiler's crash in cairo's glyph lookup while thumbnail workers drew document pages)
- **1.0.18** text sits on the pixel grid (SnapTextOrigin): the left edge of its ink and its baseline on whole device pixels. A label centred at a half pixel, or a letter with a fractional side bearing, drew its first stem as two grey columns - an R or I at the start of a file name looked blurred and lighter than the rest
- **1.0.17** the text-layout cache key holds the whole text: two texts that matched in their first 300 characters shared one layout; an entry's size counts its text
- **1.0.16** SetAlpha fades fills, strokes and text too, not only images: a colour's alpha is scaled by it, and a pattern (gradient) is painted through a group laid down at it
- **1.0.15** CompositeToSurfaceWithOpacity: the OVER composite painted at an alpha, so transparent pixels keep the destination through a fade
- **1.0.14** FlushToSurfaceWithOpacity: the flush's SOURCE copy painted at an alpha, which cairo applies as a mix with the destination
- **1.0.13** borders drawn as filled wedges of the border ring: sides meet on the corner's diagonal (mitred), each in its own colour, and rounded corners are shared the same way; dashed sides stay strokes
- **1.0.12** per-side borders: each side strokes in its own colour, dashed or solid on its own (a dashed side took the previous colour and passed its dash on to the sides after it)
- **1.0.11** A non-invertible matrix is refused instead of killing the context
