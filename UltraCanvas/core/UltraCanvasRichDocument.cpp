// core/UltraCanvasRichDocument.cpp
// UCRichDocument serializers: Markdown (editable round-trip), HTML
// (read-only rich view), plain text — plus media helpers shared by the
// ODT/DOCX readers and writers.
// Author: UltraCanvas Framework

#include "UltraCanvasRichDocument.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "HTMLReader/HTMLRichDocumentImporter.h"   // FromHTML
#include "UltraCanvasTextUtils.h"   // FormatFloatClassic

#include <algorithm>
#include <cmath>
#include <locale>
#include <map>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <tuple>

namespace UltraCanvas {

namespace {

// ===== SMALL SHARED HELPERS =====

std::string ToLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string Base64Encode(const std::vector<uint8_t>& data) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < data.size()) {
        uint32_t v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out.push_back(alphabet[(v >> 18) & 63]);
        out.push_back(alphabet[(v >> 12) & 63]);
        out.push_back(alphabet[(v >> 6) & 63]);
        out.push_back(alphabet[v & 63]);
        i += 3;
    }
    if (i + 1 == data.size()) {
        uint32_t v = data[i] << 16;
        out.push_back(alphabet[(v >> 18) & 63]);
        out.push_back(alphabet[(v >> 12) & 63]);
        out += "==";
    } else if (i + 2 == data.size()) {
        uint32_t v = (data[i] << 16) | (data[i + 1] << 8);
        out.push_back(alphabet[(v >> 18) & 63]);
        out.push_back(alphabet[(v >> 12) & 63]);
        out.push_back(alphabet[(v >> 6) & 63]);
        out.push_back('=');
    }
    return out;
}

std::string EscapeHtml(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out.push_back(c);
        }
    }
    return out;
}

// ===== MARKDOWN EMISSION =====

// Escapes characters that would otherwise start emphasis/code/link markup.
// Kept minimal on purpose: the escaped text is what the user sees and edits
// in MarkdownHybrid mode, so noise must stay low.
std::string EscapeMarkdownText(const std::string& text, bool inTableCell) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        // An embedded equation (OMML / MathML import) is LaTeX between $...$;
        // it is copied verbatim so the Markdown pipeline can typeset it.
        if (c == '$') {
            const size_t close = text.find('$', i + 1);
            if (close != std::string::npos && close > i + 1) {
                out.append(text, i, close - i + 1);
                i = close;
                continue;
            }
        }
        if (c == '\\' || c == '*' || c == '`' || c == '[') {
            out.push_back('\\');
        } else if (inTableCell && c == '|') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return out;
}

// Merges adjacent runs whose formatting is identical so per-run markers do
// not produce "**a****b**".
std::vector<RichTextRun> MergeAdjacentRuns(const std::vector<RichTextRun>& runs) {
    std::vector<RichTextRun> merged;
    for (const auto& run : runs) {
        if (!merged.empty() && !run.lineBreakBefore
            && merged.back().HasSameFormatting(run)) {
            merged.back().text += run.text;
        } else {
            merged.push_back(run);
        }
    }
    return merged;
}

// The bare markers of a quote level on an otherwise empty line: ">", "> >".
std::string QuoteMarker(int level) {
    std::string marker;
    for (int i = 0; i < level; ++i) marker += i == 0 ? ">" : " >";
    return marker;
}

// Puts one "> " per quote level in front of every line of `text` - the
// mail-quote convention Markdown shares ("> > " for a quote inside a quote).
// An empty line gets the bare markers, so the quote does not break there.
std::string QuoteLines(const std::string& text, int level) {
    if (level <= 0 || text.empty()) return text;
    std::string prefix;
    for (int i = 0; i < level; ++i) prefix += "> ";
    std::string out;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        const bool lastLine = end == std::string::npos;
        if (lastLine) end = text.size();
        if (end == start) {
            out += QuoteMarker(level);
        } else {
            out += prefix;
            out.append(text, start, end - start);
        }
        if (!lastLine) out += '\n';
        start = end + 1;
    }
    return out;
}

// Emphasis markers only work when they hug non-space characters, so leading/
// trailing whitespace is emitted outside the markers.
void SplitEdgeWhitespace(const std::string& text, std::string& lead,
                         std::string& core, std::string& trail) {
    size_t begin = text.find_first_not_of(" \t");
    if (begin == std::string::npos) {
        lead = text;
        core.clear();
        trail.clear();
        return;
    }
    size_t end = text.find_last_not_of(" \t");
    lead = text.substr(0, begin);
    core = text.substr(begin, end - begin + 1);
    trail = text.substr(end + 1);
}

// The concatenated run text with each inline-image placeholder replaced by its
// alt text in brackets. ConcatenateRunText() must keep returning the raw
// placeholder - positions index into it - so anything meant for a human reads
// through here instead.
std::string RunsToReadableText(const std::vector<RichTextRun>& runs) {
    std::string out;
    for (const auto& run : runs) {
        if (run.lineBreakBefore) out += '\n';
        if (run.IsDeleted()) continue;          // a tracked deletion: the text as it will be
        if (run.IsInlineImage()) {
            out += "[" + (run.imageAltText.empty() ? std::string("image") : run.imageAltText) + "]";
        } else if (run.IsNoteReference()) {
            out += "[" + run.text + "]";
        } else {
            out += run.text;
        }
    }
    return out;
}

std::string RunToMarkdown(const RichTextRun& run, bool inTableCell,
                          const std::vector<std::string>* mediaPaths = nullptr) {
    // An inline picture is a markdown image reference sitting in the line, not
    // a paragraph of its own. With no media directory to write files into there
    // is no path to point at, so it degrades to its alt text in brackets -
    // the same way a block image does.
    if (run.IsInlineImage()) {
        const std::string alt = run.imageAltText.empty() ? std::string("image") : run.imageAltText;
        if (mediaPaths && run.mediaIndex >= 0
            && run.mediaIndex < static_cast<int>(mediaPaths->size())
            && !(*mediaPaths)[static_cast<size_t>(run.mediaIndex)].empty()) {
            return "![" + alt + "](" + (*mediaPaths)[static_cast<size_t>(run.mediaIndex)] + ")";
        }
        return "[" + alt + "]";
    }

    // A note reference is Markdown's footnote reference.
    if (run.IsNoteReference()) return "[^" + run.text + "]";

    std::string lead, core, trail;
    SplitEdgeWhitespace(run.text, lead, core, trail);
    if (core.empty()) return run.text;

    std::string body;
    if (run.math) {
        // LaTeX source between single dollars, unescaped: the Markdown pipeline
        // hands it to the math engine. Hard breaks would end the formula, so
        // the source is flattened to one line.
        body = "$";
        for (char c : core) body.push_back(c == '\n' ? ' ' : c);
        body += "$";
    } else if (run.code) {
        // Inline code swallows other emphasis; pick a fence that is not in the text.
        std::string fence = "`";
        while (core.find(fence) != std::string::npos) fence += "`";
        body = fence + core + fence;
    } else {
        body = EscapeMarkdownText(core, inTableCell);
        if (run.bold && run.italic) body = "***" + body + "***";
        else if (run.bold)          body = "**" + body + "**";
        else if (run.italic)        body = "*" + body + "*";
        if (run.strikethrough)      body = "~~" + body + "~~";
        // ^x^ / ~x~ are the TextArea's super-/subscript markers; they only
        // work around a single word, so longer spans stay plain text.
        const bool oneWord = body.find_first_of(" \t^~") == std::string::npos;
        if (run.superscript && oneWord)     body = "^" + body + "^";
        else if (run.subscript && oneWord)  body = "~" + body + "~";
    }
    if (!run.linkTarget.empty()) {
        body = "[" + body + "](" + run.linkTarget + ")";
    }
    return lead + body + trail;
}

std::string RunsToMarkdown(const std::vector<RichTextRun>& runs, bool inTableCell,
                           const std::vector<std::string>* mediaPaths = nullptr) {
    std::string out;
    for (const auto& run : MergeAdjacentRuns(runs)) {
        if (run.lineBreakBefore && !out.empty()) {
            // Hard break inside a paragraph: markdown two-space line break in
            // normal flow, "<br>" is avoided; inside table cells fall back to a space.
            out += inTableCell ? " " : "  \n";
        }
        if (run.IsDeleted()) continue;
        out += RunToMarkdown(run, inTableCell, mediaPaths);
    }
    return out;
}

// ===== MARKDOWN PARSING (inline) =====

struct InlineStyleState {
    bool bold = false;
    bool italic = false;
    bool strikethrough = false;
    std::string linkTarget;
};

void AppendTextRun(std::vector<RichTextRun>& runs, const std::string& text,
                   const InlineStyleState& style) {
    if (text.empty()) return;
    RichTextRun run;
    run.text = text;
    run.bold = style.bold;
    run.italic = style.italic;
    run.strikethrough = style.strikethrough;
    run.linkTarget = style.linkTarget;
    runs.push_back(run);
}

// Finds the matching closing marker (e.g. "**") starting the search at from.
size_t FindClosingMarker(const std::string& text, size_t from, const std::string& marker) {
    while (from < text.size()) {
        size_t pos = text.find(marker, from);
        if (pos == std::string::npos) return std::string::npos;
        if (pos > 0 && text[pos - 1] == '\\') {
            from = pos + 1;
            continue;
        }
        return pos;
    }
    return std::string::npos;
}

void ParseInlineMarkdown(const std::string& text, const InlineStyleState& style,
                         std::vector<RichTextRun>& runs);

// Footnote labels met while FromMarkdown reads a document, in order: a
// reference's noteIndex is its label's place here. Null outside that.
thread_local std::vector<std::string>* gMarkdownNoteLabels = nullptr;

// Handles a *...* / **...** / ***...*** / ~~...~~ span. Returns true and
// advances pos past the span when a well-formed closing marker exists.
bool TryParseEmphasis(const std::string& text, size_t& pos, const InlineStyleState& style,
                      std::vector<RichTextRun>& runs, std::string& pending) {
    char c = text[pos];
    size_t markerLen = 1;
    while (markerLen < 3 && pos + markerLen < text.size() && text[pos + markerLen] == c) {
        ++markerLen;
    }
    if (c == '~' && markerLen < 2) return false;   // single ~ is literal
    if (c == '~') markerLen = 2;
    std::string marker = std::string(markerLen, c);

    size_t close = FindClosingMarker(text, pos + markerLen, marker);
    if (close == std::string::npos) return false;
    std::string inner = text.substr(pos + markerLen, close - pos - markerLen);
    if (inner.empty() || inner.front() == ' ' || inner.back() == ' ') return false;

    AppendTextRun(runs, pending, style);
    pending.clear();

    InlineStyleState innerStyle = style;
    if (c == '~') {
        innerStyle.strikethrough = true;
    } else {
        if (markerLen >= 2) innerStyle.bold = true;
        if (markerLen == 1 || markerLen == 3) innerStyle.italic = true;
    }
    ParseInlineMarkdown(inner, innerStyle, runs);
    pos = close + markerLen;
    return true;
}

// Handles [text](url). Returns true and advances pos on success.
bool TryParseLink(const std::string& text, size_t& pos, const InlineStyleState& style,
                  std::vector<RichTextRun>& runs, std::string& pending) {
    size_t closeBracket = FindClosingMarker(text, pos + 1, "]");
    if (closeBracket == std::string::npos) return false;
    if (closeBracket + 1 >= text.size() || text[closeBracket + 1] != '(') return false;
    size_t closeParen = text.find(')', closeBracket + 2);
    if (closeParen == std::string::npos) return false;

    AppendTextRun(runs, pending, style);
    pending.clear();

    InlineStyleState innerStyle = style;
    innerStyle.linkTarget = text.substr(closeBracket + 2, closeParen - closeBracket - 2);
    ParseInlineMarkdown(text.substr(pos + 1, closeBracket - pos - 1), innerStyle, runs);
    pos = closeParen + 1;
    return true;
}

void ParseInlineMarkdown(const std::string& text, const InlineStyleState& style,
                         std::vector<RichTextRun>& runs) {
    std::string pending;
    size_t pos = 0;
    while (pos < text.size()) {
        char c = text[pos];
        if (c == '\\' && pos + 1 < text.size()) {
            pending.push_back(text[pos + 1]);
            pos += 2;
            continue;
        }
        if (c == '`') {
            size_t fenceLen = 1;
            while (pos + fenceLen < text.size() && text[pos + fenceLen] == '`') ++fenceLen;
            std::string fence(fenceLen, '`');
            size_t close = text.find(fence, pos + fenceLen);
            if (close != std::string::npos) {
                AppendTextRun(runs, pending, style);
                pending.clear();
                RichTextRun codeRun;
                codeRun.text = text.substr(pos + fenceLen, close - pos - fenceLen);
                codeRun.code = true;
                codeRun.bold = style.bold;
                codeRun.italic = style.italic;
                codeRun.strikethrough = style.strikethrough;
                codeRun.linkTarget = style.linkTarget;
                runs.push_back(codeRun);
                pos = close + fenceLen;
                continue;
            }
        }
        if ((c == '*' || c == '_' || c == '~')
            && TryParseEmphasis(text, pos, style, runs, pending)) {
            continue;
        }
        if (c == '!' && pos + 1 < text.size() && text[pos + 1] == '[') {
            // Inline image inside mixed content: degrade to its alt text.
            size_t closeBracket = FindClosingMarker(text, pos + 2, "]");
            if (closeBracket != std::string::npos && closeBracket + 1 < text.size()
                && text[closeBracket + 1] == '(') {
                size_t closeParen = text.find(')', closeBracket + 2);
                if (closeParen != std::string::npos) {
                    pending += text.substr(pos + 2, closeBracket - pos - 2);
                    pos = closeParen + 1;
                    continue;
                }
            }
        }
        // A footnote reference "[^label]", while a document is being read.
        if (c == '[' && gMarkdownNoteLabels && pos + 2 < text.size() && text[pos + 1] == '^') {
            const size_t close = text.find(']', pos + 2);
            if (close != std::string::npos && close > pos + 2 && text.find(' ', pos + 2) > close) {
                AppendTextRun(runs, pending, style);
                pending.clear();
                const std::string label = text.substr(pos + 2, close - pos - 2);
                auto found = std::find(gMarkdownNoteLabels->begin(), gMarkdownNoteLabels->end(), label);
                RichTextRun reference;
                reference.noteIndex = static_cast<int>(found - gMarkdownNoteLabels->begin());
                if (found == gMarkdownNoteLabels->end()) gMarkdownNoteLabels->push_back(label);
                reference.text = label;
                reference.superscript = true;
                runs.push_back(reference);
                pos = close + 1;
                continue;
            }
        }
        if (c == '[' && TryParseLink(text, pos, style, runs, pending)) {
            continue;
        }
        pending.push_back(c);
        ++pos;
    }
    AppendTextRun(runs, pending, style);
}

// ===== MARKDOWN PARSING (blocks) =====

struct ListMarkerInfo {
    bool isList = false;
    bool ordered = false;
    int level = 0;
    std::string content;
};

ListMarkerInfo ParseListMarker(const std::string& line) {
    ListMarkerInfo info;
    size_t indent = 0;
    size_t pos = 0;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) {
        indent += (line[pos] == '\t') ? 4 : 1;
        ++pos;
    }
    if (pos >= line.size()) return info;

    char c = line[pos];
    if ((c == '-' || c == '*' || c == '+') && pos + 1 < line.size() && line[pos + 1] == ' ') {
        info.isList = true;
        info.ordered = false;
        info.content = line.substr(pos + 2);
    } else if (std::isdigit(static_cast<unsigned char>(c))) {
        size_t digitEnd = pos;
        while (digitEnd < line.size() && std::isdigit(static_cast<unsigned char>(line[digitEnd]))) {
            ++digitEnd;
        }
        if (digitEnd < line.size() && (line[digitEnd] == '.' || line[digitEnd] == ')')
            && digitEnd + 1 < line.size() && line[digitEnd + 1] == ' ') {
            info.isList = true;
            info.ordered = true;
            info.content = line.substr(digitEnd + 2);
        }
    }
    info.level = static_cast<int>(indent / 2);
    return info;
}

bool IsHorizontalRule(const std::string& line) {
    size_t begin = line.find_first_not_of(" \t");
    if (begin == std::string::npos) return false;
    char c = line[begin];
    if (c != '-' && c != '*' && c != '_') return false;
    int count = 0;
    for (size_t i = begin; i < line.size(); ++i) {
        if (line[i] == c) ++count;
        else if (line[i] != ' ' && line[i] != '\t') return false;
    }
    return count >= 3;
}

bool IsTableSeparatorLine(const std::string& line) {
    // e.g. | --- |:---:| --- |
    bool sawDash = false;
    for (char c : line) {
        if (c == '-') sawDash = true;
        else if (c != '|' && c != ':' && c != ' ' && c != '\t') return false;
    }
    return sawDash && line.find('|') != std::string::npos;
}

