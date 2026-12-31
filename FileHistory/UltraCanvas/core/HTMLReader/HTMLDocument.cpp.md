# UltraCanvas/core/HTMLReader/HTMLDocument.cpp

- **1.4.0** (2026-10-12) EscapeText
- **1.3.1** merged: the Lines layout (1.3.0) beside the inline-aware single line and the node overload (1.2.1, 1.2.2), made side by side
- **1.3.0** ExtractPlainText's Lines layout: the text as a reader sees it, line by line, from the parsed DOM
- **1.2.2** ExtractPlainText(const Node&): the same text of a parsed element
- **1.2.1** ExtractPlainText: an inline element (<b>, <span>, <a>) no longer splits a word in two; a no-break space counts as a space
- **1.2.0** attribute lookup by name is exact, then ASCII case-insensitive (viewBox inside <svg> is found as "viewbox" too)
- **1.1.0** every HTML 4 named entity (&acute; &eth; &alpha; ...)
