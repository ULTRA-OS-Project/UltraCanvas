# UltraCanvas/Plugins/Documents/Word/UltraCanvasDocLegacyFormat.cpp

- **2.9.3** (2027-01-02) every read of a stream is checked; stories, shapes, pictures, fields and styles a damaged file uses over and over have a budget
- **2.9.2** (2026-11-25) a freeform whose vertices make no outline drawn as its type (else a rectangle), not as nothing
- **2.9.1** the OfficeArt records (properties, BStore, BLIPs, freeforms) read through UltraCanvasOfficeArt.h, shared with the .ppt reader
- **2.9.0** footnotes and endnotes: their references (PlcffndRef / PlcfendRef) and words
- **2.8.0** UCRichDocument::breakAfterSlash is false for Word's documents
- **2.7.0** the sections after the first: their header, footer and margins; shapes' shadows
- **2.6.0** paragraph spacing in cells; text unkerned
- **2.5.0** documents of several sections (page size), row heights, merged cells, a cell's empty paragraphs, character styles (sprmCIstd), letter spacing, negative float offsets
- **2.4.0** EMF and WMF pictures (their compressed BLIPs inflated), pictures and fills
- **2.3.0** Pattern fills (their 1-bit bitmaps), texture and picture fills
- **2.2.0** Gradient (shade) fills
- **2.1.0** Drawn shapes and groups: lines, rectangles, ellipses, Word 97's other shape types, freeforms, groups with pictures and words
- **2.0.1**
