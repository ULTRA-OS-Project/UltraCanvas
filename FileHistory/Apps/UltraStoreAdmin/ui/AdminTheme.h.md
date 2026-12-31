# Apps/UltraStoreAdmin/ui/AdminTheme.h

- **0.5.0** one unit for type and geometry, as the store's StoreTheme.h 0.5.0: Unit() is one pixel of the design in the window's, Px() a length of the design, and every helper here takes the design's pixels and scales them, so a form keeps the design's proportions at any font size or text scale instead of clipping its fixed-width fields
- **0.4.0** the theme's type, as the store's StoreTheme.h 0.4.0: a size here is the design's CSS pixels and Pt() makes it the theme's points (they were handed over as points, a third larger than drawn, and followed no font size or text scale); the body text in the theme's interface font, as the fields beside it are; every text is set again when the theme's fonts change
- **0.3.0** a dark look: each colour is a function (Panel(), TextSecondary() ...) - the design's token under a light look, the theme's role under a dark one - and every element styled here is styled again when the look changes
- **0.2.0** the shop design's tokens, fonts and pills
- **0.1.0**
