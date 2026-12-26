// UltraCanvasMarkdownLineFormat.cpp
// List, quote and heading markers in front of Markdown lines: read, switched on and off
// Version: 1.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#include "UltraCanvasMarkdownLineFormat.h"

#include <map>

namespace UltraCanvas {

    namespace {

        struct Marker {
            MarkdownMarker kind = MarkdownMarker::NoMarker;
            size_t end = 0;            // behind the marker and the spaces after it
            bool wellFormed = false;
            char symbol = 0;
            int number = 0;
            int level = 0;
            bool checked = false;
        };

        bool IsBlankChar(char c) { return c == ' ' || c == '\t'; }

        size_t SkipBlanks(const std::string& s, size_t pos) {
            while (pos < s.size() && IsBlankChar(s[pos])) ++pos;
            return pos;
        }

        // "[ ]", "[x]", "[X]" - and what is meant by "[]", "[ x]" and "[x ]".
        // Returns the offset behind the ']', 0 when there is no checkbox.
        size_t CheckboxEnd(const std::string& s, size_t pos, bool& checked, bool& exact) {
            if (pos >= s.size() || s[pos] != '[') return 0;
            const size_t close = s.find(']', pos);
            if (close == std::string::npos || close - pos > 4) return 0;
            int ticks = 0;
            for (size_t i = pos + 1; i < close; ++i) {
                if (s[i] == 'x' || s[i] == 'X') ++ticks;
                else if (s[i] != ' ') return 0;
            }
            if (ticks > 1) return 0;
            // "[x](address)" is a link, "[x]: ..." a definition.
            if (close + 1 < s.size() && s[close + 1] != ' ') return 0;
            checked = ticks == 1;
            exact = close - pos == 2 && close + 1 < s.size();
            return close + 1;
        }

        Marker ReadMarker(const std::string& s, size_t pos) {
            Marker m;
            const size_t size = s.size();
            if (pos >= size) return m;
            const char c = s[pos];

            if (c == '#') {
                size_t end = pos;
                while (end < size && s[end] == '#') ++end;
                if (end - pos > 6 || (end < size && s[end] != ' ')) return m;
                m.kind = MarkdownMarker::Heading;
                m.level = static_cast<int>(end - pos);
                m.wellFormed = end < size;
                m.end = SkipBlanks(s, end);
                return m;
            }

            if (c == '-' || c == '*' || c == '+') {
                if (pos + 1 < size && s[pos + 1] != ' ') return m;
                m.kind = MarkdownMarker::Bullet;
                m.symbol = c;
                m.wellFormed = pos + 1 < size;
                m.end = SkipBlanks(s, pos + 1);
                bool exact = false;
                if (const size_t box = CheckboxEnd(s, m.end, m.checked, exact)) {
                    m.kind = MarkdownMarker::Checkbox;
                    m.wellFormed = exact && m.end == pos + 2;
                    m.end = SkipBlanks(s, box);
                }
                return m;
            }

            if (c == '[') {   // the "- " in front forgotten
                bool exact = false;
                if (const size_t box = CheckboxEnd(s, pos, m.checked, exact)) {
                    m.kind = MarkdownMarker::Checkbox;
                    m.end = SkipBlanks(s, box);
                }
                return m;
            }

            size_t end = pos;
            int number = 0;
            while (end < size && end - pos < 9 && s[end] >= '0' && s[end] <= '9') {
                number = number * 10 + (s[end] - '0');
                ++end;
            }
            if (end > pos && end + 1 < size && (s[end] == '.' || s[end] == ')') && s[end + 1] == ' ') {
                m.kind = MarkdownMarker::Number;
                m.symbol = s[end];
                m.number = number;
                m.wellFormed = true;
                m.end = SkipBlanks(s, end + 1);
            }
            return m;
        }

        // Behind the quote's first level, `pos` when none starts there.
        size_t QuoteLevelEnd(const std::string& s, size_t pos) {
            size_t p = pos;
            while (p < s.size() && s[p] == ' ' && p - pos < 3) ++p;
            if (p >= s.size() || s[p] != '>') return pos;
            ++p;
            if (p < s.size() && s[p] == ' ') ++p;
            return p;
        }

        bool IsListFormat(MarkdownLineFormat format) {
            return format == MarkdownLineFormat::BulletList ||
                   format == MarkdownLineFormat::NumberedList ||
                   format == MarkdownLineFormat::Checklist;
        }

        int HeadingLevelOf(MarkdownLineFormat format) {
            return 1 + static_cast<int>(format) - static_cast<int>(MarkdownLineFormat::Heading1);
        }

