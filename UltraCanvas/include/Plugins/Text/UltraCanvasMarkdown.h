// include/Plugins/Text/Markdown.h
// Markdown text display driver with full formatting and rendering support
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasTextLayoutCache.h"
#include <array>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <sstream>
#include <algorithm>

namespace UltraCanvas {

// ===== MARKDOWN ELEMENT TYPES =====
    enum class MarkdownElementType {
        Text,           // Plain text
        Header,         // # ## ### #### ##### ######
        Bold,           // **text** or __text__
        Italic,         // *text* or _text_
        Code,           // `code`
        CodeBlock,      // ```language\ncode\n```
        Link,           // [text](url)
        Image,          // ![alt](url)
        List,           // - item or 1. item
        ListItem,       // Individual list item
        Quote,          // > quote
        HorizontalRule, // --- or ***
        Table,          // | col1 | col2 |
        TableRow,       // Table row
        TableCell,      // Table cell
        LineBreak,      // \n or double space
        Strikethrough,  // ~~text~~
        Highlight,      // ==text==
        Paragraph,       // Block of text
        Unknown
    };

// ===== MARKDOWN STYLING =====
    struct MarkdownStyle {
        // Base text style
        std::string fontFamily;
        float fontSize = 10.0f;
        Color textColor = Color(50, 50, 50);
        Color backgroundColor = Colors::White;
        float lineHeight = 1.2f;

        // Header styles
        std::array<float, 6> headerSizes = {20.0f, 18.0f, 16.0f, 14.0f, 12.0f, 10.0f};
        std::array<Color, 6> headerColors = {
                Color(20, 20, 20), Color(30, 30, 30), Color(40, 40, 40),
                Color(50, 50, 50), Color(60, 60, 60), Color(70, 70, 70)
        };
        std::array<float, 6> headerMarginTop = {9.0f, 8.0f, 7.0f, 6.0f, 5.0f, 3.0f};
        std::array<float, 6> headerMarginBottom = {6.0f, 5.0f, 4.0f, 3.0f, 2.0f, 1.0f};

        // Code styling
        std::string codeFont = "Consolas";
        float codeFontSize = 10.0f;
        Color codeTextColor = Color(200, 50, 50);
        Color codeBackgroundColor = Color(245, 245, 245);
        Color codeBlockBackgroundColor = Color(248, 248, 248);
        Color codeBlockBorderColor = Color(220, 220, 220);
        int codeBlockPadding = 10;
        float codeBlockBorderWidth = 1;
        float codeBlockBorderRadius = 4.0;

        // Link styling
        Color linkColor = Color(0, 102, 204);
        Color linkHoverColor = Color(0, 80, 160);
        Color linkVisitedColor = Color(128, 0, 128);
        bool linkUnderline = true;

        // List styling
        int listIndent = 20;
        int listItemSpacing = 4;
        std::string bulletCharacter = "•";
        Color bulletColor = Color(80, 80, 80);

        // Quote styling
        int quoteIndent = 15;
        int quoteBarWidth = 4;
        Color quoteBarColor = Color(200, 200, 200);
        Color quoteBackgroundColor = Color(250, 250, 250);

        // Table styling
        Color tableBorderColor = Color(200, 200, 200);
        Color tableHeaderBackground = Color(240, 240, 240);
        float tablePadding = 8.0f;

        // Spacing
        float paragraphSpacing = 6.0f;
        float blockSpacing = 4.0f;

        // Horizontal rule
        Color horizontalRuleColor = Color(200, 200, 200);
        float horizontalRuleHeight = 2.0f;

        // Scrollbar: the theme's shape, in the light theme's colours on this
        // light page whatever the application's theme is
        ScrollbarStyle scrollbarStyle = ScrollbarStyle::FromTheme(UltraCanvasTheme::Light());

