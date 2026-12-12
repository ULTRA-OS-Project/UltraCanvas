// include/HTMLReader/HTMLSourceText.h
// The text of a line of inline content as a person edits it, tied to where
// each character is written in the HTML it was parsed from - so an editor
// can change a word of a page and write the file back with nothing else in
// it touched: the markup around the text, the attributes, the indentation,
// the entities and the line breaks of everything that was not edited stay
// byte for byte.
//
// A SourceText is made from the document's source and the nodes a line
// shows, in order (a paragraph's text nodes with the <b>, <a> and <span>
// around them looked through, its <br>s, its inline pictures - what
// BuildResult::textRuns lists for every label the element builder makes).
// Text() is that line as a text field holds it: white space collapsed as a
// browser collapses it, entities decoded, a <br> a newline. EditsFor(edited)
// compares it with what the field holds afterwards and answers with the
// source ranges to rewrite - only the characters that differ, each in the
// text node it stood in, so "Hello <b>world</b>" edited to "Hello <b>there</b>"
// rewrites five bytes inside the <b>. ApplySourceEdits writes them into the
// source; parse it again and the document shows the change.
//
// Framework-independent, like the parser: std C++ and the DOM only.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "HTMLReader/HTMLDocument.h"

#include <cstddef>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace HTML {

// One node a line of inline content shows.
struct SourceTextPart {
    // A Text node, a <br>, or another element standing in the line (an
    // inline picture: it holds no text, but the spaces either side of it
    // are both shown).
    const Node* node = nullptr;
    // The text is shown as written (white-space: pre, a <pre>): its spaces
    // and line breaks are characters, not white space to collapse.
    bool preserveWhitespace = false;
};

// Bytes [start, end) of the source replaced by `text` (HTML, escaped).
struct SourceEdit {
    size_t start = 0;
    size_t end = 0;
    std::string text;
};

struct SourceEditOptions {
    // Characters outside ASCII are written as numeric references (&#233;):
    // for a file that is not UTF-8, where they mean the same in any charset.
    bool asciiOnly = false;
    // What a line break typed into the text becomes where the line has no
    // <br> to copy the spelling of (XHTML: "<br />"). In preserved white
    // space a line break stays a line break.
    std::string lineBreak = "<br>";
};

class SourceText {
public:
    SourceText() = default;
    // `source` is the text the document was parsed from; the parts' nodes
    // are that document's.
    SourceText(const std::string& source, const std::vector<SourceTextPart>& parts);

    // The line as a text field shows it.
    const std::string& Text() const { return text; }
    // Whether every part was found in the source as the document has it.
    // False - a node made by hand, a source that is not the document's, a
    // CDATA section - and the text can be shown but not edited.
    bool Editable() const { return editable; }

    // The source ranges to rewrite so that the line reads `edited` (a
    // "\r\n" in it is a "\n"), in source order, none overlapping. Empty when
    // nothing differs, or when the text is not Editable().
    std::vector<SourceEdit> EditsFor(const std::string& edited, const SourceEditOptions& options = {}) const;

private:
    bool AddChange(size_t from, size_t to, std::string inserted, const SourceEditOptions& options,
                   std::vector<SourceEdit>& edits) const;
    enum class PieceKind {
        Plain,    // bytes shown as they are written: a shown offset maps onto a source offset
        Atom,     // one indivisible thing: an entity, a run of white space
        Break     // a <br>, shown as a newline
    };
    struct Piece {
        PieceKind kind = PieceKind::Plain;
        size_t sourceStart = 0, sourceEnd = 0;
        size_t shownStart = 0, shownLength = 0;   // in `text`; a collapsed space shows nothing
        bool preserved = false;                   // in preserved white space
        bool space = false;                       // collapsible white space
        size_t part = 0;                          // which of the line's parts it is of, from 1
    };
    std::string text;
    std::vector<Piece> pieces;
    bool editable = true;
    std::string breakSpelling;                    // the first <br> of the line, as written
};

// Text as it is written between two tags: & < and > as entities, quotes as
// they are (a page's "don't" stays readable in its source), and with
// options.asciiOnly every character outside ASCII as a numeric reference.
// Line breaks are left as they are.
std::string EscapeSourceText(const std::string& text, const SourceEditOptions& options = {});

// Writes the edits into `source`. False, and `source` as it was, when one
// reaches past its end or two overlap.
bool ApplySourceEdits(std::string& source, std::vector<SourceEdit> edits);

} // namespace HTML
} // namespace UltraCanvas
