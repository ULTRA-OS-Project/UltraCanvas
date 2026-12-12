// include/HTMLReader/HTMLParser.h
// Tolerant HTML/XHTML parser producing an HTML::Document.
// Handles real-world eBook markup: unclosed <p>/<li>, void elements,
// self-closing XHTML syntax, comments, CDATA sections, doctype, entities,
// and raw-text elements (<style>, <script>). A CDATA section is read past
// and its text dropped, as a browser does in HTML; it is kept as text only
// with ParseOptions::cdataAsText. Framework-independent.
// Version: 1.5.0 - every node read from the text knows where (Node::sourceStart / sourceEnd)
// Version: 1.4.1 - the head says CDATA's text is dropped unless cdataAsText
// Version: 1.4.0 - ParseOptions::cdataAsText: CDATA sections kept as text (feeds, XML)
// Version: 1.3.0 - kMaxTreeDepth: elements nest at most 128 deep
// Version: 1.2.0 - foreign content: inside <svg> and <math>, tag and attribute
//                  names take the case their vocabulary defines (linearGradient,
//                  viewBox), as the HTML standard adjusts them
// Version: 1.1.0 - records the doctype (Document::doctype / quirksMode)
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "HTMLReader/HTMLDocument.h"

namespace UltraCanvas {
namespace HTML {

// How deep elements nest at most. Everything that reads the tree - the style
// resolver, the element builder, the layout, the DOM's own destructor - walks
// it recursively, so a page of ten thousand nested <div>s (a few kilobytes of
// a hostile mail) overflowed the stack. An element that would open deeper is
// kept, but as a leaf: what follows it lands beside it, as browsers flatten
// past their own limit. 128 leaves the builder and the layout a wide margin
// on a 1 MB stack (Windows' main thread, in a debug build) and is far beyond
// what real mail or books nest.
constexpr size_t kMaxTreeDepth = 128;

struct ParseOptions {
    // Keep whitespace-only text nodes. Off by default: they are meaningless
    // between block elements and the builder collapses inline whitespace
    // anyway ( <pre> content is always preserved regardless of this flag).
    bool keepWhitespaceNodes = false;
    // Keep a <![CDATA[ ... ]]> section as the text of the element it stands
    // in, its characters as written (no entities decoded, no tags). Off by
    // default: in HTML content a browser takes a CDATA section for a comment
    // and shows nothing of it. On for XML that wraps text in CDATA - an RSS
    // or Atom feed's titles and descriptions.
    bool cdataAsText = false;
};

class Parser {
public:
    Document Parse(const std::string& html, const ParseOptions& options = {});

    const std::vector<std::string>& Errors() const { return errors; }

private:
    std::string input;
    size_t pos = 0;
    // The doctype seen while parsing (text after "DOCTYPE"), and whether any.
    std::string doctype;
    bool sawDoctype = false;
    ParseOptions opts;
    std::vector<std::string> errors;

    char Cur() const { return pos < input.size() ? input[pos] : '\0'; }
    char Peek(size_t offset = 1) const {
        return pos + offset < input.size() ? input[pos + offset] : '\0';
    }
    bool AtEnd() const { return pos >= input.size(); }
    bool Match(const char* s) const;
    void SkipUntil(const char* s);

    // What the open elements say the next tag is: HTML, or foreign content
    // (HTML standard 13.2.6.5) inside <svg> or <math>, up to an HTML
    // integration point (foreignObject, desc, title; mi, mo, mn, ms, mtext,
    // annotation-xml), where names are case-adjusted to the SVG / MathML
    // vocabulary (linearGradient, viewBox, definitionURL) instead of
    // lower-cased.
    enum class Content { Html, Svg, MathMl };
    static Content ContentOf(const std::vector<Node*>& openStack);

    void ParseNodes(Node* parent, std::vector<Node*>& openStack);
    void ParseTag(Node* parent, std::vector<Node*>& openStack);
    void ParseComment();
    std::string ParseTagName();
    void ParseAttributes(Node& element, Content content);
    std::string ParseAttributeValue();
    void ParseRawText(Node& element); // <style>/<script> content up to end tag

    // `start` and `end`: where the text stands in the input (Node::sourceStart).
    void AddText(Node* parent, std::string text, bool inPre, size_t start, size_t end);

    static std::string Trimmed(const std::string& text);

    void Error(const std::string& message);
};

} // namespace HTML
} // namespace UltraCanvas
