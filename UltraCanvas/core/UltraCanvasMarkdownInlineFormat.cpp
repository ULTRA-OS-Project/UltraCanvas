// UltraCanvasMarkdownInlineFormat.cpp
// Bold, italic and the other formats inside a Markdown line: read, switched on and off
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#include "UltraCanvasMarkdownInlineFormat.h"
#include "UltraCanvasMarkdownLineFormat.h"
#include "UltraCanvasUtilsUtf8.h"

#include <algorithm>
#include <vector>

namespace UltraCanvas {

    namespace {

        constexpr size_t npos = std::string_view::npos;

        bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

        // A letter or digit of any script, or a mark on one.
        bool IsWordCharacter(gunichar c) { return g_unichar_isalnum(c) || g_unichar_ismark(c); }

        size_t PreviousCharacter(std::string_view s, size_t at) {
            do --at; while (at > 0 && utf8_is_continuation_byte(static_cast<unsigned char>(s[at])));
            return at;
        }
        size_t NextCharacter(std::string_view s, size_t at) {
            do ++at; while (at < s.size() && utf8_is_continuation_byte(static_cast<unsigned char>(s[at])));
            return at;
        }
        gunichar CharacterAt(std::string_view s, size_t at) {
            const gunichar c = g_utf8_get_char_validated(s.data() + at, static_cast<gssize>(s.size() - at));
            return c == static_cast<gunichar>(-1) || c == static_cast<gunichar>(-2) ? 0xFFFD : c;
        }
        bool WordBefore(std::string_view s, size_t at) {
            return at > 0 && IsWordCharacter(CharacterAt(s, PreviousCharacter(s, at)));
        }
        bool WordAfter(std::string_view s, size_t at) {
            return at < s.size() && IsWordCharacter(CharacterAt(s, at));
        }

        // Behind an escaped character, a code span or a link's address at
        // `at`: markers in there are no markup. npos when nothing like it
        // starts there.
        size_t SkipLiteral(std::string_view s, size_t at) {
            if (s[at] == '\\' && at + 1 < s.size()) return at + 2;
            if (s[at] == '`') {
                const size_t close = s.find('`', at + 1);
                return close != npos && close > at + 1 ? close + 1 : npos;
            }
            if (s[at] == ']' && at + 1 < s.size() && s[at + 1] == '(') {
                const size_t close = s.find(')', at + 2);
                return close != npos ? close + 1 : npos;
            }
            return npos;
        }

        // A run of `*`, `_` or `~`, and whether text can start behind it or end in
        // front of it. An underscore inside a word is a letter of it.
        struct DelimiterRun {
            size_t length = 0;
            bool opens = false;
            bool closes = false;
        };
        DelimiterRun RunAt(std::string_view s, size_t at) {
            DelimiterRun run;
            size_t end = at;
            while (end < s.size() && s[end] == s[at]) ++end;
            run.length = end - at;
            run.opens = end < s.size() && !IsSpace(s[end]);
            run.closes = at > 0 && !IsSpace(s[at - 1]);
            if (s[at] == '_') {
                run.opens = run.opens && !WordBefore(s, at);
                run.closes = run.closes && !WordAfter(s, end);
            }
            return run;
        }

