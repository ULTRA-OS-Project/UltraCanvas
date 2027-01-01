# UltraCanvas/include/HTMLReader/CSSStyleSheet.h

- **1.4.0** (2026-10-07) StyleSheet::ParseImports: a sheet's @import rules (href, media), for whoever loads the sheets to fetch and inline them
- **1.3.0** selector matching lives here, for any tree: SelectorMatches / CompoundMatches / MatchingRules over a Traits type (the HTML DOM's is NodeSelectorTraits; the SVG reader supplies its own)
- **1.2.0** structural pseudo-classes (:first-child, :last-child, :nth-child() and the -of-type forms, :only-child, :root, :empty)
- **1.1.0** attribute selectors ([a], [a=v], ~= ^= $= *= |=)
- **1.0.0**
