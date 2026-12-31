# UltraCanvas/include/UltraCanvasRenderContext.h

- **2.17.0** (2026-12-31) GetOrCreateDocumentTextLayout: CreateDocumentTextLayout's layout, kept
- **2.16.1** DrawPartOfImage draws nothing for a picture with no pixmap (gone, or its pixels undecodable), where it dereferenced the null pixmap and crashed
- **2.16.0** ITextLayout::SetBaseDirection: a paragraph laid out right to left whatever its first letter
- **2.15.0** ITextLayout::GetCursorRect: the strong cursor in fractional pixels (GetCursorPos rounds toward zero)
- **2.14.0** LayoutLineExtent::fontHeight: the height of a line's fonts, line gap included, which a line spacing factor multiplies
- **2.13.0** CreateDocumentTextLayout (glyphs where the font puts them) and TextAttributeFactory::CreateFontFeatures
- **2.12.0** TextAttributeFactory::CreateLetterSpacing takes fractional pixels
- **2.11.0** GetFontStyle: the font DrawText draws in now; TextTopCentredOnCaps(row) in it; ITextLayout::GetCapHeight measures the font the text starts in, font attributes included
- **2.10.0** CreateTextLayout counts the layouts it made (TextLayoutsCreated) and calls the backend's MakeTextLayout; FontStyle compares equal
- **2.9.0** CompositeToSurfaceWithOpacity: an alpha-blended composite at an opacity (popups with rounded corners and a drop shadow fade in with it)
- **2.8.1** default bodies mark unused parameters (void): no -Wunused-parameter
- **2.8.0** GetLineBoxHeight: a line of a font's height in fractional pixels (GetTextLineHeight cuts it to whole ones), cached per font
- **2.7.0** FlushToSurfaceWithOpacity: a flush mixed with the destination (the window fades popups in with it)
- **2.6.0**
