# UltraCanvas/include/HTMLReader/HTMLDocument.h

- **1.5.0** (2026-12-12) Node::sourceStart / sourceEnd: where a node was read from, so an editor can rewrite one text and leave the rest of the file alone
- **1.4.0** EscapeText: text made safe to put in HTML (the inverse of DecodeEntities)
- **1.3.1** merged: the Lines layout (1.3.0) beside the inline-aware single line and the node overload (1.2.1, 1.2.2), made side by side
- **1.3.0** ExtractPlainText(html, PlainTextLayout::Lines): the text with its line structure, for a person to read or quote
- **1.2.2** ExtractPlainText(const Node&): the text of a parsed element
- **1.2.1** ExtractPlainText: inline elements keep a word whole; a no-break space is a space
- **1.2.0** foreign content keeps its vocabulary's case; attribute lookup is exact, then ASCII case-insensitive
- **1.1.0** doctype and quirksMode
