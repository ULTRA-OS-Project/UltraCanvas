- **Text in a drawing measured in millimetres or metres can be read.** Every
  letter was set on a whole unit of the drawing: with letters 2.5 units high
  some touched and others stood apart, and with letters half a unit high they
  all lay on one spot. `VectorRenderer` now puts each letter where its font puts
  it, at any size; ordinary text is spaced more evenly too. Words of one line,
  and a centred or right-aligned text, follow the same exact widths.
- **The box of a text in a vector drawing is as wide as the text is drawn.**
  `VectorText::GetBoundingBox` took every character as 0.6 of the size: more than
  twice too wide for "iiii", too narrow for "WWWW", so a text aligned, centred,
  selected or clicked by its box was off. The renderer now measures each span as
  it sets it - its font, weight, size and letter spacing - through
  `VectorStorage::SetTextRunMeasurer`; widths are kept per thread until the fonts
  change (`GetFontSetGeneration`). A text is measured at one size and its width
  scaled, so a drawing with thousands of sizes costs no more than one with a
  few. A program with the model and no renderer keeps
  the estimate.
- `IRenderContext::GetOrCreateDocumentTextLayout`: `CreateDocumentTextLayout`'s
  layout out of the context's cache.
