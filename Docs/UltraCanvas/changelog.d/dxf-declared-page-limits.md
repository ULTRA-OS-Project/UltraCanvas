- **DXF / DWG import: a declared page away from the origin is taken where it
  is declared.** A drawing whose `$EXTMIN` is not (0, 0) had that corner set
  to zero while the drawing was measured and never put back: a page declared
  from (100, 100) to (200, 200) became one from the origin to (200, 200), the
  drawing in its far corner at half the size. The declared corner now comes
  back before it is compared with what was measured.
- **DXF import: a limit reached is reported as one.** The block-reference
  budget, a recursive INSERT or DIMENSION, an INSERT array of more than 4096
  cells and a polyface mesh too large were listed among the "unsupported
  entity types skipped". They now come on a line of their own,
  `DXF import: limits reached: ...`, with the same names and counts.
