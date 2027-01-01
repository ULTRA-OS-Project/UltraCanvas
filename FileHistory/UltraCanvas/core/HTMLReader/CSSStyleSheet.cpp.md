# UltraCanvas/core/HTMLReader/CSSStyleSheet.cpp

- **1.7.0** (2026-10-07) ParseImports: the @import rules at the head of a sheet
- **1.6.0** AttributeValueMatches / NthPositionMatches: the matcher's tree-independent halves, moved here from the style resolver so the SVG reader's elements match through the same code
- **1.5.0** structural pseudo-classes: :first-child, :last-child, :only-child, :nth-child(an+b) / -last- / -of-type, :root, :empty (dynamic ones such as :hover still drop the rule)
- **1.4.0** attribute selectors: [a], [a=v], ~= ^= $= *= |=, quoted values, the i flag (Mailchimp: td[class=mcnTextContent])
- **1.3.0** @media blocks apply when their query matches the media width; <!-- --> around a style sheet is skipped.
- **1.2.0** a:link / :any-link selectors match links (mail styles its links that way); other pseudo-classes still drop the rule.
- **1.1.2** ParseFloatClassic moved to UltraCanvasTextUtils, so the SVG reader and the other format parsers share one copy of it