std::vector<std::string> SplitTableCells(const std::string& line) {
    std::vector<std::string> cells;
    std::string current;
    size_t pos = 0;
    // Skip the leading pipe.
    if (pos < line.size() && line[pos] == '|') ++pos;
    for (; pos < line.size(); ++pos) {
        char c = line[pos];
        if (c == '\\' && pos + 1 < line.size()) {
            current.push_back(c);
            current.push_back(line[pos + 1]);
            ++pos;
        } else if (c == '|') {
            cells.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    // Trailing text after the last pipe (tables normally end with |).
    if (!current.empty() && current.find_first_not_of(" \t") != std::string::npos) {
        cells.push_back(current);
    }
    for (auto& cell : cells) {
        size_t b = cell.find_first_not_of(" \t");
        size_t e = cell.find_last_not_of(" \t");
        cell = (b == std::string::npos) ? std::string() : cell.substr(b, e - b + 1);
    }
    return cells;
}

// Matches a line that is exactly one image reference: ![alt](path)
bool ParseStandaloneImage(const std::string& line, std::string& alt, std::string& path) {
    size_t begin = line.find_first_not_of(" \t");
    if (begin == std::string::npos || line[begin] != '!') return false;
    if (begin + 1 >= line.size() || line[begin + 1] != '[') return false;
    size_t closeBracket = FindClosingMarker(line, begin + 2, "]");
    if (closeBracket == std::string::npos) return false;
    if (closeBracket + 1 >= line.size() || line[closeBracket + 1] != '(') return false;
    size_t closeParen = line.find(')', closeBracket + 2);
    if (closeParen == std::string::npos) return false;
    if (line.find_first_not_of(" \t", closeParen + 1) != std::string::npos) return false;
    alt = line.substr(begin + 2, closeBracket - begin - 2);
    path = line.substr(closeBracket + 2, closeParen - closeBracket - 2);
    return true;
}

} // namespace

// ===== TABLE GRID =====

const RichTableGridSlot RichTableGrid::kEmpty{};

const RichTableGridSlot& RichTableGrid::At(int row, int column) const {
    if (row < 0 || row >= rowCount || column < 0 || column >= columnCount) return kEmpty;
    return slots[static_cast<size_t>(row) * static_cast<size_t>(columnCount) +
                 static_cast<size_t>(column)];
}

bool RichTableGrid::OriginOf(int row, int cellIndex, int& outRow, int& outColumn) const {
    for (int c = 0; c < columnCount; ++c) {
        const RichTableGridSlot& slot = At(row, c);
        if (slot.origin && slot.row == row && slot.cellIndex == cellIndex) {
            outRow = row;
            outColumn = c;
            return true;
        }
    }
    return false;
}

bool RichTableGrid::CellAt(int row, int column, int& outRow, int& outCellIndex) const {
    const RichTableGridSlot& slot = At(row, column);
    if (!slot.Occupied()) return false;
    outRow = slot.row;
    outCellIndex = slot.cellIndex;
    return true;
}

RichTableGrid BuildTableGrid(const RichDocBlock& table) {
    RichTableGrid grid;
    if (table.type != RichBlockType::Table || table.tableRows.empty()) return grid;

    grid.rowCount = static_cast<int>(table.tableRows.size());

    // The grid is as wide as the widest row counting column spans, not as the
    // row with the most cells: one cell spanning three columns is three wide.
    size_t cellCount = 0, widest = 0;
    for (const RichTableRow& row : table.tableRows) {
        size_t width = 0;
        for (const RichTableCell& cell : row.cells) width += static_cast<size_t>(std::max(1, cell.columnSpan));
        widest = std::max(widest, width);
        cellCount += row.cells.size();
    }
    // Room for a grid in keeping with the cells that are there: a few rows
    // that claim to be millions of columns wide, or one wide row above
    // thousands of narrow ones, would otherwise need more memory than any
    // computer has. Four million slots is a full Word table (32767 rows of 63
    // columns) twice over.
    constexpr size_t kFewestSlots = size_t{1} << 22, kSlotsPerCell = 64;
    const size_t slotLimit = std::max(kFewestSlots, cellCount * kSlotsPerCell);
    grid.columnCount = static_cast<int>(std::min({widest, std::max<size_t>(1, slotLimit / table.tableRows.size()),
                                                  static_cast<size_t>(std::numeric_limits<int>::max())}));
    if (grid.columnCount == 0) {
        grid.rowCount = 0;
        return grid;
    }
    grid.slots.assign(static_cast<size_t>(grid.rowCount) * static_cast<size_t>(grid.columnCount),
                      RichTableGridSlot{});

    auto slotAt = [&grid](int row, int column) -> RichTableGridSlot& {
        return grid.slots[static_cast<size_t>(row) * static_cast<size_t>(grid.columnCount) +
                          static_cast<size_t>(column)];
    };

    for (int r = 0; r < grid.rowCount; ++r) {
        const RichTableRow& row = table.tableRows[static_cast<size_t>(r)];
        int cellIndex = 0;
        for (int column = 0; column < grid.columnCount; ) {
            if (slotAt(r, column).Occupied()) {
                column++;                       // taken by a cell spanning down from above
                continue;
            }
            if (cellIndex >= static_cast<int>(row.cells.size())) break;   // ragged row
            const RichTableCell& cell = row.cells[static_cast<size_t>(cellIndex)];
            // Clamp both spans to what the grid can hold: a document claiming a
            // rowSpan past the last row is malformed, and every caller after
            // this point would otherwise index out of bounds.
            const int columnSpan = std::min(std::max(1, cell.columnSpan), grid.columnCount - column);
            const int rowSpan = std::min(std::max(1, cell.rowSpan), grid.rowCount - r);
            for (int dr = 0; dr < rowSpan; ++dr) {
                for (int dc = 0; dc < columnSpan; ++dc) {
                    RichTableGridSlot& slot = slotAt(r + dr, column + dc);
                    slot.row = r;
                    slot.cellIndex = cellIndex;
                    slot.origin = (dr == 0 && dc == 0);
                }
            }
            column += columnSpan;
            cellIndex++;
        }
    }
    return grid;
}

// ===== MEDIA HELPERS =====

int UCRichDocument::AddMedia(std::string name, std::string mimeType, std::vector<uint8_t> data) {
    for (size_t i = 0; i < media.size(); ++i) {
        if (media[i].data == data && media[i].mimeType == mimeType) {
            return static_cast<int>(i);
        }
    }
    RichDocMedia entry;
    entry.name = std::move(name);
    entry.mimeType = std::move(mimeType);
    entry.data = std::move(data);
    media.push_back(std::move(entry));
    return static_cast<int>(media.size()) - 1;
}

std::string UCRichDocument::MimeTypeForImageName(const std::string& fileName) {
    std::string ext = ToLowerCopy(PathToUtf8(PathFromUtf8(fileName).extension()));
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg" || ext == ".jfif") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".bmp") return "image/bmp";
    if (ext == ".webp") return "image/webp";
    if (ext == ".tif" || ext == ".tiff") return "image/tiff";
    if (ext == ".emf") return "image/x-emf";
    if (ext == ".wmf") return "image/x-wmf";
    return "application/octet-stream";
}

std::string UCRichDocument::FileExtensionForMimeType(const std::string& mimeType) {
    if (mimeType == "image/png") return "png";
    if (mimeType == "image/jpeg") return "jpg";
    if (mimeType == "image/gif") return "gif";
    if (mimeType == "image/svg+xml") return "svg";
    if (mimeType == "image/bmp") return "bmp";
    if (mimeType == "image/webp") return "webp";
    if (mimeType == "image/tiff") return "tif";
    if (mimeType == "image/x-emf") return "emf";
    if (mimeType == "image/x-wmf") return "wmf";
    return "bin";
}

// A chart as drawn shapes - see the header.
bool UCRichDocument::ChartAsShapes(const RichChart& chart, float width, float height,
                                   std::vector<RichTextFrame>& frames, RichShape& group) {
    using Kind = RichChart::Kind;
    if (!chart.IsChart() || width < 40.0f || height < 40.0f) return false;
    struct Series {
        std::string name, color;
        std::vector<double> values;
        std::vector<double> across;         // a scatter chart's x of each value
        bool joined = true, marked = true;
    };
    static const char* const kPalette[] = {"#4472C4", "#ED7D31", "#A5A5A5", "#FFC000", "#5B9BD5", "#70AD47"};
    // A damaged file's numbers can be as large as a double: kept where sums
    // and axes of them still are numbers.
    auto tame = [](double value) { return std::isfinite(value) ? std::clamp(value, -1e100, 1e100) : 0.0; };
    std::vector<Series> series;
    for (const RichChartSeries& given : chart.series) {
        if (given.values.empty()) continue;
        Series one;
        one.name = given.name;
        one.color = given.color.empty() ? kPalette[series.size() % 6] : given.color;
        one.values = given.values;
        for (size_t i = 0; i < one.values.size(); i++) {
            one.values[i] = tame(one.values[i]);
            one.across.push_back(given.xValues.size() == one.values.size() ? tame(given.xValues[i]) : static_cast<double>(i + 1));
        }
        one.joined = given.joined;
        one.marked = given.marked;
        series.push_back(std::move(one));
    }
    if (series.empty()) return false;
    const std::vector<std::string>& categories = chart.categories;
    const std::vector<std::string>& pointColors = chart.pointColors;
    const bool pie = chart.kind == Kind::Pie || chart.kind == Kind::Doughnut;
    // (As shapes a bubble chart is its points, a radar or stock chart its
    // series as lines over the categories.)
    const bool scatter = chart.kind == Kind::Scatter || chart.kind == Kind::Bubble;
    const bool lines = chart.kind == Kind::Line || chart.kind == Kind::Area || scatter
                    || chart.kind == Kind::Radar || chart.kind == Kind::Stock;
    const bool horizontal = chart.kind == Kind::Bar;
    const bool percent = chart.percent;
    const bool stacked = chart.stacked && chart.kind != Kind::Line && !scatter;
    const bool legend = chart.legend;
    size_t count = categories.size();
    double highest = 0.0;
    for (const Series& one : series) {
        count = std::max(count, one.values.size());
        for (double value : one.values) highest = std::max(highest, value);
    }
    if (count == 0) return false;
    if (stacked) {
        // Stacked: a category's values one on the other - as shares of
        // their sum where the chart says per cent.
        highest = 0.0;
        for (size_t c = 0; c < count; c++) {
            double sum = 0.0;
            for (const Series& one : series) sum += c < one.values.size() ? std::max(0.0, one.values[c]) : 0.0;
            if (percent && sum > 0.0) {
                for (Series& one : series) {
                    if (c < one.values.size()) one.values[c] = std::max(0.0, one.values[c]) * 100.0 / sum;
                }
                sum = 100.0;
            }
            highest = std::max(highest, sum);
        }
    }
    // The value axis: a round step, five or so of them to the top.
    // (The reader stays free of the UI stack, so the step is worked out
    // here, by the rule of the chart engine's NiceNumber.)
    auto roundStep = [](double rough) {
        if (!(rough > 0.0) || !std::isfinite(rough)) return 1.0;
        const double magnitude = std::pow(10.0, std::floor(std::log10(rough)));
        const double share = rough / magnitude;
        return (share <= 1.0 ? 1.0 : share <= 2.0 ? 2.0 : share <= 5.0 ? 5.0 : 10.0) * magnitude;
    };
    const double step = roundStep(highest / 5.0);
    const int steps = std::max(1, static_cast<int>(std::ceil(highest / step - 1e-9)));
    const double top = step * steps;

    const float legendWidth = legend ? std::min(90.0f, width * 0.25f) : 0.0f;
    // (Beside horizontal bars the categories take the room at the left.)
    const float left = horizontal ? std::min(70.0f, width * 0.25f) : 26.0f;
    const float plotTop = 8.0f, right = width - legendWidth - 6.0f, bottom = height - 18.0f;
    const float plotWidth = std::max(10.0f, right - left), plotHeight = std::max(10.0f, bottom - plotTop);

    group = RichShape();
    group.kind = RichShape::Kind::Group;
    group.widthPt = width;
    group.heightPt = height;
    {
        // The chart's area: nothing to see, but it keeps the drawing as
        // large as the chart where a group is as large as its members
        // (ODF's draw:g).
        RichShape area;
        area.widthPt = width;
        area.heightPt = height;
        group.children.push_back(std::move(area));
    }
    // A chart of more marks and words than this shows no more of them (each
    // is a shape of its own, and some of them far under a tenth of a point).
    constexpr size_t kMaxShapes = 20000;
    auto words = [&](float x, float y, float w, float h, const std::string& text, RichTextAlign align) {
        if (group.children.size() >= kMaxShapes) return;
        RichTextFrame label;
        label.shapeText = true;
        RichDocBlock paragraph;
        paragraph.align = align;
        paragraph.spaceBeforePt = 0.0f;
        paragraph.spaceAfterPt = 0.0f;
        RichTextRun letters;
        letters.text = text;
        letters.fontSizePt = 7.0f;
        paragraph.runs.push_back(std::move(letters));
        label.blocks.push_back(std::move(paragraph));
        RichShape box;
        box.xPt = x;
        box.yPt = y;
        box.widthPt = w;
        box.heightPt = h;
        box.textPaddingPt = 0.0f;
        box.textFrame = static_cast<int>(frames.size());
        frames.push_back(std::move(label));
        group.children.push_back(std::move(box));
    };
    auto rule = [&](float x, float y, float w, float h, const char* color) {
        RichShape line;
        line.kind = RichShape::Kind::Line;
        line.xPt = x;
        line.yPt = y;
        line.widthPt = w;
        line.heightPt = h;
        line.lineColor = color;
        line.lineWidthPt = 0.5f;
        group.children.push_back(std::move(line));
    };
    auto filled = [&](float x, float y, float w, float h, const std::string& color) {
        if (w <= 0.0f || h <= 0.0f || group.children.size() >= kMaxShapes) return;
        RichShape box;
        box.xPt = x;
        box.yPt = y;
        box.widthPt = w;
        box.heightPt = h;
        box.fillColor = color;
        group.children.push_back(std::move(box));
    };
    // What the legend names: the series - or, for a pie, its slices.
    std::vector<std::pair<std::string, std::string>> keys;      // name, colour
    if (pie) {
        // A pie: the first series' values as slices, clockwise from
        // twelve o'clock, each a path of arcs in the pie's square.
        const Series& one = series.front();
        double total = 0.0;
        for (double value : one.values) total += std::max(0.0, value);
        if (total <= 0.0) return false;
        const float side = std::max(10.0f, std::min(width - legendWidth - 12.0f, height - 12.0f));
        const float pieLeft = (width - legendWidth - side) * 0.5f, pieTop = (height - side) * 0.5f;
        constexpr double kTurn = 6.283185307179586;
        double angle = -kTurn / 4.0;
        for (size_t i = 0; i < one.values.size(); i++) {
            const std::string color = i < pointColors.size() && !pointColors[i].empty() ? pointColors[i] : kPalette[i % 6];
            keys.emplace_back(i < categories.size() ? categories[i] : one.name, color);
            const double sweep = std::max(0.0, one.values[i]) / total * kTurn;
            if (sweep <= 0.0 || group.children.size() >= kMaxShapes) continue;
            RichShape slice;
            slice.kind = RichShape::Kind::Path;
            slice.xPt = pieLeft;
            slice.yPt = pieTop;
            slice.widthPt = side;
            slice.heightPt = side;
            slice.fillColor = color;
            slice.lineColor = "#FFFFFF";
            slice.lineWidthPt = 0.75f;
            auto at = [](double a) { return std::pair<float, float>(static_cast<float>(0.5 + 0.5 * std::cos(a)),
                                                                    static_cast<float>(0.5 + 0.5 * std::sin(a))); };
            RichShape::PathPoint point;
            point.op = RichShape::PathPoint::Op::Move;
            point.x = point.y = 0.5f;
            slice.path.push_back(point);
            point.op = RichShape::PathPoint::Op::Line;
            std::tie(point.x, point.y) = at(angle);
            slice.path.push_back(point);
            const int pieces = std::max(1, static_cast<int>(std::ceil(sweep / (kTurn / 4.0) - 1e-9)));
            const double piece = sweep / pieces, reach = 4.0 / 3.0 * std::tan(piece / 4.0) * 0.5;
            for (int k = 0; k < pieces; k++) {
                const double from = angle + piece * k, to = from + piece;
                RichShape::PathPoint arc;
                arc.op = RichShape::PathPoint::Op::Curve;
                arc.c1x = static_cast<float>(0.5 + 0.5 * std::cos(from) - reach * std::sin(from));
                arc.c1y = static_cast<float>(0.5 + 0.5 * std::sin(from) + reach * std::cos(from));
                arc.c2x = static_cast<float>(0.5 + 0.5 * std::cos(to) + reach * std::sin(to));
                arc.c2y = static_cast<float>(0.5 + 0.5 * std::sin(to) - reach * std::cos(to));
                std::tie(arc.x, arc.y) = at(to);
                slice.path.push_back(arc);
            }
            RichShape::PathPoint close;
            close.op = RichShape::PathPoint::Op::Close;
            slice.path.push_back(close);
            group.children.push_back(std::move(slice));
            angle += sweep;
        }
    } else if (scatter) {
        // Points over two value axes: each runs from a round number
        // under its lowest value (nought, unless the values lie far
        // from it) to one over its highest, or as the file states.
        for (const Series& one : series) keys.emplace_back(one.name, one.color);
        struct Axis { double low = 0.0, high = 1.0, step = 1.0; };
        auto axisOver = [&](bool along) {
            double low = 0.0, high = 0.0;
            bool any = false;
            for (const Series& one : series) {
                for (double v : along ? one.across : one.values) {
                    low = any ? std::min(low, v) : v;
                    high = any ? std::max(high, v) : v;
                    any = true;
                }
            }
            if (low > 0.0 && low < high * 5.0 / 6.0) low = 0.0;
            if (high < 0.0 && high > low * 5.0 / 6.0) high = 0.0;
            if (high <= low) { high = low + std::max(1.0, std::abs(low) * 1e-6); if (low > 0.0) low = std::max(0.0, low - 1.0); }
            // What the file states for this axis.
            const double statedLowValue = along ? chart.xMin : chart.valueMin;
            const double statedHighValue = along ? chart.xMax : chart.valueMax;
            const bool statedLow = std::isfinite(statedLowValue), statedHigh = std::isfinite(statedHighValue);
            if (statedLow) low = tame(statedLowValue);
            if (statedHigh) high = tame(statedHighValue);
            // (One more, or as much more as a number that large can tell.)
            if (high <= low) high = low + std::max(1.0, std::abs(low) * 1e-6);
            Axis axis;
            axis.step = roundStep((high - low) / 5.0);
            axis.low = statedLow ? low : std::floor(low / axis.step + 1e-9) * axis.step;
            axis.high = statedHigh ? high : std::ceil(high / axis.step - 1e-9) * axis.step;
            return axis;
        };
        const Axis xAxis = axisOver(true), yAxis = axisOver(false);
        auto label = [](double v, double step) {
            if (std::abs(v) < step * 1e-9) v = 0.0;
            std::ostringstream text;
            text.imbue(std::locale::classic());
            text << v;
            return text.str();
        };
        auto share = [](const Axis& axis, double v) {
            return static_cast<float>(std::clamp((v - axis.low) / (axis.high - axis.low), 0.0, 1.0));
        };
        // The grid: a rule and its value at each step of both axes, the
        // axes themselves where the other's nought is (else at its low end).
        const float noughtX = left + plotWidth * share(xAxis, 0.0), noughtY = bottom - plotHeight * share(yAxis, 0.0);
        // The values of an axis with a rule: five or so, whatever their size
        // (added to a large enough number, a step changes nothing).
        auto marksOf = [](const Axis& axis) {
            std::vector<double> marks;
            const double first = std::ceil(axis.low / axis.step - 1e-9) * axis.step;
            for (int i = 0; i < 32; i++) {
                const double v = first + axis.step * i;
                if (!(v <= axis.high + axis.step * 1e-6)) break;
                marks.push_back(v);
            }
            return marks;
        };
        for (const double v : marksOf(yAxis)) {
            const float y = bottom - plotHeight * share(yAxis, v);
            rule(left, y, plotWidth, 0.0f, "#D0D0D0");
            words(0.0f, y - 5.0f, left - 4.0f, 10.0f, label(v, yAxis.step), RichTextAlign::Right);
        }
        for (const double v : marksOf(xAxis)) {
            const float x = left + plotWidth * share(xAxis, v);
            rule(x, plotTop, 0.0f, plotHeight, "#D0D0D0");
            words(x - 20.0f, bottom + 3.0f, 40.0f, 12.0f, label(v, xAxis.step), RichTextAlign::Center);
        }
        rule(left, noughtY, plotWidth, 0.0f, "#808080");
        rule(noughtX, plotTop, 0.0f, plotHeight, "#808080");
        for (const Series& one : series) {
            if (one.joined && one.values.size() > 1) {
                RichShape path;
                path.kind = RichShape::Kind::Path;
                path.xPt = left;
                path.yPt = plotTop;
                path.widthPt = plotWidth;
                path.heightPt = plotHeight;
                path.lineColor = one.color;
                path.lineWidthPt = 1.5f;
                for (size_t c = 0; c < one.values.size(); c++) {
                    RichShape::PathPoint point;
                    point.op = c == 0 ? RichShape::PathPoint::Op::Move : RichShape::PathPoint::Op::Line;
                    point.x = share(xAxis, one.across[c]);
                    point.y = 1.0f - share(yAxis, one.values[c]);
                    path.path.push_back(point);
                }
                group.children.push_back(std::move(path));
            }
            if (!one.marked) continue;
            for (size_t c = 0; c < one.values.size() && group.children.size() < kMaxShapes; c++) {
                constexpr float kMark = 5.0f;
                RichShape mark;
                mark.kind = RichShape::Kind::Ellipse;
                mark.xPt = left + plotWidth * share(xAxis, one.across[c]) - kMark * 0.5f;
                mark.yPt = bottom - plotHeight * share(yAxis, one.values[c]) - kMark * 0.5f;
                mark.widthPt = kMark;
                mark.heightPt = kMark;
                mark.fillColor = one.color;
                group.children.push_back(std::move(mark));
            }
        }
    } else {
        for (const Series& one : series) keys.emplace_back(one.name, one.color);
        auto value = [&](int i) {
            std::ostringstream text;
            text.imbue(std::locale::classic());
            text << step * i;
            return text.str() + (percent ? "%" : "");
        };
        const float slot = (horizontal ? plotHeight : plotWidth) / static_cast<float>(count);
        if (horizontal) {
            // Bars lying down: the values along the foot, the
            // categories up the left, the first at the bottom.
            for (int i = 0; i <= steps; i++) {
                const float x = left + plotWidth * static_cast<float>(i) / static_cast<float>(steps);
                rule(x, plotTop, 0.0f, plotHeight, i == 0 ? "#808080" : "#D0D0D0");
                words(x - 20.0f, bottom + 3.0f, 40.0f, 12.0f, value(i), RichTextAlign::Center);
            }
            rule(left, bottom, plotWidth, 0.0f, "#808080");
            for (size_t c = 0; c < count && c < categories.size(); c++) {
                words(0.0f, bottom - slot * (static_cast<float>(c) + 0.5f) - 5.0f, left - 4.0f, 10.0f, categories[c],
                      RichTextAlign::Right);
            }
        } else {
            // The grid and its values, from the foot up.
            for (int i = 0; i <= steps; i++) {
                const float y = bottom - plotHeight * static_cast<float>(i) / static_cast<float>(steps);
                rule(left, y, plotWidth, 0.0f, i == 0 ? "#808080" : "#D0D0D0");
                words(0.0f, y - 5.0f, left - 4.0f, 10.0f, value(i), RichTextAlign::Right);
            }
            rule(left, plotTop, 0.0f, plotHeight, "#808080");
            for (size_t c = 0; c < count && c < categories.size(); c++) {
                words(left + slot * static_cast<float>(c), bottom + 3.0f, slot, 12.0f, categories[c], RichTextAlign::Center);
            }
        }
        if (lines) {
            for (const Series& one : series) {
                RichShape path;
                path.kind = RichShape::Kind::Path;
                path.xPt = left;
                path.yPt = plotTop;
                path.widthPt = plotWidth;
                path.heightPt = plotHeight;
                path.lineColor = one.color;
                path.lineWidthPt = 1.5f;
                for (size_t c = 0; c < one.values.size(); c++) {
                    RichShape::PathPoint point;
                    point.op = c == 0 ? RichShape::PathPoint::Op::Move : RichShape::PathPoint::Op::Line;
                    point.x = (static_cast<float>(c) + 0.5f) / static_cast<float>(count);
                    point.y = 1.0f - static_cast<float>(std::clamp(one.values[c] / top, 0.0, 1.0));
                    path.path.push_back(point);
                }
                group.children.push_back(std::move(path));
            }
        } else {
            // Columns (or bars): side by side in their category's slot,
            // or one on the other.
            const float extent = horizontal ? plotWidth : plotHeight;
            const float thick = slot * 0.7f / (stacked ? 1.0f : static_cast<float>(series.size()));
            for (size_t c = 0; c < count; c++) {
                float base = 0.0f;
                for (size_t s = 0; s < series.size(); s++) {
                    if (c >= series[s].values.size()) continue;
                    const float length = extent * static_cast<float>(std::clamp(series[s].values[c] / top, 0.0, 1.0));
                    const float across = slot * static_cast<float>(c) + slot * 0.15f
                                       + (stacked ? 0.0f : thick * static_cast<float>(s));
                    if (horizontal) filled(left + base, bottom - across - thick, length, thick, series[s].color);
                    else filled(left + across, bottom - base - length, thick, length, series[s].color);
                    if (stacked) base += length;
                }
            }
        }
    }
    if (legend) {
        const float x = right + 10.0f;
        float y = plotTop + std::max(0.0f, (plotHeight - 11.0f * static_cast<float>(keys.size())) * 0.5f);
        for (const auto& [name, color] : keys) {
            filled(x, y + 2.0f, 6.0f, 6.0f, color);
            words(x + 9.0f, y, std::max(10.0f, width - x - 9.0f), 10.0f, name, RichTextAlign::Left);
            y += 11.0f;
        }
    }

    return true;
}

bool UCRichDocument::SniffImagePixelSize(const std::vector<uint8_t>& data, int& width, int& height) {
    width = height = 0;
    if (data.size() >= 24 && data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') {
        width  = (data[16] << 24) | (data[17] << 16) | (data[18] << 8) | data[19];
        height = (data[20] << 24) | (data[21] << 16) | (data[22] << 8) | data[23];
        return width > 0 && height > 0;
    }
    if (data.size() >= 10 && data[0] == 'G' && data[1] == 'I' && data[2] == 'F') {
        width  = data[6] | (data[7] << 8);
        height = data[8] | (data[9] << 8);
        return width > 0 && height > 0;
    }
    if (data.size() >= 4 && data[0] == 0xFF && data[1] == 0xD8) {
        // JPEG: walk the marker chain until a start-of-frame marker.
        size_t pos = 2;
        while (pos + 9 < data.size()) {
            if (data[pos] != 0xFF) { ++pos; continue; }
            uint8_t marker = data[pos + 1];
            if (marker == 0xFF) { ++pos; continue; }
            if (marker >= 0xD0 && marker <= 0xD9) { pos += 2; continue; }
            size_t segLen = (data[pos + 2] << 8) | data[pos + 3];
            bool isSOF = (marker >= 0xC0 && marker <= 0xCF)
                         && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
            if (isSOF && pos + 8 < data.size()) {
                height = (data[pos + 5] << 8) | data[pos + 6];
                width  = (data[pos + 7] << 8) | data[pos + 8];
                return width > 0 && height > 0;
            }
            if (segLen < 2) break;
            pos += 2 + segLen;
        }
    }
    return false;
}

std::string UCRichDocument::ConcatenateRunText(const std::vector<RichTextRun>& runs) {
    std::string out;
    for (const auto& run : runs) {
        // Every line break counts, the first run's too: a block can start
        // with an empty line (a code block whose first line is blank), and
        // the editor's positions count that '\n' as well.
        if (run.lineBreakBefore) out.push_back('\n');
        out += run.text;
    }
    return out;
}

// ===== MARKDOWN SERIALIZER =====

namespace {

// WithFramesInlineIn's work; `depth` stops a frame that (in a damaged file)
// contains itself.
std::vector<RichDocBlock> FramesInline(const UCRichDocument& document, const std::vector<RichDocBlock>& in,
                                       int depth);

// `blocks` as the runs of one table cell: a paragraph a line, a table's row
// a line with a tab between its cells.
void AppendAsCellRuns(const UCRichDocument& document, const std::vector<RichDocBlock>& blocks,
                      std::vector<RichTextRun>& out, int depth) {
    auto append = [&](const std::vector<RichTextRun>& runs, bool newLine) {
        bool first = true;
        for (const RichTextRun& run : runs) {
            out.push_back(run);
            if (first) out.back().lineBreakBefore = newLine && out.size() > 1;
            first = false;
        }
        if (first && newLine && !out.empty()) {
            RichTextRun empty;
            empty.lineBreakBefore = true;
            out.push_back(std::move(empty));
        }
    };
    for (const RichDocBlock& block : FramesInline(document, blocks, depth + 1)) {
        if (block.type != RichBlockType::Table) {
            append(block.runs, true);
            continue;
        }
        for (const RichTableRow& row : block.tableRows) {
            bool firstCell = true;
            for (const RichTableCell& cell : row.cells) {
                if (firstCell) {
                    append(cell.runs, true);
                } else {
                    RichTextRun tab;
                    tab.text = "\t";
                    out.push_back(std::move(tab));
                    append(cell.runs, false);
                }
                firstCell = false;
            }
        }
    }
}

std::vector<RichDocBlock> FramesInline(const UCRichDocument& document, const std::vector<RichDocBlock>& in,
                                       int depth) {
    bool any = false;
    for (const RichDocBlock& block : in) {
        for (const RichTextRun& run : block.runs) any = any || run.IsTextFrame();
        for (const RichTableRow& row : block.tableRows) {
            for (const RichTableCell& cell : row.cells) {
                for (const RichTextRun& run : cell.runs) any = any || run.IsTextFrame();
            }
        }
    }
    if (!any) return in;
    std::vector<RichDocBlock> out;
    out.reserve(in.size());
    for (const RichDocBlock& block : in) {
        std::vector<RichTextRun> kept;
        bool hadFrame = false;
        bool pendingBreak = false;
        for (const RichTextRun& run : block.runs) {
            if (run.IsTextFrame()) {
                hadFrame = true;
                pendingBreak = pendingBreak || run.lineBreakBefore;
                const RichTextFrame* frame = document.FrameFor(run);
                if (frame && depth < 8) {
                    std::vector<RichDocBlock> inner = FramesInline(document, frame->blocks, depth + 1);
                    out.insert(out.end(), std::make_move_iterator(inner.begin()), std::make_move_iterator(inner.end()));
                    // A drawing's words: those in its group members' boxes.
                    std::vector<const RichShape*> stack;
                    for (auto it = frame->shapes.rbegin(); it != frame->shapes.rend(); ++it) stack.push_back(&*it);
                    while (!stack.empty()) {
                        const RichShape* shape = stack.back();
                        stack.pop_back();
                        if (shape->textFrame >= 0 && shape->textFrame < static_cast<int>(document.frames.size())) {
                            std::vector<RichDocBlock> words = FramesInline(
                                document, document.frames[static_cast<size_t>(shape->textFrame)].blocks, depth + 1);
                            out.insert(out.end(), std::make_move_iterator(words.begin()), std::make_move_iterator(words.end()));
                        }
                        for (auto it = shape->children.rbegin(); it != shape->children.rend(); ++it) stack.push_back(&*it);
                    }
                }
                continue;
            }
            kept.push_back(run);
            if (pendingBreak) {
                kept.back().lineBreakBefore = kept.size() > 1;
                pendingBreak = false;
            }
        }
        // A paragraph that only anchored frames has nothing left to say.
        if (hadFrame && kept.empty() && block.type == RichBlockType::Paragraph) continue;
        RichDocBlock copy = block;
        if (hadFrame) copy.runs = std::move(kept);
        // A table's cells: a frame's or nested table's words in the cell's
        // own lines.
        for (RichTableRow& row : copy.tableRows) {
            for (RichTableCell& cell : row.cells) {
                bool framed = false;
                for (const RichTextRun& run : cell.runs) framed = framed || run.IsTextFrame();
                if (!framed) continue;
                std::vector<RichTextRun> runs;
                for (const RichTextRun& run : cell.runs) {
                    const RichTextFrame* frame = run.IsTextFrame() ? document.FrameFor(run) : nullptr;
                    if (!run.IsTextFrame()) {
                        runs.push_back(run);
                    } else if (frame && depth < 8) {
                        const size_t before = runs.size();
                        AppendAsCellRuns(document, frame->blocks, runs, depth);
                        if (runs.size() > before) runs[before].lineBreakBefore = run.lineBreakBefore && before > 0;
                    }
                }
                cell.runs = std::move(runs);
            }
        }
        out.push_back(std::move(copy));
    }
    return out;
}

} // namespace

// ===== DRAWN SHAPES =====

bool RichShape::PatternBit(const std::string& pattern, int x, int y) {
    x &= 7;
    y &= 7;
    if (pattern.size() == 21 && pattern.compare(0, 5, "bits:") == 0) {
        const int row = std::stoi(pattern.substr(5 + static_cast<size_t>(y) * 2, 2), nullptr, 16);
        return (row & (0x80 >> x)) != 0;
    }
    // Percent shades: dots spread evenly through the tile.
    struct Tile { const char* name; uint8_t rows[8]; };
    static const Tile kShades[] = {
        {"pct5", {0x80, 0, 0, 0, 0x08, 0, 0, 0}},
        {"pct10", {0x80, 0, 0x08, 0, 0x80, 0, 0x08, 0}},
        {"pct20", {0x88, 0, 0x22, 0, 0x88, 0, 0x22, 0}},
        {"pct25", {0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22}},
        {"pct30", {0xAA, 0x44, 0xAA, 0x11, 0xAA, 0x44, 0xAA, 0x11}},
        {"pct40", {0xAA, 0x55, 0xAA, 0x51, 0xAA, 0x55, 0xAA, 0x15}},
        {"pct50", {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}},
        {"pct60", {0xEE, 0x55, 0xBB, 0x55, 0xEE, 0x55, 0xBB, 0x55}},
        {"pct70", {0x77, 0xDD, 0x77, 0xD5, 0x77, 0xDD, 0x77, 0x5D}},
        {"pct75", {0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD}},
        {"pct80", {0xF7, 0xDD, 0x7F, 0xDD, 0xF7, 0xDD, 0x7F, 0xDD}},
        {"pct90", {0xFF, 0xF7, 0xFF, 0x7F, 0xFF, 0xF7, 0xFF, 0x7F}},
        {"smConfetti", {0x80, 0x04, 0x40, 0x02, 0x20, 0x01, 0x10, 0x08}},
        {"lgConfetti", {0xC1, 0x18, 0x83, 0x30, 0x0C, 0x61, 0x06, 0x30}},
        {"horzBrick", {0xFF, 0x80, 0x80, 0x80, 0xFF, 0x08, 0x08, 0x08}},
        {"diagBrick", {0x80, 0x40, 0x20, 0x10, 0x18, 0x24, 0x42, 0x81}},
        {"solidDmnd", {0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00}},
        {"openDmnd", {0x80, 0x41, 0x22, 0x14, 0x08, 0x14, 0x22, 0x41}},
        {"dotDmnd", {0x80, 0x00, 0x22, 0x00, 0x08, 0x00, 0x22, 0x00}},
        {"plaid", {0xAA, 0x55, 0xAA, 0x55, 0xF0, 0xF0, 0xF0, 0xF0}},
        {"sphere", {0x77, 0x98, 0xF8, 0xF8, 0x77, 0x89, 0x8F, 0x8F}},
        {"weave", {0x88, 0x54, 0x22, 0x45, 0x88, 0x14, 0x22, 0x51}},
        {"divot", {0x00, 0x10, 0x08, 0x10, 0x00, 0x01, 0x80, 0x01}},
        {"shingle", {0x03, 0x84, 0x48, 0x30, 0x0C, 0x02, 0x01, 0x01}},
        {"wave", {0x00, 0x18, 0x25, 0xC0, 0x00, 0x18, 0x25, 0xC0}},
        {"trellis", {0xFF, 0x66, 0xFF, 0x99, 0xFF, 0x66, 0xFF, 0x99}},
        {"zigZag", {0x81, 0x42, 0x24, 0x18, 0x81, 0x42, 0x24, 0x18}},
    };
    for (const Tile& tile : kShades) {
        if (pattern == tile.name) return (tile.rows[y] & (0x80 >> x)) != 0;
    }
    // Lines: across, down, and both diagonals, light (thin, far apart),
    // dark (thick) and narrow (close together).
    auto rows = [&](int every, int thick) { return y % every < thick; };
    auto columns = [&](int every, int thick) { return x % every < thick; };
    auto down = [&](int every, int thick) { return ((x - y) % every + every) % every < thick; };
    auto up = [&](int every, int thick) { return (x + y) % every < thick; };
    if (pattern == "horz") return rows(8, 1);
    if (pattern == "ltHorz") return rows(4, 1);
    if (pattern == "narHorz") return rows(2, 1);
    if (pattern == "dkHorz") return rows(4, 2);
    if (pattern == "dashHorz") return rows(4, 1) && x < 4;
    if (pattern == "vert") return columns(8, 1);
    if (pattern == "ltVert") return columns(4, 1);
    if (pattern == "narVert") return columns(2, 1);
    if (pattern == "dkVert") return columns(4, 2);
    if (pattern == "dashVert") return columns(4, 1) && y < 4;
    if (pattern == "dnDiag") return down(8, 1);
    if (pattern == "ltDnDiag") return down(4, 1);
    if (pattern == "dkDnDiag") return down(4, 2);
    if (pattern == "wdDnDiag") return down(8, 3);
    if (pattern == "dashDnDiag") return down(4, 1) && y < 4;
    if (pattern == "upDiag") return up(8, 1);
    if (pattern == "ltUpDiag") return up(4, 1);
    if (pattern == "dkUpDiag") return up(4, 2);
    if (pattern == "wdUpDiag") return up(8, 3);
    if (pattern == "dashUpDiag") return up(4, 1) && y < 4;
    if (pattern == "cross" || pattern == "lgGrid") return rows(8, 1) || columns(8, 1);
    if (pattern == "smGrid") return rows(4, 1) || columns(4, 1);
    if (pattern == "dotGrid") return (rows(4, 1) || columns(4, 1)) && (x + y) % 2 == 0;
    if (pattern == "diagCross") return down(8, 1) || up(8, 1);
    if (pattern == "smCheck") return ((x / 2) + (y / 2)) % 2 == 0;
    if (pattern == "lgCheck") return ((x / 4) + (y / 4)) % 2 == 0;
    return (x + y) % 2 == 0;                     // a name it does not know: half and half
}

std::string RichShape::NearestPresetPattern(const std::string& pattern) {
    static const char* kPresets[] = {
        "pct5", "pct10", "pct20", "pct25", "pct30", "pct40", "pct50", "pct60", "pct70", "pct75", "pct80", "pct90",
        "horz", "vert", "ltHorz", "ltVert", "dkHorz", "dkVert", "narHorz", "narVert", "dashHorz", "dashVert",
        "cross", "dnDiag", "upDiag", "ltDnDiag", "ltUpDiag", "dkDnDiag", "dkUpDiag", "wdDnDiag", "wdUpDiag",
        "dashDnDiag", "dashUpDiag", "diagCross", "smCheck", "lgCheck", "smGrid", "lgGrid", "dotGrid",
        "smConfetti", "lgConfetti", "horzBrick", "diagBrick", "solidDmnd", "openDmnd", "dotDmnd", "plaid",
        "sphere", "weave", "divot", "shingle", "wave", "trellis", "zigZag"};
    if (pattern.compare(0, 5, "bits:") != 0) return pattern;
    std::string best = "pct50";
    int bestDistance = 65;
    for (const char* preset : kPresets) {
        int distance = 0;
        for (int i = 0; i < 64; ++i) {
            distance += PatternBit(pattern, i % 8, i / 8) != PatternBit(preset, i % 8, i / 8) ? 1 : 0;
        }
        if (distance < bestDistance) {
            bestDistance = distance;
            best = preset;
        }
    }
    return best;
}

bool RichShape::IsOpen() const {
    if (kind == Kind::Line) return true;
    if (kind != Kind::Path) return false;
    for (const PathPoint& point : path) {
        if (point.op == PathPoint::Op::Close) return false;
    }
    return true;
}

bool RichShape::ApplyPreset(const std::string& preset) {
    using Op = PathPoint::Op;
    path.clear();
    auto polygon = [&](std::initializer_list<std::pair<float, float>> points) {
        kind = Kind::Path;
        bool first = true;
        for (const auto& [x, y] : points) {
            PathPoint point;
            point.op = first ? Op::Move : Op::Line;
            point.x = x;
            point.y = y;
            path.push_back(point);
            first = false;
        }
        PathPoint close;
        close.op = Op::Close;
        path.push_back(close);
    };
    kind = Kind::Rectangle;
    if (preset == "rect" || preset == "flowChartProcess" || preset == "textBox" || preset == "frame") return true;
    if (preset == "roundRect" || preset == "flowChartAlternateProcess") { kind = Kind::RoundRectangle; return true; }
    if (preset == "flowChartTerminator") { kind = Kind::RoundRectangle; cornerRadius = 0.5f; return true; }
    if (preset == "ellipse" || preset == "flowChartConnector") { kind = Kind::Ellipse; return true; }
    if (preset == "line" || preset.rfind("straightConnector", 0) == 0) { kind = Kind::Line; return true; }
    if (preset == "triangle" || preset == "flowChartExtract") { polygon({{0.5f, 0}, {1, 1}, {0, 1}}); return true; }
    if (preset == "flowChartMerge") { polygon({{0, 0}, {1, 0}, {0.5f, 1}}); return true; }
    if (preset == "rtTriangle") { polygon({{0, 0}, {1, 1}, {0, 1}}); return true; }
    if (preset == "diamond" || preset == "flowChartDecision") { polygon({{0.5f, 0}, {1, 0.5f}, {0.5f, 1}, {0, 0.5f}}); return true; }
    if (preset == "parallelogram" || preset == "flowChartInputOutput") {
        polygon({{0.25f, 0}, {1, 0}, {0.75f, 1}, {0, 1}});
        return true;
    }
    if (preset == "trapezoid") { polygon({{0.25f, 0}, {0.75f, 0}, {1, 1}, {0, 1}}); return true; }
    if (preset == "pentagon") { polygon({{0.5f, 0}, {1, 0.38f}, {0.81f, 1}, {0.19f, 1}, {0, 0.38f}}); return true; }
    if (preset == "hexagon" || preset == "flowChartPreparation") {
        polygon({{0.25f, 0}, {0.75f, 0}, {1, 0.5f}, {0.75f, 1}, {0.25f, 1}, {0, 0.5f}});
        return true;
    }
    if (preset == "octagon") {
        polygon({{0.29f, 0}, {0.71f, 0}, {1, 0.29f}, {1, 0.71f}, {0.71f, 1}, {0.29f, 1}, {0, 0.71f}, {0, 0.29f}});
        return true;
    }
    if (preset == "homePlate") { polygon({{0, 0}, {0.8f, 0}, {1, 0.5f}, {0.8f, 1}, {0, 1}}); return true; }
    if (preset == "chevron") { polygon({{0, 0}, {0.8f, 0}, {1, 0.5f}, {0.8f, 1}, {0, 1}, {0.2f, 0.5f}}); return true; }
    if (preset == "plus" || preset == "mathPlus") {
        polygon({{0.35f, 0}, {0.65f, 0}, {0.65f, 0.35f}, {1, 0.35f}, {1, 0.65f}, {0.65f, 0.65f}, {0.65f, 1},
                 {0.35f, 1}, {0.35f, 0.65f}, {0, 0.65f}, {0, 0.35f}, {0.35f, 0.35f}});
        return true;
    }
    if (preset == "rightArrow") {
        polygon({{0, 0.25f}, {0.6f, 0.25f}, {0.6f, 0}, {1, 0.5f}, {0.6f, 1}, {0.6f, 0.75f}, {0, 0.75f}});
        return true;
    }
    if (preset == "leftArrow") {
        polygon({{1, 0.25f}, {0.4f, 0.25f}, {0.4f, 0}, {0, 0.5f}, {0.4f, 1}, {0.4f, 0.75f}, {1, 0.75f}});
        return true;
    }
    if (preset == "upArrow") {
        polygon({{0.25f, 1}, {0.25f, 0.4f}, {0, 0.4f}, {0.5f, 0}, {1, 0.4f}, {0.75f, 0.4f}, {0.75f, 1}});
        return true;
    }
    if (preset == "downArrow") {
        polygon({{0.25f, 0}, {0.25f, 0.6f}, {0, 0.6f}, {0.5f, 1}, {1, 0.6f}, {0.75f, 0.6f}, {0.75f, 0}});
        return true;
    }
    if (preset == "star5") {
        polygon({{0.5f, 0}, {0.62f, 0.38f}, {1, 0.38f}, {0.69f, 0.62f}, {0.81f, 1}, {0.5f, 0.76f},
                 {0.19f, 1}, {0.31f, 0.62f}, {0, 0.38f}, {0.38f, 0.38f}});
        return true;
    }
    if (preset == "star4") {
        polygon({{0.5f, 0}, {0.6f, 0.4f}, {1, 0.5f}, {0.6f, 0.6f}, {0.5f, 1}, {0.4f, 0.6f}, {0, 0.5f}, {0.4f, 0.4f}});
        return true;
    }
    // Lines that turn, as connectors draw them: open, never filled.
    auto open = [&](std::initializer_list<std::pair<float, float>> points) {
        kind = Kind::Path;
        bool first = true;
        for (const auto& [x, y] : points) {
            PathPoint point;
            point.op = first ? Op::Move : Op::Line;
            point.x = x;
            point.y = y;
            path.push_back(point);
            first = false;
        }
    };
    if (preset == "bentConnector2") { open({{0, 0}, {1, 0}, {1, 1}}); return true; }
    if (preset.rfind("bentConnector", 0) == 0) { open({{0, 0}, {0.5f, 0}, {0.5f, 1}, {1, 1}}); return true; }
    if (preset.rfind("curvedConnector", 0) == 0) {
        kind = Kind::Path;
        PathPoint start;
        start.op = Op::Move;
        path.push_back(start);
        PathPoint curve;
        curve.op = Op::Curve;
        curve.c1x = 0.5f;
        curve.c2x = 0.5f;
        curve.c2y = 1;
        curve.x = 1;
        curve.y = 1;
        path.push_back(curve);
        return true;
    }
    if (preset == "leftRightArrow") {
        polygon({{0, 0.5f}, {0.2f, 0}, {0.2f, 0.25f}, {0.8f, 0.25f}, {0.8f, 0}, {1, 0.5f}, {0.8f, 1}, {0.8f, 0.75f},
                 {0.2f, 0.75f}, {0.2f, 1}});
        return true;
    }
    if (preset == "upDownArrow") {
        polygon({{0.5f, 0}, {1, 0.2f}, {0.75f, 0.2f}, {0.75f, 0.8f}, {1, 0.8f}, {0.5f, 1}, {0, 0.8f}, {0.25f, 0.8f},
                 {0.25f, 0.2f}, {0, 0.2f}});
        return true;
    }
    if (preset == "notchedRightArrow") {
        polygon({{0, 0.25f}, {0.6f, 0.25f}, {0.6f, 0}, {1, 0.5f}, {0.6f, 1}, {0.6f, 0.75f}, {0, 0.75f}, {0.12f, 0.5f}});
        return true;
    }
    // Regular stars and polygons, their points round the box.
    auto ring = [&](int corners, float inner) {
        kind = Kind::Path;
        const int points = inner > 0 ? corners * 2 : corners;
        for (int i = 0; i < points; ++i) {
            const double angle = -3.14159265358979323846 / 2 + 2 * 3.14159265358979323846 * i / points;
            const double reach = inner > 0 && i % 2 ? inner : 1.0;
            PathPoint point;
            point.op = i == 0 ? Op::Move : Op::Line;
            point.x = static_cast<float>(0.5 + 0.5 * reach * std::cos(angle));
            point.y = static_cast<float>(0.5 + 0.5 * reach * std::sin(angle));
            path.push_back(point);
        }
        PathPoint close;
        close.op = Op::Close;
        path.push_back(close);
    };
    if (preset == "star6") { ring(6, 0.58f); return true; }
    if (preset == "star7") { ring(7, 0.6f); return true; }
    if (preset == "star8") { ring(8, 0.62f); return true; }
    if (preset == "star10") { ring(10, 0.7f); return true; }
    if (preset == "star12") { ring(12, 0.75f); return true; }
    if (preset == "star16" || preset == "star24" || preset == "star32") { ring(16, 0.8f); return true; }
    if (preset == "heptagon") { ring(7, 0); return true; }
    if (preset == "decagon") { ring(10, 0); return true; }
    if (preset == "dodecagon") { ring(12, 0); return true; }
    if (preset == "snip1Rect") { polygon({{0, 0}, {0.83f, 0}, {1, 0.17f}, {1, 1}, {0, 1}}); return true; }
    if (preset == "snip2SameRect") { polygon({{0.17f, 0}, {0.83f, 0}, {1, 0.17f}, {1, 1}, {0, 1}, {0, 0.17f}}); return true; }
    if (preset == "plaque" || preset == "round1Rect" || preset == "round2SameRect" || preset == "round2DiagRect"
        || preset == "snipRoundRect") {
        kind = Kind::RoundRectangle;
        return true;
    }
    if (preset == "flowChartManualInput") { polygon({{0, 0.2f}, {1, 0}, {1, 1}, {0, 1}}); return true; }
    if (preset == "flowChartManualOperation") { polygon({{0, 0}, {1, 0}, {0.8f, 1}, {0.2f, 1}}); return true; }
    if (preset == "flowChartOffpageConnector") { polygon({{0, 0}, {1, 0}, {1, 0.8f}, {0.5f, 1}, {0, 0.8f}}); return true; }
    if (preset == "flowChartPunchedCard") { polygon({{0.2f, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0.2f}}); return true; }
    if (preset == "flowChartPredefinedProcess" || preset == "flowChartInternalStorage") return true;   // a box
    if (preset == "flowChartDocument" || preset == "flowChartMultidocument") {
        kind = Kind::Path;
        auto add = [&](Op op, float x, float y) {
            PathPoint point;
            point.op = op;
            point.x = x;
            point.y = y;
            path.push_back(point);
        };
        add(Op::Move, 0, 0);
        add(Op::Line, 1, 0);
        add(Op::Line, 1, 0.83f);
        PathPoint wave;
        wave.op = Op::Curve;
        wave.c1x = 0.7f;
        wave.c1y = 0.67f;
        wave.c2x = 0.3f;
        wave.c2y = 1.08f;
        wave.x = 0;
        wave.y = 0.87f;
        path.push_back(wave);
        add(Op::Close, 0, 0);
        return true;
    }
    if (preset == "wedgeRectCallout" || preset == "wedgeRoundRectCallout" || preset == "wedgeEllipseCallout") {
        // The box and its tail, pointing down to the left.
        polygon({{0, 0}, {1, 0}, {1, 0.8f}, {0.42f, 0.8f}, {0.29f, 1}, {0.25f, 0.8f}, {0, 0.8f}});
        return true;
    }
    if (preset == "can" || preset == "cube" || preset == "bevel" || preset == "foldedCorner") return true;   // a box
    return false;
}

std::vector<RichDocBlock> UCRichDocument::WithFramesInlineIn(const std::vector<RichDocBlock>& blocks) const {
    return FramesInline(*this, blocks, 0);
}

UCRichDocument UCRichDocument::WithFramesInline() const {
    UCRichDocument flat = *this;
    flat.blocks = WithFramesInlineIn(blocks);
    for (RichPageFurniture* furniture : flat.AllFurniture()) {
        furniture->header = WithFramesInlineIn(furniture->header);
        furniture->footer = WithFramesInlineIn(furniture->footer);
    }
    flat.frames.clear();
    return flat;
}

UCRichDocument UCRichDocument::WithFirstPageFurnitureInline() const {
    UCRichDocument flat = *this;
    flat.pageFurniture = RichPageFurniture{};
    flat.firstPageFurniture = RichPageFurniture{};
    flat.firstPageDiffers = false;
    const RichPageFurniture& furniture = FurnitureForPage(0);
    std::vector<RichDocBlock> blocksInline;
    RichDocBlock rule;
    rule.type = RichBlockType::HorizontalRule;
    if (!furniture.header.empty()) {
        blocksInline.insert(blocksInline.end(), furniture.header.begin(), furniture.header.end());
        blocksInline.push_back(rule);
    }
    blocksInline.insert(blocksInline.end(), blocks.begin(), blocks.end());
    if (!furniture.footer.empty()) {
        blocksInline.push_back(rule);
        blocksInline.insert(blocksInline.end(), furniture.footer.begin(), furniture.footer.end());
    }
    flat.blocks = std::move(blocksInline);
    return flat;
}

namespace {
const char* const kBallotBox = "\xE2\x98\x90";          // ☐ U+2610
const char* const kBallotBoxChecked = "\xE2\x98\x92";   // ☒ U+2612
const char* const kBallotBoxTicked = "\xE2\x98\x91";    // ☑ U+2611
const char* const kNoBreakSpace = "\xC2\xA0";
} // namespace

int UCRichDocument::ReadCheckboxPrefixes() {
    int converted = 0;
    for (RichDocBlock& block : blocks) {
        if (block.checkbox) continue;
        if (block.type != RichBlockType::ListItem && block.type != RichBlockType::Paragraph) continue;
        if (block.type == RichBlockType::ListItem && block.orderedList) continue;
        // The box is the first visible character; a picture or a break first
        // means it is not a check box.
        size_t first = 0;
        while (first < block.runs.size() && block.runs[first].text.empty()
               && !block.runs[first].lineBreakBefore && !block.runs[first].IsInlineImage()) {
            ++first;
        }
        if (first >= block.runs.size()) continue;
        RichTextRun& run = block.runs[first];
        if (run.IsInlineImage() || run.lineBreakBefore || run.text.size() < 3) continue;
        const std::string box = run.text.substr(0, 3);
        const bool ticked = box == kBallotBoxChecked || box == kBallotBoxTicked;
        if (!ticked && box != kBallotBox) continue;
        size_t cut = 3;
        // The space Word puts between the box and the text goes with it.
        while (cut < run.text.size() && (run.text[cut] == ' ' || run.text[cut] == '\t')) ++cut;
        if (run.text.compare(cut, 2, kNoBreakSpace) == 0) cut += 2;
        run.text.erase(0, cut);
        if (run.text.empty() && block.runs.size() > 1) block.runs.erase(block.runs.begin() + static_cast<long>(first));
        if (block.type == RichBlockType::Paragraph) {
            block.type = RichBlockType::ListItem;
            block.listLevel = 0;
        }
        block.orderedList = false;
        block.checkbox = true;
        block.checked = ticked;
        if (block.bulletText == kNoBreakSpace) block.bulletText.clear();
        ++converted;
    }
    return converted;
}

UCRichDocument UCRichDocument::WithCheckboxesAsPrefixes() const {
    UCRichDocument out = *this;
    for (RichDocBlock& block : out.blocks) {
        if (!block.checkbox || block.type != RichBlockType::ListItem) continue;
        RichTextRun box;
        if (!block.runs.empty() && !block.runs.front().IsInlineImage()) {
            box = block.runs.front();       // the text's own font and size
            box.linkTarget.clear();
            box.lineBreakBefore = false;
            box.field = RichTextRun::Field::Plain;
        }
        box.text = std::string(block.checked ? kBallotBoxChecked : kBallotBox) + " ";
        block.runs.insert(block.runs.begin(), box);
        // The box stands where the bullet would; a bullet beside it would be
        // two markers for one item.
        block.bulletText = kNoBreakSpace;
        block.checkbox = false;
        block.checked = false;
    }
    return out;
}

std::string UCRichDocument::ToMarkdown(const RichDocumentMarkdownOptions& options) const {
    // Text output has no pages: the first page's header and footer go before
    // and after the body, set off by rules.
    if (!FurnitureForPage(0).IsEmpty()) return WithFirstPageFurnitureInline().ToMarkdown(options);
    if (!frames.empty()) return WithFramesInline().ToMarkdown(options);
    // Write referenced media to disk once, remembering the path per index.
    std::vector<std::string> mediaPaths(media.size());
    if (!options.imageDirectory.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(UltraCanvas::PathFromUtf8(options.imageDirectory), ec);
        for (size_t i = 0; i < media.size(); ++i) {
            std::string name = media[i].name.empty()
                ? "image" + std::to_string(i + 1) + "." + FileExtensionForMimeType(media[i].mimeType)
                : PathToUtf8(PathFromUtf8(media[i].name).filename());
            std::filesystem::path target = PathFromUtf8(options.imageDirectory) / PathFromUtf8(name);
            std::ofstream out(UltraCanvas::PathFromUtf8(target), std::ios::binary);
            if (out.is_open()) {
                out.write(reinterpret_cast<const char*>(media[i].data.data()),
                          static_cast<std::streamsize>(media[i].data.size()));
                mediaPaths[i] = PathToUtf8(target);
            }
        }
    }

    std::ostringstream out;
    bool first = true;
    int previousQuote = 0;

    for (size_t bi = 0; bi < blocks.size(); ++bi) {
        const RichDocBlock& block = blocks[bi];
        // Each block is written on its own, then every line of it gets one
        // "> " per quote level, so a quoted reply stays one quote. The blank
        // line before it belongs to the shallower of the two blocks it
        // separates: inside a quote it keeps the quote going, at its edge it
        // ends it.
        std::ostringstream md;
        bool separated = false;
        auto blockSeparator = [&]() {
            if (!first) separated = true;
            first = false;
        };
        switch (block.type) {
            case RichBlockType::Heading: {
                blockSeparator();
                int level = std::clamp(block.headingLevel, 1, 6);
                // A heading is bold already: a heading style's bold on its runs
                // would otherwise come out as "# **Title**".
                std::vector<RichTextRun> runs = block.runs;
                for (RichTextRun& run : runs) run.bold = false;
                md << std::string(level, '#') << ' ' << RunsToMarkdown(runs, false, &mediaPaths) << "\n";
                break;
            }
            case RichBlockType::ListItem: {
                // Consecutive list items form one list without blank lines.
                bool previousIsListItem = bi > 0 && blocks[bi - 1].type == RichBlockType::ListItem;
                if (!previousIsListItem) blockSeparator();
                else first = false;
                md << std::string(static_cast<size_t>(std::max(0, block.listLevel)) * 2, ' ')
                   // A list that starts at N (or runs on past an interruption)
                   // spells N on its item: Markdown starts a list at its first
                   // number and counts on from there.
                   << (!block.orderedList ? std::string(block.checkbox ? (block.checked ? "- [x] " : "- [ ] ") : "- ")
                       : std::to_string(block.listStartNumber > 0 ? block.listStartNumber : 1) + ". ")
                   << RunsToMarkdown(block.runs, false, &mediaPaths) << "\n";
                break;
            }
            case RichBlockType::CodeBlock: {
                blockSeparator();
                md << "```" << block.codeLanguage << "\n"
                   << ConcatenateRunText(block.runs) << "\n```\n";
                break;
            }
            case RichBlockType::BlockQuote: {
                blockSeparator();
                md << "> " << RunsToMarkdown(block.runs, false, &mediaPaths) << "\n";
                break;
            }
            case RichBlockType::Table: {
                blockSeparator();
                for (size_t r = 0; r < block.tableRows.size(); ++r) {
                    const auto& row = block.tableRows[r];
                    md << "|";
                    size_t columns = 0;
                    for (const auto& cell : row.cells) {
                        md << ' ' << RunsToMarkdown(cell.runs, true, &mediaPaths) << " |";
                        // Markdown has no column spans: a spanning cell is
                        // followed by empty cells so the grid stays aligned.
                        for (int span = 1; span < cell.columnSpan; ++span) md << " |";
                        columns += static_cast<size_t>(std::max(1, cell.columnSpan));
                    }
                    md << "\n";
                    if (r == 0) {
                        // Markdown tables require a header separator after row one.
                        md << "|";
                        for (size_t c = 0; c < columns; ++c) md << " --- |";
                        md << "\n";
                    }
                }
                break;
            }
            case RichBlockType::Image: {
                blockSeparator();
                std::string alt = block.imageAltText.empty() ? "image" : block.imageAltText;
                if (block.mediaIndex >= 0 && block.mediaIndex < static_cast<int>(mediaPaths.size())
                    && !mediaPaths[block.mediaIndex].empty()) {
                    md << "![" << alt << "](" << mediaPaths[block.mediaIndex] << ")\n";
                } else {
                    md << "[" << alt << "]\n";
                }
                break;
            }
            case RichBlockType::HorizontalRule:
            case RichBlockType::PageBreak: {
                blockSeparator();
                md << "---\n";
                break;
            }
            case RichBlockType::MathBlock: {
                // A `$$` fence pair: the Markdown renderer typesets the lines
                // between them as one centred display formula.
                blockSeparator();
                md << "$$\n" << ConcatenateRunText(block.runs) << "\n$$\n";
                break;
            }
            case RichBlockType::Paragraph:
            default: {
                blockSeparator();
                md << RunsToMarkdown(block.runs, false, &mediaPaths) << "\n";
                break;
            }
        }
        if (separated) out << QuoteMarker(std::min(previousQuote, block.quoteLevel)) << "\n";
        out << QuoteLines(md.str(), block.quoteLevel);
        previousQuote = block.quoteLevel;
    }
    // The notes, as footnote definitions after the body - footnotes, then
    // endnotes, each once, in the order of their first reference. A note of
    // several paragraphs continues indented.
    const std::vector<std::string> marks = NoteMarks();
    const std::vector<NoteReference> references = NoteReferences();
    std::vector<bool> written(notes.size(), false);
    bool firstNote = true;
    for (RichNote::Kind kind : {RichNote::Kind::Footnote, RichNote::Kind::Endnote}) {
        for (const NoteReference& reference : references) {
            const size_t index = static_cast<size_t>(reference.noteIndex);
            const RichNote& note = notes[index];
            if (note.kind != kind || written[index] || marks[index].empty()) continue;
            written[index] = true;
            out << (firstNote ? "\n" : "") << "[^" << marks[index] << "]: ";
            firstNote = false;
            bool firstParagraph = true;
            for (const RichDocBlock& noteBlock : note.blocks) {
                if (!firstParagraph) out << "\n    ";
                out << RunsToMarkdown(noteBlock.runs, false, &mediaPaths);
                firstParagraph = false;
            }
            out << "\n";
        }
    }
    return out.str();
}

// ===== MARKDOWN PARSER =====

UCRichDocument UCRichDocument::FromMarkdown(const std::string& markdown,
                                            const std::string& baseDirectory) {
    UCRichDocument doc;

    std::vector<std::string> lines;
    {
        std::string normalized;
        normalized.reserve(markdown.size());
        for (char c : markdown) {
            if (c != '\r') normalized.push_back(c);
        }
        size_t start = 0;
        while (start <= normalized.size()) {
            size_t nl = normalized.find('\n', start);
            if (nl == std::string::npos) {
                lines.push_back(normalized.substr(start));
                break;
            }
            lines.push_back(normalized.substr(start, nl - start));
            start = nl + 1;
        }
    }

    // Footnote definitions - "[^label]: text", continued by indented lines -
    // are taken out of the flow first; references anywhere then find them.
    std::vector<std::pair<std::string, std::vector<std::string>>> noteDefinitions;
    {
        std::vector<std::string> kept;
        for (size_t li = 0; li < lines.size(); ++li) {
            const std::string& line = lines[li];
            const size_t close = line.find("]:");
            if (line.rfind("[^", 0) == 0 && close != std::string::npos && close > 2
                && line.find(' ', 2) > close) {
                std::vector<std::string> paragraphs{line.substr(close + 2)};
                while (li + 1 < lines.size()
                       && (lines[li + 1].rfind("    ", 0) == 0 || lines[li + 1].rfind("\t", 0) == 0)) {
                    ++li;
                    const size_t text = lines[li].find_first_not_of(" \t");
                    paragraphs.push_back(text == std::string::npos ? std::string() : lines[li].substr(text));
                }
                for (std::string& paragraph : paragraphs) {
                    const size_t text = paragraph.find_first_not_of(" \t");
                    paragraph = text == std::string::npos ? std::string() : paragraph.substr(text);
                }
                noteDefinitions.emplace_back(line.substr(2, close - 2), std::move(paragraphs));
                continue;
            }
            kept.push_back(line);
        }
        lines = std::move(kept);
    }
    std::vector<std::string> noteLabels;
    for (const auto& definition : noteDefinitions) noteLabels.push_back(definition.first);
    struct LabelScope {
        explicit LabelScope(std::vector<std::string>* labels) { gMarkdownNoteLabels = labels; }
        ~LabelScope() { gMarkdownNoteLabels = nullptr; }
    } labelScope(&noteLabels);

    auto parseInlineToBlock = [](const std::string& text, RichDocBlock& block) {
        ParseInlineMarkdown(text, InlineStyleState{}, block.runs);
    };

    for (size_t li = 0; li < lines.size(); ++li) {
        const std::string& line = lines[li];
        std::string trimmed = line;
        {
            size_t b = trimmed.find_first_not_of(" \t");
            trimmed = (b == std::string::npos) ? std::string() : trimmed.substr(b);
        }
        if (trimmed.empty()) continue;

        // Display-math fence: `$$` alone on a line up to the next such line.
        if (trimmed == "$$") {
            RichDocBlock block;
            block.type = RichBlockType::MathBlock;
            bool firstLine = true;
            while (++li < lines.size()) {
                std::string mathLine = lines[li];
                size_t b = mathLine.find_first_not_of(" \t");
                if (b != std::string::npos && mathLine.substr(b) == "$$") break;
                RichTextRun run;
                run.text = mathLine;
                run.lineBreakBefore = !firstLine;
                firstLine = false;
                block.runs.push_back(run);
            }
            doc.blocks.push_back(std::move(block));
            continue;
        }

        // Fenced code block.
        if (trimmed.rfind("```", 0) == 0) {
            RichDocBlock block;
            block.type = RichBlockType::CodeBlock;
            block.codeLanguage = trimmed.substr(3);
            bool firstLine = true;
            while (++li < lines.size()) {
                std::string codeLine = lines[li];
                std::string codeTrimmed = codeLine;
                size_t b = codeTrimmed.find_first_not_of(" \t");
                if (b != std::string::npos && codeTrimmed.substr(b).rfind("```", 0) == 0) break;
                RichTextRun run;
                run.text = codeLine;
                run.code = true;
                run.lineBreakBefore = !firstLine;
                firstLine = false;
                block.runs.push_back(run);
            }
            doc.blocks.push_back(std::move(block));
            continue;
        }

        // ATX heading.
        if (trimmed[0] == '#') {
            size_t level = 0;
            while (level < trimmed.size() && trimmed[level] == '#' && level < 6) ++level;
            if (level < trimmed.size() && trimmed[level] == ' ') {
                RichDocBlock block;
                block.type = RichBlockType::Heading;
                block.headingLevel = static_cast<int>(level);
                parseInlineToBlock(trimmed.substr(level + 1), block);
                doc.blocks.push_back(std::move(block));
                continue;
            }
        }

        // Horizontal rule (checked before list markers so "---" is not a list).
        if (IsHorizontalRule(line)) {
            RichDocBlock block;
            block.type = RichBlockType::HorizontalRule;
            doc.blocks.push_back(std::move(block));
            continue;
        }

        // Block quote.
        if (trimmed[0] == '>') {
            RichDocBlock block;
            block.type = RichBlockType::BlockQuote;
            std::string content = trimmed.substr(1);
            if (!content.empty() && content[0] == ' ') content = content.substr(1);
            parseInlineToBlock(content, block);
            doc.blocks.push_back(std::move(block));
            continue;
        }

        // Standalone image line.
        {
            std::string alt, path;
            if (ParseStandaloneImage(line, alt, path)) {
                std::filesystem::path resolved(UltraCanvas::PathFromUtf8(path));
                if (resolved.is_relative() && !baseDirectory.empty()) {
                    resolved = PathFromUtf8(baseDirectory) / resolved;
                }
                std::ifstream in(resolved, std::ios::binary);
                if (in.is_open()) {
                    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                               std::istreambuf_iterator<char>());
                    RichDocBlock block;
                    block.type = RichBlockType::Image;
                    block.imageAltText = alt;
                    block.mediaIndex = doc.AddMedia(PathToUtf8(resolved.filename()),
                                                    MimeTypeForImageName(PathToUtf8(resolved)),
                                                    std::move(bytes));
                    int w = 0, h = 0;
                    if (SniffImagePixelSize(doc.media[block.mediaIndex].data, w, h)) {
                        // Screen pixels to points at the conventional 96 DPI.
                        block.imageWidthPt = static_cast<float>(w) * 72.0f / 96.0f;
                        block.imageHeightPt = static_cast<float>(h) * 72.0f / 96.0f;
                    }
                    doc.blocks.push_back(std::move(block));
                    continue;
                }
                // Unreadable image file: keep the raw markdown so nothing is lost.
                RichDocBlock block;
                block.type = RichBlockType::Paragraph;
                RichTextRun run;
                run.text = line;
                block.runs.push_back(run);
                doc.blocks.push_back(std::move(block));
                continue;
            }
        }

        // List item.
        {
            ListMarkerInfo info = ParseListMarker(line);
            if (info.isList) {
                RichDocBlock block;
                block.type = RichBlockType::ListItem;
                block.orderedList = info.ordered;
                block.listLevel = info.level;
                // GitHub task list: "- [ ] todo" / "- [x] done".
                std::string content = info.content;
                if (!info.ordered && content.size() >= 3 && content[0] == '['
                    && (content[1] == ' ' || content[1] == 'x' || content[1] == 'X') && content[2] == ']'
                    && (content.size() == 3 || content[3] == ' ')) {
                    block.checkbox = true;
                    block.checked = content[1] != ' ';
                    content.erase(0, std::min<size_t>(4, content.size()));
                }
                parseInlineToBlock(content, block);
                doc.blocks.push_back(std::move(block));
                continue;
            }
        }

        // Pipe table (requires a separator line right below the header).
        if (trimmed[0] == '|' && li + 1 < lines.size() && IsTableSeparatorLine(lines[li + 1])) {
            RichDocBlock block;
            block.type = RichBlockType::Table;
            RichTableRow headerRow;
            headerRow.header = true;
            for (const auto& cellText : SplitTableCells(trimmed)) {
                RichTableCell cell;
                ParseInlineMarkdown(cellText, InlineStyleState{}, cell.runs);
                headerRow.cells.push_back(std::move(cell));
            }
            block.tableRows.push_back(std::move(headerRow));
            ++li; // skip separator
            while (li + 1 < lines.size()) {
                std::string next = lines[li + 1];
                size_t b = next.find_first_not_of(" \t");
                if (b == std::string::npos || next[b] != '|') break;
                ++li;
                RichTableRow row;
                for (const auto& cellText : SplitTableCells(next.substr(b))) {
                    RichTableCell cell;
                    ParseInlineMarkdown(cellText, InlineStyleState{}, cell.runs);
                    row.cells.push_back(std::move(cell));
                }
                block.tableRows.push_back(std::move(row));
            }
            doc.blocks.push_back(std::move(block));
            continue;
        }

        // Plain paragraph (one source line = one paragraph, matching the
        // line-oriented editing model of the TextArea).
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        parseInlineToBlock(line, block);
        doc.blocks.push_back(std::move(block));
    }

    // One note per label, in the order labels were met; a definition's text
    // becomes its paragraphs (a reference inside a note stays text).
    gMarkdownNoteLabels = nullptr;
    for (const std::string& label : noteLabels) {
        RichNote note;
        for (const auto& [defined, paragraphs] : noteDefinitions) {
            if (defined != label) continue;
            for (const std::string& paragraph : paragraphs) {
                RichDocBlock block;
                ParseInlineMarkdown(paragraph, InlineStyleState{}, block.runs);
                note.blocks.push_back(std::move(block));
            }
            break;
        }
        if (note.blocks.empty()) note.blocks.emplace_back();
        doc.notes.push_back(std::move(note));
    }
    if (!doc.notes.empty()) doc.UpdateNoteMarks();
    return doc;
}

