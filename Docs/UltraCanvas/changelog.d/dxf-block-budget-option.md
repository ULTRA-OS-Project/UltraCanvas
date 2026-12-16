- **DXF / DWG import: the limit on block references is the caller's.**
  `ConversionOptions::MaxBlockReferenceElements` says how much the block
  references of a drawing may draw - 500,000 elements unless set, where a
  fixed 250,000 had been chosen by the fuzzer's memory and time limits rather
  than by what a drawing needs. The fuzz targets set 20,000.
- **DXF import: a drawing past half the limit no longer loses content.** The
  reader builds the drawing twice, once to measure it, and the second pass
  did not start the budget again: a drawing that used more than half of it
  came out incomplete, and one that used all of it came out without any
  block content.
- **DXF import: the measuring pass's drawing is released before the real one
  is built**, which halves the memory a large drawing needs while it is read.
- `Tests/Fuzz/corpus/dxf/array-of-blocks.dxf` is a small drawing that reaches
  the fuzzer's budget in a quarter of a second instead of two.