        // The theme's colours over a base's own fonts, sizes and distances:
        // the page a spreadsheet's and a text document's have (white in the
        // light theme) with ink on it, code blocks and quotes on the surface
        // beside it, quote bars and rules in the control border's colour,
        // links in the accent - darkened or lightened until they read on the
        // page. A view that follows the theme takes it by itself.
        static MarkdownStyle FromTheme(const UltraCanvasTheme& theme, const MarkdownStyle& base);
        static MarkdownStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, MarkdownStyle()); }
        static MarkdownStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        static MarkdownStyle Default() {
            return MarkdownStyle();
        }

        static MarkdownStyle DarkMode() {
            MarkdownStyle style;
            style.backgroundColor = Color(30, 30, 30);
            style.textColor = Color(220, 220, 220);

            for (auto& color : style.headerColors) {
                color = Color(240, 240, 240);
            }

            style.codeTextColor = Color(255, 150, 150);
            style.codeBackgroundColor = Color(50, 50, 50);
            style.codeBlockBackgroundColor = Color(40, 40, 40);
            style.codeBlockBorderColor = Color(80, 80, 80);

            style.linkColor = Color(100, 180, 255);
            style.linkHoverColor = Color(150, 200, 255);
            style.linkVisitedColor = Color(180, 140, 255);

            style.quoteBarColor = Color(100, 100, 100);
            style.quoteBackgroundColor = Color(40, 40, 40);

            style.tableBorderColor = Color(80, 80, 80);
            style.tableHeaderBackground = Color(50, 50, 50);

            style.horizontalRuleColor = Color(100, 100, 100);
            style.scrollbarStyle = ScrollbarStyle::FromTheme(UltraCanvasTheme::Dark());

            return style;
        }

        static MarkdownStyle DocumentStyle() {
            MarkdownStyle style;
            style.fontFamily = "Georgia";
            style.fontSize = 16.0f;
            style.lineHeight = 1.6f;
            return style;
        }
    };

// ===== MARKDOWN ELEMENT STRUCTURE =====
    // A link inside a text: the bytes [start, end) it has in the text as it is
    // shown, without markup, and its address.
    struct MarkdownLink {
        int start = 0;
        int end = 0;
        std::string url;
    };

    struct MarkdownElement {
        MarkdownElementType type;
        std::string text;       // As it is written, **bold** and all: what stands
                                // behind the heading, list or quote marker
        std::string url;        // For links and images
        std::string altText;    // For images
        std::string language;   // For code blocks
        int level = 0;          // For headers (1-6) and list nesting
        int orderNumber = 0;          // For headers (1-6) and list nesting
        bool ordered = false;   // For lists

        // Styling override
        std::unique_ptr<TextStyle> customStyle;

        // Layout information (calculated during rendering), in the display's
        // own coordinates while nothing is scrolled
        Rect2Di bounds;
        UltraCanvasTextLayoutCache layout;   // the text formatted and wrapped, while it is in view
        std::vector<MarkdownLink> links;     // the links in it
        bool visible = true;
        bool clickable = false;

        // Child elements (for complex structures)
        std::vector<std::shared_ptr<MarkdownElement>> children;

        MarkdownElement(MarkdownElementType t = MarkdownElementType::Text)
                : type(t) {}

        static std::shared_ptr<MarkdownElement> CreateText(const std::string& content);
        static std::shared_ptr<MarkdownElement> CreateHeader(int headerLevel, const std::string& content);
        static std::shared_ptr<MarkdownElement> CreateLink(const std::string& text, const std::string& url);
        static std::shared_ptr<MarkdownElement> CreateCodeBlock(const std::string& code, const std::string& language = "");
    };

// ===== INLINE STYLE CONVERSION FOR PANGO MARKUP =====
    // One line's inline formats as Pango markup: bold, italic, strikethrough,
    // super- and subscript as ReadMarkdownInlineSpan reads them for the text
    // area too (UltraCanvasMarkdownInlineFormat.h), code spans and
    // [links](address). A backslash in front of a punctuation character takes
    // its meaning away; every other character, < and & included, is shown as
    // it is written.
    class MarkdownInlineConverter {
    public:
        // A link's colour, from its place among the line's links and its address
        using LinkColor = std::function<Color(size_t index, const std::string& url)>;

        // The formats alone: code in the monospace font, links underlined
        static std::string ConvertToPangoMarkup(const std::string& text);

        // In a style's colours, for a text of `fontSize`: code in the style's
        // code font, colour and ground, links in `linkColor`'s colour - the
        // style's without one. `links` gets the line's links.
        static std::string ConvertToPangoMarkup(const std::string& text, const MarkdownStyle& style, float fontSize,
                                                std::vector<MarkdownLink>& links, const LinkColor& linkColor = {});
    };

// ===== MARKDOWN PARSER =====
    class MarkdownParser {
    public:
        static std::vector<std::shared_ptr<MarkdownElement>> Parse(const std::string& markdown);

    private:
        static std::shared_ptr<MarkdownElement> ParseLine(const std::string& line, const std::string& previousLine);

        static std::shared_ptr<MarkdownElement> ParseHeader(const std::string& line);

        static std::shared_ptr<MarkdownElement> ParseQuote(const std::string& line);

        // FIXED: Proper list item detection with space requirement
        static bool IsListItem(const std::string& line);

        static std::shared_ptr<MarkdownElement> ParseListItem(const std::string& line);

        static std::shared_ptr<MarkdownElement> ParseParagraph(const std::string& line);

        static bool IsHorizontalRule(const std::string& line);

        static std::string TrimWhitespace(const std::string& str);
    };