        // Where the text behind a `width` wide opener ends; npos when nothing
        // closes it. `tripled`: the opener is the outer part of "***", so an
        // inner one opens right at `from` and must end first.
        size_t EmphasisEnd(std::string_view s, size_t from, char marker, size_t width, bool tripled) {
            int nested = 0;            // the same format opened again inside
            int opened = 0;            // openers seen; this many are no emphasis,
                                       // and a line full of them is read once
            bool other = false;        // the other width is open inside
            bool firstOther = tripled; // ... and it is still the one of the "***"
            for (size_t j = from; j < s.size();) {
                if (const size_t skipped = SkipLiteral(s, j); skipped != npos) {
                    j = skipped;
                    continue;
                }
                if (s[j] != marker) {
                    ++j;
                    continue;
                }
                const DelimiterRun run = RunAt(s, j);
                if (!run.closes && run.opens && ++opened > 32) return npos;
                if (run.length == width) {
                    if (run.closes) {
                        if (other && firstOther) return npos;
                        if (nested == 0) return j;
                        --nested;
                    } else if (run.opens) {
                        ++nested;
                    }
                } else if (run.length == 3 - width) {
                    if (other && run.closes) other = firstOther = false;
                    else if (run.opens) other = true;
                } else if (run.length == 3) {
                    if (run.closes) {
                        if (nested == 0) return other ? j + (3 - width) : j;
                        --nested;
                        other = firstOther = false;
                    } else if (run.opens) {
                        ++nested;
                        other = true;
                    }
                } else if (run.length > 3 && run.closes && nested == 0) {
                    return j + run.length - width;   // an empty pair yet to be filled, then this
                }
                j += run.length;
            }
            return npos;
        }

        MarkdownInlineSpan MakeSpan(MarkdownInlineFormat format, size_t open, size_t width, size_t textEnd) {
            return {format, open, open + width, textEnd, textEnd + width};
        }

        // `*`, `_` and `~`: one format when doubled, another when single.
        bool ReadEmphasis(std::string_view s, size_t at, MarkdownInlineSpan& span) {
            const char marker = s[at];
            const auto doubled = marker == '~' ? MarkdownInlineFormat::Strikethrough : MarkdownInlineFormat::Bold;
            const auto single = marker == '~' ? MarkdownInlineFormat::Subscript : MarkdownInlineFormat::Italic;
            const DelimiterRun run = RunAt(s, at);
            if (run.opens && run.length <= 3) {
                if (run.length >= 2) {
                    const size_t end = EmphasisEnd(s, at + 2, marker, 2, run.length == 3);
                    if (end != npos) {
                        span = MakeSpan(doubled, at, 2, end);
                        return true;
                    }
                }
                if (run.length != 2) {
                    const size_t end = EmphasisEnd(s, at + 1, marker, 1, run.length == 3);
                    // A subscript has no spaces: "~5 to ~7" is about numbers.
                    if (end != npos && (marker != '~' || std::none_of(s.begin() + at, s.begin() + end, IsSpace))) {
                        span = MakeSpan(single, at, 1, end);
                        return true;
                    }
                }
            }
            // "**Note: **text": a space inside the markers, which strict readers
            // show as typed. It is common, and what is meant is plain.
            if (run.length == 2) {
                for (size_t j = at + 2; j + 1 < s.size(); ++j) {
                    if (s[j] == '\\') ++j;
                    else if (s[j] == marker && s[j + 1] == marker) {
                        span = MakeSpan(doubled, at, 2, j);
                        return true;
                    }
                }
            }
            return false;
        }

        // ===== THE LINE AS SPANS =====

        // A format's span, or a code span, link, picture or escaped character.
        // Of these a link's text can be formatted in part; the others only as
        // a `whole`.
        struct Span : MarkdownInlineSpan {
            bool isFormat = true;
            bool whole = false;
            bool Is(MarkdownInlineFormat f) const { return isFormat && format == f; }
        };

