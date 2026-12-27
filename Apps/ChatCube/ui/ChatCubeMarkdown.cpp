// Apps/ChatCube/ui/ChatCubeMarkdown.cpp
// A message written in Markdown, read into its words and their styles
// (ChatCubeMarkdown.h).
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "ChatCubeMarkdown.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t'; }

// A letter or a digit, or a byte of a character past ASCII: "_" between two
// of them is part of a word (snake_case), not a mark.
bool IsWordChar(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) || u >= 0x80;
}

bool IsAsciiPunct(char c) { return std::ispunct(static_cast<unsigned char>(c)) != 0; }

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && IsSpace(s[a])) ++a;
    while (b > a && IsSpace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

// The columns a line's leading spaces take, a tab as four.
size_t Indent(const std::string& line) {
    size_t n = 0;
    for (char c : line) {
        if (c == ' ') ++n;
        else if (c == '\t') n += 4;
        else break;
    }
    return n;
}

// The characters in a UTF-8 string: what a table's columns are lined up by.
size_t CodePoints(const std::string& s) {
    size_t n = 0;
    for (char c : s) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++n;
    }
    return n;
}

bool StartsWithNoCase(const std::string& s, const char* prefix) {
    size_t i = 0;
    for (; prefix[i]; ++i) {
        if (i >= s.size() || std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
    }
    return true;
}

// What a link's address opens: http and https as they are, "www." with
// https before it; anything else (javascript:, file:, a bare word) nothing.
bool LinkTarget(const std::string& url, std::string& open) {
    if (url.find_first_of(" \t\r\n") != std::string::npos) return false;
    if (StartsWithNoCase(url, "http://") || StartsWithNoCase(url, "https://")) {
        if (url.size() <= (StartsWithNoCase(url, "https://") ? 8u : 7u)) return false;
        open = url;
        return true;
    }
    if (StartsWithNoCase(url, "www.") && url.find('.', 4) != std::string::npos) {
        open = "https://" + url;
        return true;
    }
    return false;
}

const char* const kRule = "\xE2\x94\x80";        // ─
const char* const kColumn = " \xE2\x94\x82 ";    // " │ "
const char* const kCross = "\xE2\x94\xBC";       // ┼
const char* const kQuoteIndent = "\xE2\x80\x83"; // an em space

class Reader {
public:
    explicit Reader(MarkdownText& md) : md_(md) {}

    void Read(const std::string& markdown) {
        std::vector<std::string> lines;
        size_t start = 0;
        while (start <= markdown.size()) {
            size_t end = markdown.find('\n', start);
            if (end == std::string::npos) end = markdown.size();
            std::string line = markdown.substr(start, end - start);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(std::move(line));
            start = end + 1;
        }
        size_t i = 0;
        while (i < lines.size()) i = Block(lines, i);
        // No blank lines left at the end.
        while (!md_.text.empty() && md_.text.back() == '\n') md_.text.pop_back();
        for (MarkdownSpan& span : md_.spans) span.end = std::min(span.end, md_.text.size());
        md_.spans.erase(std::remove_if(md_.spans.begin(), md_.spans.end(),
                                       [](const MarkdownSpan& s) { return s.begin >= s.end; }),
                        md_.spans.end());
        // The bare addresses, where no link or code already is.
        for (const TextLink& found : FindLinks(md_.text)) {
            const bool taken = std::any_of(covered_.begin(), covered_.end(), [&](const std::pair<size_t, size_t>& c) {
                return found.begin < c.second && c.first < found.end;
            });
            if (!taken) md_.links.push_back(found);
        }
        std::sort(md_.links.begin(), md_.links.end(),
                  [](const TextLink& a, const TextLink& b) { return a.begin < b.begin; });
        if (listItems_ >= 2) md_.markdown = true;
    }

private:
    MarkdownText& md_;
    bool anyLine_ = false;
    bool lastBlank_ = false;
    int listItems_ = 0;
    std::vector<std::pair<size_t, size_t>> covered_;   // links and code: no bare address found in them

    void Span(size_t begin, MarkdownStyle style) { md_.spans.push_back({begin, md_.text.size(), style}); }

    // A new line of the words; blank lines between blocks, one at most.
    void NewLine(bool blank = false) {
        if (blank && (lastBlank_ || !anyLine_)) return;
        if (anyLine_) md_.text += '\n';
        anyLine_ = true;
        lastBlank_ = blank;
    }

    static bool IsFence(const std::string& line, char& mark, size_t& length) {
        if (Indent(line) > 3) return false;
        const std::string t = Trim(line);
        if (t.size() < 3 || (t[0] != '`' && t[0] != '~')) return false;
        size_t n = 0;
        while (n < t.size() && t[n] == t[0]) ++n;
        if (n < 3) return false;
        if (t[0] == '`' && t.find('`', n) != std::string::npos) return false;
        mark = t[0];
        length = n;
        return true;
    }

    static bool IsRule(const std::string& line) {
        if (Indent(line) > 3) return false;
        const std::string t = Trim(line);
        if (t.empty() || (t[0] != '-' && t[0] != '*' && t[0] != '_')) return false;
        size_t marks = 0;
        for (char c : t) {
            if (c == t[0]) ++marks;
            else if (!IsSpace(c)) return false;
        }
        return marks >= 3;
    }

    // A table's second line: | --- | :-: | ---: |
    static bool IsTableRule(const std::string& line) {
        const std::string t = Trim(line);
        if (t.find('-') == std::string::npos || t.find('|') == std::string::npos) return false;
        return t.find_first_not_of("|:- \t") == std::string::npos;
    }

    static std::vector<std::string> Cells(const std::string& line) {
        std::string t = Trim(line);
        if (!t.empty() && t.front() == '|') t.erase(0, 1);
        if (!t.empty() && t.back() == '|' && (t.size() < 2 || t[t.size() - 2] != '\\')) t.pop_back();
        std::vector<std::string> cells;
        std::string cell;
        for (size_t i = 0; i < t.size(); ++i) {
            if (t[i] == '\\' && i + 1 < t.size() && t[i + 1] == '|') {
                cell += '|';
                ++i;
            } else if (t[i] == '|') {
                cells.push_back(Trim(cell));
                cell.clear();
            } else {
                cell += t[i];
            }
        }
        cells.push_back(Trim(cell));
        return cells;
    }

    // A list item: "- x", "* x", "+ x", "1. x", "1) x"; its marker and words.
    static bool ListItem(const std::string& line, std::string& marker, std::string& words, size_t& level) {
        const size_t indent = Indent(line);
        size_t i = line.find_first_not_of(" \t");
        if (i == std::string::npos) return false;
        size_t m = i;
        if (line[i] == '-' || line[i] == '*' || line[i] == '+') {
            m = i + 1;
        } else {
            while (m < line.size() && m - i < 9 && std::isdigit(static_cast<unsigned char>(line[m]))) ++m;
            if (m == i || m >= line.size() || (line[m] != '.' && line[m] != ')')) return false;
            ++m;
        }
        if (m < line.size() && !IsSpace(line[m])) return false;
        marker = line.substr(i, m - i);
        words = m < line.size() ? Trim(line.substr(m)) : std::string();
        level = std::min<size_t>(indent / 2, 4);
        return true;
    }

    size_t Block(const std::vector<std::string>& lines, size_t i) {
        const std::string& line = lines[i];
        if (Trim(line).empty()) {
            NewLine(true);
            return i + 1;
        }
        char mark = 0;
        size_t fence = 0;
        if (IsFence(line, mark, fence)) return CodeBlock(lines, i, mark, fence);
        const size_t indent = Indent(line);
        const std::string t = Trim(line);
        if (indent <= 3 && t[0] == '#') {
            size_t level = 0;
            while (level < t.size() && t[level] == '#') ++level;
            if (level <= 6 && (level == t.size() || IsSpace(t[level]))) {
                std::string words = Trim(t.substr(level));
                // A closing run of #s, after a space, is no part of it.
                size_t end = words.size();
                while (end > 0 && words[end - 1] == '#') --end;
                if (end == 0 || (end < words.size() && IsSpace(words[end - 1]))) words = Trim(words.substr(0, end));
                NewLine();
                const size_t begin = md_.text.size();
                Inline(words, 0, words.size());
                Span(begin, level == 1 ? MarkdownStyle::Heading1
                            : level == 2 ? MarkdownStyle::Heading2
                                         : MarkdownStyle::Heading3);
                md_.markdown = true;
                return i + 1;
            }
        }
        if (IsRule(line)) {
            NewLine();
            const size_t begin = md_.text.size();
            for (int n = 0; n < 16; ++n) md_.text += kRule;
            Span(begin, MarkdownStyle::Rule);
            return i + 1;
        }
        if (line.find('|') != std::string::npos && i + 1 < lines.size() && IsTableRule(lines[i + 1]))
            return Table(lines, i);
        if (indent <= 3 && t[0] == '>') return Quote(lines, i);
        std::string marker, words;
        size_t level = 0;
        if (ListItem(line, marker, words, level)) {
            ++listItems_;
            NewLine();
            md_.text += std::string(level * 3, ' ');
            if (marker == "-" || marker == "*" || marker == "+") {
                if (words.size() >= 3 && words[0] == '[' && words[2] == ']' &&
                    (words.size() == 3 || IsSpace(words[3])) && (words[1] == ' ' || words[1] == 'x' || words[1] == 'X')) {
                    md_.text += words[1] == ' ' ? "\xE2\x98\x90" : "\xE2\x98\x91";   // ☐ ☑
                    words = Trim(words.substr(3));
                    md_.markdown = true;
                } else {
                    const size_t begin = md_.text.size();
                    // • at every depth, the depth shown by the indent: not every
                    // font has ◦ and ▪.
                    md_.text += "\xE2\x80\xA2";
                    Span(begin, MarkdownStyle::Muted);
                }
            } else {
                md_.text += marker;
            }
            md_.text += ' ';
            Inline(words, 0, words.size());
            return i + 1;
        }
        NewLine();
        // A line ending in two spaces or a \ breaks there: here every line does.
        std::string plain = t;
        if (!plain.empty() && plain.back() == '\\') plain.pop_back();
        Inline(plain, 0, plain.size());
        return i + 1;
    }

    size_t CodeBlock(const std::vector<std::string>& lines, size_t i, char mark, size_t fence) {
        const size_t indent = Indent(lines[i]);
        size_t j = i + 1;
        bool first = true;
        size_t begin = 0;
        for (; j < lines.size(); ++j) {
            const std::string t = Trim(lines[j]);
            size_t n = 0;
            while (n < t.size() && t[n] == mark) ++n;
            if (n >= fence && n == t.size() && Indent(lines[j]) <= 3) break;
            NewLine();
            if (first) begin = md_.text.size();
            first = false;
            // The block's own indent off each line, no more.
            size_t drop = 0;
            while (drop < indent && drop < lines[j].size() && lines[j][drop] == ' ') ++drop;
            md_.text += lines[j].substr(drop);
        }
        if (!first) {
            Span(begin, MarkdownStyle::CodeBlock);
            covered_.emplace_back(begin, md_.text.size());
        }
        md_.markdown = true;
        lastBlank_ = false;
        return j < lines.size() ? j + 1 : j;
    }

    size_t Quote(const std::vector<std::string>& lines, size_t i) {
        size_t begin = std::string::npos;
        for (; i < lines.size(); ++i) {
            const std::string t = Trim(lines[i]);
            if (Indent(lines[i]) > 3 || t.empty() || t[0] != '>') break;
            std::string words = t.substr(1);
            if (!words.empty() && IsSpace(words[0])) words.erase(0, 1);
            NewLine();
            if (begin == std::string::npos) begin = md_.text.size();
            // Room for the bar the bubble draws at its left: an em space.
            md_.text += kQuoteIndent;
            Inline(words, 0, words.size());
        }
        if (begin != std::string::npos) Span(begin, MarkdownStyle::Quote);
        md_.markdown = true;
        return i;
    }

    size_t Table(const std::vector<std::string>& lines, size_t i) {
        // Each cell read on its own, then the columns lined up.
        struct Cell {
            MarkdownText words;
        };
        std::vector<std::vector<Cell>> rows;
        const size_t first = i;
        for (size_t j = first; j < lines.size(); ++j) {
            if (j == first + 1) {
                i = j;
                continue;   // the rule under the heading
            }
            if (Trim(lines[j]).empty() || lines[j].find('|') == std::string::npos) break;
            std::vector<Cell> row;
            for (const std::string& text : Cells(lines[j])) {
                Cell cell;
                Reader reader(cell.words);
                reader.Inline(text, 0, text.size());
                row.push_back(std::move(cell));
            }
            rows.push_back(std::move(row));
            i = j;
        }
        size_t columns = 0;
        for (const auto& row : rows) columns = std::max(columns, row.size());
        std::vector<size_t> widths(columns, 0);
        for (const auto& row : rows)
            for (size_t c = 0; c < row.size(); ++c) widths[c] = std::max(widths[c], CodePoints(row[c].words.text));

        NewLine();
        const size_t tableBegin = md_.text.size();
        for (size_t r = 0; r < rows.size(); ++r) {
            if (r > 0) md_.text += '\n';
            const size_t rowBegin = md_.text.size();
            for (size_t c = 0; c < columns; ++c) {
                if (c > 0) {
                    const size_t bar = md_.text.size();
                    md_.text += kColumn;
                    Span(bar, MarkdownStyle::Muted);
                }
                const size_t at = md_.text.size();
                size_t used = 0;
                if (c < rows[r].size()) {
                    const MarkdownText& w = rows[r][c].words;
                    md_.text += w.text;
                    used = CodePoints(w.text);
                    for (MarkdownSpan s : w.spans) md_.spans.push_back({at + s.begin, at + s.end, s.style});
                    for (TextLink l : w.links) {
                        l.begin += at;
                        l.end += at;
                        covered_.emplace_back(l.begin, l.end);
                        md_.links.push_back(l);
                    }
                }
                // The last column needs no padding after it.
                if (c + 1 < columns) md_.text += std::string(widths[c] - used, ' ');
            }
            if (r == 0) {
                Span(rowBegin, MarkdownStyle::Bold);
                md_.text += '\n';
                const size_t rule = md_.text.size();
                for (size_t c = 0; c < columns; ++c) {
                    if (c > 0) {
                        md_.text += kRule;
                        md_.text += kCross;
                        md_.text += kRule;
                    }
                    for (size_t n = 0; n < std::max<size_t>(widths[c], 1); ++n) md_.text += kRule;
                }
                Span(rule, MarkdownStyle::Muted);
            }
        }
        Span(tableBegin, MarkdownStyle::Table);
        md_.markdown = true;
        lastBlank_ = false;
        return i + 1;
    }

    // Where a run of `n` marks `c` closes the one opened before `from`, or npos.
    static size_t Closer(const std::string& s, size_t from, size_t to, char c, size_t n) {
        for (size_t j = from; j + n <= to; ++j) {
            if (s[j] == '\\') {
                ++j;
                continue;
            }
            if (s[j] == '`') {
                // Over a code span: its marks are its own.
                size_t run = 0;
                while (j + run < to && s[j + run] == '`') ++run;
                const size_t close = s.find(std::string(run, '`'), j + run);
                if (close != std::string::npos && close + run <= to) j = close + run - 1;
                else j += run - 1;
                continue;
            }
            if (s[j] != c) continue;
            size_t run = 0;
            while (j + run < to && s[j + run] == c) ++run;
            // As many as opened - or three, closing an inner one with it
            // ("**a *b***").
            if ((run == n || (run == 3 && n < 3)) && j > from && !IsSpace(s[j - 1]) &&
                (c != '_' || j + run >= to || !IsWordChar(s[j + run]))) {
                return j + run - n;
            }
            j += run - 1;
        }
        return std::string::npos;
    }

public:
    void Inline(const std::string& s, size_t from, size_t to) {
        // Where a search for a mark's close found none, by the mark (*, _,
        // ~) and how many: one opened later finds none either (it looks at
        // fewer places), so it does not look - a line of a thousand lone _s
        // is read once, not a thousand times.
        size_t noClose[3][4];
        for (auto& row : noClose)
            for (size_t& at : row) at = std::string::npos;
        const auto closeOf = [&](char mark, size_t start, size_t run) {
            size_t& failed = noClose[mark == '*' ? 0 : mark == '_' ? 1 : 2][run];
            if (failed != std::string::npos && start >= failed) return std::string::npos;
            const size_t close = Closer(s, start, to, mark, run);
            if (close == std::string::npos) failed = std::min(failed, start);
            return close;
        };
        size_t i = from;
        while (i < to) {
            const char c = s[i];
            if (c == '\\' && i + 1 < to && IsAsciiPunct(s[i + 1])) {
                md_.text += s[i + 1];
                i += 2;
                continue;
            }
            if (c == '`') {
                size_t run = 0;
                while (i + run < to && s[i + run] == '`') ++run;
                size_t close = s.find(std::string(run, '`'), i + run);
                // Exactly as many: a longer run is no close.
                while (close != std::string::npos && close + run < to && s[close + run] == '`')
                    close = s.find(std::string(run, '`'), close + run + 1);
                if (close != std::string::npos && close + run <= to) {
                    std::string code = s.substr(i + run, close - i - run);
                    if (code.size() >= 2 && code.front() == ' ' && code.back() == ' ' &&
                        code.find_first_not_of(' ') != std::string::npos)
                        code = code.substr(1, code.size() - 2);
                    const size_t begin = md_.text.size();
                    md_.text += code;
                    Span(begin, MarkdownStyle::Code);
                    covered_.emplace_back(begin, md_.text.size());
                    md_.markdown = true;
                    i = close + run;
                } else {
                    md_.text.append(run, '`');
                    i += run;
                }
                continue;
            }
            if ((c == '[' || (c == '!' && i + 1 < to && s[i + 1] == '[')) && Link(s, i, to)) continue;
            if (c == '<') {
                const size_t close = s.find('>', i + 1);
                if (close != std::string::npos && close < to) {
                    const std::string url = s.substr(i + 1, close - i - 1);
                    std::string open;
                    if ((StartsWithNoCase(url, "http://") || StartsWithNoCase(url, "https://")) && LinkTarget(url, open)) {
                        const size_t begin = md_.text.size();
                        md_.text += url;
                        md_.links.push_back({begin, md_.text.size(), open});
                        covered_.emplace_back(begin, md_.text.size());
                        i = close + 1;
                        continue;
                    }
                }
            }
            if (c == '~' && i + 2 < to && s[i + 1] == '~' && !IsSpace(s[i + 2])) {
                const size_t close = closeOf('~', i + 2, 2);
                if (close != std::string::npos) {
                    const size_t begin = md_.text.size();
                    Inline(s, i + 2, close);
                    Span(begin, MarkdownStyle::Strike);
                    md_.markdown = true;
                    i = close + 2;
                    continue;
                }
            }
            if (c == '*' || c == '_') {
                size_t run = 0;
                while (i + run < to && s[i + run] == c) ++run;
                const bool opens = run <= 3 && i + run < to && !IsSpace(s[i + run]) &&
                                   (c != '_' || i == from || !IsWordChar(s[i - 1]));
                const size_t close = opens ? closeOf(c, i + run, run) : std::string::npos;
                if (close != std::string::npos) {
                    const size_t begin = md_.text.size();
                    Inline(s, i + run, close);
                    if (run >= 2) Span(begin, MarkdownStyle::Bold);
                    if (run != 2) Span(begin, MarkdownStyle::Italic);
                    if (run >= 2) md_.markdown = true;
                    i = close + run;
                } else {
                    md_.text.append(run, c);
                    i += run;
                }
                continue;
            }
            md_.text += c;
            ++i;
        }
    }

private:
    // [label](url) or ![alt](url) at `i`: the label, a link when the
    // address is one ChatCube opens. False when it is no link after all.
    bool Link(const std::string& s, size_t& i, size_t to) {
        const bool image = s[i] == '!';
        const size_t open = image ? i + 1 : i;
        int depth = 0;
        size_t close = std::string::npos;
        for (size_t j = open; j < to; ++j) {
            if (s[j] == '\\') {
                ++j;
                continue;
            }
            if (s[j] == '[') ++depth;
            else if (s[j] == ']' && --depth == 0) {
                close = j;
                break;
            }
        }
        if (close == std::string::npos || close + 1 >= to || s[close + 1] != '(') return false;
        size_t end = std::string::npos;
        depth = 0;
        for (size_t j = close + 1; j < to; ++j) {
            if (s[j] == '(') ++depth;
            else if (s[j] == ')' && --depth == 0) {
                end = j;
                break;
            }
        }
        if (end == std::string::npos) return false;
        std::string url = Trim(s.substr(close + 2, end - close - 2));
        // A title after the address ("url \"title\"") is not shown.
        const size_t space = url.find_first_of(" \t");
        if (space != std::string::npos) url = url.substr(0, space);
        if (url.size() >= 2 && url.front() == '<' && url.back() == '>') url = url.substr(1, url.size() - 2);
        const size_t begin = md_.text.size();
        if (image) md_.text += "\xF0\x9F\x96\xBC ";   // 🖼
        Inline(s, open + 1, close);
        if (md_.text.size() == begin + (image ? 5u : 0u)) md_.text += url;   // [](url): the address itself
        std::string target;
        if (LinkTarget(url, target)) {
            md_.links.push_back({begin, md_.text.size(), target});
            covered_.emplace_back(begin, md_.text.size());
        }
        md_.markdown = true;
        i = end + 1;
        return true;
    }
};

} // namespace

MarkdownText ParseMarkdown(const std::string& markdown) {
    MarkdownText md;
    Reader reader(md);
    reader.Read(markdown);
    return md;
}

bool LooksLikeMarkdown(const std::string& text) {
    if (text.find_first_of("*_`#[>|~-+<") == std::string::npos) return false;
    return ParseMarkdown(text).markdown;
}
