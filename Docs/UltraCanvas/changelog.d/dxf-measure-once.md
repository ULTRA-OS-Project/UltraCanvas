- **DXF / DWG import: the drawing is measured without being built.** The
  page is the drawing's real extents, and to find them the reader built the
  whole drawing a first time and threw it away. It now goes through the
  drawing keeping only points, and measures a block once - every further
  insert places the outline of the first. A drawing made of block references
  reads in about half the time (a 230,000-element one in 0.49 s instead of
  1.18 s) and never holds two copies; a drawing without blocks reads as fast
  as before. The page comes out the same.
- **DXF import: an INSERT array of more than 4096 cells says so.** It was,
  and is, drawn once where it stands; the import now reports
  `INSERT(array of more than 4096 cells, drawn once)` through the warning
  callback.
