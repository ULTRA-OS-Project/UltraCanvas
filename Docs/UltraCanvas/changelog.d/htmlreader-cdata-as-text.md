- **`HTML::Parser` can keep CDATA sections as text.** `ParseOptions::cdataAsText`
  (off by default, so HTML parses as before) turns `<![CDATA[ ... ]]>` into a
  text node holding the section's contents verbatim instead of dropping it,
  as an XML-flavoured document such as an RSS or Atom feed needs - its titles
  and descriptions are often wrapped in CDATA. UltraDesktop's news widget
  reads feeds with it.
