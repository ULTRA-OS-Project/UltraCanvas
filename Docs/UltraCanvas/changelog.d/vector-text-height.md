- **The box of a text in a vector drawing is as tall as the lines of its fonts,
  the capitals in its middle.** `VectorText::GetBoundingBox` took a line as 1.2 of
  the size, 1.0 of it above the baseline, in every font. The renderer now measures
  the line with the width (`VectorStorage::TextRunMeasurer` fills a
  `TextRunExtent`): the font's descent below the baseline, and as much above its
  capitals. A letter that reaches past that, a capital with two accents, makes the
  box taller, so it is not left out where only that part is in view. An empty line
  has its height, and a program with the model and no renderer keeps the estimate.
