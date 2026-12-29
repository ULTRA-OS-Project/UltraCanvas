// include/UltraCanvasLabel.h
// Modern text display label control with styling and alignment options.
// Exemplar of the new CSSLayout intrinsic-sizing protocol: overrides
// MeasureOwnContent (constraint-aware content sizing) and ComputeIntrinsicSizes
// (constraint-free max/min-content) so the engine can place the label
// without the widget mutating finalBounds itself.
// Version: 2.22.0 - what the text measures is kept while its layout is the same (TextMeasures)
// Version: 2.21.0 - LabelStyle::minFontSize / SetMinFontSize: a single line too wide for its box is drawn
//                  smaller, down to this size, before it is cut; GetShownFontSize: the size drawn.
//                  SetSize / SetBounds by hand re-wrap the text
// Version: 2.20.0 - LabelStyle::insertHyphens / SetInsertHyphens: false, and a word broken across lines
//                  gets no hyphen the text does not have (a file name under a picture)
// Version: 2.19.0 - a one-character text, centred both ways, is centred on its ink (a "+", an "x")
// Version: 2.18.0 - one string is the identifier, as on every element: UltraCanvasLabel(identifier),
//                  CreateLabel(identifier). It was the text; ("", text) is a label with text and no name
// Version: 2.17.0 - a font size or family set by hand (SetFontSize, SetFont) survives ApplyTheme: the
//                  colours follow the theme, the label keeps its size
// Version: 2.16.0 - FromTheme sets the body size, a heading the heading size; the SetStyle rule and
//                  the constructor tail of an element that follows by default
// Version: 2.15.0 - GetNaturalTextWidth: the width the text takes, for placing
//                  something right after it
// Version: 2.14.0 - the layout is an UltraCanvasTextLayoutCache: rebuilt when its inputs change, not reset by every setter
// Version: 2.13.0 - LabelVariant (Body, Muted, Faint, Heading): FromTheme maps the theme's
//                  ink onto a label's part; SetThemeVariant on the element
// Version: 2.12.0 - LabelStyle::FromTheme, ApplyTheme
// Version: 2.11.0 - LabelTextLink::quiet: a link with no tooltip or hover report
// Version: 2.10.0 - LabelTextBox / SetTextBoxes: backgrounds and borders around
//                  byte ranges of the text (CSS inline boxes), a piece per line
// Version: 2.9.0 - selectable text: SetSelectable / SetTextSelection, a drag
//                 selects, a double-click a word, a triple-click all of it,
//                 Ctrl+C copies (UltraCanvasTextSelection.h)
// Version: 2.8.0 - a label to screen readers, named by its text
// Version: 2.6.0 - onLinkHovered: the link under the pointer (a status line shows
//                 where it goes)
// Version: 2.5.0 - NaturalTextWidth: the width the text fits on its lines at
// Version: 2.4.0 - LabelStyle::lineHeightPx (CSS line-height)
// Version: 2.3.0 - an inline image's border per side (LabelInlineImageBorder)
// Version: 2.2.0 - an inline image has a frame: margin, border, padding,
//                 background, rounded corners (LabelInlineImageFrame)
// Version: 2.1.0 - an inline image has a fit mode and position (object-fit /
//                 object-position)
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasEvent.h"
#include <array>
#include <chrono>
#include <string>
#include <functional>
#include <memory>
#include <utility>

namespace UltraCanvas {

    class UltraCanvasTextSelection;

// ===== LABEL STYLE CONFIGURATION =====
    // A label's part in the window, which FromTheme maps the theme's ink
    // onto: Body - primary text; Muted - secondary text (a note, a caption,
    // a status line); Faint - a hint, a placeholder; Heading - a panel or
    // section title (ink; a theme may name "label.heading" for its own)
    enum class LabelVariant { Body, Muted, Faint, Heading };

