# UltraCanvas/include/DataFormats/UltraCanvasVectorRenderer.h

- **2.6.0** (2026-12-15) a picture is drawn from pixels made for its size on the device (DrawPicture): zoomed in, it was a copy the size of its box in the drawing's units, stretched
- **2.5.0** MinStrokeOpacity: in artwork with fills a stroke thinner than MinStrokePixels is drawn with the ink of its own width; line art keeps solid hairlines
- **2.4.0** a Picture transparency (a picture's brightness as the level) drawn as a mask
- **2.3.0** pattern fills and strokes (PatternData, a VectorPattern reference): the tile drawn at device resolution and repeated - bitmap fills among them
- **2.2.0** FillCurrentPath: the fill under the style's fill rule
- **2.1.1**