        // The spans of line[from, to), outer ones before those in them.
        void CollectSpans(std::string_view line, size_t from, size_t to, std::vector<Span>& spans) {
            const std::string_view s = line.substr(from, to - from);
            auto add = [&](const MarkdownInlineSpan& at, bool isFormat, bool whole) {
                Span span;
                static_cast<MarkdownInlineSpan&>(span) =
                        {at.format, from + at.open, from + at.textStart, from + at.textEnd, from + at.close};
                span.isFormat = isFormat;
                span.whole = whole;
                spans.push_back(span);
                if (!whole) CollectSpans(line, span.textStart, span.textEnd, spans);
            };
            for (size_t i = 0; i < s.size();) {
                const char c = s[i];
                MarkdownInlineSpan found;
                if (c == '\\') {
                    if (i + 1 < s.size() && g_ascii_ispunct(s[i + 1])) {
                        add({MarkdownInlineFormat::Bold, i, i + 1, i + 2, i + 2}, false, true);
                        ++i;
                    }
                    ++i;
                } else if (c == '`') {
                    const size_t end = SkipLiteral(s, i);
                    if (end == npos) {
                        ++i;
                        continue;
                    }
                    add({MarkdownInlineFormat::Bold, i, i + 1, end - 1, end}, false, true);
                    i = end;
                } else if (c == '[' || (c == '!' && i + 1 < s.size() && s[i + 1] == '[')) {
                    const bool image = c == '!';
                    const size_t text = i + (image ? 2 : 1);
                    size_t close = text;
                    for (int depth = 1; close < s.size(); ++close) {
                        if (s[close] == '[') ++depth;
                        else if (s[close] == ']' && --depth == 0) break;
                    }
                    const size_t end = close < s.size() ? SkipLiteral(s, close) : npos;
                    if (end == npos) {
                        ++i;
                        continue;
                    }
                    add({MarkdownInlineFormat::Bold, i, text, close, end}, false, image);
                    i = end;
                } else if (c == '*' || c == '_' || c == '~' || c == '^') {
                    if (ReadMarkdownInlineSpan(s, i, found)) {
                        add(found, true, false);
                        i = found.close;
                    } else {
                        while (i < s.size() && s[i] == c) ++i;
                    }
                } else {
                    ++i;
                }
            }
        }

        std::vector<Span> SpansOf(const std::string& line) {
            std::vector<Span> spans;
            const size_t from = ParseMarkdownLine(line).textStart;
            if (from < line.size()) CollectSpans(line, from, line.size(), spans);
            return spans;
        }

        std::vector<char> MarkupOf(const std::string& line, const std::vector<Span>& spans) {
            std::vector<char> markup(line.size(), 0);
            for (const Span& span : spans) {
                std::fill(markup.begin() + span.open, markup.begin() + span.textStart, 1);
                std::fill(markup.begin() + span.textEnd, markup.begin() + span.close, 1);
            }
            return markup;
        }

        // A backslash of the text that would escape a marker put in at `at`: the
        // one of "C:\dir" in front of its "dir".
        bool BehindBackslash(const std::string& line, const std::vector<char>& markup, size_t at) {
            if (at == 0 || line[at - 1] != '\\' || markup[at - 1]) return false;
            return at < 2 || line[at - 2] != '\\' || !markup[at - 2];   // no escaped one
        }

        // Text of [from, to) a reader sees: neither markup nor space.
        bool HasVisibleText(const std::string& line, const std::vector<char>& markup, size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) {
                if (!markup[i] && !IsSpace(line[i])) return true;
            }
            return false;
        }

        // The part of the range that is the line's own text, without the
        // spaces at its ends. False when nothing is left of it.
        bool ClipToText(const std::string& line, size_t& start, size_t& end) {
            end = std::min(end, line.size());
            start = std::max(start, ParseMarkdownLine(line).textStart);
            while (start < end && IsSpace(line[start])) ++start;
            while (end > start && IsSpace(line[end - 1])) --end;
            return start < end;
        }

        const char* MarkerOf(MarkdownInlineFormat format) {
            switch (format) {
                case MarkdownInlineFormat::Bold:          return "**";
                case MarkdownInlineFormat::Italic:        return "*";
                case MarkdownInlineFormat::Strikethrough: return "~~";
                case MarkdownInlineFormat::Superscript:   return "^";
                case MarkdownInlineFormat::Subscript:     return "~";
            }
            return "";
        }

        bool IsScript(MarkdownInlineFormat format) {
            return format == MarkdownInlineFormat::Superscript || format == MarkdownInlineFormat::Subscript;
        }

