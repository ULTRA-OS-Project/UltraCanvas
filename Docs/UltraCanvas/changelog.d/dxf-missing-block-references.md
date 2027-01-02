- **DXF import: a reference to a missing block is reported as one.** An INSERT
  of a block the file does not hold, and a DIMENSION naming no rendered block
  or a missing one, were listed under "unsupported entity types skipped",
  though they are not types the reader cannot read but a damaged file. They
  now have a line of their own, `DXF import: references to missing blocks
  skipped: ...`. An INSERT naming no block at all had been dropped without a
  word; it is counted on that line too.