// ===== HTML READER =====

UCRichDocument UCRichDocument::FromHTML(const std::string& html) {
    // A paste reads through the HTMLReader's importer, the one HTML reader of
    // the framework: <pre> is a code block, and the number Word types out in
    // front of a numbered heading is left out (its list paragraphs are list
    // items anyway, their labels the markers).
    HTMLRichImportOptions options;
    options.preAsCodeBlock = true;
    options.skipWordListLabels = true;
    UCRichDocument doc = ImportHTMLToRichDocument(html, options);
    // A no-break space is a space here (browsers write runs of spaces as
    // &nbsp; when they copy).
    auto plainSpaces = [](std::vector<RichTextRun>& runs) {
        for (RichTextRun& run : runs) {
            for (size_t at; (at = run.text.find("\xC2\xA0")) != std::string::npos;) run.text.replace(at, 2, " ");
        }
    };
    for (RichDocBlock& block : doc.blocks) {
        plainSpaces(block.runs);
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) plainSpaces(cell.runs);
        }
    }
    return doc;
}

// ===== HTML SERIALIZER =====

namespace {

// The src of media entry `index`: what the caller's hook says, else the
// bytes as a data: URI. Empty when there is no such entry.
using HtmlImageSource = std::function<std::string(int)>;

std::string HtmlImageSrc(int index, const std::vector<RichDocMedia>& media,
                         const HtmlImageSource& source) {
    if (index < 0 || index >= static_cast<int>(media.size())) return "";
    if (source) return source(index);
    const RichDocMedia& m = media[static_cast<size_t>(index)];
    return "data:" + m.mimeType + ";base64," + Base64Encode(m.data);
}

// width="…" height="…" in CSS pixels (the model keeps points), or nothing
// for a picture shown at its own size.
std::string HtmlImageSize(float widthPt, float heightPt) {
    std::string out;
    if (widthPt > 0.0f)
        out += " width=\"" + std::to_string(static_cast<int>(std::lround(widthPt * 4.0f / 3.0f))) + "\"";
    if (heightPt > 0.0f)
        out += " height=\"" + std::to_string(static_cast<int>(std::lround(heightPt * 4.0f / 3.0f))) + "\"";
    return out;
}

std::string RunsToHtml(const std::vector<RichTextRun>& runs,
                       const std::vector<RichDocMedia>* media = nullptr,
                       const HtmlImageSource& imageSource = {}) {
    std::string out;
    for (const auto& run : MergeAdjacentRuns(runs)) {
        if (run.lineBreakBefore && !out.empty()) out += "<br/>";
        if (run.IsDeleted()) continue;
        if (run.IsNoteReference()) {
            const std::string mark = EscapeHtml(run.text);
            out += "<sup><a href=\"#note-" + mark + "\">" + mark + "</a></sup>";
            continue;
        }
        if (run.IsInlineImage()) {
            const std::string alt = EscapeHtml(run.imageAltText);
            const std::string src = media ? HtmlImageSrc(run.mediaIndex, *media, imageSource) : "";
            if (!src.empty()) {
                // A floating picture floats in HTML too, at its side.
                std::string floatStyle;
                if (run.IsFloatingImage() && run.imageWrap == RichTextRun::ImageWrap::Square) {
                    floatStyle = run.imageFloatAlign == RichTextAlign::Right
                        ? " style=\"float:right;margin:0 0 0.5em 1em\""
                        : " style=\"float:left;margin:0 1em 0.5em 0\"";
                } else if (run.IsFloatingImage() && run.imageWrap == RichTextRun::ImageWrap::TopAndBottom) {
                    floatStyle = " style=\"display:block\"";
                }
                out += "<img alt=\"" + alt + "\"" + floatStyle + " src=\"" + EscapeHtml(src) + "\""
                     + HtmlImageSize(run.imageWidthPt, run.imageHeightPt) + "/>";
            } else {
                out += "[" + alt + "]";
            }
            continue;
        }
        std::string body = EscapeHtml(run.text);
        if (run.math) body = "<span class=\"math\">$" + body + "$</span>";
        if (run.code) body = "<code>" + body + "</code>";
        if (run.bold) body = "<b>" + body + "</b>";
        if (run.italic) body = "<i>" + body + "</i>";
        if (run.underline) body = "<u>" + body + "</u>";
        if (run.strikethrough) body = "<s>" + body + "</s>";
        if (run.subscript) body = "<sub>" + body + "</sub>";
        if (run.superscript) body = "<sup>" + body + "</sup>";
        std::string style;
        if (!run.color.empty()) style += "color:" + run.color + ";";
        if (!run.highlightColor.empty()) style += "background-color:" + run.highlightColor + ";";
        if (!run.fontFamily.empty()) style += "font-family:'" + run.fontFamily + "';";
        // Dot-decimal whatever the desktop's locale: std::to_string wrote
        // "24,500000pt" on a comma-decimal one, which no CSS reader takes.
        if (run.fontSizePt > 0) style += "font-size:" + FormatFloatClassic(run.fontSizePt) + "pt;";
        if (run.letterSpacingPt) style += "letter-spacing:" + FormatFloatClassic(*run.letterSpacingPt) + "pt;";
        // A regular word in a heading, which is bold of its own.
        if (run.notBold && !run.bold) style += "font-weight:normal;";
        if (!style.empty()) body = "<span style=\"" + style + "\">" + body + "</span>";
        if (!run.linkTarget.empty()) {
            body = "<a href=\"" + EscapeHtml(run.linkTarget) + "\">" + body + "</a>";
        }
        out += body;
    }
    return out;
}

// border-* and background-color declarations for a cell's document frame.
// Numbers go out dot-decimal whatever the process locale.
std::string CellFrameCss(const RichTableCell& cell) {
    std::ostringstream css;
    css.imbue(std::locale::classic());
    auto side = [&](const char* name, const RichBorder& border) {
        css << "border-" << name << ":";
        if (border.IsVisible()) {
            // CSS names the four line styles as ODF does.
            css << border.widthPt << "pt " << RichBorderStyleOdfName(border.style) << " " << (border.color.empty() ? "#000000" : border.color) << ";";
        } else {
            css << "none;";
        }
    };
    side("top", cell.borderTop);
    side("bottom", cell.borderBottom);
    side("left", cell.borderLeft);
    side("right", cell.borderRight);
    if (!cell.backgroundColor.empty()) css << "background-color:" << cell.backgroundColor << ";";
    return css.str();
}

const char* AlignCss(RichTextAlign align) {
    switch (align) {
        case RichTextAlign::Center: return "center";
        case RichTextAlign::Right: return "right";
        case RichTextAlign::Justify: return "justify";
        default: return nullptr;
    }
}

// A paragraph's line spacing as CSS line-height (with its ';'), or nothing.
// A set height ("exactly", or "at least", which CSS has no word for) in
// points; a multiple of the font's own line as a plain number, a multiple
// of the font size - the same multiple of CSS's normal line (1.2 sizes), as
// the HTML importer reads it back.
std::string LineHeightCss(const RichDocBlock& block) {
    if (block.lineHeightPt > 0.0f)
        return "line-height:" + FormatFloatClassic(std::round(block.lineHeightPt * 100.0) / 100.0) + "pt;";
    if (block.lineSpacing > 0.0f)
        return "line-height:" + FormatFloatClassic(std::round(block.lineSpacing * 1.2 * 1000.0) / 1000.0) + ";";
    return std::string();
}

} // namespace

