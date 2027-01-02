# Apps/UltraStore/ui/StoreTheme.h

- **0.5.0** one unit for type and geometry: Unit() is one pixel of the design in the window's (the theme's Body over the design's 14 px body), Px() a length of the design, and every helper here takes the design's pixels and scales them - a pill, a gap, a card's corners and padding, a chip - so the page keeps the design's proportions at any font size or text scale instead of clipping fixed-width controls; UnitPin for the web store, which is the design 1:1
- **0.4.0** the theme's type: a size here is the design's CSS pixels and Pt() makes it the theme's points (the design's 14 px body is the theme's Body, every other size in its proportion - they were handed over as points, a third larger than drawn, and followed no font size or text scale); the body text in the theme's interface font, as the fields beside it are; Face names a text's font; every text is set again when the theme's fonts change
- **0.3.0** a dark look: each colour is a function (Panel(), TextSecondary() ...) - the design's token under a light look, the theme's role under a dark one - and every element styled here is styled again when the look changes
- **0.2.1** an eyebrow upper-cases any script, not only ASCII
- **0.2.0** the shop design: tokens, fonts, pills, the section helpers
- **0.1.0**
