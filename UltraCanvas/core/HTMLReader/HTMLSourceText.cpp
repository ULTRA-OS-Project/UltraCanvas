// core/HTMLReader/HTMLSourceText.cpp
// See HTMLSourceText.h: a line's text as an editor holds it, mapped onto the
// source it was parsed from, and the source edits a change of it comes to.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "HTMLReader/HTMLSourceText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace UltraCanvas {
namespace HTML {

namespace {

// HTML's white space: what collapses, and what DecodeEntities never makes.
bool IsHtmlSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

bool IsContinuation(const std::string& s, size_t at) {
    return at < s.size() && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80;
}

} // namespace

std::string EscapeSourceText(const std::string& text, const SourceEditOptions& options) {
    const bool asciiOnly = options.asciiOnly;
    std::string out;
    out.reserve(text.size() + text.size() / 8);
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '&') { out += "&amp;"; ++i; continue; }
        if (c == '<') { out += "&lt;"; ++i; continue; }
        if (c == '>') { out += "&gt;"; ++i; continue; }
        if (c < 0x80 || !asciiOnly) { out += static_cast<char>(c); ++i; continue; }
        // One UTF-8 sequence as its code point.
        int length = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        unsigned code = length == 4 ? (c & 0x07u) : length == 3 ? (c & 0x0Fu) : length == 2 ? (c & 0x1Fu) : 0xFFFDu;
        int taken = 1;
        for (; taken < length && i + taken < text.size() && IsContinuation(text, i + taken); ++taken)
            code = (code << 6) | (static_cast<unsigned char>(text[i + taken]) & 0x3Fu);
        if (taken != length) code = 0xFFFDu;   // a broken sequence: the replacement character
        char reference[16];
        std::snprintf(reference, sizeof(reference), "&#%u;", code);
        out += reference;
        i += static_cast<size_t>(taken);
    }
    return out;
}