std::string UCRichDocument::ToHTML(const RichDocumentHTMLOptions& options) const {
    if (!FurnitureForPage(0).IsEmpty()) return WithFirstPageFurnitureInline().ToHTML(options);
    if (!frames.empty()) return WithFramesInline().ToHTML(options);
    std::ostringstream html;
    int openListLevel = -1;   // -1 = no list open
    std::vector<bool> listOrderedStack;
    // Whether each open list's last item is still open: a deeper list goes
    // inside it (<li>one<ul>...</ul></li>), which is the only place HTML
    // allows one, so an item is closed by the next at its level or by the
    // end of its list.
    std::vector<bool> itemOpen;
    int openQuotes = 0;
    const HtmlImageSource& imageSource = options.imageSource;
    auto runsHtml = [&](const std::vector<RichTextRun>& runs) {
        return RunsToHtml(runs, &media, imageSource);
    };

    auto closeListsTo = [&](int level) {
        while (openListLevel > level) {
            if (itemOpen.back()) html << "</li>\n";
            html << (listOrderedStack.back() ? "</ol>\n" : "</ul>\n");
            listOrderedStack.pop_back();
            itemOpen.pop_back();
            --openListLevel;
        }
    };
    // A quote level is a nesting of <blockquote>s, marked as a quotation the
    // way mail programs mark theirs (type="cite") and styled inline, since a
    // mail's reader ignores style sheets: a grey bar at the left.
    auto quoteTo = [&](int level) {
        level = std::max(0, level);
        if (level == openQuotes) return;
        closeListsTo(-1);   // a list never straddles a quote's edge
        for (; openQuotes > level; --openQuotes) html << "</blockquote>\n";
        for (; openQuotes < level; ++openQuotes)
            html << "<blockquote type=\"cite\" style=\"margin:0 0 0 0.8ex;"
                    "border-left:2px solid #cccccc;padding-left:1ex\">\n";
    };

    for (const auto& block : blocks) {
        quoteTo(block.quoteLevel);
        if (block.type != RichBlockType::ListItem) closeListsTo(-1);

        switch (block.type) {
            case RichBlockType::Heading: {
                int level = std::clamp(block.headingLevel, 1, 6);
                html << "<h" << level << (block.rightToLeft ? " dir=\"rtl\"" : "");
                if (options.headingId) {
                    const std::string id = options.headingId(level, ConcatenateRunText(block.runs));
                    if (!id.empty()) html << " id=\"" << EscapeHtml(id) << "\"";
                }
                {
                    std::string css;
                    if (const char* alignCss = AlignCss(block.align)) css += std::string("text-align:") + alignCss + ";";
                    css += LineHeightCss(block);
                    if (!css.empty()) html << " style=\"" << EscapeHtml(css) << "\"";
                }
                // A heading is bold already: its runs' bold (a heading style's,
                // or the one HTML import reads from <hN> itself) would
                // otherwise come out as <hN><b>Title</b></hN>.
                std::vector<RichTextRun> runs = block.runs;
                for (RichTextRun& run : runs) run.bold = false;
                html << ">" << runsHtml(runs) << "</h" << level << ">\n";
                break;
            }
            case RichBlockType::ListItem: {
                closeListsTo(block.listLevel);
                // A kind change (ul <-> ol) at the same level starts a new list.
                if (openListLevel == block.listLevel && !listOrderedStack.empty()
                    && listOrderedStack.back() != block.orderedList) {
                    closeListsTo(block.listLevel - 1);
                }
                // The item open at this level ends where this one begins.
                if (openListLevel == block.listLevel && itemOpen.back()) {
                    html << "</li>\n";
                    itemOpen.back() = false;
                }
                while (openListLevel < block.listLevel) {
                    // A deeper list goes inside the item above it; a level
                    // with no item of its own (a list that starts deeper)
                    // gets an empty one to hold it.
                    if (openListLevel >= 0) {
                        if (!itemOpen.back()) html << "<li>";
                        itemOpen.back() = true;
                        html << "\n";
                    }
                    if (!block.orderedList) {
                        html << "<ul>\n";
                    } else {
                        // HTML spells letters and Roman numerals itself.
                        const char* type = block.numberFormat == RichNumberFormat::LowerLetter ? "a"
                                         : block.numberFormat == RichNumberFormat::UpperLetter ? "A"
                                         : block.numberFormat == RichNumberFormat::LowerRoman ? "i"
                                         : block.numberFormat == RichNumberFormat::UpperRoman ? "I" : nullptr;
                        html << (type ? std::string("<ol type=\"") + type + "\">\n" : std::string("<ol>\n"));
                    }
                    listOrderedStack.push_back(block.orderedList);
                    itemOpen.push_back(false);
                    ++openListLevel;
                }
                // <li value> carries a number the item holds itself, which
                // also keeps a list running on after an interruption.
                {
                    const std::string css = LineHeightCss(block);
                    html << "<li";
                    if (block.orderedList && block.listStartNumber > 0) html << " value=\"" << block.listStartNumber << "\"";
                    if (!css.empty()) html << " style=\"" << EscapeHtml(css) << "\"";
                    html << ">";
                }
                if (block.checkbox) {
                    html << (block.checked ? "<input type=\"checkbox\" disabled checked> "
                                           : "<input type=\"checkbox\" disabled> ");
                }
                html << runsHtml(block.runs);
                itemOpen.back() = true;
                break;
            }
            case RichBlockType::CodeBlock:
                if (options.codeBlock) {
                    html << options.codeBlock(block.codeLanguage, ConcatenateRunText(block.runs)) << "\n";
                    break;
                }
                html << "<pre><code>" << EscapeHtml(ConcatenateRunText(block.runs))
                     << "</code></pre>\n";
                break;
            case RichBlockType::BlockQuote:
                html << "<blockquote><p>" << runsHtml(block.runs) << "</p></blockquote>\n";
                break;
            case RichBlockType::Table: {
                // A document's own frames become CSS on the cells; otherwise
                // the plain bordered table.
                // Its width, and its columns' shares of it, as laid out here.
                std::string tableCss = block.tableBordersFromDocument ? "border-collapse:collapse" : "";
                std::string columnsHtml;
                if (block.tableBordersFromDocument && !block.tableAutoFit) {
                    if (block.tableWidthPt > 0.0f) tableCss += ";width:" + FormatFloatClassic(block.tableWidthPt) + "pt";
                    else tableCss += ";width:" + FormatFloatClassic(block.tableWidthPercent > 0.0f ? block.tableWidthPercent : 100.0f) + "%";
                    float total = 0.0f;
                    for (float width : block.tableColumnWidths) total += std::max(0.0f, width);
                    if (total > 0.0f) {
                        columnsHtml = "<colgroup>";
                        for (float width : block.tableColumnWidths)
                            columnsHtml += "<col style=\"width:" + FormatFloatClassic(std::max(0.0f, width) * 100.0f / total) + "%\">";
                        columnsHtml += "</colgroup>\n";
                    }
                }
                html << (block.tableBordersFromDocument ? "<table style=\"" + tableCss + "\">\n" : "<table border=\"1\">\n") << columnsHtml;
                for (const auto& row : block.tableRows) {
                    const char* tag = row.header ? "th" : "td";
                    html << "<tr>";
                    for (const auto& cell : row.cells) {
                        html << "<" << tag;
                        if (cell.columnSpan > 1) html << " colspan=\"" << cell.columnSpan << "\"";
                        if (cell.rowSpan > 1) html << " rowspan=\"" << cell.rowSpan << "\"";
                        std::string css;
                        if (const char* alignCss = AlignCss(cell.align)) css += std::string("text-align:") + alignCss + ";";
                        if (block.tableBordersFromDocument) {
                            // A header cell is as its words say, not as a browser sets one.
                            if (row.header && css.empty()) css += "text-align:left;";
                            if (row.header) css += "font-weight:normal;";
                            css += CellFrameCss(cell);
                        }
                        if (!css.empty()) html << " style=\"" << EscapeHtml(css) << "\"";
                        html << ">" << runsHtml(cell.runs) << "</" << tag << ">";
                    }
                    html << "</tr>\n";
                }
                html << "</table>\n";
                break;
            }
            case RichBlockType::Image: {
                const std::string src = HtmlImageSrc(block.mediaIndex, media, imageSource);
                if (!src.empty()) {
                    const char* alignCss = AlignCss(block.align);
                    html << (alignCss ? std::string("<p style=\"text-align:") + alignCss + "\">" : std::string("<p>"))
                         << "<img alt=\"" << EscapeHtml(block.imageAltText)
                         << "\" src=\"" << EscapeHtml(src) << "\""
                         << HtmlImageSize(block.imageWidthPt, block.imageHeightPt) << "/></p>\n";
                } else {
                    html << "<p>[" << EscapeHtml(block.imageAltText) << "]</p>\n";
                }
                break;
            }
            case RichBlockType::HorizontalRule:
            case RichBlockType::PageBreak:
                html << "<hr/>\n";
                break;
            case RichBlockType::MathBlock:
                html << "<p class=\"math\" style=\"text-align:center\">$$"
                     << EscapeHtml(ConcatenateRunText(block.runs)) << "$$</p>\n";
                break;
            case RichBlockType::Paragraph:
            default: {
                std::string css;
                if (const char* alignCss = AlignCss(block.align)) css += std::string("text-align:") + alignCss + ";";
                css += LineHeightCss(block);
                if (block.HasParagraphFrame()) {
                    // Same declarations as a cell frame.
                    RichTableCell frame;
                    frame.borderTop = block.paragraphBorderTop;
                    frame.borderBottom = block.paragraphBorderBottom;
                    frame.borderLeft = block.paragraphBorderLeft;
                    frame.borderRight = block.paragraphBorderRight;
                    frame.backgroundColor = block.paragraphBackground;
                    css += CellFrameCss(frame);
                }
                const char* dir = block.rightToLeft ? " dir=\"rtl\"" : "";
                if (!css.empty()) html << "<p" << dir << " style=\"" << EscapeHtml(css) << "\">";
                else html << "<p" << dir << ">";
                html << runsHtml(block.runs) << "</p>\n";
                break;
            }
        }
    }
    closeListsTo(-1);
    quoteTo(0);
    // The notes after the body, each with the mark its references link to.
    const std::vector<std::string> marks = NoteMarks();
    std::vector<bool> written(notes.size(), false);
    bool opened = false;
    for (RichNote::Kind kind : {RichNote::Kind::Footnote, RichNote::Kind::Endnote}) {
        for (const NoteReference& reference : NoteReferences()) {
            const size_t index = static_cast<size_t>(reference.noteIndex);
            if (notes[index].kind != kind || written[index] || marks[index].empty()) continue;
            written[index] = true;
            if (!opened) {
                html << "<section class=\"notes\"><hr/>\n";
                opened = true;
            }
            const std::string mark = EscapeHtml(marks[index]);
            html << "<div id=\"note-" << mark << "\"><sup>" << mark << "</sup> ";
            for (const RichDocBlock& noteBlock : notes[index].blocks) {
                html << "<p>" << runsHtml(noteBlock.runs) << "</p>";
            }
            html << "</div>\n";
        }
    }
    if (opened) html << "</section>\n";
    return html.str();
}

