## UltraCanvas/Plugins/Vector/UltraCanvasDXFReader.cpp
a reference to a block the file does not hold - an INSERT of a missing block or naming none, a DIMENSION naming no rendered block or a missing one - is reported as "references to missing blocks skipped", a damaged file, apart from the entity types the reader does not read; an INSERT naming no block had been dropped without a word

## Tests/DWGReaderTest.cpp
TestMissingBlocksReportedApart: an INSERT and a DIMENSION of a missing block or naming none are on the missing-block line, not the unsupported one
