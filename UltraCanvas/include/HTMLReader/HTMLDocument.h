// include/HTMLReader/HTMLDocument.h
// Lightweight HTML/XHTML DOM used by the HTMLReader module.
// This layer is framework-independent (std C++ only) so it can be unit-tested
// without linking the UltraCanvas library. The DOM is consumed by
// HTMLStyleResolver (CSS cascade) and HTMLElementBuilder (native element trees).
// Version: 1.5.0 - Node::sourceStart / sourceEnd: where a node was read from, so an
//                  editor can rewrite one text and leave the rest of the file alone
// Version: 1.4.0 - EscapeText: text made safe to put in HTML (the inverse of DecodeEntities)
// Version: 1.3.1 - merged: the Lines layout (1.3.0) beside the inline-aware single
//                  line and the node overload (1.2.1, 1.2.2), made side by side
// Version: 1.3.0 - ExtractPlainText(html, PlainTextLayout::Lines): the text with
//                  its line structure, for a person to read or quote
// Version: 1.2.2 - ExtractPlainText(const Node&): the text of a parsed element
// Version: 1.2.1 - ExtractPlainText: inline elements keep a word whole; a no-break
//                  space is a space
// Version: 1.2.0 - foreign content keeps its vocabulary's case; attribute lookup
//                  is exact, then ASCII case-insensitive
// Version: 1.1.0 - doctype and quirksMode
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include <cstddef>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>

namespace UltraCanvas {
namespace HTML {

enum class NodeType {
    Document,
    Element,
    Text,
    Comment
};

struct Node;
using NodePtr = std::shared_ptr<Node>;

// One DOM node. A single struct (rather than an Element/Text class hierarchy)
// keeps the parser and consumers simple; `type` says which fields are valid.
struct Node {
    NodeType type = NodeType::Element;

    // Element fields. Tag and attribute names are stored lower-case for HTML
    // elements. Inside <svg> and <math> (foreign content) they carry the case
    // their vocabulary defines - linearGradient, viewBox, definitionURL - as
    // the HTML standard adjusts them, whatever case the source used; HTML
    // resumes inside foreignObject, desc, title and the MathML text elements.
    // HasAttribute / GetAttribute / SetAttribute find a name exactly first
    // and then in any ASCII case, so GetAttribute("viewbox") finds viewBox.
    std::string tag;
    std::vector<std::pair<std::string, std::string>> attributes;

    // Text / Comment content (entity-decoded for Text).
    std::string text;

    std::vector<NodePtr> children;
    Node* parent = nullptr;

    // Where the parser read the node, as byte offsets into the text it was
    // given: a Text node's characters as they are written there (entities
    // not decoded, the whitespace of the file), an Element's start tag from
    // its '<' to past its '>'. kNoSource for a node that is not in the text -
    // the html / head / body the parser supplies, a node built by hand. What
    // an editor needs to change one piece of text and leave every other byte
    // of the file as it was (HTMLSourceText.h).
    static constexpr size_t kNoSource = static_cast<size_t>(-1);
    size_t sourceStart = kNoSource;
    size_t sourceEnd = kNoSource;
    bool HasSource() const { return sourceStart != kNoSource && sourceEnd != kNoSource && sourceEnd >= sourceStart; }

    bool IsElement() const { return type == NodeType::Element; }
    bool IsElement(const std::string& tagName) const {
        return type == NodeType::Element && tag == tagName;
    }
    bool IsText() const { return type == NodeType::Text; }

    bool HasAttribute(const std::string& name) const;
    // Returns "" when absent.
    std::string GetAttribute(const std::string& name) const;
    void SetAttribute(const std::string& name, const std::string& value);

    std::string GetId() const { return GetAttribute("id"); }
    std::vector<std::string> ClassList() const;
    bool HasClass(const std::string& className) const;

    // Concatenated text of this node and all descendants.
    std::string TextContent() const;

    // First descendant element with the given tag (depth-first), or nullptr.
    Node* FindFirst(const std::string& tagName);

    // Depth-first visit of every descendant element (including this one if it
    // is an element). Return false from the callback to stop the walk.
    void ForEachElement(const std::function<bool(Node&)>& fn);
};

struct Document {
    // Root <html> element. The parser guarantees an html/body structure even
    // for fragments, so Body() is always available after a successful parse.
    NodePtr root;

    std::string title;

    // The <!DOCTYPE ...> declaration's text (after "DOCTYPE"), empty when the
    // document has none. quirksMode: the document is laid out as browsers lay
    // out pages without a standards doctype (most HTML mail) - see
    // IsQuirksDoctype.
    std::string doctype;
    bool quirksMode = true;

    // Contents of <style> blocks, in document order.
    std::vector<std::string> styleSheets;
    // hrefs of <link rel="stylesheet">, in document order. The caller resolves
    // and loads these (e.g. from an EPUB archive) and feeds the text to the
    // style resolver.
    std::vector<std::string> styleSheetLinks;

    std::unordered_map<std::string, std::string> meta;

    Node* Head() const;
    Node* Body() const;
    Node* GetElementById(const std::string& id) const;

    int CountElements() const;
};

// Whether a doctype puts a page in quirks mode, as the HTML standard decides
// it (reduced to what pages use): none at all, a name other than "html",
// pre-HTML 4.01 and IETF / vendor public ids, and HTML 4.01 Transitional or
// Frameset without a system id. <!DOCTYPE html>, HTML 4.01 Strict and XHTML
// are standards mode.
bool IsQuirksDoctype(const std::string& doctype, bool present);

// Decode HTML entities (&amp;, &#233;, &#x2019;, ...) into UTF-8.
std::string DecodeEntities(const std::string& text);

// Text as HTML that shows it: & < > " and ' as entities, so it can go in an
// element or a quoted attribute value. The inverse of DecodeEntities.
std::string EscapeText(const std::string& text);

// How ExtractPlainText lays the text out.
enum class PlainTextLayout {
    // All on one line, every run of whitespace - a no-break space counts - a
    // single space. A block, <br> or picture separates words; an inline
    // element (<b>, <span>, <a> ...) does not, as on screen - "wor<b>ld</b>"
    // is "world". For search, indexing, matching and other paths that never
    // show the text.
    SingleLine,
    // As a reader sees it - a browser's innerText, simplified: a block
    // element (<p>, <div>, <li>, <tr>, a heading) on lines of its own, a
    // blank line around paragraphs, headings, quotes and <pre>; <br> a line
    // break; the cells of a table row a tab apart; list items as "- " or
    // "1. "; <pre> as written; a no-break space as a space. What a browser
    // does not show is left out: <head>, <script>, <style>, the hidden
    // attribute, an inline display:none or visibility:hidden (a mail's
    // preheader). For text a person reads or quotes - an HTML mail shown as
    // plain text, the quote in a reply.
    Lines,
};

// Strip all tags from an HTML string; entity-decoded, laid out as `layout`
// says (one line by default).
std::string ExtractPlainText(const std::string& html,
                             PlainTextLayout layout = PlainTextLayout::SingleLine);

// The SingleLine text of an element already parsed (its children, by the
// same rules): what a link, a cell or a heading says, read from the DOM.
std::string ExtractPlainText(const Node& node);

} // namespace HTML
} // namespace UltraCanvas