// ===== PLAIN TEXT SERIALIZER =====

std::string UCRichDocument::ToPlainText() const {
    if (!FurnitureForPage(0).IsEmpty()) return WithFirstPageFurnitureInline().ToPlainText();
    if (!frames.empty()) return WithFramesInline().ToPlainText();
    std::ostringstream out;
    bool first = true;
    int previousQuote = 0;
    for (const auto& block : blocks) {
        // Written per block so a quoted block's lines can carry "> "; the
        // blank line between two blocks is quoted as deep as the shallower.
        if (!first) out << QuoteMarker(std::min(previousQuote, block.quoteLevel)) << "\n";
        first = false;
        previousQuote = block.quoteLevel;
        std::ostringstream text;
        switch (block.type) {
            case RichBlockType::Table:
                for (const auto& row : block.tableRows) {
                    bool firstCell = true;
                    for (const auto& cell : row.cells) {
                        if (!firstCell) text << "\t";
                        firstCell = false;
                        text << RunsToReadableText(cell.runs);
                    }
                    text << "\n";
                }
                break;
            case RichBlockType::Image:
                text << "[" << (block.imageAltText.empty() ? "image" : block.imageAltText) << "]\n";
                break;
            case RichBlockType::HorizontalRule:
            case RichBlockType::PageBreak:
                text << "----------\n";
                break;
            default:
                if (block.checkbox) text << (block.checked ? "[x] " : "[ ] ");
                text << RunsToReadableText(block.runs) << "\n";
                break;
        }
        out << QuoteLines(text.str(), block.quoteLevel);
    }
    // The notes after a rule: "[1] text".
    const std::vector<std::string> marks = NoteMarks();
    std::vector<bool> written(notes.size(), false);
    bool ruled = false;
    for (RichNote::Kind kind : {RichNote::Kind::Footnote, RichNote::Kind::Endnote}) {
        for (const NoteReference& reference : NoteReferences()) {
            const size_t index = static_cast<size_t>(reference.noteIndex);
            if (notes[index].kind != kind || written[index] || marks[index].empty()) continue;
            written[index] = true;
            if (!ruled) {
                out << "\n----------\n";
                ruled = true;
            }
            out << "[" << marks[index] << "] ";
            bool firstParagraph = true;
            for (const RichDocBlock& noteBlock : notes[index].blocks) {
                if (!firstParagraph) out << "\n    ";
                out << RunsToReadableText(noteBlock.runs);
                firstParagraph = false;
            }
            out << "\n";
        }
    }
    return out.str();
}

