# UltraCanvas/Plugins/Vector/UltraCanvasSVGConverter.cpp

- **1.11.0** (2026-12-17) paint set on the <svg> element (fill, stroke, stroke-width, ...) reaches its shapes, and each stroke property is inherited on its own (an icon's lines were filled black, not stroked, and a one-segment line vanished)
- **1.10.0** a ClipView written as a <clipPath> of its keyholes and a group clipped to it (it was left out: a cropped picture vanished from the SVG)
- **1.9.0** a pattern drawn once (PatternData::Extend NoExtend / Pad) written as one tile over the whole element, a padded diamond on its outer colour
- **1.8.0** <pattern> fills read (tile, units, viewBox, patternTransform, href), so a bitmap fill written as <pattern><image/></pattern> reads back as one
- **1.7.0** fill-rule read (inherited) into VectorStyle::ShapeFillRule and written on shapes
- **1.6.0** a <tspan>'s own fill colour: a span of a text in its own colour, both ways
- **1.5.1** <style> sheets match through the HTMLReader's selector matcher (HTML::MatchingRules over SelectorTraits); the copy of it that lived here is gone
- **1.5.0** width profiles and brushes exported as the shapes they draw, with the data the reader rebuilds the stroke from
- **1.4.0** line-gallery arrowheads exported as <marker>s and read back
- **1.3.0** <marker>: marker-start/-mid/-end drawn as grouped shapes
- **1.2.0** <style> sheets: class/id/type/descendant selectors cascade with presentation attributes and style="" (SVG 2 order)
- **1.1.0**