// ===== MARKDOWN DISPLAY COMPONENT =====
    class UltraCanvasMarkdownDisplay : public UltraCanvasUIElement {
    private:
        // Markdown content and styling
        std::string markdownText;
        MarkdownStyle style;
        std::vector<std::shared_ptr<MarkdownElement>> elements;

        // Layout and rendering
        int contentHeight = 0;
        int verticalScrollOffset = 0;
        // ScrollBy() — the wheel's path — glides to its target; ScrollTo()
        // positions the page directly, so a programmatic jump to an anchor
        // still lands at once (see UltraCanvasSmoothScroll.h).
        UltraCanvasSmoothScroll scrollAnim;
        bool needsReparse = true;
        bool needsRelayout = true;
        int laidOutWidth = -1;        // the width the blocks were wrapped to
        PaintedScrollbar scrollbar;

        // Interaction state
        // A link by its block and its place among that block's links
        struct LinkPlace {
            std::shared_ptr<MarkdownElement> element;
            size_t index = 0;
            bool operator==(const LinkPlace&) const = default;
        };
        LinkPlace hoveredLink;
        LinkPlace pressedLink;
        std::vector<std::string> visitedLinks;

        // Event callbacks
        std::function<void(const std::string& url)> onLinkClicked;
        std::function<void(const std::string& text)> onTextSelected;
        std::function<void(int position)> onScrollChanged;

    public:
        // ===== CONSTRUCTOR =====
        UltraCanvasMarkdownDisplay(const std::string& identifier = "MarkdownDisplay", float x = 0, float y = 0, float w = 400, float h = 300)
                : UltraCanvasUIElement(identifier, x, y, w, h) {

            style = MarkdownStyle::Default();
            ApplyThemeIfFollowing();
        }

        virtual ~UltraCanvasMarkdownDisplay() = default;

        // ===== MARKDOWN CONTENT =====
        void SetMarkdownText(const std::string& markdown);

        const std::string& GetMarkdownText() const {
            return markdownText;
        }

        // ===== STYLING =====
        // A style set by hand stays: the view no longer follows the theme
        void SetStyle(const MarkdownStyle& newStyle);
        void ApplyTheme(const UltraCanvasTheme& theme) override;

        const MarkdownStyle& GetStyle() const {
            return style;
        }

        // ===== SCROLLING =====
        void ScrollTo(int offset);
        int  MaxScrollOffset() const;
        void ApplyScrollOffset(int offset);

        void ScrollBy(int delta);

        int GetScrollOffset() const {
            return verticalScrollOffset;
        }

        int GetContentHeight() const {
            return contentHeight;
        }

        // ===== CALLBACKS =====
        // A click on a link's words, with its address; the view opens nothing itself
        void SetLinkClickCallback(std::function<void(const std::string&)> callback) {
            onLinkClicked = callback;
        }

        void SetTextSelectedCallback(std::function<void(const std::string&)> callback) {
            onTextSelected = callback;
        }

        void SetScrollChangedCallback(std::function<void(float)> callback) {
            onScrollChanged = callback;
        }

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    private:
        void PerformLayout(IRenderContext* ctx);
        FontStyle TextFont(const MarkdownElement& element) const;
        Rect2Di TextBounds(const MarkdownElement& element) const;   // where a block's text stands in its bounds
        ITextLayout* TextLayout(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        int CalculateElementHeight(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        Rect2Di GetAdjustedBounds(const Rect2Di& bounds);
        void RenderElement(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        void RenderCodeBlock(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        void RenderQuote(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        void RenderListItem(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        void RenderHorizontalRule(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        void RenderText(IRenderContext* ctx, const std::shared_ptr<MarkdownElement>& element);
        int TextWidth() const;        // the page less its margins and the scrollbar's room

// ===== EVENT HANDLERS =====
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleMouseWheel(const UCEvent& event);

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        std::shared_ptr<MarkdownElement> FindElementAtPosition(int x, int y);
        LinkPlace FindLinkAtPosition(int x, int y);
        bool SetHoveredLink(LinkPlace link);      // true when it is another one
        bool IsLinkVisited(const std::string& url) const;
        void MarkLinkAsVisited(const std::string& url);
    };

// ===== FACTORY FUNCTION =====
    inline std::shared_ptr<UltraCanvasMarkdownDisplay> CreateMarkdownDisplay(
            const std::string& identifier = "MarkdownDisplay", float x = 0, float y = 0, float w = 400, float h = 300) {

        return std::make_shared<UltraCanvasMarkdownDisplay>(identifier, x, y, w, h);
    }

} // namespace UltraCanvas