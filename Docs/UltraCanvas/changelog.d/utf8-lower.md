- **`utf8_lower` (`UltraCanvasUtilsUtf8.h`).** A string lower-cased in every
  script, in the form the case-insensitive `utf8_find` / `utf8_find_all`
  compare in. Those lower-case the whole haystack on each call; a caller that
  searches one long text many times (UltraMail's search over the text of a
  folder's messages) lower-cases it once and searches it case-sensitively.
