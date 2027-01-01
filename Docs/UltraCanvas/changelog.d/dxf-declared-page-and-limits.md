- **DXF import: a page the file declares off the origin is its own again.**
  The reader measures a drawing under a plain flip and then compares it with
  the page `$EXTMIN` / `$EXTMAX` declare, but it had set `$EXTMIN` to zero
  before measuring, so the declared page was compared from the origin. A page
  from (100, 100) was taken as starting at (0, 0), with the drawing 100 units
  in; a page from (1000, 2000), or below the origin, was refused and the
  drawing's own outline used. The declared corner is now kept aside and
  compared. `media/vector/DXF/women-body.dxf` now gets its declared
  18.85 x 26.67 cm page.
- **DXF import: what a limit cut short has a warning line of its own.** An
  INSERT array past 4096 cells, the block reference budget, a block nested too
  deep or inside itself, and a polyface past 200,000 faces were listed under
  "unsupported entity types skipped". They are now reported as
  `DXF import: limits reached: ...`; the unsupported line names only what the
  reader does not read.