    struct LabelStyle {
        // Text appearance
        FontStyle fontStyle;
        Color textColor = Colors::Black;
        // Used instead of textColor while the label IsDisabled(), so captions
        // grey out together with the control they describe.
        Color disabledTextColor = Color(178, 178, 184, 255);

        // Text alignment. Vertical defaults to Middle so labels line up with
        // the text of neighbouring controls (buttons, checkboxes) in rows;
        // for auto-sized labels the box hugs the text and Middle == Top.
        TextAlignment horizontalAlign = TextAlignment::Left;
        VerticalAlignment verticalAlign = VerticalAlignment::Middle;
        // Word wrapping
        TextWrap wrap = TextWrap::WrapNone;
        // A word broken across lines (WrapChar, WrapWordChar) gets a hyphen
        // at the break; false leaves the text as written - a file name, a
        // code, an address.
        bool insertHyphens = true;
        // A single line (WrapNone) too wide for its box is drawn smaller, down
        // to this size, and cut with an ellipsis only if it does not fit then
        // either; 0: it is cut at its full size. The label asks for the room
        // of its full size all the same.
        float minFontSize = 0.f;
        // Height of each line in px (CSS line-height), the text centred in it;
        // 0: the font's own. A line holding a taller inline image still grows
        // to hold it.
        float lineHeightPx = 0.f;

        // Behind the selected text of a selectable label (the text area's
        // selection colour).
        Color selectionColor = Color(51, 153, 255, 100);

        // Text effects
        bool hasShadow = false;
        Color shadowColor = Color(0, 0, 0, 128);
        Point2Di shadowOffset = Point2Di(1, 1);

        // The theme's roles by the label's variant: ink (Body, Heading),
        // muted ink (Muted) or faint ink (Faint) - "label.muted",
        // "label.faint" and "label.heading" where a theme names them -
        // faint ink when disabled, the accent behind a selection, over a
        // base's own shape (font, alignment, wrap), or a default one
        static LabelStyle FromTheme(const UltraCanvasTheme& theme, const LabelStyle& base,
                                    LabelVariant variant = LabelVariant::Body);
        static LabelStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, LabelStyle()); }
        static LabelStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        static LabelStyle DefaultStyle() {
            return LabelStyle{};
        }

        static LabelStyle HeaderStyle();
        static LabelStyle SubHeaderStyle();
        static LabelStyle CaptionStyle();
        static LabelStyle StatusStyle();
    };

