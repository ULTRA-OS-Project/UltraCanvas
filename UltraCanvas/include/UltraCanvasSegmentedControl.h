// include/UltraCanvasSegmentedControl.h
// Segmented control component for mutually exclusive selection between options
// Version: 1.12.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.11.0 - SegmentedControlStyle::minFontSize: captions that do not fit are drawn
//                  smaller, down to that size, before they are shortened
// Version: 1.10.0 - SegmentedControlStyle::iconAbove: a segment's icon above its caption
// Version: 1.9.0 - SetSegmentBadge: a count chip after a segment's caption; Equal segments
//                  measure as wide as the widest content
// Version: 1.8.0 - Modern / Flat: the theme's accent, not the fixed blue
// Version: 1.7.0 - a one-character caption ("<", "+") is centred on its ink
// Version: 1.6.0 - SegmentedControlStyle::FromTheme, ApplyTheme: the control follows the theme;
//                  a SetStyle by hand stops the following
// Version: 1.5.0 - SetSegmentTooltip: each segment its own tooltip, switched as the pointer
//                 moves from segment to segment
// Version: 1.4.0 - SegmentedControlStyle::iconAsMask: line icons in the segment's text colour;
//                 an icon and a centred caption are centred together
// Version: 1.3.0 - SetSegmentTextColor: one segment's own text colour
// Version: 1.2.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <algorithm>
#include <set>

namespace UltraCanvas {

// ===== SEGMENTED CONTROL ENUMS =====

    enum class SegmentWidthMode {
        Equal,        // All segments have equal width
        FitContent,   // Segments sized to fit their content
        Custom        // Custom width per segment
    };

    enum class SegmentSelectionMode {
        Single,       // Only one segment can be selected at a time (default)
        Multiple,     // Multiple segments can be selected simultaneously
        Toggle        // Each segment acts as an independent toggle
    };
// ===== SEGMENT DATA STRUCTURE =====

    struct SegmentData {
        std::string text;
        std::string iconPath;
        bool enabled = true;
        TextAlignment alignment;
        std::unique_ptr<ITextLayout> textLayout;
        // A one-character caption ("<", "+") centred on its ink
        // (DrawTextCentredOnInk); the segment owns it as it owns textLayout.
        UltraCanvasTextLayoutCache inkLayout;
        double customWidth = 0.0f;  // Used when SegmentWidthMode::Custom
        // The segment's own text colour while it is not selected; alpha 0
        // (the default) uses the style's normal / hover text colour.
        Color textColor = Colors::Transparent;
        // The segment's own tooltip; "" (the default) shows the control's.
        std::string tooltip;
        // A chip after the caption ("12"); "" (the default) draws none.
        std::string badge;

        SegmentData() = default;
        SegmentData(const std::string& txt, TextAlignment al) : text(txt), alignment(al) {}
        SegmentData(const std::string& txt, const std::string& icon, TextAlignment al)
                : text(txt), iconPath(icon), alignment(al) {}

        bool HasIcon() const { return !iconPath.empty(); }
        bool HasText() const { return !text.empty(); }
    };

// ===== SEGMENTED CONTROL APPEARANCE =====

    struct SegmentedControlStyle {
        // Colors for different states
        Color normalColor = Colors::ButtonFace;
        Color selectedColor = Colors::Selection;
        Color hoverColor = Colors::SelectionHover;
        Color disabledColor = Colors::ControlDisabled;

        Color normalTextColor = Colors::TextDefault;
        Color selectedTextColor = Colors::White;
        Color hoverTextColor = Colors::TextDefault;
        Color disabledTextColor = Colors::TextDisabled;

        Color borderColor = Colors::ButtonShadow;
        double borderWidth = 1.0f;

        Color separatorColor = Color(200, 200, 200, 255);
        double separatorWidth = 1.0f;

        // Layout
        double cornerRadius = ThemeRadius::Control;   // or a number of pixels
        int paddingHorizontal = 10;
        int paddingVertical = 6;
        int iconSpacing = 6;
        int segmentSpacing = 0;  // Space between segments (usually 0 for bordered style)