        // Changes to a line, given in the offsets it had, and where those
        // offsets are afterwards.
        class LineEdits {
        public:
            void Insert(size_t at, std::string text) { edits.push_back({at, 0, std::move(text)}); }
            void Remove(size_t from, size_t to) { edits.push_back({from, to - from, {}}); }

            std::string Apply(const std::string& line) {
                std::stable_sort(edits.begin(), edits.end(),
                                 [](const Edit& a, const Edit& b) { return a.at < b.at; });
                std::string result;
                size_t copied = 0;
                for (const Edit& edit : edits) {
                    result.append(line, copied, edit.at - copied);
                    result += edit.text;
                    copied = edit.at + edit.removed;
                }
                result.append(line, copied, npos);
                return result;
            }

            // `behindInserted`: an offset where text was put in goes behind it.
            size_t Moved(size_t offset, bool behindInserted) const {
                size_t added = 0, removed = 0;
                for (const Edit& edit : edits) {
                    if (edit.removed > 0) {
                        if (edit.at < offset) removed += std::min(edit.removed, offset - edit.at);
                    } else if (edit.at < offset || (edit.at == offset && behindInserted)) {
                        added += edit.text.size();
                    }
                }
                return offset + added - removed;
            }

        private:
            struct Edit {
                size_t at;
                size_t removed;
                std::string text;
            };
            std::vector<Edit> edits;
        };

        MarkdownInlineEdit Finish(const std::string& line, LineEdits& edits, size_t start, size_t end) {
            return {edits.Apply(line), edits.Moved(start, true), edits.Moved(end, false)};
        }

        // Widens the range until no span is cut by it: each is outside it, all
        // in it, or - unless it takes a format only as a whole - all around it.
        // Only the spans inside [from, to) count.
        void WidenToSpans(const std::vector<Span>& spans, size_t from, size_t to, bool aroundIsFine,
                          size_t& start, size_t& end) {
            for (bool changed = true; changed;) {
                changed = false;
                for (const Span& span : spans) {
                    if (span.open < from || span.close > to) continue;
                    if (span.close <= start || span.open >= end) continue;
                    if (start <= span.open && span.close <= end) continue;
                    if (aroundIsFine && !span.whole && span.textStart <= start && end <= span.textEnd) continue;
                    start = std::min(start, span.open);
                    end = std::max(end, span.close);
                    changed = true;
                }
            }
        }

