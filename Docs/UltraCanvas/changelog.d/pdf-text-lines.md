- **PDF import joins words into lines.** `ImportPDFAsVectorDocument` /
  `ImportPDFAsVectorPages` made a span per word, pinned where the PDF put it,
  so a line could not be edited as a sentence - and many PDF writers set
  every word with a text object of its own. Glyphs now gather into one
  `VectorText` per line that flows, across text objects too, while the next
  glyph sits on the line's baseline at its size and angle, not far after it,
  with nothing drawn in between; a gap the PDF left instead of a space
  becomes a space, a wider one (a column, a tab) starts a text of its own
  where the PDF put it, and a run of another font or colour is a span of its
  own in the line. `VectorPagesTest` checks it on a hand-made PDF.
- **`VectorHistory::LastEditJoined()`**: whether the edit just reported was
  joined to the step before (`EndEdit`'s coalesce) rather than made a step of
  its own, for whoever keeps its own list of the steps (ArtCreator's undo
  list across a drawing's pages).
