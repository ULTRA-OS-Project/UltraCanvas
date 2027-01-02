// Plugins/Text/Markdown.cpp
// Markdown text display driver with full formatting and rendering support
// Author: UltraCanvas Framework
#include "Plugins/Text/UltraCanvasMarkdown.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMarkdownInlineFormat.h"
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <functional>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraCanvas {
    // Above and below a quote's text, inside its box
    static constexpr int kQuoteMargin = 10;

    static int CalculateNestingDepth(const std::string& line) {
        int leadingSpaces = 0;
        for (char ch : line) {
            if (ch == ' ') {
                leadingSpaces++;
            } else if (ch == '\t') {
                leadingSpaces += 4; // Count tab as 4 spaces
            } else {
                break;
            }
        }
        // Each nesting level is typically 2-4 spaces
        // Use 2 spaces as standard for nesting detection
        return leadingSpaces / 2;
    }

    std::shared_ptr<MarkdownElement> MarkdownElement::CreateText(const std::string &content) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::Text);
        element->text = content;
        return element;
    }

    std::shared_ptr<MarkdownElement> MarkdownElement::CreateHeader(int headerLevel, const std::string &content) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::Header);
        element->level = std::clamp(headerLevel, 1, 6);
        element->text = content;
        return element;
    }

    std::shared_ptr<MarkdownElement> MarkdownElement::CreateLink(const std::string &text, const std::string &url) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::Link);
        element->text = text;
        element->url = url;
        element->clickable = true;
        return element;
    }

    std::shared_ptr<MarkdownElement>
    MarkdownElement::CreateCodeBlock(const std::string &code, const std::string &language) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::CodeBlock);
        element->text = code;
        element->language = language;
        return element;
    }

    namespace {

        constexpr size_t npos = std::string_view::npos;

        // Formats inside one another are read this deep; what is nested
        // further stays as it is written.
        constexpr int kDeepestNesting = 32;

        const char* TagOf(MarkdownInlineFormat format) {
            switch (format) {
                case MarkdownInlineFormat::Bold:          return "b";
                case MarkdownInlineFormat::Italic:        return "i";
                case MarkdownInlineFormat::Strikethrough: return "s";
                case MarkdownInlineFormat::Superscript:   return "sup";
                case MarkdownInlineFormat::Subscript:     return "sub";
            }
            return "b";
        }

        // A code span at `at`: as many backticks close it as open it, so that
        // "``a`b``" can hold one. The content is [textStart, textEnd).
        struct CodeSpan { size_t textStart = 0, textEnd = 0, close = 0; };
        bool ReadCodeSpan(std::string_view s, size_t at, CodeSpan& code) {
            const size_t textStart = s.find_first_not_of('`', at);
            if (textStart == npos) return false;
            const size_t ticks = textStart - at;
            for (size_t i = s.find('`', textStart); i != npos;) {
                const size_t end = std::min(s.find_first_not_of('`', i), s.size());
                if (end - i == ticks) {
                    code = {textStart, i, end};
                    // One space beside the backticks is there to hold them apart
                    const std::string_view text = s.substr(textStart, i - textStart);
                    if (ticks > 1 && text.size() > 2 && text.front() == ' ' && text.back() == ' ') {
                        ++code.textStart;
                        --code.textEnd;
                    }
                    return true;
                }
                i = s.find('`', end);
            }
            return false;
        }

        // "[text](address)" or "[text](address "title")" whose '[' is at `at`.
        // Without a text or an address there is nothing to follow: no link.
        struct LinkSpan { size_t textStart = 0, textEnd = 0, close = 0; std::string_view url; };
        bool ReadLink(std::string_view s, size_t at, LinkSpan& link) {
            // The bracket that closes the one at `open`, past those in between
            auto closing = [&](size_t open, char opener, char closer) {
                int depth = 0;
                for (size_t i = open; i < s.size(); ++i) {
                    if (s[i] == '\\') ++i;
                    else if (s[i] == opener) ++depth;
                    else if (s[i] == closer && --depth == 0) return i;
                }
                return npos;
            };
            const size_t textEnd = closing(at, '[', ']');
            if (textEnd == npos || textEnd == at + 1 || textEnd + 1 >= s.size() || s[textEnd + 1] != '(') return false;
            const size_t end = closing(textEnd + 1, '(', ')');
            if (end == npos) return false;
            std::string_view url = s.substr(textEnd + 2, end - textEnd - 2);
            url.remove_prefix(std::min(url.find_first_not_of(" \t"), url.size()));
            if (!url.empty() && url.front() == '<' && url.find('>') != npos) url = url.substr(1, url.find('>') - 1);
            else url = url.substr(0, url.find_first_of(" \t"));
            if (url.empty()) return false;
            link = {at + 1, textEnd, end + 1, url};
            return true;
        }

        // Writes a line's markup, and notes its links on the way.
        class InlineWriter {
        public:
            std::string markup;
            std::vector<MarkdownLink> links;

            InlineWriter(const MarkdownStyle* inStyle, float size, MarkdownInlineConverter::LinkColor color)
                    : style(inStyle), fontSize(size), linkColor(std::move(color)) {}

            void Write(std::string_view s, bool inLink = false, int depth = 0) {
                for (size_t i = 0; i < s.size();) {
                    const char c = s[i];
                    MarkdownInlineSpan span;
                    CodeSpan code;
                    LinkSpan link;
                    if (c == '\\' && i + 1 < s.size() && g_ascii_ispunct(s[i + 1])) {
                        Text(s.substr(i + 1, 1));
                        i += 2;
                    } else if (c == '`') {
                        if (ReadCodeSpan(s, i, code)) {
                            Code(s.substr(code.textStart, code.textEnd - code.textStart));
                            i = code.close;
                        } else {
                            i = Run(s, i);
                        }
                    } else if (c == '*' || c == '_' || c == '~' || c == '^') {
                        if (depth < kDeepestNesting && ReadMarkdownInlineSpan(s, i, span)) {
                            const std::string tag = TagOf(span.format);
                            markup += "<" + tag + ">";
                            Write(s.substr(span.textStart, span.textEnd - span.textStart), inLink, depth + 1);
                            markup += "</" + tag + ">";
                            i = span.close;
                        } else {
                            i = Run(s, i);
                        }
                    } else if (c == '!' && i + 1 < s.size() && s[i + 1] == '[' && ReadLink(s, i + 1, link)) {
                        // The view draws no pictures: one stays as it is written
                        Text(s.substr(i, link.close - i));
                        i = link.close;
                    } else if (c == '[' && !inLink && depth < kDeepestNesting && ReadLink(s, i, link)) {
                        Link(s.substr(link.textStart, link.textEnd - link.textStart), link.url, depth + 1);
                        i = link.close;
                    } else {
                        Text(s.substr(i, 1));
                        ++i;
                    }
                }
            }

        private:
            const MarkdownStyle* style;       // null: no colours and no font of its own
            float fontSize;
            MarkdownInlineConverter::LinkColor linkColor;
            int shown = 0;                    // bytes of text so far, markup not counted

            void Text(std::string_view text) {
                for (const char ch : text) {
                    switch (ch) {
                        case '&':  markup += "&amp;"; break;
                        case '<':  markup += "&lt;"; break;
                        case '>':  markup += "&gt;"; break;
                        case '"':  markup += "&quot;"; break;
                        case '\'': markup += "&apos;"; break;
                        default:   markup += ch; break;
                    }
                }
                shown += static_cast<int>(text.size());
            }

            // Markers that are none stay as they are typed, the whole run of them
            size_t Run(std::string_view s, size_t from) {
                const size_t end = std::min(s.find_first_not_of(s[from], from), s.size());
                Text(s.substr(from, end - from));
                return end;
            }

            static std::string ColorAttribute(const char* name, const char* alphaName, const Color& color) {
                std::string attribute = std::string(" ") + name + "=\"" + color.ToHexString() + "\"";
                if (color.a < 255) attribute += std::string(" ") + alphaName + "=\"" + std::to_string(std::max(1, color.a * 257)) + "\"";
                return attribute;
            }

            void Code(std::string_view text) {
                if (!style) {
                    markup += "<tt>";
                    Text(text);
                    markup += "</tt>";
                    return;
                }
                // As much smaller than a heading's letters as it is than a paragraph's
                const double size = style->fontSize > 0 ? fontSize * style->codeFontSize / style->fontSize
                                                        : style->codeFontSize;
                markup += "<span font_family=\"";
                for (const char ch : style->codeFont) {
                    if (ch != '"' && ch != '<' && ch != '&') markup += ch;
                }
                markup += "\" size=\"" + std::to_string(std::max(1, static_cast<int>(size * 1024))) + "\"";
                markup += ColorAttribute("foreground", "fgalpha", style->codeTextColor);
                if (style->codeBackgroundColor.a > 0) {
                    markup += ColorAttribute("background", "bgalpha", style->codeBackgroundColor);
                }
                markup += ">";
                Text(text);
                markup += "</span>";
            }

            void Link(std::string_view text, std::string_view url, int depth) {
                const size_t index = links.size();
                links.push_back({shown, shown, std::string(url)});
                if (style) {
                    markup += "<span";
                    markup += ColorAttribute("foreground", "fgalpha",
                                             linkColor ? linkColor(index, links[index].url) : style->linkColor);
                    if (style->linkUnderline) markup += " underline=\"single\"";
                    markup += ">";
                } else {
                    markup += "<u>";
                }
                Write(text, true, depth);
                markup += style ? "</span>" : "</u>";
                links[index].end = shown;
            }
        };

    } // namespace

    std::string MarkdownInlineConverter::ConvertToPangoMarkup(const std::string &text) {
        InlineWriter writer(nullptr, 0.0f, {});
        writer.Write(utf8_make_valid(text));
        return std::move(writer.markup);
    }

    std::string MarkdownInlineConverter::ConvertToPangoMarkup(const std::string &text, const MarkdownStyle &style,
                                                              float fontSize, std::vector<MarkdownLink> &links,
                                                              const LinkColor &linkColor) {
        InlineWriter writer(&style, fontSize, linkColor);
        writer.Write(utf8_make_valid(text));
        links = std::move(writer.links);
        return std::move(writer.markup);
    }

    std::vector<std::shared_ptr<MarkdownElement>> MarkdownParser::Parse(const std::string &markdown) {
        std::vector<std::shared_ptr<MarkdownElement>> elements;
        std::istringstream stream(markdown);
        std::string line;
        std::string previousLine;
        bool inCodeBlock = false;
        std::string codeBlockContent;
        std::string codeBlockLanguage;

        while (std::getline(stream, line)) {
            // Handle code blocks
            if (line.find("```") == 0) {
                if (!inCodeBlock) {
                    // Starting code block
                    inCodeBlock = true;
                    codeBlockLanguage = line.substr(3);
                    codeBlockContent.clear();
                } else {
                    // Ending code block
                    inCodeBlock = false;
                    auto element = MarkdownElement::CreateCodeBlock(codeBlockContent, codeBlockLanguage);
                    elements.push_back(element);
                    codeBlockContent.clear();
                    codeBlockLanguage.clear();
                }
                previousLine = line;
                continue;
            }

            if (inCodeBlock) {
                // Accumulate code block content
                if (!codeBlockContent.empty()) {
                    codeBlockContent += "\n";
                }
                codeBlockContent += line;
                previousLine = line;
                continue;
            }

            // Parse regular lines
            auto element = ParseLine(line, previousLine);
            if (element) {
                elements.push_back(element);
            }
            previousLine = line;
        }

        // Fix ordered list numbering per CommonMark spec:
        // first item's number sets the start; subsequent items increment by 1
        int currentOrderNumber = 0;
        int currentLevel = -1;
        bool inOrderedList = false;

        for (auto& el : elements) {
            if (el->type == MarkdownElementType::ListItem && el->ordered) {
                if (!inOrderedList || el->level != currentLevel) {
                    currentOrderNumber = el->orderNumber;
                    currentLevel = el->level;
                    inOrderedList = true;
                } else {
                    currentOrderNumber++;
                }
                el->orderNumber = currentOrderNumber;
            } else {
                inOrderedList = false;
                currentLevel = -1;
            }
        }

        return elements;
    }

    std::shared_ptr<MarkdownElement> MarkdownParser::ParseLine(const std::string &line, const std::string &previousLine) {
        std::string trimmed = TrimWhitespace(line);

        // Empty line - only create spacing element if previous line wasn't empty
        if (trimmed.empty()) {
            if (!previousLine.empty()) {
                auto element = std::make_shared<MarkdownElement>(MarkdownElementType::LineBreak);
                return element;
            }
            return nullptr; // Skip consecutive empty lines
        }

        // Headers
        if (trimmed[0] == '#') {
            return ParseHeader(trimmed);
        }

        // Horizontal rules (---, ***, ___)
        if (IsHorizontalRule(trimmed)) {
            return std::make_shared<MarkdownElement>(MarkdownElementType::HorizontalRule);
        }

        // Quotes
        if (trimmed[0] == '>') {
            return ParseQuote(trimmed);
        }

        // Lists - FIXED: Check for space after marker
        if (IsListItem(trimmed)) {
            return ParseListItem(line);
        }

        // Default: paragraph text with inline styling
        return ParseParagraph(trimmed);
    }

    std::shared_ptr<MarkdownElement> MarkdownParser::ParseHeader(const std::string &line) {
        size_t hashCount = 0;
        while (hashCount < line.length() && line[hashCount] == '#') {
            hashCount++;
        }

        if (hashCount > 6) hashCount = 6;

        std::string content = TrimWhitespace(line.substr(hashCount));
        return MarkdownElement::CreateHeader(static_cast<int>(hashCount), content);
    }

    std::shared_ptr<MarkdownElement> MarkdownParser::ParseQuote(const std::string &line) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::Quote);
        std::string content = TrimWhitespace(line.substr(1));
        element->text = content;
        return element;
    }

    bool MarkdownParser::IsListItem(const std::string &line) {
        if (line.empty()) return false;

        std::string trimmed = TrimWhitespace(line);
        if (trimmed.length() < 2) return false;

        // Check for unordered list: "- ", "* ", "+ " (requires space after marker)
        if ((trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') && trimmed[1] == ' ') {
            return true;
        }

        // Check for ordered list: "1. ", "2. ", etc.
        if (std::isdigit(trimmed[0])) {
            size_t dotPos = trimmed.find('.');
            if (dotPos != std::string::npos && dotPos + 1 < trimmed.length() && trimmed[dotPos + 1] == ' ') {
                // Verify all characters before dot are digits
                for (size_t i = 0; i < dotPos; i++) {
                    if (!std::isdigit(trimmed[i])) return false;
                }
                return true;
            }
        }

        return false;
    }

    std::shared_ptr<MarkdownElement> MarkdownParser::ParseListItem(const std::string& line) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::ListItem);

        // Calculate nesting depth from leading spaces BEFORE trimming
        element->level = CalculateNestingDepth(line);

        std::string trimmed = TrimWhitespace(line);

        // Determine if ordered or unordered
        if (std::isdigit(trimmed[0])) {
            element->ordered = true;
            size_t dotPos = trimmed.find('.');

            // Extract the actual number from the list item
            std::string numberStr = trimmed.substr(0, dotPos);
            element->orderNumber = std::stoi(numberStr);  // Store the actual item number

            std::string content = TrimWhitespace(trimmed.substr(dotPos + 1));
            element->text = content;
        } else {
            element->ordered = false;
            element->orderNumber = 0;  // Unordered lists don't use level for numbering
            // Skip the marker (-, *, +) and space
            std::string content = TrimWhitespace(trimmed.substr(2));
            element->text = content;
        }

        return element;
    }

    std::shared_ptr<MarkdownElement> MarkdownParser::ParseParagraph(const std::string &line) {
        auto element = std::make_shared<MarkdownElement>(MarkdownElementType::Paragraph);
        element->text = line;
        return element;
    }

    bool MarkdownParser::IsHorizontalRule(const std::string &line) {
        std::string trimmed = TrimWhitespace(line);
        if (trimmed.length() < 3) return false;

        // Check for ---, ***, or ___
        char ch = trimmed[0];
        if (ch != '-' && ch != '*' && ch != '_') return false;

        for (char c : trimmed) {
            if (c != ch && c != ' ') return false;
        }

        // Count non-space characters
        int count = 0;
        for (char c : trimmed) {
            if (c != ' ') count++;
        }

        return count >= 3;
    }

    std::string MarkdownParser::TrimWhitespace(const std::string &str) {
        size_t start = str.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return "";

        size_t end = str.find_last_not_of(" \t\r\n");
        return str.substr(start, end - start + 1);
    }


    void UltraCanvasMarkdownDisplay::SetMarkdownText(const std::string &markdown) {
        if (markdownText != markdown) {
            markdownText = markdown;
            needsReparse = true;
            needsRelayout = true;
            pressedLink = {};
            SetHoveredLink({});
            RequestRedraw();
        }
    }

    MarkdownStyle MarkdownStyle::FromTheme(const UltraCanvasTheme& theme, const MarkdownStyle& base) {
        MarkdownStyle s = base;
        const ThemeRoles& r = theme.roles;
        // The page is the lighter of the well and the panel, as a
        // spreadsheet's and a text document's is, and what is set off from it
        // stands on the other.
        const bool wellLighter = UltraCanvasTheme::Luminance(r.well) > UltraCanvasTheme::Luminance(r.panel);
        const Color page = theme.Role("markdown.page", wellLighter ? r.well : r.panel);
        const Color beside = wellLighter ? r.panel : r.well;
        // A coloured text moved toward the ink until it reads on both
        const double least = theme.highContrast ? 7.0 : 4.5;
        auto readable = [&](Color color) {
            auto reads = [&](const Color& c) {
                return UltraCanvasTheme::Contrast(c, page) >= least && UltraCanvasTheme::Contrast(c, beside) >= least;
            };
            for (int step = 0; step < 12 && !reads(color); ++step) color = color.Blend(r.ink, 0.15f);
            return color;
        };
        s.textColor = r.ink;
        s.backgroundColor = page;
        s.headerColors.fill(r.ink);
        s.codeTextColor = readable(theme.ForThisLook(MarkdownStyle().codeTextColor));
        s.codeBackgroundColor = beside;
        s.codeBlockBackgroundColor = beside;
        s.codeBlockBorderColor = theme.highContrast ? r.lineStrong : r.line;
        s.linkColor = readable(r.accent);
        s.linkHoverColor = readable(r.accentHover);
        s.linkVisitedColor = readable(theme.ForThisLook(MarkdownStyle().linkVisitedColor));
        s.bulletColor = r.inkMuted;
        s.quoteBarColor = r.lineStrong;
        s.quoteBackgroundColor = beside;
        s.tableBorderColor = r.lineStrong;
        s.tableHeaderBackground = r.ground;
        s.horizontalRuleColor = r.lineStrong;
        s.scrollbarStyle = ScrollbarStyle::FromTheme(theme, base.scrollbarStyle);
        return s;
    }

    void UltraCanvasMarkdownDisplay::ApplyTheme(const UltraCanvasTheme& theme) {
        SetStyle(MarkdownStyle::FromTheme(theme, style));
    }

    void UltraCanvasMarkdownDisplay::SetStyle(const MarkdownStyle &newStyle) {
        StyleSetByHand();
        style = newStyle;
        needsRelayout = true;
        RequestRedraw();
    }

    void UltraCanvasMarkdownDisplay::ScrollTo(int offset) {
        // Positioning the page: lands at once (a jump to an anchor or a
        // programmatic position is not a scroll gesture).
        scrollAnim.Cancel();
        ApplyScrollOffset(offset);
    }

    void UltraCanvasMarkdownDisplay::ScrollBy(int delta) {
        // The wheel comes through here, so it glides to its target instead of
        // jumping (see UltraCanvasSmoothScroll.h).
        if (!scrollAnim.IsBound()) {
            scrollAnim.Bind([this] { return static_cast<double>(verticalScrollOffset); },
                            [this](double v) {
                                ApplyScrollOffset(static_cast<int>(std::lround(v)));
                            });
        }
        scrollAnim.AnimateBy(delta, 0, MaxScrollOffset());
    }

    int UltraCanvasMarkdownDisplay::MaxScrollOffset() const {
        return std::max(0, static_cast<int>(contentHeight - GetHeight()));
    }

    // The one place the offset is stored, so an eased step and a direct
    // position notify onScrollChanged and repaint identically.
    void UltraCanvasMarkdownDisplay::ApplyScrollOffset(int offset) {
        verticalScrollOffset = std::clamp(offset, 0, MaxScrollOffset());
        RequestRedraw();
        if (onScrollChanged) {
            onScrollChanged(verticalScrollOffset);
        }
    }

    void UltraCanvasMarkdownDisplay::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        if (!IsVisible()) return;

        ctx->PushState();
        // Parse if needed
        if (needsReparse) {
            elements = MarkdownParser::Parse(markdownText);
            needsReparse = false;
            needsRelayout = true;
        }

        // Layout if needed: a new text or style, or another width, which wraps
        // the paragraphs at other places
        if (needsRelayout || laidOutWidth != TextWidth()) {
            PerformLayout(ctx);
            needsRelayout = false;
            laidOutWidth = TextWidth();
        }
        // A text or a view that became shorter must not stay scrolled past its end
        verticalScrollOffset = std::clamp(verticalScrollOffset, 0, MaxScrollOffset());

        // The context is the element's own: its top left corner is 0,0
        const Rect2Df bounds = GetLocalBounds();

        // Draw background
        ctx->SetFillPaint(style.backgroundColor);
        ctx->FillRectangle(bounds);
        ctx->PushState();
        // Set clipping region
        ctx->ClipRect(bounds);

        // Render elements
        for (auto& element : elements) {
            if (element->visible) {
                RenderElement(ctx, element);
            }
        }
        ctx->PopState();

        // The scrollbar, where the text is longer than the view
        scrollbar.Layout(style.scrollbarStyle, ScrollbarPainter::Strip(bounds, style.scrollbarStyle, false), false,
                         GetHeight(), contentHeight, verticalScrollOffset);
        scrollbar.Draw(ctx, style.scrollbarStyle, *this);

        ctx->PopState();
    }

    FontStyle UltraCanvasMarkdownDisplay::TextFont(const MarkdownElement& element) const {
        FontStyle font;
        font.fontFamily = style.fontFamily;
        font.fontSize = style.fontSize;
        if (element.type == MarkdownElementType::Header) {
            font.fontSize = style.headerSizes[std::clamp(element.level - 1, 0, 5)];
            font.fontWeight = FontWeight::Bold;
        }
        return font;
    }

    Rect2Di UltraCanvasMarkdownDisplay::TextBounds(const MarkdownElement& element) const {
        Rect2Di box = element.bounds;
        if (element.type == MarkdownElementType::Quote) {
            box.x += style.quoteIndent;
            box.width -= style.quoteIndent;
            box.y += kQuoteMargin;
            box.height -= kQuoteMargin * 2;
        } else if (element.type == MarkdownElementType::ListItem) {
            box.x += style.listIndent;
            box.width -= style.listIndent;
        }
        return box;
    }

    ITextLayout* UltraCanvasMarkdownDisplay::TextLayout(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element) {
        if (element->text.empty()) return nullptr;
        TextLayoutKey key;
        key.font = TextFont(*element);
        key.text = MarkdownInlineConverter::ConvertToPangoMarkup(
                element->text, style, static_cast<float>(key.font.fontSize), element->links,
                [&](size_t index, const std::string& url) {
                    if (hoveredLink.element == element && hoveredLink.index == index) return style.linkHoverColor;
                    return IsLinkVisited(url) ? style.linkVisitedColor : style.linkColor;
                });
        key.markup = true;
        key.wrap = TextWrap::WrapWordChar;
        key.width = std::max(1, TextBounds(*element).width);
        key.insertHyphens = false;       // an address broken over two lines is read as it is
        return element->layout.Get(ctx, key);
    }

    // The height of a block whose left edge and width are set in its bounds
    int UltraCanvasMarkdownDisplay::CalculateElementHeight(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element) {
        auto textHeight = [&]() {
            ITextLayout* layout = TextLayout(ctx, element);
            return layout ? static_cast<int>(std::ceil(layout->GetLayoutHeight())) : 0;
        };
        switch (element->type) {
            case MarkdownElementType::Header:
                return textHeight() + 10;

            case MarkdownElementType::Paragraph:
                return textHeight();

            case MarkdownElementType::CodeBlock: {
                int lineCount = 1;
                for (char c : element->text) {
                    if (c == '\n') lineCount++;
                }
                return lineCount * static_cast<float>(style.codeFontSize) * style.lineHeight * 1.2 +
                       style.codeBlockPadding * 2;
            }

            case MarkdownElementType::Quote:
                return textHeight() + kQuoteMargin * 2;

            case MarkdownElementType::ListItem:
                return textHeight() + style.listItemSpacing;

            case MarkdownElementType::HorizontalRule:
                return style.horizontalRuleHeight + 20;

            case MarkdownElementType::LineBreak:
                return style.blockSpacing;

            default:
                return 20;
        }
    }

    int UltraCanvasMarkdownDisplay::TextWidth() const {
        return static_cast<int>(GetWidth()) - 20 - style.scrollbarStyle.Gutter();
    }

    // The blocks one under the other, in the element's own coordinates: their
    // bounds are where they are drawn while nothing is scrolled.
    void UltraCanvasMarkdownDisplay::PerformLayout(IRenderContext* ctx) {
        int currentY = 10;
        const int maxWidth = TextWidth();

        MarkdownElementType previousElementType = MarkdownElementType::Unknown;

        for (auto& element : elements) {
            // Calculate spacing based on element type and previous element
            float topSpacing = 0.0f;

            // Add block spacing only when there's an actual line break element
            if (element->type == MarkdownElementType::LineBreak) {
                topSpacing = style.blockSpacing;
            } else if (previousElementType != MarkdownElementType::Unknown && previousElementType != MarkdownElementType::LineBreak) {
                topSpacing = style.paragraphSpacing;
            }

            currentY += topSpacing;

            // Calculate X position with nesting indent for list items
            int elementX = 10;
            if (element->type == MarkdownElementType::ListItem) {
                // Add indentation based on nesting depth
                elementX += style.listIndent * element->level;
            }

            // The width first: it decides where the text wraps, and so the height
            element->bounds = Rect2Di(elementX, currentY, maxWidth - (elementX - 10), 0);
            element->bounds.height = CalculateElementHeight(ctx, element);

            currentY += element->bounds.height;
            previousElementType = element->type;
        }

        contentHeight = currentY + 10;
    }

    Rect2Di UltraCanvasMarkdownDisplay::GetAdjustedBounds(const Rect2Di &bounds) {
        return Rect2Di(bounds.x, bounds.y - verticalScrollOffset, bounds.width, bounds.height);
    }

    void UltraCanvasMarkdownDisplay::RenderElement(IRenderContext *ctx, const std::shared_ptr<MarkdownElement>& element) {
        // Skip if element is scrolled out of view; its text is laid out again
        // when it comes back, so a long document keeps what it shows
        Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);
        if (adjustedBounds.y + adjustedBounds.height < 0 || adjustedBounds.y > GetHeight()) {
            element->layout.Reset();
            return;
        }

        switch (element->type) {
            case MarkdownElementType::CodeBlock:
                RenderCodeBlock(ctx, element);
                break;

            case MarkdownElementType::Quote:
                RenderQuote(ctx, element);
                break;

            case MarkdownElementType::ListItem:
                RenderListItem(ctx, element);
                break;

            case MarkdownElementType::HorizontalRule:
                RenderHorizontalRule(ctx, element);
                break;

            default:
                RenderText(ctx, element);
                break;
        }
    }

    // The block's text, formatted and wrapped, in the colour of its kind
    void UltraCanvasMarkdownDisplay::RenderText(IRenderContext *ctx, const std::shared_ptr<MarkdownElement>& element) {
        ITextLayout* layout = TextLayout(ctx, element);
        if (!layout) return;
        ctx->SetTextPaint(element->type == MarkdownElementType::Header
                                  ? style.headerColors[std::clamp(element->level - 1, 0, 5)]
                                  : style.textColor);
        ctx->DrawTextLayout(*layout, GetAdjustedBounds(TextBounds(*element)).TopLeft());
    }

    void UltraCanvasMarkdownDisplay::RenderCodeBlock(IRenderContext *ctx, const std::shared_ptr<MarkdownElement>& element) {
        Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);
        // Draw background
        ctx->DrawFilledRectangle(adjustedBounds, style.codeBlockBackgroundColor, style.codeBlockBorderWidth, style.codeBlockBorderColor, 0);

        // Draw code text, as it is written
        ctx->SetFontFace(style.codeFont, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(style.codeFontSize);
        ctx->SetTextPaint(style.codeTextColor);

        Point2Di textPos(
                adjustedBounds.x + style.codeBlockPadding,
                adjustedBounds.y + style.codeBlockPadding
        );

        // Split into lines and render
        std::istringstream stream(element->text);
        std::string line;
        int lineY = textPos.y;

        while (std::getline(stream, line)) {
            ctx->DrawText(line, {textPos.x, lineY});
            lineY += static_cast<float>(style.codeFontSize) * style.lineHeight * 1.2;
        }
    }

    void UltraCanvasMarkdownDisplay::RenderQuote(IRenderContext *ctx, const std::shared_ptr<MarkdownElement>& element) {
        Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);

        // Draw background
        ctx->SetFillPaint(style.quoteBackgroundColor);
        ctx->FillRectangle(adjustedBounds);

        // Draw left bar
        ctx->SetFillPaint(style.quoteBarColor);
        ctx->FillRectangle(Rect2Dd(adjustedBounds.x, adjustedBounds.y,
                           static_cast<int>(style.quoteBarWidth), adjustedBounds.height));

        RenderText(ctx, element);
    }

    void UltraCanvasMarkdownDisplay::RenderListItem(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element) {
        Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);

        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(style.fontSize);
        ctx->SetTextPaint(style.textColor);

        // Draw bullet or number
        Point2Di bulletPos(adjustedBounds.x, adjustedBounds.y);

        if (element->ordered) {
            // Draw the actual item number from element->level
            std::string numberText = std::to_string(element->orderNumber) + ".";
            ctx->DrawText(numberText, bulletPos);
        } else {
            // Draw bullet
            ctx->SetTextPaint(style.bulletColor);
            ctx->DrawText(style.bulletCharacter, bulletPos);
        }

        RenderText(ctx, element);
    }

    void UltraCanvasMarkdownDisplay::RenderHorizontalRule(IRenderContext *ctx, const std::shared_ptr<MarkdownElement>& element) {
        Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);

        ctx->SetStrokePaint(style.horizontalRuleColor);
        ctx->SetStrokeWidth(style.horizontalRuleHeight);
        ctx->DrawLine({adjustedBounds.x, adjustedBounds.y + adjustedBounds.height / 2},
                      { adjustedBounds.x + adjustedBounds.width, adjustedBounds.y + adjustedBounds.height / 2}
        );
        ctx->Stroke();
    }

    bool UltraCanvasMarkdownDisplay::HandleMouseDown(const UCEvent &event) {
        switch (scrollbar.Press(event.pointer)) {
            case ScrollbarPart::Thumb:
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                RequestRedraw();
                return true;
            case ScrollbarPart::TrackBefore:
                ScrollBy(-static_cast<int>(scrollbar.Page()));
                return true;
            case ScrollbarPart::TrackAfter:
                ScrollBy(static_cast<int>(scrollbar.Page()));
                return true;
            case ScrollbarPart::Outside:
                break;
        }

        // Check for link clicks
        if (event.button == UCMouseButton::Left) {
            pressedLink = FindLinkAtPosition(event.pointer.x, event.pointer.y);
            if (pressedLink.element) return true;
        }

        return false;
    }

    bool UltraCanvasMarkdownDisplay::HandleMouseMove(const UCEvent &event) {
        if (scrollbar.IsHeld()) {
            ScrollTo(static_cast<int>(std::lround(scrollbar.OffsetAt(event.pointer))));
            return true;
        }
        const bool barChanged = scrollbar.PointAt(event.pointer);

        const bool linkChanged = SetHoveredLink(FindLinkAtPosition(event.pointer.x, event.pointer.y));

        // Return true if something looks different now, to trigger redraw
        return barChanged || linkChanged;
    }

    bool UltraCanvasMarkdownDisplay::HandleMouseUp(const UCEvent &event) {
        bool wasHandled = false;

        if (scrollbar.Release()) {
            RequestRedraw();
            wasHandled = true;
        }

        // Handle link clicks
        if (pressedLink.element) {
            const LinkPlace link = std::exchange(pressedLink, {});
            if (link == FindLinkAtPosition(event.pointer.x, event.pointer.y)) {
                // Noted first: the callback may set another text
                const std::string url = link.element->links[link.index].url;
                MarkLinkAsVisited(url);
                RequestRedraw();
                if (onLinkClicked) onLinkClicked(url);
            }
            wasHandled = true;
        }

        return wasHandled;
    }

    bool UltraCanvasMarkdownDisplay::HandleMouseWheel(const UCEvent &event) {
        // ~3 text lines per wheel notch (wheelDelta is ±1 per notch)
        ScrollBy(-event.wheelDelta * 60);

        return true;
    }

    bool UltraCanvasMarkdownDisplay::OnEvent(const UCEvent &event) {
        if (IsDisabled() || !IsVisible()) return false;

        switch (event.type) {
            case UCEventType::MouseWheel:
                return HandleMouseWheel(event);

            case UCEventType::MouseDoubleClick:   // the second of two quick presses
            case UCEventType::MouseDown:
                return HandleMouseDown(event);

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::MouseLeave: {
                const bool linkLeft = SetHoveredLink({});
                if (scrollbar.PointerLeft() || linkLeft) RequestRedraw();
                break;
            }

            case UCEventType::MouseMove:
                if (HandleMouseMove(event)) {
                    RequestRedraw();
                    return true;
                }
                break;

            default:
                break;
        }

        return false;
    }

    std::shared_ptr<MarkdownElement> UltraCanvasMarkdownDisplay::FindElementAtPosition(int x, int y) {
        Point2Di mousePos(x, y);
        for (const auto& element : elements) {
            Rect2Di adjustedBounds = GetAdjustedBounds(element->bounds);
            if (adjustedBounds.Contains(mousePos)) {
                return element;
            }
        }
        return nullptr;
    }

    // The link whose words are at a point of the view. Only what is drawn can
    // be pointed at, so its layout is there.
    UltraCanvasMarkdownDisplay::LinkPlace UltraCanvasMarkdownDisplay::FindLinkAtPosition(int x, int y) {
        const std::shared_ptr<MarkdownElement> element = FindElementAtPosition(x, y);
        ITextLayout* layout = element ? element->layout.Current() : nullptr;
        if (!layout || element->links.empty()) return {};
        const Rect2Di text = GetAdjustedBounds(TextBounds(*element));
        const UCLayoutHitResult hit = layout->XYToIndex(x - text.x, y - text.y);
        if (!hit.inside) return {};
        for (size_t i = 0; i < element->links.size(); ++i) {
            if (hit.index >= element->links[i].start && hit.index < element->links[i].end) return {element, i};
        }
        return {};
    }

    bool UltraCanvasMarkdownDisplay::SetHoveredLink(LinkPlace link) {
        if (link == hoveredLink) return false;
        hoveredLink = std::move(link);
        SetMouseCursor(hoveredLink.element ? UCMouseCursor::Hand : UCMouseCursor::Default);
        return true;
    }

    bool UltraCanvasMarkdownDisplay::IsLinkVisited(const std::string &url) const {
        return std::find(visitedLinks.begin(), visitedLinks.end(), url) != visitedLinks.end();
    }

    void UltraCanvasMarkdownDisplay::MarkLinkAsVisited(const std::string &url) {
        if (!IsLinkVisited(url)) {
            visitedLinks.push_back(url);
        }
    }
} // namespace UltraCanvas