// ===== LIST NUMBERING =====

int RichDocOrderedItemNumber(const std::vector<RichDocBlock>& blocks, size_t index) {
    if (index >= blocks.size()) return 0;
    const RichDocBlock& block = blocks[index];
    if (block.type != RichBlockType::ListItem || !block.orderedList) return 0;
    if (block.listStartNumber > 0) return block.listStartNumber;
    int number = 1;
    for (size_t i = index; i-- > 0;) {
        const RichDocBlock& previous = blocks[i];
        if (previous.type != RichBlockType::ListItem) break;
        if (previous.listLevel < block.listLevel) break;
        if (previous.listLevel > block.listLevel) continue;
        if (previous.orderedList != block.orderedList) break;
        if (previous.listStartNumber > 0) {
            return number < std::numeric_limits<int>::max() - previous.listStartNumber
                       ? previous.listStartNumber + number : std::numeric_limits<int>::max();
        }
        number++;
    }
    return number;
}

// ===== NOTES =====

std::vector<UCRichDocument::NoteReference> UCRichDocument::NoteReferences() const {
    std::vector<NoteReference> out;
    auto scan = [&](const std::vector<RichTextRun>& runs, int block, int row, int cell) {
        for (size_t r = 0; r < runs.size(); r++) {
            if (runs[r].noteIndex >= 0 && runs[r].noteIndex < static_cast<int>(notes.size())) {
                out.push_back({block, row, cell, static_cast<int>(r), runs[r].noteIndex});
            }
        }
    };
    for (size_t b = 0; b < blocks.size(); b++) {
        const RichDocBlock& block = blocks[b];
        scan(block.runs, static_cast<int>(b), -1, -1);
        for (size_t r = 0; r < block.tableRows.size(); r++) {
            for (size_t c = 0; c < block.tableRows[r].cells.size(); c++) {
                scan(block.tableRows[r].cells[c].runs, static_cast<int>(b), static_cast<int>(r), static_cast<int>(c));
            }
        }
    }
    return out;
}