        // Formats [start, end), widened to the spans it would cut.
        LineEdits AddFormat(const std::string& line, const std::vector<Span>& spans, size_t& start, size_t& end,
                            MarkdownInlineFormat format) {
            WidenToSpans(spans, 0, line.size(), true, start, end);

            LineEdits edits;
            const std::string marker = MarkerOf(format);
            const std::vector<char> markup = MarkupOf(line, spans);
            // A character of the text that the marker would run together with
            // ("2 * 3") is escaped.
            const auto escape = [&](size_t i) {
                if (i < line.size() && line[i] == marker[0] && !markup[i] && (i == 0 || line[i - 1] != '\\')) {
                    edits.Insert(i, "\\");
                    return true;
                }
                return false;
            };
            const auto open = [&](size_t at) {
                for (size_t i = at; i > 0 && escape(i - 1);) --i;
                if (BehindBackslash(line, markup, at)) edits.Insert(at - 1, "\\");
                edits.Insert(at, marker);
                for (size_t i = at; escape(i);) ++i;
            };
            const auto close = [&](size_t from, size_t at) {
                size_t i = at;
                while (i > from && line[i - 1] == marker[0] && !markup[i - 1]) --i;
                if (i > from) while (i < at && escape(i)) ++i;
                if (BehindBackslash(line, markup, at)) edits.Insert(at - 1, "\\");
                edits.Insert(at, marker);
                for (i = at; escape(i);) ++i;
            };
            std::vector<char> dropped(line.size(), 0);
            // A stretch of it right beside the range goes on into it: two of
            // them back to back ("*a**b*") would be read as something else.
            bool goesOnBefore = false, goesOnBehind = false;
            for (const Span& span : spans) {
                if (!span.Is(format) || line.compare(span.open, marker.size(), marker) != 0) continue;
                if (span.close == start) {
                    std::fill(dropped.begin() + span.textEnd, dropped.begin() + span.close, 1);
                    goesOnBefore = true;
                } else if (span.open == end) {
                    std::fill(dropped.begin() + span.open, dropped.begin() + span.textStart, 1);
                    goesOnBehind = true;
                }
            }
            for (const Span& span : spans) {   // it is all one stretch of the format now
                if (!span.Is(format) || span.open < start || span.close > end) continue;
                std::fill(dropped.begin() + span.open, dropped.begin() + span.textStart, 1);
                std::fill(dropped.begin() + span.textEnd, dropped.begin() + span.close, 1);
            }
            if (!IsScript(format)) {
                if (!goesOnBefore) open(start);
            } else {
                // Super- and subscript have no spaces in them: word by word,
                // inside whatever format starts or ends within the word.
                // Code with a space in it can have neither.
                const auto codeWithSpace = [&](size_t i) -> const Span* {
                    for (const Span& span : spans) {
                        if (span.whole && span.open == i &&
                            std::any_of(line.begin() + span.open, line.begin() + span.close, IsSpace)) return &span;
                    }
                    return nullptr;
                };
                for (size_t i = start; i < end;) {
                    if (IsSpace(line[i])) {
                        ++i;
                        continue;
                    }
                    if (const Span* code = codeWithSpace(i)) {
                        i = code->close;
                        continue;
                    }
                    size_t from = i;
                    while (i < end && !IsSpace(line[i]) && !codeWithSpace(i)) ++i;
                    size_t to = i;
                    for (const Span& span : spans) {
                        if (span.open >= from && span.open < to && span.close > to) from = std::min(span.textStart, to);
                    }
                    for (size_t k = spans.size(); k-- > 0;) {
                        const Span& span = spans[k];
                        if (span.close > from && span.close <= to && span.open < from) to = std::max(span.textEnd, from);
                    }
                    if (from == to) continue;
                    if (!(goesOnBefore && from == start)) open(from);
                    if (!(goesOnBehind && to == end)) close(from, to);
                }
            }
            for (size_t i = 0; i < line.size(); ++i) {
                if (!dropped[i]) continue;
                size_t to = i;
                while (to < line.size() && dropped[to]) ++to;
                edits.Remove(i, to);
                i = to;
            }
            if (!IsScript(format) && !goesOnBehind) close(start, end);
            return edits;
        }

        LineEdits RemoveFormat(const std::string& line, const std::vector<Span>& spans, size_t start, size_t end,
                               MarkdownInlineFormat format) {
            const std::vector<char> markup = MarkupOf(line, spans);
            LineEdits edits;
            for (const Span& span : spans) {
                if (!span.Is(format) || span.close <= start || span.open >= end) continue;
                size_t from = std::clamp(start, span.textStart, span.textEnd);
                size_t to = std::clamp(end, span.textStart, span.textEnd);
                if (!HasVisibleText(line, markup, from, to)) continue;
                // What is left of it on either side keeps it.
                WidenToSpans(spans, span.textStart, span.textEnd, false, from, to);
                const bool before = HasVisibleText(line, markup, span.textStart, from);
                const bool behind = HasVisibleText(line, markup, to, span.textEnd);
                while (before && IsSpace(line[from - 1])) --from;
                while (behind && IsSpace(line[to])) ++to;
                std::string marker = line.substr(span.open, span.textStart - span.open);
                // An underscore ends or starts nothing inside a word.
                const bool stars = marker[0] == '_' &&
                                   ((before && WordAfter(line, from)) || (behind && WordBefore(line, to)));
                if (stars) marker = MarkerOf(format);
                if (!before || stars) edits.Remove(span.open, span.textStart);
                if (before) {
                    if (stars) edits.Insert(span.textStart, marker);
                    edits.Insert(from, marker);
                }
                if (behind) {
                    edits.Insert(to, marker);
                    if (stars) edits.Insert(span.textEnd, marker);
                }
                if (!behind || stars) edits.Remove(span.textEnd, span.close);
            }
            return edits;
        }