        // Typography
        std::string fontFamily;
        float fontSize = 12.0f;
        FontWeight fontWeight = FontWeight::Normal;
        // Where the control is narrower than its captions need (a tool panel,
        // a longer language), they are all drawn smaller to fit, down to this
        // size, and only then shortened with an ellipsis. 0: never smaller.
        float minFontSize = 0.0f;

        // The theme's roles: the raised surface for a segment at rest, the
        // accent with text on it for the selected one, the hover fill, the
        // panel disabled, the control border and hairline separators; the
        // interface font at the body size - over a base's own shape
        // (padding, radius, icons, weight), or a default one
        static SegmentedControlStyle FromTheme(const UltraCanvasTheme& theme, const SegmentedControlStyle& base);
        static SegmentedControlStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, SegmentedControlStyle()); }
        static SegmentedControlStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // Animation
        bool enableAnimation = false;
        double animationDuration = 0.15f;

        // Icons
        int iconSize = 16;
        // Draw each icon as a mask in its segment's text colour (white on the
        // selected segment, grey when disabled), for one-colour line icons;
        // false draws the icon's own colours.
        bool iconAsMask = false;
        // A segment's icon above its caption instead of beside it, the two
        // centred across the segment (iconSpacing is then the gap between
        // them, and the control as tall as both): a choice shown as a small
        // picture with its name under it. A segment with only an icon or
        // only a caption is drawn as ever.
        bool iconAbove = false;

        static SegmentedControlStyle Default() {
            return SegmentedControlStyle();
        }

        static SegmentedControlStyle Modern() {
            SegmentedControlStyle style;
            style.normalColor = Color(255, 255, 255, 0);
            style.selectedColor = Color(255, 255, 255, 255);
            style.hoverColor = Color(255, 255, 255, 128);
            const Color accent = UltraCanvasTheme::Current().roles.accent;
            style.borderColor = accent;
            style.normalTextColor = accent;
            style.selectedTextColor = accent;
            style.borderWidth = 1.0f;
            return style;
        }

        static SegmentedControlStyle Flat() {
            SegmentedControlStyle style;
            style.normalColor = Colors::Transparent;
            const ThemeRoles& r = UltraCanvasTheme::Current().roles;
            style.selectedColor = r.accent;
            style.selectedTextColor = r.onAccent;
            style.hoverColor = r.accent.WithAlpha(64);
            style.borderWidth = 0.0f;
            style.separatorWidth = 0.0f;
            style.segmentSpacing = 4;
            return style;
        }

        static SegmentedControlStyle Bar() {
            SegmentedControlStyle style;
            style.separatorWidth = 0.0f;
            return style;
        }
    };

