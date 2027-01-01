# UltraCanvas/Plugins/Vector/UltraCanvasDXFReader.cpp

- **1.6.0** (2027-01-01) a declared page ($EXTMIN / $EXTMAX) is compared with the drawing as the file declares it: the measuring pass had zeroed $EXTMIN first, so a page off the origin was refused, or taken from the origin with the drawing off its corner; what a limit cut short is reported as "limits reached", apart from the unsupported entity types
- **1.5.0** the drawing is measured without being built: each block is measured once and its outline placed wherever it is inserted, where the whole drawing was built a first time only to be measured; an INSERT array of more than 4096 cells, drawn once as before, is reported
- **1.4.0** the budget of block references is the caller's (ConversionOptions::MaxBlockReferenceElements, 500,000 elements unless set) instead of a fixed 250,000 that the fuzzer's limits had chosen; the budget starts again for the real pass - the measuring pass had spent it, so a drawing past half of it lost content and one past all of it was empty
- **1.3.0** the budget of block references counts what they draw - elements, points and path commands - instead of records by their length in the file: 250,000 plain elements as before, or sixteen million points - a long polyline or hatch inside a block costs about a fifth of what it did
- **1.2.4** the budget of block references is 250,000 records, not two million (a 1.3 KB file reached two gigabytes), and a long record spends more of it; a hatch's path, edge, vertex, knot and control-point counts are limited to the tags its record holds (found by DxfReaderFuzzer in CI)
- **1.2.3** a colour or vertex index of the most negative int is no longer negated (found by DxfReaderFuzzer in CI)
- **1.2.2** a whole number too long for an int is read as the largest one (ParseInt / ParseLong) where atoi left the result undefined
- **1.2.1** a damaged file's numbers: a spline whose degree its control points cannot carry read past them, and an arc between far-apart angles took a step per turn (or never ended)
- **1.2.0** a hatch is filled even-odd (odd parity), as CAD programs fill it
- **1.1.0**