        // The innermost span of the format the caret stands in, its markup
        // included; nullptr when there is none.
        const Span* SpanAroundCaret(const std::vector<Span>& spans, size_t caret, MarkdownInlineFormat format) {
            const Span* found = nullptr;
            for (const Span& span : spans) {
                if (span.Is(format) && span.open < caret && caret < span.close) found = &span;
            }
            return found;
        }

        // "**|**": the markers are there, the text is yet to be typed. Bold and
        // italic together are three of them. Not the markers of a format that
        // has text.
        bool InEmptySpan(const std::string& line, const std::vector<char>& markup, size_t caret,
                         MarkdownInlineFormat format) {
            const std::string marker = MarkerOf(format);
            auto isMarker = [&](size_t i) { return i < line.size() && line[i] == marker[0] && !markup[i]; };
            size_t before = 0, after = 0;
            while (before < caret && isMarker(caret - 1 - before)) ++before;
            while (isMarker(caret + after)) ++after;
            const size_t pairs = std::min(before, after);
            if (pairs > 3) return false;
            if (marker[0] == '*') return (pairs & marker.size()) != 0;
            return pairs == marker.size();
        }

        // The offset the caret is at when the markup beside it is not counted:
        // the text it stands at in the rendered line.
        size_t BehindMarkup(const std::vector<char>& markup, size_t caret, bool forward) {
            if (forward) while (caret < markup.size() && markup[caret]) ++caret;
            else while (caret > 0 && markup[caret - 1]) --caret;
            return caret;
        }

    } // namespace

    bool ReadMarkdownInlineSpan(std::string_view line, size_t at, MarkdownInlineSpan& span) {
        if (at >= line.size()) return false;
        const char c = line[at];
        if (c == '*' || c == '_' || c == '~') return ReadEmphasis(line, at, span);
        if (c == '^') {
            size_t j = at + 1;
            while (j < line.size() && line[j] != '^' && !IsSpace(line[j])) ++j;
            if (j == at + 1 || j >= line.size() || line[j] != '^') return false;
            span = MakeSpan(MarkdownInlineFormat::Superscript, at, 1, j);
            return true;
        }
        return false;
    }

    bool FindMarkdownWord(const std::string& line, size_t caret, size_t& start, size_t& end) {
        caret = std::min(caret, line.size());
        // Between two letters only; "_word_" and "'word'" are marked words.
        auto joins = [](gunichar c) { return c == '_' || c == '\'' || c == 0x2019; };
        const std::string_view s = line;
        start = end = caret;
        while (start > 0) {
            const size_t previous = PreviousCharacter(s, start);
            const gunichar c = CharacterAt(s, previous);
            if (!IsWordCharacter(c) && !(joins(c) && WordBefore(s, previous) && WordAfter(s, start))) break;
            start = previous;
        }
        while (end < s.size()) {
            const gunichar c = CharacterAt(s, end);
            const size_t next = NextCharacter(s, end);
            if (!IsWordCharacter(c) && !(joins(c) && WordBefore(s, end) && WordAfter(s, next))) break;
            end = next;
        }
        return start < end;
    }

    bool MarkdownInlineHasFormat(const std::string& line, size_t start, size_t end, MarkdownInlineFormat format) {
        if (start == end) {
            // Asked at every step of the caret: nothing to read without a marker.
            const char* marker = MarkerOf(format);
            if (line.find(marker[0]) == std::string::npos &&
                (marker[0] != '*' || line.find('_') == std::string::npos)) return false;
            const std::vector<Span> spans = SpansOf(line);
            return SpanAroundCaret(spans, start, format) || InEmptySpan(line, MarkupOf(line, spans), start, format);
        }
        if (!ClipToText(line, start, end)) return false;
        const std::vector<Span> spans = SpansOf(line);
        std::vector<char> done = MarkupOf(line, spans);
        if (!HasVisibleText(line, done, start, end)) return false;
        for (const Span& span : spans) {
            if (span.Is(format)) std::fill(done.begin() + span.textStart, done.begin() + span.textEnd, 1);
        }
        return !HasVisibleText(line, done, start, end);
    }

    bool MarkdownInlineHasText(const std::string& line, size_t start, size_t end) {
        return ClipToText(line, start, end) && HasVisibleText(line, MarkupOf(line, SpansOf(line)), start, end);
    }

    MarkdownInlineEdit SetMarkdownInlineFormat(const std::string& line, size_t start, size_t end,
                                               MarkdownInlineFormat format, bool on) {
        if (!MarkdownInlineHasText(line, start, end)) return {line, start, end};
        size_t from = start, to = end;
        ClipToText(line, from, to);
        const std::vector<Span> spans = SpansOf(line);
        LineEdits edits = on ? AddFormat(line, spans, from, to, format) : RemoveFormat(line, spans, from, to, format);
        return Finish(line, edits, from, to);
    }

    MarkdownInlineEdit ToggleMarkdownInlineFormatAt(const std::string& line, size_t caret,
                                                    MarkdownInlineFormat format, const std::string& sampleText) {
        caret = std::min(caret, line.size());
        const std::string marker = MarkerOf(format);

        const std::vector<Span> spans = SpansOf(line);
        if (const Span* span = SpanAroundCaret(spans, caret, format)) {
            LineEdits edits;
            edits.Remove(span->open, span->textStart);
            edits.Remove(span->textEnd, span->close);
            return Finish(line, edits, caret, caret);
        }
        const std::vector<char> markup = MarkupOf(line, spans);
        if (InEmptySpan(line, markup, caret, format)) {
            LineEdits edits;
            edits.Remove(caret - marker.size(), caret);
            edits.Remove(caret, caret + marker.size());
            return Finish(line, edits, caret, caret);
        }

        // In front of the text is in front of its first word.
        const size_t textStart = ParseMarkdownLine(line).textStart;
        size_t at = std::max(caret, textStart);
        // Not, with what is typed next, into an address, code or an escape.
        const auto leave = [&](bool formats) {
            for (const Span& span : spans) {
                if (at <= span.open || at >= span.close || (span.isFormat && !formats)) continue;
                if (!span.whole && span.textStart <= at && at <= span.textEnd) continue;
                if (!span.isFormat) at = span.close;
                else at = at < span.textStart ? span.textStart : span.textEnd;
            }
        };
        if (IsScript(format)) leave(false);
        size_t from = 0, to = 0;
        bool word = FindMarkdownWord(line, at, from, to);
        for (const bool forward : {true, false}) {
            if (word) break;
            // Right beside a stretch that has the format: into it.
            const size_t beside = std::max(BehindMarkup(markup, at, forward), textStart);
            if (beside == at) continue;
            if (SpanAroundCaret(spans, beside, format)) return {line, beside, beside};
            word = FindMarkdownWord(line, beside, from, to);
            if (word) at = beside;
        }
        if (word && !(IsScript(format) && at == to)) {
            from = std::max(from, textStart);
            LineEdits edits = AddFormat(line, spans, from, to, format);
            // At either end of the word the caret stays inside the format.
            const size_t place = edits.Moved(at, at != to);
            return {edits.Apply(line), place, place};
        }

        leave(true);

        const bool blank = line.find_first_not_of(" \t", textStart) == std::string::npos;
        const std::string text = blank ? sampleText : std::string();
        MarkdownInlineEdit edit;
        const std::string backslash = BehindBackslash(line, markup, at) ? "\\" : "";
        edit.line = line.substr(0, at) + backslash + marker + text + marker + line.substr(at);
        edit.start = at + backslash.size() + marker.size();
        edit.end = edit.start + text.size();
        return edit;
    }

} // namespace UltraCanvas