// ===== MAIN SEGMENTED CONTROL CLASS =====

    class UltraCanvasSegmentedControl : public UltraCanvasUIElement {
    private:
        // Segments
        std::vector<SegmentData> segments;
// Selection state
        SegmentSelectionMode selectionMode = SegmentSelectionMode::Single;

        std::set<int> selectedIndices;  // For multiple selection mode
        int selectedIndex = -1;  // For single selection mode
        int hoveredIndex = -1;
        int pressedIndex = -1;

        // Appearance
        SegmentedControlStyle style;
        SegmentWidthMode widthMode = SegmentWidthMode::Equal;

        // Layout cache
        std::vector<Rect2Di> segmentRects;
        bool layoutDirty = true;
        // The captions' size as drawn: style.fontSize, or a smaller one down
        // to style.minFontSize where they would not fit; 0: not worked out.
        float shownFontSize = 0.0f;

        // Animation
        float selectionAnimationProgress = 1.0f;
        int animationFromIndex = -1;
        int animationToIndex = -1;
        std::chrono::steady_clock::time_point animationStartTime;

    public:
        // ===== CONSTRUCTORS =====
        UltraCanvasSegmentedControl(const std::string &identifier, float x, float y, float w, float h)
                : UltraCanvasUIElement(identifier, x, y, w, h) {

            mouseCursor = UCMouseCursor::Hand;
            ApplyThemeIfFollowing();
        }

        UltraCanvasSegmentedControl(const std::string &identifier, float w, float h)
                : UltraCanvasSegmentedControl(identifier, -1, -1, w, h) {}

        explicit UltraCanvasSegmentedControl(const std::string &identifier)
                : UltraCanvasSegmentedControl(identifier, -1, -1, -1, -1) {}

        bool AcceptsFocus() const override { return true; }

        // ===== SEGMENT MANAGEMENT =====

        int AddSegment(const std::string &text, TextAlignment alignment = TextAlignment::Center);
        int AddSegment(const std::string &text, const std::string &iconPath, TextAlignment alignment = TextAlignment::Center);
        int InsertSegment(int index, const std::string &text, TextAlignment alignment=TextAlignment::Center);
        void RemoveSegment(int index);
        void ClearSegments();

        int GetSegmentCount() const {
            return static_cast<int>(segments.size());
        }

        // ===== SEGMENT PROPERTIES =====

        void SetSegmentText(int index, const std::string &text);
        std::string GetSegmentText(int index) const;

        void SetSegmentIcon(int index, const std::string &iconPath);
        void SetSegmentEnabled(int index, bool enabled);
        // A text colour for one segment while it is not selected (a warning
        // option in red, say); selected, it takes selectedTextColor like the
        // rest. Colors::Transparent restores the style's colours.
        void SetSegmentTextColor(int index, const Color& color);
        // A tooltip for one segment - an icon-only segment naming itself. It
        // shows while the pointer is over that segment and changes as the
        // pointer moves to the next; a segment without one shows the
        // control's own (SetTooltip). "" removes it.
        void SetSegmentTooltip(int index, const std::string& text);
        std::string GetSegmentTooltip(int index) const;
        // A small chip after one segment's caption - a count, as a mail
        // folder's tab shows its messages: a pill in the segment's text
        // colour, faint, with the text in that colour, so it reads on the
        // selected segment as on the others. The segment widens by it. ""
        // removes it.
        void SetSegmentBadge(int index, const std::string& text);
        std::string GetSegmentBadge(int index) const;
        bool IsSegmentEnabled(int index) const;
        void SetSegmentWidth(int index, float width);

        // ===== SELECTION =====

        void SetSelectionMode(SegmentSelectionMode mode);
        SegmentSelectionMode GetSelectionMode() const { return selectionMode; }

        // ===== SINGLE SELECTION (Legacy compatibility) =====

        void SetSelectedIndex(int index);
        int GetSelectedIndex() const;
        std::string GetSelectedText() const;

        // ===== MULTIPLE SELECTION =====

        void SetSelectedIndices(const std::vector<int>& indices);
        std::vector<int> GetSelectedIndices() const;

        void SelectSegment(int index, bool select = true);
        void ToggleSegmentSelection(int index);
        bool IsSegmentSelected(int index) const;

        void SelectAll();
        void DeselectAll();

        std::vector<std::string> GetSelectedTexts() const;

        void SetAllowNoSelection(bool allow);

        // ===== STYLING =====
        void SetStyle(SegmentedControlStyle newStyle);
        SegmentedControlStyle GetStyle() const { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(SegmentedControlStyle::FromTheme(theme, style)); }

        void SetWidthMode(SegmentWidthMode mode);
        SegmentWidthMode GetWidthMode() const { return widthMode; }

        // ===== RENDERING =====

        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // CSS layout: publish the control's preferred content-box size from its
        // segment content, and place the per-segment rects in Arrange (local
        // coordinates). The engine owns finalBounds.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent &event) override;

        // ===== CALLBACKS =====

        std::function<void(int)> onSegmentSelected;      // Called when selection changes
        std::function<void(const std::vector<int>&)> onSelectionChanged;  // Called when selection changes (multiple mode)
        std::function<void(int)> onSegmentClick;         // Called when segment is clicked
        std::function<void(int)> onSegmentHover;         // Called when segment is hovered

    private:
        bool allowNoSelection = false;

        bool CanDeselectSegment(int index) const;
        bool CanSelectSegment(int index) const;

        // ===== LAYOUT CALCULATION =====

        void CalculateLayout(IRenderContext *ctx);
        int CalculateSegmentContentWidth(IRenderContext *ctx, SegmentData &segment);
        // The chip's size (0 x 0 without one) and its drawing
        Size2Dd BadgeSize(IRenderContext *ctx, const SegmentData &segment);
        void DrawBadge(IRenderContext *ctx, const SegmentData &segment, double x, double centreY,
                       const Color &textColor, bool selected);
        // Content-box preferred size (sum of segment content widths + spacing;
        // height from text/icon + vertical padding), excluding border. Used by
        // MeasureOwnContent / ComputeIntrinsicSizes.
        Size2Df MeasureContentSize(IRenderContext* rc);
        // The captions at that size from here on; their layouts are made anew.
        void ShowFontSize(float size);
        ITextLayout* GetOrCreateTextLayout(IRenderContext* ctx, SegmentData& segment);

        // ===== RENDERING HELPERS =====

        void RenderSegments(IRenderContext *ctx);
        void RenderSegment(IRenderContext *ctx, int index);

        // ===== ANIMATION =====

        void UpdateAnimation();

        // ===== EVENT HANDLERS =====

        bool HandleMouseDown(const UCEvent &event);
        bool HandleMouseUp(const UCEvent &event);
        bool HandleMouseMove(const UCEvent &event);
        bool HandleKeyDown(const UCEvent &event);

        int GetSegmentAtPosition(int x, int y) const;
        // The tooltip for the segment under the pointer: the segment's own,
        // else the control's; a tooltip already up or pending switches to it.
        void UpdateSegmentTooltip(const UCEvent& event, int index);
        std::string controlTooltip;   // the control's own, kept while a segment's shows
        bool controlTooltipKept = false;
        std::string lastSegmentTooltip;  // what UpdateSegmentTooltip last set
    };