// ===== TEXT LINKS =====
    // A hyperlink inside the label's rendered text. Byte offsets refer to the
    // text as laid out (markup parsed, entities decoded) — the same indexing
    // that ITextLayout::XYToIndex reports.
    struct LabelTextLink {
        int startByte = 0;
        int endByte = 0;      // exclusive
        std::string href;
        // Clickable without showing it: no tooltip, and onLinkHovered is
        // told nothing (the HTML reader's <label> text, which acts on its
        // form control).
        bool quiet = false;
    };

    // An image flowing in the text, like a browser's inline <img>: it stands on
    // the line's baseline at the place of a U+FFFC placeholder character in
    // the rendered text, and the line grows to hold it. Wider than the line,
    // it is scaled down to fit, keeping its aspect ratio.
    // Where an inline image sits against the text of its line (CSS
    // vertical-align): standing on the baseline, centred on the x-height, its
    // top at the text's top, or its bottom at the text's bottom.
    enum class LabelInlineImageAlign { Baseline, Middle, Top, Bottom };

    // The box around an inline image, as CSS draws it around an inline <img>:
    // margins keep the text away, the background fills the border box, the
    // border is drawn inside it, and padding separates the picture from the
    // border. The picture is clipped to the rounded corners.
    struct LabelInlineImageBorder {
        float width = 0.f;
        Color color = Colors::Black;
        UCDashPattern dash;             // empty: solid
    };

    struct LabelInlineImageFrame {
        float marginTop = 0.f, marginRight = 0.f, marginBottom = 0.f, marginLeft = 0.f;
        float paddingTop = 0.f, paddingRight = 0.f, paddingBottom = 0.f, paddingLeft = 0.f;
        // Each side its own width, colour and dash (empty: solid).
        LabelInlineImageBorder borderTop, borderRight, borderBottom, borderLeft;
        float borderRadius = 0.f;           // of the border box's outer corners
        Color background = Colors::Transparent;

        // Everything the frame adds around the picture, across and down.
        float Horizontal() const {
            return marginLeft + marginRight + paddingLeft + paddingRight +
                   borderLeft.width + borderRight.width;
        }
        float Vertical() const {
            return marginTop + marginBottom + paddingTop + paddingBottom +
                   borderTop.width + borderBottom.width;
        }
        // One border all round.
        void SetBorders(float width, const Color& color) {
            borderTop = borderRight = borderBottom = borderLeft = LabelInlineImageBorder{ width, color, {} };
        }
        bool HasBorder() const {
            return borderTop.width > 0.f || borderRight.width > 0.f ||
                   borderBottom.width > 0.f || borderLeft.width > 0.f;
        }
    };

    struct LabelInlineImage {
        int   byteOffset = 0;       // of the U+FFFC placeholder in the rendered text
        float width = 0.f;          // display size in px (before any fit-to-line)
        float height = 0.f;
        std::shared_ptr<UCImage> image;
        LabelInlineImageAlign align = LabelInlineImageAlign::Baseline;
        // How the picture fills its box (CSS object-fit; Fill stretches it,
        // the CSS default) and where it sits when it does not (object-position).
        ImageFitMode  fit = ImageFitMode::Fill;
        ImagePosition position;
        LabelInlineImageFrame frame;   // none by default: the picture alone
    };

    // The box of an inline element in the text (CSS's inline box): its
    // background and border drawn around the bytes [startByte, endByte),
    // one piece per line, behind the text. The bytes hold its horizontal
    // padding and border as room (the HTML reader's U+FFFC placeholders), so
    // the box's sides fall at the room's outer edges; the vertical padding
    // reaches above and below the text without moving the lines, as in CSS.
    // When the element breaks across lines, the left border is on its first
    // piece and the right one on its last (box-decoration-break: slice).
    struct LabelTextBox {
        int startByte = 0;
        int endByte = 0;
        Color background = Colors::Transparent;
        LabelInlineImageBorder borderTop, borderRight, borderBottom, borderLeft;
        float paddingTop = 0.f, paddingBottom = 0.f;
        float borderRadius = 0.f;           // on a box that fits on one line
    };

