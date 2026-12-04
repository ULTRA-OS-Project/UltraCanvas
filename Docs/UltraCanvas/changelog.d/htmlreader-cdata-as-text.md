- **`HTML::Parser` can keep CDATA sections as text.** `ParseOptions::cdataAsText`
  (off by default, so HTML parses as before) turns `<![CDATA[ ... ]]>` into a
  text node holding the section's contents verbatim instead of dropping it,
  as an XML-flavoured document such as an RSS or Atom feed needs - its titles
  and descriptions are often wrapped in CDATA. UltraDesktop's news widget
  reads feeds with it.
- The head of `HTMLParser.h` now says what happens to a CDATA section: its
  text is dropped, as a browser does in HTML, unless `cdataAsText` is set. It
  used to list CDATA among what the parser "handles", which read as if the
  text were kept.