SourceText::SourceText(const std::string& source, const std::vector<SourceTextPart>& parts) {
    // White space collapses against what the line already shows: at its
    // start, after a <br> and after another space it shows nothing.
    bool lineStart = true;
    bool afterSpace = false;

    size_t partIndex = 0;   // the part being read, counted from 1
    auto add = [&](PieceKind kind, size_t from, size_t to, const std::string& shown, bool preserved, bool space) {
        Piece piece;
        piece.kind = kind;
        piece.sourceStart = from;
        piece.sourceEnd = to;
        piece.shownStart = text.size();
        piece.shownLength = shown.size();
        piece.preserved = preserved;
        piece.space = space;
        piece.part = partIndex;
        text += shown;
        pieces.push_back(piece);
    };
    // The spaces a line ends in show nothing either: before a <br>, and at
    // the end of the whole line.
    auto dropTrailingSpace = [&]() {
        for (size_t i = pieces.size(); i-- > 0;) {
            Piece& piece = pieces[i];
            if (piece.shownLength == 0) continue;
            if (!piece.space) break;
            text.erase(piece.shownStart, piece.shownLength);
            piece.shownLength = 0;
        }
    };

    for (const SourceTextPart& part : parts) {
        ++partIndex;
        const Node* node = part.node;
        if (!node) continue;
        if (node->IsElement()) {
            if (node->tag == "br") {
                if (!node->HasSource() || node->sourceEnd > source.size()) {
                    editable = false;
                    text += '\n';
                } else {
                    dropTrailingSpace();
                    if (breakSpelling.empty())
                        breakSpelling = source.substr(node->sourceStart, node->sourceEnd - node->sourceStart);
                    add(PieceKind::Break, node->sourceStart, node->sourceEnd, "\n", false, false);
                }
                lineStart = true;
                afterSpace = false;
            } else {
                // A picture in the line: no text, but something a space
                // before it and a space after it both stand against.
                lineStart = false;
                afterSpace = false;
            }
            continue;
        }
        if (node->type != NodeType::Text) continue;

        if (!node->HasSource() || node->sourceEnd > source.size()) {
            editable = false;
            text += node->text;
            lineStart = false;
            afterSpace = false;
            continue;
        }
        const size_t base = node->sourceStart;
        const std::string raw = source.substr(base, node->sourceEnd - base);
        // The source has to be this node's: decoded, it is the node's text
        // (or white space the parser folded into one space).
        const bool blank = std::all_of(raw.begin(), raw.end(), IsHtmlSpace);
        if (!(DecodeEntities(raw) == node->text || (blank && node->text == " "))) {
            editable = false;
            text += node->text;
            lineStart = false;
            afterSpace = false;
            continue;
        }

        const bool preserved = part.preserveWhitespace;
        size_t plainStart = std::string::npos;
        auto flushPlain = [&](size_t upTo) {
            if (plainStart == std::string::npos) return;
            add(PieceKind::Plain, base + plainStart, base + upTo, raw.substr(plainStart, upTo - plainStart), preserved, false);
            plainStart = std::string::npos;
            lineStart = false;
            afterSpace = false;
        };
        for (size_t i = 0; i < raw.size();) {
            const char c = raw[i];
            if (IsHtmlSpace(c)) {
                if (preserved) {
                    // A line end of the file is one newline in the field.
                    if (c == '\r') {
                        flushPlain(i);
                        const size_t end = (i + 1 < raw.size() && raw[i + 1] == '\n') ? i + 2 : i + 1;
                        add(PieceKind::Atom, base + i, base + end, "\n", true, false);
                        i = end;
                    } else {
                        if (plainStart == std::string::npos) plainStart = i;
                        ++i;
                    }
                    continue;
                }
                flushPlain(i);
                size_t end = i;
                while (end < raw.size() && IsHtmlSpace(raw[end])) ++end;
                const bool shows = !lineStart && !afterSpace;
                add(PieceKind::Atom, base + i, base + end, shows ? " " : "", false, true);
                afterSpace = true;
                i = end;
                continue;
            }
            if (c == '&') {
                // An entity, as DecodeEntities reads one: up to a ';' close by.
                const size_t semi = raw.find(';', i + 1);
                if (semi != std::string::npos && semi - i <= 10) {
                    const std::string token = raw.substr(i, semi - i + 1);
                    const std::string decoded = DecodeEntities(token);
                    if (decoded != token) {
                        flushPlain(i);
                        add(PieceKind::Atom, base + i, base + semi + 1, decoded, preserved, false);
                        lineStart = false;
                        afterSpace = false;
                        i = semi + 1;
                        continue;
                    }
                }
            }
            if (plainStart == std::string::npos) plainStart = i;
            ++i;
        }
        flushPlain(raw.size());
    }
    dropTrailingSpace();
}

