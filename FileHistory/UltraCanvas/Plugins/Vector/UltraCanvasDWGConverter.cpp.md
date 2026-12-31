# UltraCanvas/Plugins/Vector/UltraCanvasDWGConverter.cpp

- **1.4.0** (2026-12-04) the LibreDWG converters are started without a shell, on files in a directory of the call's own (was /tmp/uc_dwg_<number>); found on PATH by looking, not through "command -v"; a damaged drawing is handed to dwg2dxf only when ULTRACANVAS_DWG2DXF names it
- **1.3.1** ULTRACANVAS_DXF2DWG / ULTRACANVAS_DWG2DXF read as UTF-8 and checked as paths
- **1.3.0**