std::vector<std::string> UCRichDocument::NoteMarks() const {
    std::vector<std::string> marks(notes.size());
    int footnotes = 0, endnotes = 0;
    for (const NoteReference& reference : NoteReferences()) {
        std::string& mark = marks[static_cast<size_t>(reference.noteIndex)];
        if (!mark.empty()) continue;            // referred to again: same mark
        if (notes[static_cast<size_t>(reference.noteIndex)].kind == RichNote::Kind::Endnote) {
            mark = FormatListNumber(++endnotes, RichNumberFormat::LowerRoman);
        } else {
            mark = std::to_string(++footnotes);
        }
    }
    return marks;
}

bool UCRichDocument::UpdateNoteMarks() {
    const std::vector<std::string> marks = NoteMarks();
    bool changed = false;
    auto update = [&](std::vector<RichTextRun>& runs) {
        for (RichTextRun& run : runs) {
            if (run.noteIndex < 0 || run.noteIndex >= static_cast<int>(marks.size())) continue;
            const std::string& mark = marks[static_cast<size_t>(run.noteIndex)];
            if (!mark.empty() && run.text != mark) {
                run.text = mark;
                changed = true;
            }
            run.superscript = true;
        }
    };
    for (RichDocBlock& block : blocks) {
        update(block.runs);
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) update(cell.runs);
        }
    }
    return changed;
}

// ===== BOOKMARKS, CAPTIONS, CROSS-REFERENCES, CONTENTS =====

