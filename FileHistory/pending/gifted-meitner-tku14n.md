## UltraCanvas/Plugins/Vector/UltraCanvasPDFVectorConverter.cpp
A non-zero fill that loses subpaths goes out as the subpaths that bound it (NonZeroAsEvenOdd), filled f, and its outline as a separate stroke: LibreOffice's PDF import fills every shape even-odd

## UltraCanvas/Plugins/Vector/UltraCanvasDXFConverter.cpp
HATCH boundaries are polylines, curves flattened to within 0.02 pt (kHatchFlatness, scaled to the drawing unit): LibreOffice's DXF import drops a hatch with spline edges

## scripts/check_libreoffice_render.py
No expected failures: the PDF and DXF writers now write what LibreOffice draws as meant