// ===== FACTORY FUNCTIONS =====

    inline std::shared_ptr<UltraCanvasSegmentedControl> CreateSegmentedControl(
            const std::string& identifier, float x, float y, float w, float h) {
        return UltraCanvasUIElementFactory::Create<UltraCanvasSegmentedControl>(
                identifier, x, y, w, h
        );
    }

    inline std::shared_ptr<UltraCanvasSegmentedControl> CreateSegmentedControl(
            const std::string& identifier, const Rect2Di& bounds) {
        return CreateSegmentedControl(
                identifier, bounds.x, bounds.y, bounds.width, bounds.height
        );
    }

// ===== BUILDER PATTERN =====

    class SegmentedControlBuilder {
    private:
        std::shared_ptr<UltraCanvasSegmentedControl> control;

    public:
        SegmentedControlBuilder(const std::string& identifier, float x, float y, float w, float h) {
            control = CreateSegmentedControl(identifier, x, y, w, h);
        }

        SegmentedControlBuilder& AddSegment(const std::string& text) {
            control->AddSegment(text);
            return *this;
        }

        SegmentedControlBuilder& AddSegment(const std::string& text, const std::string& icon) {
            control->AddSegment(text, icon);
            return *this;
        }

        SegmentedControlBuilder& SetStyle(SegmentedControlStyle style) {
            control->SetStyle(style);
            return *this;
        }

        SegmentedControlBuilder& SetWidthMode(SegmentWidthMode mode) {
            control->SetWidthMode(mode);
            return *this;
        }

        SegmentedControlBuilder& SetSelectedIndex(int index) {
            control->SetSelectedIndex(index);
            return *this;
        }

        SegmentedControlBuilder& AllowNoSelection(bool allow) {
            control->SetAllowNoSelection(allow);
            return *this;
        }

        SegmentedControlBuilder& OnSegmentSelected(std::function<void(int)> callback) {
            control->onSegmentSelected = callback;
            return *this;
        }

        SegmentedControlBuilder& OnSegmentClick(std::function<void(int)> callback) {
            control->onSegmentClick = callback;
            return *this;
        }

        std::shared_ptr<UltraCanvasSegmentedControl> Build() {
            return control;
        }
    };

} // namespace UltraCanvas