namespace {

// Every run list of the body (paragraphs and table cells) with its block.
template <typename Blocks, typename Visit>
void ForEachBodyRuns(Blocks& blocks, Visit visit) {
    for (size_t b = 0; b < blocks.size(); b++) {
        visit(blocks[b].runs, static_cast<int>(b));
        for (auto& row : blocks[b].tableRows) {
            for (auto& cell : row.cells) visit(cell.runs, static_cast<int>(b));
        }
    }
}

// A paragraph's text as a reference or a contents entry shows it: no object
// placeholders, no line breaks, trimmed.
std::string ShownText(const std::vector<RichTextRun>& runs) {
    std::string text;
    for (const RichTextRun& run : runs) {
        if (run.IsInlineImage() || run.IsNoteReference()) continue;
        if (run.lineBreakBefore && !text.empty()) text += ' ';
        text += run.text;
    }
    for (size_t at; (at = text.find('\t')) != std::string::npos;) text[at] = ' ';
    const size_t first = text.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

} // namespace

const RichSectionSetup& UCRichDocument::SectionFor(int index) const {
    for (int i = std::min(index, static_cast<int>(blocks.size()) - 1); i >= 0; i--) {
        if (blocks[static_cast<size_t>(i)].sectionStart) return blocks[static_cast<size_t>(i)].section;
    }
    return firstSection;
}

bool UCRichDocument::HasColumns() const {
    if (firstSection.columns > 1) return true;
    for (const RichDocBlock& block : blocks) {
        if (block.sectionStart && block.section.columns > 1) return true;
    }
    return false;
}

bool UCRichDocument::HasTrackedChanges() const {
    bool any = false;
    ForEachBodyRuns(blocks, [&](const std::vector<RichTextRun>& runs, int) {
        for (const RichTextRun& run : runs) any = any || run.change != RichTextRun::Change::Unchanged;
    });
    return any;
}

std::vector<int> UCRichDocument::ActiveComments() const {
    std::vector<int> out;
    std::vector<bool> seen(comments.size(), false);
    ForEachBodyRuns(blocks, [&](const std::vector<RichTextRun>& runs, int) {
        for (const RichTextRun& run : runs) {
            for (int id : run.commentIds) {
                if (id < 0 || id >= static_cast<int>(comments.size()) || seen[static_cast<size_t>(id)]) continue;
                seen[static_cast<size_t>(id)] = true;
                out.push_back(id);
            }
        }
    });
    return out;
}

std::vector<UCRichDocument::BookmarkInfo> UCRichDocument::Bookmarks() const {
    std::vector<BookmarkInfo> out;
    for (size_t b = 0; b < blocks.size(); b++) {
        for (const std::string& name : blocks[b].bookmarks) out.push_back({name, static_cast<int>(b)});
    }
    return out;
}

int UCRichDocument::FindBookmark(const std::string& name) const {
    if (name.empty()) return -1;
    for (size_t b = 0; b < blocks.size(); b++) {
        for (const std::string& mark : blocks[b].bookmarks) {
            if (mark == name) return static_cast<int>(b);
        }
    }
    return -1;
}

std::string UCRichDocument::UniqueBookmarkName(const std::string& base) const {
    if (!base.empty() && FindBookmark(base) < 0) return base;
    for (int n = 1;; n++) {
        const std::string name = base + std::to_string(n);
        if (FindBookmark(name) < 0) return name;
    }
}

bool UCRichDocument::UpdateFields() {
    bool changed = false;
    std::map<std::string, int> counters;
    std::map<int, std::string> captions;          // block -> "Figure 3"
    ForEachBodyRuns(blocks, [&](std::vector<RichTextRun>& runs, int block) {
        for (RichTextRun& run : runs) {
            if (run.field != RichTextRun::Field::Sequence) continue;
            const std::string number = std::to_string(++counters[run.fieldArgument]);
            if (run.text != number) {
                run.text = number;
                changed = true;
            }
            if (!captions.count(block)) captions[block] = run.fieldArgument + " " + number;
        }
    });
    ForEachBodyRuns(blocks, [&](std::vector<RichTextRun>& runs, int) {
        for (RichTextRun& run : runs) {
            if (run.field != RichTextRun::Field::Reference) continue;
            const int target = FindBookmark(run.fieldArgument);
            if (target < 0) continue;              // left as last shown
            auto caption = captions.find(target);
            std::string value = caption != captions.end() ? caption->second
                                                           : ShownText(blocks[static_cast<size_t>(target)].runs);
            if (value.empty()) value = run.fieldArgument;
            if (run.text != value) {
                run.text = value;
                changed = true;
            }
        }
    });
    return changed;
}

bool UCRichDocument::UpdatePageReferences(const std::vector<int>& blockPages) {
    bool changed = false;
    ForEachBodyRuns(blocks, [&](std::vector<RichTextRun>& runs, int) {
        for (RichTextRun& run : runs) {
            if (run.field != RichTextRun::Field::PageReference) continue;
            const int target = FindBookmark(run.fieldArgument);
            if (target < 0 || target >= static_cast<int>(blockPages.size())) continue;
            const std::string page = std::to_string(blockPages[static_cast<size_t>(target)]);
            if (run.text != page) {
                run.text = page;
                changed = true;
            }
        }
    });
    return changed;
}

std::vector<RichDocBlock> UCRichDocument::BuildTableOfContents(int maxLevel) {
    std::vector<RichDocBlock> entries;
    // The page numbers line up at the text column's right edge.
    const float columnPt = page.HasPage() ? page.widthPt - page.marginLeftPt - page.marginRightPt
                                          : 595.3f - 2.0f * 56.7f;
    for (RichDocBlock& block : blocks) {
        if (block.type != RichBlockType::Heading || block.tocLevel > 0) continue;
        if (block.headingLevel < 1 || block.headingLevel > maxLevel) continue;
        const std::string text = ShownText(block.runs);
        if (text.empty()) continue;
        if (block.bookmarks.empty()) block.bookmarks.push_back(UniqueBookmarkName("_Toc"));
        const std::string target = block.bookmarks.front();

        RichDocBlock entry;
        entry.tocLevel = block.headingLevel;
        const std::string style = "TOC" + std::to_string(block.headingLevel);
        if (FindStyle(style)) entry.styleId = style;
        entry.leftIndentPt = 12.0f * static_cast<float>(block.headingLevel - 1);
        entry.tabStops.push_back({std::max(columnPt, 72.0f), RichTabKind::Right});
        RichTextRun title;
        title.text = text;
        RichTextRun tab;
        tab.text = "\t";
        RichTextRun pageNumber;
        pageNumber.field = RichTextRun::Field::PageReference;
        pageNumber.fieldArgument = target;
        pageNumber.text = "1";
        entry.runs = {title, tab, pageNumber};
        entries.push_back(std::move(entry));
    }
    if (entries.empty()) {
        // Kept as a one-line placeholder, so the next update finds its place.
        RichDocBlock entry;
        entry.tocLevel = 1;
        RichTextRun note;
        note.text = "No headings found.";
        entry.runs = {note};
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool UCRichDocument::UpdateTableOfContents(int maxLevel) {
    size_t first = 0;
    while (first < blocks.size() && blocks[first].tocLevel <= 0) first++;
    if (first == blocks.size()) return false;
    size_t end = first;
    while (end < blocks.size() && blocks[end].tocLevel > 0) end++;
    std::vector<RichDocBlock> entries = BuildTableOfContents(maxLevel);
    blocks.erase(blocks.begin() + static_cast<std::ptrdiff_t>(first), blocks.begin() + static_cast<std::ptrdiff_t>(end));
    blocks.insert(blocks.begin() + static_cast<std::ptrdiff_t>(first), entries.begin(), entries.end());
    return true;
}

// ===== NAMED STYLES =====

void RichStyleCharacter::ApplyTo(RichTextRun& run) const {
    if (bold) run.bold = *bold;
    if (italic) run.italic = *italic;
    if (underline) run.underline = *underline;
    if (strikethrough) run.strikethrough = *strikethrough;
    if (code) run.code = *code;
    if (fontFamily) run.fontFamily = *fontFamily;
    if (fontSizePt) run.fontSizePt = *fontSizePt;
    if (color) run.color = *color;
    if (highlightColor) run.highlightColor = *highlightColor;
    if (letterSpacingPt) run.letterSpacingPt = *letterSpacingPt;
}

void RichStyleCharacter::Overlay(const RichStyleCharacter& over) {
    if (over.bold) bold = over.bold;
    if (over.italic) italic = over.italic;
    if (over.underline) underline = over.underline;
    if (over.strikethrough) strikethrough = over.strikethrough;
    if (over.code) code = over.code;
    if (over.fontFamily) fontFamily = over.fontFamily;
    if (over.fontSizePt) fontSizePt = over.fontSizePt;
    if (over.color) color = over.color;
    if (over.highlightColor) highlightColor = over.highlightColor;
    if (over.letterSpacingPt) letterSpacingPt = over.letterSpacingPt;
}

void RichStyleParagraph::ApplyTo(RichDocBlock& block) const {
    if (headingLevel && (block.type == RichBlockType::Paragraph || block.type == RichBlockType::Heading)) {
        if (*headingLevel >= 1 && *headingLevel <= 6) {
            block.type = RichBlockType::Heading;
            block.headingLevel = *headingLevel;
        } else {
            block.type = RichBlockType::Paragraph;
            block.headingLevel = 0;
        }
    }
    if (align) block.align = *align;
    if (leftIndentPt) block.leftIndentPt = *leftIndentPt;
    if (rightIndentPt) block.rightIndentPt = *rightIndentPt;
    if (firstLineIndentPt) block.firstLineIndentPt = *firstLineIndentPt;
    if (spaceBeforePt) block.spaceBeforePt = *spaceBeforePt;
    if (spaceAfterPt) block.spaceAfterPt = *spaceAfterPt;
    if (lineSpacing) block.lineSpacing = *lineSpacing;
}

void RichStyleParagraph::Overlay(const RichStyleParagraph& over) {
    if (over.headingLevel) headingLevel = over.headingLevel;
    if (over.align) align = over.align;
    if (over.leftIndentPt) leftIndentPt = over.leftIndentPt;
    if (over.rightIndentPt) rightIndentPt = over.rightIndentPt;
    if (over.firstLineIndentPt) firstLineIndentPt = over.firstLineIndentPt;
    if (over.spaceBeforePt) spaceBeforePt = over.spaceBeforePt;
    if (over.spaceAfterPt) spaceAfterPt = over.spaceAfterPt;
    if (over.lineSpacing) lineSpacing = over.lineSpacing;
}

const RichStyle* UCRichDocument::FindStyle(const std::string& id) const {
    for (const RichStyle& style : styles) {
        if (style.id == id) return &style;
    }
    return nullptr;
}

RichStyle UCRichDocument::ResolveStyle(const std::string& id) const {
    // The chain from the root down, then folded root first so the style's own
    // properties win. Bounded: a cycle in a file's basedOn cannot hang it.
    std::vector<const RichStyle*> chain;
    for (const RichStyle* style = FindStyle(id); style && chain.size() < 16;
         style = style->basedOn.empty() || style->basedOn == style->id ? nullptr : FindStyle(style->basedOn)) {
        chain.push_back(style);
    }
    RichStyle resolved;
    if (chain.empty()) {
        resolved.id = id;
        return resolved;
    }
    resolved = *chain.front();
    resolved.character = RichStyleCharacter{};
    resolved.paragraph = RichStyleParagraph{};
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        resolved.character.Overlay((*it)->character);
        resolved.paragraph.Overlay((*it)->paragraph);
    }
    return resolved;
}

RichStyleParagraph UCRichDocument::ParagraphStyleOf(const RichDocBlock& block) const {
    if (styles.empty()) return RichStyleParagraph{};
    // The id the style system reads (UCRichDocumentEditor's EffectiveStyleId):
    // none is Normal, a heading naming none its level's heading style.
    std::string id = block.styleId;
    if (id.empty())
        id = block.type == RichBlockType::Heading ? "Heading" + std::to_string(std::clamp(block.headingLevel, 1, 6))
                                                  : std::string("Normal");
    if (!FindStyle(id)) id = "Normal";
    return ResolveStyle(id).paragraph;
}

bool UCRichDocument::StyleDerivesFrom(const std::string& id, const std::string& ancestorId) const {
    std::string current = id;
    for (int depth = 0; depth < 16 && !current.empty(); ++depth) {
        if (current == ancestorId) return true;
        const RichStyle* style = FindStyle(current);
        if (!style || style->basedOn == current) return false;
        current = style->basedOn;
    }
    return false;
}

std::vector<RichStyle> UCRichDocument::DefaultStyles() {
    std::vector<RichStyle> out;
    auto paragraph = [&](const std::string& id, const std::string& name, const std::string& basedOn) -> RichStyle& {
        RichStyle style;
        style.id = id;
        style.name = name;
        style.basedOn = basedOn;
        out.push_back(style);
        return out.back();
    };
    paragraph("Normal", "Normal", "");
    {
        RichStyle& title = paragraph("Title", "Title", "Normal");
        title.character.fontSizePt = 26.0f;
        title.character.bold = true;
        title.paragraph.spaceAfterPt = 6.0f;
        title.nextStyle = "Normal";
    }
    {
        RichStyle& subtitle = paragraph("Subtitle", "Subtitle", "Normal");
        subtitle.character.fontSizePt = 15.0f;
        subtitle.character.color = "#595959";
        subtitle.nextStyle = "Normal";
    }
    static const float headingSizes[6] = {20.0f, 16.0f, 14.0f, 12.0f, 11.0f, 11.0f};
    for (int level = 1; level <= 6; level++) {
        RichStyle& heading = paragraph("Heading" + std::to_string(level), "Heading " + std::to_string(level), "Normal");
        heading.paragraph.headingLevel = level;
        heading.paragraph.spaceBeforePt = level <= 2 ? 12.0f : 8.0f;
        heading.paragraph.spaceAfterPt = 4.0f;
        heading.character.bold = true;
        heading.character.fontSizePt = headingSizes[level - 1];
        heading.nextStyle = "Normal";
    }
    {
        RichStyle& quote = paragraph("Quote", "Quote", "Normal");
        quote.character.italic = true;
        quote.paragraph.leftIndentPt = 36.0f;
        quote.paragraph.rightIndentPt = 36.0f;
    }
    {
        RichStyle& code = paragraph("CodeBlock", "Code", "Normal");
        code.character.code = true;
        code.character.fontFamily = "Courier New";
    }
    {
        RichStyle& caption = paragraph("Caption", "Caption", "Normal");
        caption.character.italic = true;
        caption.character.fontSizePt = 9.0f;
        caption.paragraph.spaceAfterPt = 10.0f;
    }
    auto character = [&](const std::string& id, const std::string& name) -> RichStyle& {
        RichStyle style;
        style.id = id;
        style.name = name;
        style.kind = RichStyle::Kind::Character;
        out.push_back(style);
        return out.back();
    };
    character("Strong", "Strong").character.bold = true;
    character("Emphasis", "Emphasis").character.italic = true;
    {
        RichStyle& code = character("SourceText", "Source Text");
        code.character.code = true;
    }
    return out;
}

const char* RichBorderStyleWordName(RichBorderStyle style) {
    switch (style) {
        case RichBorderStyle::Dotted: return "dotted";
        case RichBorderStyle::Dashed: return "dashed";
        case RichBorderStyle::Double: return "double";
        default:                      return "single";
    }
}

const char* RichBorderStyleOdfName(RichBorderStyle style) {
    switch (style) {
        case RichBorderStyle::Dotted: return "dotted";
        case RichBorderStyle::Dashed: return "dashed";
        case RichBorderStyle::Double: return "double";
        default:                      return "solid";
    }
}

RichBorderStyle RichBorderStyleFromName(const std::string& name) {
    const std::string lower = ToLowerCopy(name);
    if (lower.find("double") != std::string::npos || lower.find("triple") != std::string::npos
        || lower.find("thinthick") != std::string::npos || lower.find("thickthin") != std::string::npos) {
        return RichBorderStyle::Double;
    }
    // "dotDash" and "dotDotDash" read as dashes: the dash is what the eye sees.
    if (lower.find("dash") != std::string::npos) return RichBorderStyle::Dashed;
    if (lower.find("dot") != std::string::npos) return RichBorderStyle::Dotted;
    return RichBorderStyle::Solid;
}

std::string FormatListNumber(int number, RichNumberFormat format) {
    switch (format) {
        case RichNumberFormat::NoNumber:
            return "";
        case RichNumberFormat::DecimalZero:
            return (number >= 0 && number < 10 ? "0" : "") + std::to_string(number);
        case RichNumberFormat::LowerLetter:
        case RichNumberFormat::UpperLetter: {
            // Word and Writer repeat the letter past z: y, z, aa, bb, ...
            if (number < 1) return std::to_string(number);
            const char base = format == RichNumberFormat::LowerLetter ? 'a' : 'A';
            return std::string(static_cast<size_t>((number - 1) / 26 + 1),
                               static_cast<char>(base + (number - 1) % 26));
        }
        case RichNumberFormat::LowerRoman:
        case RichNumberFormat::UpperRoman: {
            if (number < 1 || number > 3999) return std::to_string(number);
            static const std::pair<int, const char*> numerals[] = {
                {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
                {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
            std::string out;
            for (const auto& [value, text] : numerals) {
                while (number >= value) { out += text; number -= value; }
            }
            if (format == RichNumberFormat::LowerRoman) {
                for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return out;
        }
        case RichNumberFormat::Decimal:
        default:
            return std::to_string(number);
    }
}

std::string RichDocListLabel(const std::vector<RichDocBlock>& blocks, size_t index) {
    if (index >= blocks.size()) return "";
    const RichDocBlock& block = blocks[index];
    if (block.type != RichBlockType::ListItem || !block.orderedList) return "";
    const std::string templ = block.numberTemplate.empty()
            ? "%" + std::to_string(std::clamp(block.listLevel, 0, 8) + 1) + "."
            : block.numberTemplate;
    // The number of level `level` as seen from this item.
    auto levelNumber = [&](int level) -> std::string {
        if (level == block.listLevel) {
            return FormatListNumber(RichDocOrderedItemNumber(blocks, index), block.numberFormat);
        }
        for (size_t i = index; i-- > 0;) {
            const RichDocBlock& previous = blocks[i];
            if (previous.type != RichBlockType::ListItem) break;
            if (previous.listLevel == level) {
                return previous.orderedList
                        ? FormatListNumber(RichDocOrderedItemNumber(blocks, i), previous.numberFormat) : "";
            }
            if (previous.listLevel < level) break;
        }
        return "1";
    };
    std::string label;
    for (size_t i = 0; i < templ.size(); ++i) {
        if (templ[i] == '%' && i + 1 < templ.size() && templ[i + 1] >= '1' && templ[i + 1] <= '9') {
            label += levelNumber(templ[i + 1] - '1');
            ++i;
        } else {
            label.push_back(templ[i]);
        }
    }
    return label;
}

std::vector<RichListNumbering::Counter>& RichListNumbering::LevelsOf(const std::string& listKey) {
    return lists_.try_emplace(listKey, std::vector<Counter>(10)).first->second;
}

int RichListNumbering::Next(const std::string& listKey, int level, int startAt) {
    std::vector<Counter>& levels = LevelsOf(listKey);
    const size_t l = static_cast<size_t>(std::clamp(level, 0, static_cast<int>(levels.size()) - 1));
    Counter& counter = levels[l];
    if (counter.restartAt > 0) {
        counter.value = counter.restartAt;
        counter.restartAt = 0;
    } else if (!counter.started) {
        counter.value = startAt;
    } else if (counter.value < std::numeric_limits<int>::max()) {
        counter.value++;
    }
    counter.started = true;
    // A deeper level begins again under this item.
    for (size_t deeper = l + 1; deeper < levels.size(); deeper++) {
        levels[deeper].started = false;
        levels[deeper].restartAt = 0;
    }
    return counter.value;
}

void RichListNumbering::Restart(const std::string& listKey, int level, int number) {
    std::vector<Counter>& levels = LevelsOf(listKey);
    const size_t l = static_cast<size_t>(std::clamp(level, 0, static_cast<int>(levels.size()) - 1));
    levels[l].restartAt = number;
}

void RichListNumbering::Apply(std::vector<RichDocBlock>& blocks, size_t index, int number) {
    if (index >= blocks.size() || number <= 0) return;
    RichDocBlock& block = blocks[index];
    if (block.type != RichBlockType::ListItem || !block.orderedList) return;
    block.listStartNumber = 0;
    // An item's number is counted back to the last one that states it: in a
    // very long list one in a thousand does, or reading and showing the list
    // would take the square of its length.
    constexpr size_t kStateEvery = 1000;
    bool counted = index < kStateEvery;
    for (size_t i = index; !counted && i-- > index - kStateEvery;) {
        const RichDocBlock& previous = blocks[i];
        counted = previous.type != RichBlockType::ListItem || previous.listLevel < block.listLevel
               || (previous.listLevel == block.listLevel
                   && (!previous.orderedList || previous.listStartNumber > 0));
    }
    if (!counted || RichDocOrderedItemNumber(blocks, index) != number) block.listStartNumber = number;
}

} // namespace UltraCanvas