        bool HasFormat(const MarkdownLineParts& parts, MarkdownLineFormat format) {
            switch (format) {
                case MarkdownLineFormat::BulletList:
                    return parts.wellFormed && parts.marker == MarkdownMarker::Bullet;
                case MarkdownLineFormat::NumberedList:
                    return parts.wellFormed && parts.marker == MarkdownMarker::Number;
                case MarkdownLineFormat::Checklist:
                    return parts.wellFormed && parts.marker == MarkdownMarker::Checkbox;
                case MarkdownLineFormat::Quote:
                    return parts.quoteEnd > 0;
                default:
                    return parts.wellFormed && parts.marker == MarkdownMarker::Heading &&
                           parts.level == HeadingLevelOf(format);
            }
        }

        // Nothing on the line a format could be given to: no text, no marker.
        // To a quote, its ">" counts as something.
        bool IsBlankFor(const std::string& line, const MarkdownLineParts& parts, MarkdownLineFormat format) {
            if (format == MarkdownLineFormat::Quote && parts.quoteEnd > 0) return false;
            return parts.marker == MarkdownMarker::NoMarker && parts.textStart >= line.size();
        }

        // The numbers and bullets in use at each indent, so an item goes on
        // with the list it lands in.
        class ListLevels {
        public:
            // Takes in a line of the list as it stands.
            void Read(const std::string& line, const MarkdownLineParts& parts) {
                const size_t indent = Enter(line, parts);
                Level& level = levels[indent];
                if (parts.marker == MarkdownMarker::Number) {
                    // Shown one after the other, whatever number is typed.
                    level.number = level.number > 0 ? level.number + 1 : parts.number;
                    level.delimiter = parts.symbol;
                } else {
                    level.number = 0;
                    if (parts.marker == MarkdownMarker::Bullet) level.bullet = parts.symbol;
                }
            }
            std::string NextNumber(const std::string& line, const MarkdownLineParts& parts) {
                Level& level = levels[Enter(line, parts)];
                return std::to_string(++level.number) + level.delimiter + " ";
            }
            std::string Bullet(const std::string& line, const MarkdownLineParts& parts) {
                return std::string(1, levels[Enter(line, parts)].bullet) + " ";
            }

        private:
            struct Level { int number = 0; char delimiter = '.'; char bullet = '-'; };
            std::map<size_t, Level> levels;   // by the indent's width in columns

            // Leaves the lists nested deeper than this line.
            size_t Enter(const std::string& line, const MarkdownLineParts& parts) {
                size_t width = 0;
                for (size_t i = parts.quoteEnd; i < parts.markerStart; ++i) {
                    width += line[i] == '\t' ? 4 - width % 4 : 1;
                }
                levels.erase(levels.upper_bound(width), levels.end());
                return width;
            }
        };

    } // namespace

    MarkdownLineParts ParseMarkdownLine(const std::string& line) {
        MarkdownLineParts parts;
        for (size_t next; (next = QuoteLevelEnd(line, parts.quoteEnd)) != parts.quoteEnd;) {
            parts.quoteEnd = next;
        }
        parts.markerStart = SkipBlanks(line, parts.quoteEnd);
        parts.textStart = parts.markerStart;

        const Marker first = ReadMarker(line, parts.markerStart);
        if (first.kind == MarkdownMarker::NoMarker) return parts;
        parts.marker = first.kind;
        parts.wellFormed = first.wellFormed;
        parts.symbol = first.symbol;
        parts.number = first.number;
        parts.level = first.level;
        parts.checked = first.checked;
        parts.textStart = first.end;

        // Markers piled up behind it ("1. 1. - - text"): a list item starts
        // with one, the others are leftovers. A number right in front of the
        // text is the text's own - "- 3. October" is a date.
        for (;;) {
            const Marker next = ReadMarker(line, parts.textStart);
            bool leftover = false;
            switch (next.kind) {
                case MarkdownMarker::NoMarker:
                    break;
                case MarkdownMarker::Heading:
                    leftover = first.kind == MarkdownMarker::Heading;
                    break;
                case MarkdownMarker::Number: {
                    const MarkdownMarker behind = ReadMarker(line, next.end).kind;
                    leftover = behind != MarkdownMarker::NoMarker && behind != MarkdownMarker::Heading;
                    break;
                }
                default:
                    leftover = true;
                    break;
            }
            if (!leftover) break;
            parts.checked = parts.checked || next.checked;
            parts.textStart = next.end;
        }
        return parts;
    }