// ===== LABEL COMPONENT =====
    class UltraCanvasLabel : public UltraCanvasUIElement {
    private:
        // ===== LABEL PROPERTIES =====
        std::string text;
        LabelStyle style;
        LabelVariant themeVariant = LabelVariant::Body;
        // A size / family set by SetFontSize or SetFont: ApplyTheme keeps them
        bool fontSizeByHand = false;
        bool fontFamilyByHand = false;
        // The size the text is drawn at where the full one is too wide
        // (style.minFontSize); 0: the style's.
        float fittedFontSize = 0.f;
        std::vector<LabelTextLink> textLinks;
        int hoveredLink = -1;
        bool showLinkTooltips = false;
        std::vector<LabelInlineImage> inlineImages;
        float inlineFitWidth = -1.f;   // line width the image shapes were sized for; -1 = none
        std::vector<float> inlineAscents;   // per image: its top above the baseline, as laid out
        std::vector<LabelTextBox> textBoxes;

        // ===== TEXT SELECTION =====
        std::shared_ptr<UltraCanvasTextSelection> textSelection;
        int selectionStart = 0, selectionEnd = 0;   // bytes of the rendered text; equal: none
        bool selectionDragging = false;
        // A link pressed in a selectable label: it opens on the release,
        // unless the press became a drag that selected something.
        std::string pressedLinkHref;
        // The last double-click, so a third press soon after takes the whole text.
        std::chrono::steady_clock::time_point lastDoubleClickTime{};
        Point2Di lastDoubleClickPoint;

        // ===== COMPUTED LAYOUT =====
        Rect2Di textArea;
        // The text's layout, kept while the text, the font, the wrap, the
        // alignment and the line height are the ones it was built with
        // (UltraCanvasTextLayoutCache); the inline images are not in the key,
        // and their setter resets it.
        UltraCanvasTextLayoutCache textLayout;
        // What `textLayout` measured, kept until it is rebuilt. A layout pass
        // asks a label for its size many times over - a table cell for its
        // narrowest, its natural and its final width, and again for every
        // flex box and scrollbar pass around it - and each answer shapes the
        // text anew: Pango drops its lines when the width changes.
        struct TextMeasures {
            float naturalWidth = -1.f;      // -1: not measured yet, here and below
            float naturalHeight = -1.f;
            float narrowestWidth = -1.f;    // the widest run that cannot break
            struct Wrapped { float width = -1.f; float height = 0.f; };
            std::array<Wrapped, 4> wrapped; // the last widths asked for
            size_t nextWrapped = 0;
        };
        TextMeasures measured;
        unsigned long textMeasurements = 0;
        // A one-character text centred on its ink (DrawTextCentredOnInk).
        UltraCanvasTextLayoutCache inkLayout;
        bool isMarkup = false;

        bool internalLayoutValid = false;
    public:
        // ===== ACCESSIBILITY =====
        // A label, named by its text (SetAccessibleName() replaces it).
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Label; }
        std::string GetAccessibleName() const override {
            return GetAccessibleNameOverride().empty() ? text : GetAccessibleNameOverride();
        }

        // ===== CONSTRUCTOR =====
        UltraCanvasLabel(const std::string &identifier, float x, float y, float w, float h,
                         const std::string &labelText = "");

        UltraCanvasLabel(const std::string &identifier, float w, float h, const std::string &labelText = "")
                : UltraCanvasLabel(identifier, -1, -1, w, h, labelText) {}

        UltraCanvasLabel(const std::string &identifier, const std::string &labelText)
                : UltraCanvasLabel(identifier, -1, -1, -1, -1, labelText) {}

        // One string alone is the IDENTIFIER, as on every element; the text
        // is empty until SetText. (Until 2.18.0 it was the text, and the
        // label had no identifier.) A label that has text and needs no name
        // is ("", text). scripts/check_label_identifiers.py refuses words
        // written here, and debugOutput names the ones it cannot see.
        explicit UltraCanvasLabel(const std::string &identifier = "")
                : UltraCanvasLabel(identifier, -1, -1, -1, -1, "") {
            WarnIfIdentifierReadsAsText("UltraCanvasLabel", identifier);
        }

        virtual ~UltraCanvasLabel();

        // ===== TEXT MANAGEMENT =====
        void SetText(const std::string &newText);

        const std::string &GetText() const {
            return text;
        }

        // ===== TEXT LINKS =====
        // Clickable byte ranges inside the rendered text; activation is
        // reported through onLinkActivated. Hit testing needs the text
        // layout, so it only works once the label has been rendered.
        void SetTextLinks(std::vector<LabelTextLink> links) {
            textLinks = std::move(links);
            hoveredLink = -1;
        }
        const std::vector<LabelTextLink> &GetTextLinks() const { return textLinks; }
        // Show the href of the text link under the pointer as a tooltip (off
        // by default: an app may show it in its status line instead).
        void SetShowLinkTooltips(bool show) { showLinkTooltips = show; }
        bool GetShowLinkTooltips() const { return showLinkTooltips; }
        // Index into GetTextLinks() of the link at a label-local point, or -1.
        int LinkIndexAtPoint(const Point2Di& localPoint);

        // ===== INLINE BOXES =====
        // Backgrounds and borders around byte ranges of the text (see
        // LabelTextBox), drawn in order: an enclosing box before the boxes
        // inside it.
        void SetTextBoxes(std::vector<LabelTextBox> boxes);
        const std::vector<LabelTextBox>& GetTextBoxes() const { return textBoxes; }
        // Where box `index` is drawn, label-local: one rectangle per line it
        // spans (its border box). Empty before the first layout.
        std::vector<Rect2Df> TextBoxPieces(size_t index);

        // ===== INLINE IMAGES =====
        // Images drawn at U+FFFC placeholders of the text (see LabelInlineImage).
        void SetInlineImages(std::vector<LabelInlineImage> images);
        const std::vector<LabelInlineImage>& GetInlineImages() const { return inlineImages; }
        // Where an inline image's picture is drawn (its content box),
        // label-local; empty before the first layout or for an index out of
        // range.
        Rect2Df InlineImageRect(size_t index);
        // The image's border box: its frame's background and border, inside
        // the margins.
        Rect2Df InlineImageBoxRect(size_t index);

        // ===== TEXT SELECTION =====
        // Lets the reader select the text and copy it: a drag selects, a
        // double-click takes a word and a triple-click the whole text; Ctrl+C
        // (or Ctrl+Insert) copies and Ctrl+A selects all. Off by default. In a
        // selectable label a text link opens when the button is released
        // without having dragged, so a drag that starts on a link selects.
        void SetSelectable(bool selectable);
        bool IsSelectable() const { return textSelection != nullptr; }
        // Joins a selection several labels share (UltraCanvasTextSelection),
        // so that a drag runs on from this label into the next ones; null
        // makes the label unselectable again. SetSelectable(true) gives the
        // label a selection of its own.
        void SetTextSelection(std::shared_ptr<UltraCanvasTextSelection> selection);
        const std::shared_ptr<UltraCanvasTextSelection>& GetTextSelection() const { return textSelection; }

        // The highlighted bytes of the rendered text (GetRenderedText()); an
        // end past the text stands for its end. The selection sets them; set
        // them directly to highlight a range from code.
        void SetSelectedRange(int startByte, int endByte);
        void ClearSelectedRange() { SetSelectedRange(0, 0); }
        bool HasSelectedRange() const { return selectionEnd > selectionStart; }
        int GetSelectionStart() const { return selectionStart; }
        int GetSelectionEnd() const { return selectionEnd; }
        // The highlighted text as a reader would copy it: pictures in the
        // text (their U+FFFC placeholders) and soft hyphens left out, a
        // no-break space as a plain space.
        std::string GetSelectedText();
        // The text as laid out - markup parsed, entities decoded: the bytes
        // the selection, link and image offsets count. Needs the text layout,
        // so a markup label not in a window yet answers "".
        std::string GetRenderedText();
        // The text position (a byte offset into GetRenderedText()) nearest a
        // label-local point: above the text its start, below it its end, left
        // or right of a line that line's start or end. -1 when the label has
        // no text layout yet.
        int TextIndexAtPoint(const Point2Df& localPoint);
        // The word around a byte offset of the rendered text: [first, second).
        std::pair<int, int> WordRangeAt(int byteIndex);

        // ===== STYLE MANAGEMENT =====
        void SetStyle(const LabelStyle &newStyle);
        const LabelStyle &GetStyle() const {
            return style;
        }

        // ===== CONVENIENCE STYLE SETTERS =====
        // A font set here is the label's own: ApplyTheme keeps it (the family
        // and the size with SetFont, the size with SetFontSize) while the
        // colours follow the theme, so a label with a size of its own does
        // not jump to the body size when the look changes. SetTextColor does
        // not stop the following: a theme change gives the variant's colour
        // again (SetThemeVariant chooses which). SetStyle replaces it all.
        void SetFont(const std::string &fontFamily, float fontSize = 12.0f, FontWeight weight = FontWeight::Normal);
        void SetFontSize(float fontSize);
        void SetFontWeight(const FontWeight w);
        void SetTextColor(const Color &color);
        void SetAlignment(TextAlignment horizontal, VerticalAlignment vertical = VerticalAlignment::Middle);
        void SetWrap(TextWrap wrap);
        // false: no hyphen where a word is broken across lines (LabelStyle::insertHyphens)
        void SetInsertHyphens(bool insert);
        // Draws a single line too wide for its box smaller, down to `fontSize`,
        // before cutting it; 0: never smaller (LabelStyle::minFontSize)
        void SetMinFontSize(float fontSize);
        // The size the text was last drawn at: the style's, or a smaller one
        // down to minFontSize.
        float GetShownFontSize() const { return fittedFontSize > 0.f ? fittedFontSize : style.fontStyle.fontSize; }
        void SetTextIsMarkup(bool markup);

        // ===== ENGINE-DRIVEN LAYOUT =====
        // Content-box size of the text. nullopt width → max-content width;
        // a definite width → height at that width (reflects wrapping). The
        // block layout adds padding/border and applies size.*/constraints.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;

        // Constraint-free: publishes intrinsic min/max-content via the
        // inherited `intrinsic` cache, in BORDER-BOX units (i.e. including
        // padding + border) to match what measured.* would return.
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;

        void InvalidateLayout() override;

        // The width the text takes on its own lines - its natural (max-content)
        // width, line breaks kept - in pixels, without padding or border. For
        // putting something right after the text rather than after the box,
        // which is usually wider: a copy button after a code, a badge after a
        // name. The text starts at GetBorderLeftWidth() + GetPaddingLeft() in a
        // left-aligned label. 0 for empty text, and before the label can reach
        // a render context (not yet in a window).
        float GetNaturalTextWidth();
        // How often the text was measured, for a test: a second layout pass
        // over an unchanged label measures nothing.
        unsigned long GetTextMeasurementCount() const { return textMeasurements; }

        // A size set by hand (SetSize, SetWidth, SetBounds) re-wraps and
        // re-fits the text as one the engine gives does.
        using UltraCanvasUIElement::SetBounds;
        void SetBounds(const Rect2Df& b) override;

        // Re-sync the cached text layout when the engine re-arranges us to a
        // new size (e.g. a window resize growing a grid/flex cell); otherwise
        // wrapped text keeps its previous wrap width.
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        void UpdateInternalLayout(IRenderContext *ctx);

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        // LabelStyle::FromTheme for the label's variant; a font size or
        // family set by hand (SetFontSize, SetFont) is kept
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        // The label's part in the window for the theme (Body unless set); a
        // following label re-styles at once
        void SetThemeVariant(LabelVariant variant) {
            themeVariant = variant;
            ApplyThemeIfFollowing();
        }
        LabelVariant GetThemeVariant() const { return themeVariant; }

        // A selectable label takes the keyboard focus when it is pressed - the
        // one its selection last pressed, so a page of them is a single stop
        // in the Tab order - and copies on Ctrl+C there.
        bool AcceptsFocus() const override;

        // A label with a click handler behaves like a hyperlink, so it reports
        // the hand/pointer cursor automatically (for text links only while
        // the pointer is over a link range); a selectable label shows the text
        // I-beam elsewhere. An explicit SetMouseCursor() (i.e. a non-Default
        // cursor) always takes precedence.
        UCMouseCursor GetMouseCursor() const override {
            if (mouseCursor == UCMouseCursor::Default &&
                (onClick || hoveredLink >= 0)) {
                return UCMouseCursor::Hand;
            }
            if (mouseCursor == UCMouseCursor::Default && textSelection) {
                return UCMouseCursor::Text;
            }
            return mouseCursor;
        }

        // ===== EVENT CALLBACKS =====
        std::function<void()> onClick;
        // Fired with LabelTextLink::href when a text link is clicked.
        std::function<void(const std::string&)> onLinkActivated;
        // Fired with a text link's href when the pointer comes onto it, and with
        // "" when it leaves the link (onto plain text, or out of the label) -
        // what a mail reader shows in its status line before the click.
        std::function<void(const std::string&)> onLinkHovered;
        std::function<void()> onHoverEnter;
        std::function<void()> onHoverLeave;
        std::function<void(const std::string&)> onTextChanged;

    protected:
        // Build the cached ITextLayout if missing and configure it with the
        // current font/wrap/alignment. Does NOT set explicit width — callers
        // (MeasureOwnContent / ComputeIntrinsicSizes) own that.
        // Returns true if the layout is now valid, false if no render context
        // is available (in which case callers should bail gracefully).
        //
        // `ctx` is the context the caller is about to draw into, and is used
        // in preference to the one reachable through the element's window.
        // They are the same object for a label in a window; they differ for a
        // label rendered into an offscreen surface, where the element has no
        // window to ask and only the caller knows the context.
        bool EnsureTextLayout(IRenderContext* ctx = nullptr);

    private:
        // Works out fittedFontSize for a content box `width` wide.
        void FitFontSize(IRenderContext* ctx, float width);

        // The display size of an inline image on a line `inlineFitWidth` wide.
        Size2Df InlineImageSize(const LabelInlineImage& image) const;
        void RenderTextBoxes(IRenderContext* ctx);
        // Natural (max-content) text width that keeps the natural line breaks.
        float NaturalTextWidth();
        // The three sizes a layout asks for, each measured once per text
        // layout (`measured`). EnsureTextLayout first.
        Size2Df NaturalTextSize();
        float NarrowestTextWidth();
        float WrappedTextHeight(float width);
        // The margin box an inline image reserves on its line, label-local.
        Rect2Df InlineImageMarginRect(size_t index);
        // Size the images for a line `width` wide (-1: unbounded); drops the
        // text layout when that changes an image's box, so it is rebuilt.
        void FitInlineImages(float width);
        // The selection's highlight, under the text (content-box coordinates).
        void RenderSelection(IRenderContext* ctx, int contentX, int contentY);
        // A selectable label's mouse and keyboard handling; false when the
        // event is not one it takes.
        bool HandleSelectionEvent(const UCEvent& event);
    };


// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasLabel>
    CreateLabel(const std::string &identifier, float x, float y, float w, float h,
                const std::string &text = "") {
        return std::make_shared<UltraCanvasLabel>(identifier, x, y, w, h, text);
    }

    inline std::shared_ptr<UltraCanvasLabel>
    CreateLabel(const std::string &identifier, float w, float h, const std::string &text = "") {
        return std::make_shared<UltraCanvasLabel>(identifier, 0, 0, w, h, text);
    }

    // One string is the identifier, as the constructor's.
    inline std::shared_ptr<UltraCanvasLabel> CreateLabel(const std::string &identifier) {
        return std::make_shared<UltraCanvasLabel>(identifier);
    }

    inline std::shared_ptr<UltraCanvasLabel> CreateLabel(const std::string &identifier,
                                                  const std::string &text) {
        return std::make_shared<UltraCanvasLabel>(identifier, text);
    }

// ===== BUILDER PATTERN =====
    class LabelBuilder {
    private:
        std::shared_ptr<UltraCanvasLabel> label;

    public:
        LabelBuilder(const std::string& identifier);

        LabelBuilder& SetText(const std::string& text);
        LabelBuilder& SetFont(const std::string& fontFamily, float fontSize = 12.0f);
        LabelBuilder& SetTextColor(const Color& color);
        LabelBuilder& SetBackgroundColor(const Color& color);
        LabelBuilder& SetAlignment(TextAlignment align);
        LabelBuilder& SetPadding(float padding);
        LabelBuilder& SetStyle(const LabelStyle& style);
        LabelBuilder& OnClick(std::function<void()> callback);

        std::shared_ptr<UltraCanvasLabel> Build() {
            return label;
        }
    };
} // namespace UltraCanvas