namespace {

// One stretch of the shown text that changed: [from, to) of it goes and
// `inserted` comes in its place.
struct Hunk {
    size_t from = 0, to = 0;
    std::string inserted;
};

// The words, the runs of spaces and the line breaks of a text, as byte ranges.
std::vector<std::pair<size_t, size_t>> Words(const std::string& text) {
    std::vector<std::pair<size_t, size_t>> words;
    size_t i = 0;
    while (i < text.size()) {
        const size_t start = i;
        if (text[i] == '\n') {
            ++i;
        } else if (text[i] == ' ' || text[i] == '\t') {
            while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
        } else {
            while (i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\n') ++i;
        }
        words.emplace_back(start, i);
    }
    return words;
}

// A hunk without the characters its two sides start and end with alike, cut
// between characters of both.
void Tighten(const std::string& text, Hunk& hunk) {
    const std::string was = text.substr(hunk.from, hunk.to - hunk.from);
    const std::string& now = hunk.inserted;
    size_t prefix = 0;
    const size_t shortest = std::min(was.size(), now.size());
    while (prefix < shortest && was[prefix] == now[prefix]) ++prefix;
    while (prefix > 0 && (IsContinuation(was, prefix) || IsContinuation(now, prefix))) --prefix;
    size_t suffix = 0;
    while (suffix < shortest - prefix && was[was.size() - 1 - suffix] == now[now.size() - 1 - suffix]) ++suffix;
    while (suffix > 0 && (IsContinuation(was, was.size() - suffix) || IsContinuation(now, now.size() - suffix))) --suffix;
    hunk.inserted = now.substr(prefix, now.size() - suffix - prefix);
    hunk.to -= suffix;
    hunk.from += prefix;
}

// What changed between the text shown and the text edited: word by word
// (the longest run of words both have in common stays), so that two words
// changed in one line are two small changes and what lies between them is
// not written again. A text too long to compare word by word is one change
// from its first difference to its last.
std::vector<Hunk> Changes(const std::string& text, const std::string& edited) {
    std::vector<Hunk> hunks;
    const std::vector<std::pair<size_t, size_t>> a = Words(text), b = Words(edited);
    auto same = [&](size_t i, size_t j) {
        return a[i].second - a[i].first == b[j].second - b[j].first &&
               text.compare(a[i].first, a[i].second - a[i].first, edited, b[j].first, b[j].second - b[j].first) == 0;
    };
    // The words both start and end with are not compared.
    size_t head = 0;
    while (head < a.size() && head < b.size() && same(head, head)) ++head;
    size_t tail = 0;
    while (tail < a.size() - head && tail < b.size() - head && same(a.size() - 1 - tail, b.size() - 1 - tail)) ++tail;
    const size_t n = a.size() - head - tail, m = b.size() - head - tail;
    auto startA = [&](size_t i) { return i < a.size() ? a[i].first : text.size(); };
    auto startB = [&](size_t j) { return j < b.size() ? b[j].first : edited.size(); };
    const size_t kMostCells = 4000000;
    if (n == 0 || m == 0 || n > kMostCells / m) {
        Hunk hunk;
        hunk.from = startA(head);
        hunk.to = startA(head + n);
        hunk.inserted = edited.substr(startB(head), startB(head + m) - startB(head));
        hunks.push_back(std::move(hunk));
    } else {
        // common[i][j]: the words a[head+i..] and b[head+j..] have in common, in order.
        std::vector<uint32_t> common((n + 1) * (m + 1), 0);
        auto at = [&](size_t i, size_t j) -> uint32_t& { return common[i * (m + 1) + j]; };
        for (size_t i = n; i-- > 0;)
            for (size_t j = m; j-- > 0;)
                at(i, j) = same(head + i, head + j) ? at(i + 1, j + 1) + 1 : std::max(at(i + 1, j), at(i, j + 1));
        size_t i = 0, j = 0;
        bool open = false;
        size_t fromA = 0, fromB = 0;
        auto close = [&]() {
            if (!open) return;
            Hunk hunk;
            hunk.from = startA(head + fromA);
            hunk.to = startA(head + i);
            hunk.inserted = edited.substr(startB(head + fromB), startB(head + j) - startB(head + fromB));
            hunks.push_back(std::move(hunk));
            open = false;
        };
        while (i < n || j < m) {
            if (i < n && j < m && same(head + i, head + j) && at(i, j) == at(i + 1, j + 1) + 1) {
                close();
                ++i;
                ++j;
                continue;
            }
            if (!open) {
                open = true;
                fromA = i;
                fromB = j;
            }
            if (j >= m || (i < n && at(i + 1, j) >= at(i, j + 1))) ++i;
            else ++j;
        }
        close();
    }
    for (Hunk& hunk : hunks) Tighten(text, hunk);
    hunks.erase(std::remove_if(hunks.begin(), hunks.end(),
                               [](const Hunk& hunk) { return hunk.from == hunk.to && hunk.inserted.empty(); }),
                hunks.end());
    return hunks;
}

} // namespace

std::vector<SourceEdit> SourceText::EditsFor(const std::string& editedText, const SourceEditOptions& options) const {
    std::vector<SourceEdit> edits;
    if (!editable) return edits;
    std::string edited;
    edited.reserve(editedText.size());
    for (size_t i = 0; i < editedText.size(); ++i) {
        if (editedText[i] == '\r') {
            if (i + 1 < editedText.size() && editedText[i + 1] == '\n') continue;
            edited += '\n';
        } else {
            edited += editedText[i];
        }
    }
    if (edited == text) return edits;

    // Every stretch that changed, each rewritten where it stands. Should two
    // of them reach for the same bytes - an entity of several characters cut
    // by both - the line is rewritten as one change instead.
    std::vector<Hunk> hunks = Changes(text, edited);
    // A word taken out goes with the space before it or the space after it;
    // the text reads the same either way. It goes with the one that leaves
    // more of the markup alone: "About us" losing " us" inside its link,
    // not "us" and the line end between that link and the next.
    auto nodesIn = [&](size_t from, size_t to) {
        size_t count = 0, last = 0;
        for (const Piece& piece : pieces) {
            if (piece.shownLength == 0 || piece.shownStart + piece.shownLength <= from || piece.shownStart >= to) continue;
            if (piece.part != last) ++count;
            last = piece.part;
        }
        return count;
    };
    for (size_t h = 0; h < hunks.size(); ++h) {
        Hunk& hunk = hunks[h];
        if (!hunk.inserted.empty() || hunk.from == hunk.to) continue;
        const size_t floor = h == 0 ? 0 : hunks[h - 1].to;
        size_t slide = 0;
        while (hunk.from - slide > floor && slide < hunk.to - hunk.from &&
               text[hunk.from - 1 - slide] == text[hunk.to - 1 - slide])
            ++slide;
        while (slide > 0 && IsContinuation(text, hunk.from - slide)) --slide;
        if (slide > 0 && nodesIn(hunk.from - slide, hunk.to - slide) < nodesIn(hunk.from, hunk.to)) {
            hunk.from -= slide;
            hunk.to -= slide;
        }
    }
    for (int attempt = 0; attempt < 2; ++attempt) {
        edits.clear();
        bool placedAll = true;
        for (const Hunk& hunk : hunks) placedAll = AddChange(hunk.from, hunk.to, hunk.inserted, options, edits) && placedAll;
        std::sort(edits.begin(), edits.end(), [](const SourceEdit& a, const SourceEdit& b) {
            return a.start != b.start ? a.start < b.start : a.end < b.end;
        });
        bool apart = placedAll;
        for (size_t i = 1; apart && i < edits.size(); ++i) apart = edits[i - 1].end <= edits[i].start;
        if (apart) return edits;
        if (hunks.size() < 2) break;
        Hunk whole;
        whole.from = hunks.front().from;
        whole.to = hunks.back().to;
        const size_t kept = text.size() - whole.to;      // the end both texts share
        whole.inserted = edited.substr(whole.from, edited.size() - kept - whole.from);
        hunks.assign(1, std::move(whole));
    }
    return {};
}

// One change: [from, to) of the shown text goes, `inserted` comes. False
// when there is nowhere to put it.
bool SourceText::AddChange(size_t from, size_t to, std::string inserted, const SourceEditOptions& options,
                           std::vector<SourceEdit>& edits) const {
    const size_t firstOwn = edits.size();    // a change's edits join each other, never another change's
    // An entity or a <br> goes whole: where the change cuts one in two (an
    // entity of several characters), all of it goes and what the change
    // kept of it comes back as plain text.
    for (const Piece& piece : pieces) {
        if (piece.kind == PieceKind::Plain || piece.shownLength == 0) continue;
        const size_t start = piece.shownStart, end = piece.shownStart + piece.shownLength;
        if (end <= from || start >= to) continue;
        if (start < from) {
            inserted.insert(0, text, start, from - start);
            from = start;
        }
        if (end > to) {
            inserted.append(text, to, end - to);
            to = end;
        }
    }

    // What goes: the part of every shown piece inside [from, to).
    for (const Piece& piece : pieces) {
        if (piece.shownLength == 0) continue;
        const size_t start = piece.shownStart, end = piece.shownStart + piece.shownLength;
        const size_t cutFrom = std::max(start, from), cutTo = std::min(end, to);
        if (cutFrom >= cutTo) continue;
        SourceEdit edit;
        if (piece.kind == PieceKind::Plain) {
            edit.start = piece.sourceStart + (cutFrom - start);
            edit.end = piece.sourceStart + (cutTo - start);
        } else {
            edit.start = piece.sourceStart;
            edit.end = piece.sourceEnd;
        }
        if (edits.size() > firstOwn && edits.back().end == edit.start) edits.back().end = edit.end;   // neighbours in one node
        else edits.push_back(edit);
    }

    if (!inserted.empty()) {
        // Where the new text goes: into the piece the caret stood in or at
        // the end of - typing after a bold word goes on in bold, as in any
        // editor - else in front of the piece that starts there.
        const Piece* home = nullptr;
        size_t position = 0;
        for (const Piece& piece : pieces) {
            if (piece.shownLength == 0) continue;
            const size_t start = piece.shownStart, end = piece.shownStart + piece.shownLength;
            if (start < from && from <= end) {
                home = &piece;
                position = piece.kind == PieceKind::Plain ? piece.sourceStart + (from - start) : piece.sourceEnd;
                break;
            }
            if (start == from && !home) {
                home = &piece;
                position = piece.sourceStart;
            }
        }
        if (!home) {
            // Nothing shown at all (a line of collapsed space): into the
            // first piece there is.
            if (pieces.empty()) return false;
            home = &pieces.front();
            position = home->sourceStart;
        }
        // The text as HTML: a line break is the line's own <br>, or stays a
        // line break where white space is preserved.
        const std::string lineBreak = home->preserved ? std::string("\n")
                                                      : !breakSpelling.empty() ? breakSpelling : options.lineBreak;
        std::string html;
        size_t lineFrom = 0;
        while (true) {
            const size_t lineEnd = inserted.find('\n', lineFrom);
            html += EscapeSourceText(inserted.substr(lineFrom, lineEnd == std::string::npos ? std::string::npos : lineEnd - lineFrom),
                                     options);
            if (lineEnd == std::string::npos) break;
            html += lineBreak;
            lineFrom = lineEnd + 1;
        }
        // Beside a range that goes it is one edit; otherwise one of its own.
        bool placed = false;
        for (size_t i = firstOwn; i < edits.size(); ++i) {
            SourceEdit& edit = edits[i];
            if (edit.start == position) {
                edit.text = html + edit.text;
                placed = true;
                break;
            }
            if (edit.end == position) {
                edit.text += html;
                placed = true;
                break;
            }
        }
        if (!placed) edits.push_back(SourceEdit{position, position, html});
    }
    return true;
}

bool ApplySourceEdits(std::string& source, std::vector<SourceEdit> edits) {
    std::sort(edits.begin(), edits.end(), [](const SourceEdit& a, const SourceEdit& b) {
        return a.start != b.start ? a.start < b.start : a.end < b.end;
    });
    for (size_t i = 0; i < edits.size(); ++i) {
        if (edits[i].start > edits[i].end || edits[i].end > source.size()) return false;
        if (i > 0 && edits[i].start < edits[i - 1].end) return false;
    }
    for (size_t i = edits.size(); i-- > 0;)
        source.replace(edits[i].start, edits[i].end - edits[i].start, edits[i].text);
    return true;
}

} // namespace HTML
} // namespace UltraCanvas
