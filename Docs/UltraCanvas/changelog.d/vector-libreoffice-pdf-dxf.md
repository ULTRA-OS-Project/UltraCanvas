- **LibreOffice draws our PDF and DXF output as meant.** The LibreOffice
  check (`scripts/check_libreoffice_render.py`) listed four files it drew
  wrong; none now.
  - PDF (and so AI): a non-zero ring wound one way drew with a hole, because
    LibreOffice's PDF import fills every shape even-odd. A non-zero fill that
    loses subpaths is now written as the subpaths that bound it
    (`NonZeroAsEvenOdd`), still filled `f`, and its outline as a separate
    stroke. It fills the same area by either rule, so readers that honour
    `f` draw it as before. Subpaths that cross keep the path as it was.
  - DXF (and so DWG): LibreOffice dropped every fill with a curve in its
    outline, so the rings and the ellipse vanished. HATCH boundaries are now
    polylines, a curve flattened to within 0.02 pt (in the drawing's own
    unit where it has one). Outlines stay exact SPLINE entities.