    bool FindMarkdownCheckbox(const std::string& line, MarkdownCheckbox& box) {
        const MarkdownLineParts parts = ParseMarkdownLine(line);
        size_t open = 0;
        if (parts.marker == MarkdownMarker::Checkbox && parts.wellFormed) {
            open = parts.markerStart + 2;
        } else if (parts.marker == MarkdownMarker::Number) {
            open = SkipBlanks(line, line.find(parts.symbol, parts.markerStart) + 1);
        } else {
            return false;
        }
        bool exact = false;
        const size_t end = CheckboxEnd(line, open, box.checked, exact);
        if (end == 0 || !exact) return false;
        box.open = open;
        box.textStart = end + 1;
        return true;
    }

    bool IsBlankMarkdownLine(const std::string& line) {
        const MarkdownLineParts parts = ParseMarkdownLine(line);
        return parts.marker == MarkdownMarker::NoMarker && parts.textStart >= line.size();
    }

    bool MarkdownLineHasFormat(const std::string& line, MarkdownLineFormat format) {
        return HasFormat(ParseMarkdownLine(line), format);
    }

    bool MarkdownLinesHaveFormat(const std::vector<std::string>& lines, MarkdownLineFormat format) {
        bool any = false;
        for (const std::string& line : lines) {
            const MarkdownLineParts parts = ParseMarkdownLine(line);
            if (IsBlankFor(line, parts, format)) continue;
            if (!HasFormat(parts, format)) return false;
            any = true;
        }
        return any;
    }

    std::vector<MarkdownToggledLine> ToggleMarkdownLines(const std::vector<std::string>& lines,
                                                         MarkdownLineFormat format,
                                                         const std::vector<std::string>& above) {
        const bool takeAway = MarkdownLinesHaveFormat(lines, format);
        bool onlyBlank = true;
        for (const std::string& line : lines) {
            if (!IsBlankFor(line, ParseMarkdownLine(line), format)) onlyBlank = false;
        }

        ListLevels levels;
        if (IsListFormat(format) && !takeAway) {
            for (const std::string& line : above) levels.Read(line, ParseMarkdownLine(line));
        }

        std::vector<MarkdownToggledLine> result;
        result.reserve(lines.size());
        for (const std::string& line : lines) {
            const MarkdownLineParts parts = ParseMarkdownLine(line);
            MarkdownToggledLine out{line, parts.textStart, parts.textStart};

            if (format == MarkdownLineFormat::Quote) {
                // Around the whole line, its marker included. A blank line in
                // between is quoted with the others: without it, two quotes.
                std::string prefix = IsBlankFor(line, parts, format) && !onlyBlank ? ">" : "> ";
                size_t cut = 0;
                if (takeAway) {
                    cut = QuoteLevelEnd(line, 0);
                    prefix.clear();
                } else if (parts.quoteEnd > 0) {
                    prefix.clear();
                }
                out.line = prefix + line.substr(cut);
                out.newTextStart = parts.textStart - cut + prefix.size();
                result.push_back(std::move(out));
                continue;
            }

            if (IsBlankFor(line, parts, format) && !onlyBlank) {
                result.push_back(std::move(out));
                continue;
            }

            const std::string quote = line.substr(0, parts.quoteEnd);
            const std::string indent = line.substr(parts.quoteEnd, parts.markerStart - parts.quoteEnd);
            size_t textStart = parts.textStart;
            std::string prefix = quote + indent;
            if (!takeAway) {
                switch (format) {
                    case MarkdownLineFormat::BulletList:
                        // An item that is one already keeps its own bullet.
                        if (HasFormat(parts, format)) levels.Read(line, parts);
                        prefix += levels.Bullet(line, parts);
                        break;
                    case MarkdownLineFormat::NumberedList: {
                        // "# 1. Introduction": the number is there already.
                        const Marker own = ReadMarker(line, textStart);
                        if (parts.marker == MarkdownMarker::Heading && own.kind == MarkdownMarker::Number) {
                            textStart = own.end;
                        }
                        prefix += levels.NextNumber(line, parts);
                        break;
                    }
                    case MarkdownLineFormat::Checklist:
                        prefix += parts.checked ? "- [x] " : "- [ ] ";
                        break;
                    default:
                        // An indented "#" would be code. The number of a
                        // numbered line is part of the title, unless another
                        // marker or the text's own number is behind it.
                        prefix = quote + std::string(HeadingLevelOf(format), '#') + " ";
                        if (parts.marker == MarkdownMarker::Number &&
                            ReadMarker(line, parts.markerStart).end == parts.textStart &&
                            ReadMarker(line, parts.textStart).kind == MarkdownMarker::NoMarker) {
                            textStart = parts.markerStart;
                        }
                        break;
                }
            }
            out.line = prefix + line.substr(textStart);
            out.oldTextStart = textStart;
            out.newTextStart = prefix.size();
            result.push_back(std::move(out));
        }
        return result;
    }

} // namespace UltraCanvas
