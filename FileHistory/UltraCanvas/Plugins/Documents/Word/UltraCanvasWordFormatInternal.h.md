# UltraCanvas/Plugins/Documents/Word/UltraCanvasWordFormatInternal.h

- **1.4.0** (2026-11-25) ApplyOfficeArtShapeType through OfficeArt::PresetOfShapeType (UltraCanvasOfficeArt.h): the shape types the .doc and .ppt readers share, more of them
- **1.3.0** FindDocxMainPart: the main document part named by the package's relationships, not only word/document.xml
- **1.2.0** ApplyOfficeArtShapeType: Word 97 / VML shape types as RichShape geometry; ReadNumberAt / ReadNumbers: dot-decimal shape geometry; ApplyOfficeShade
- **1.1.1** <cstdlib> for std::strtof, which libc++ no longer brings in through <string> (MSYS2 CLANG64, 2026-10-09)
