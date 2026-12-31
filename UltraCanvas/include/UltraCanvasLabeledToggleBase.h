// UltraCanvasLabeledToggleBase.h
// Abstract base for labeled toggle controls (checkbox, radio, switch).
// Owns label/layout/event/state plumbing; subclasses provide indicator drawing.
// Version: 1.5.0 - focusRingWidth 0 is the theme's; FocusRingWidth, GetIndicatorCornerRadius
// Version: 1.4.0 - SetLabelWrap: a label longer than the toggle is wide wraps onto more lines
// Version: 1.3.0 - LabeledToggleVisualStyle::FromTheme: the label, the focus ring and the body font from the theme
// Version: 1.2.0 - toggles take the keyboard focus (Tab reaches them, Space activates
//                 them, a click focuses them); SetAcceptsFocus(false) opts one out
// Version: 1.1.0 - a checkbox to screen readers: name, toggle state and action
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include <string>
#include <functional>

namespace UltraCanvas {

// ===== TOGGLE STATE =====
    enum class CheckedState {
        Unchecked,
        Checked,
        Indeterminate  // Only checkbox uses this; radio/switch clamp to Unchecked.
    };

// ===== SHARED LABEL/FOCUS/FONT VISUAL FIELDS =====
    struct LabeledToggleVisualStyle {
        // Text appearance
        Color textColor = Colors::TextDefault;
        Color textHoverColor = Colors::TextDefault;
        Color textDisabledColor = Colors::TextDisabled;

        // Layout
        int textSpacing = 6;  // Space between indicator and label

        // Text styling
        std::string fontFamily = "Arial";
        float fontSize = 12.0f;
        FontWeight fontWeight = FontWeight::Normal;

        // Focus ring
        bool hasFocusRing = true;
        Color focusRingColor = Colors::Selection;
        // 0: the focus line's width in the theme (ThemeShape::focusWidth)
        float focusRingWidth = 0.0f;
        float FocusRingWidth() const {
            return focusRingWidth > 0.0f ? focusRingWidth : UltraCanvasTheme::Current().shape.focusWidth;
        }

        // The theme's roles for the label and the focus ring - ink, faint
        // ink disabled, the focus colour at half alpha - and its interface
        // font at the body size, over a base's own shape (spacing, weight,
        // flags); the checkbox, the radio and the switch start from it
        static LabeledToggleVisualStyle FromTheme(const UltraCanvasTheme& theme, const LabeledToggleVisualStyle& base) {
            LabeledToggleVisualStyle s = base;
            const ThemeRoles& r = theme.roles;
            const FontStyle body = theme.Font(ThemeTextRole::Body);
            s.fontFamily = body.fontFamily;
            s.fontSize = static_cast<float>(body.fontSize);
            s.textColor = r.ink;
            s.textHoverColor = r.ink;
            s.textDisabledColor = r.inkFaint;
            s.focusRingColor = r.focus;
            return s;
        }
    };

// ===== ABSTRACT BASE =====
    class UltraCanvasLabeledToggleBase : public UltraCanvasUIElement {
    protected:
        // Core state
        std::string text;
        CheckedState checkState = CheckedState::Unchecked;
        bool acceptsFocus = true;
        bool labelWrap = false;          // SetLabelWrap
        bool labelWrapped = false;       // the label takes more than one line now

        // Layout
        bool layoutDirty = true;
        Rect2Df indicatorRect;  // Position+size of the visual indicator (box, circle, or track)
        Rect2Df textRect;
        Rect2Df totalBounds;

        // Helpers
        void CalculateLayout(IRenderContext* ctx);
        // Measures the natural content size (indicator + spacing + label). Measure
        // only — must not mutate this element's size (the block measure owns that).
        // `availableWidth` > 0: the content width it has, at which a wrapping
        // label (SetLabelWrap) breaks into lines.
        Size2Df MeasureContentSize(IRenderContext* ctx, float availableWidth = -1.0f) const;
        void DrawLabel(IRenderContext* ctx);

        // Subclass hooks
        virtual void DrawIndicator(IRenderContext* ctx) = 0;
        virtual Size2Df GetIndicatorSize() const = 0;
        virtual void OnActivate() = 0;
        virtual const LabeledToggleVisualStyle& GetBaseVisualStyle() const = 0;
        virtual void DrawFocusRingShape(IRenderContext* ctx);  // Default: rectangle around indicator.
        virtual float GetIndicatorCornerRadius() const { return 0.0f; }   // ... along these corners of it

    public:
        UltraCanvasLabeledToggleBase(const std::string& identifier,
                                     float x, float y, float w, float h,
                                     const std::string& labelText);
        virtual ~UltraCanvasLabeledToggleBase() = default;

        // ===== STATE =====
        void SetChecked(bool checked);
        bool IsChecked() const { return checkState == CheckedState::Checked; }

        virtual void SetCheckState(CheckedState state);
        CheckedState GetCheckState() const { return checkState; }

        virtual void Toggle();

        // ===== TEXT/LAYOUT =====
        void SetText(const std::string& labelText);
        std::string GetText() const { return text; }
        // Whether the label wraps onto more lines when the toggle is narrower
        // than it - a long caption, or a translation longer than the English.
        // Off (one line, as before) unless set. Give such a toggle a width
        // (or let its container stretch it) and an Auto height: it grows a
        // line at a time, and the box, dot or track sits level with the
        // label's first line.
        void SetLabelWrap(bool wrap);
        bool GetLabelWrap() const { return labelWrap; }

        // ===== ACCESSIBILITY =====
        // A checkbox (radio button, switch: see the subclasses), named by
        // SetAccessibleName() or its label, with its checked state. A screen
        // reader's action activates it as a click does.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::CheckBox; }
        std::string GetAccessibleName() const override;
        AccessibleToggleState GetAccessibleToggleState() const override;
        std::string GetAccessibleActionName() const override { return "toggle"; }
        bool DoAccessibleAction() override;

        // ===== LAYOUT (CSS Measure/Arrange) =====
        // Toggles have intrinsic size (indicator + spacing + label); we report it
        // as a content box via MeasureOwnContent (Button pattern) and position our
        // sub-rects in Arrange. For content sizing, leave size.width/height = Auto
        // (the default); an explicit size wins per normal CSS.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // ===== FOCUS =====
        // A toggle takes the keyboard focus like a button: Tab reaches it, a
        // click focuses it, and Space then activates it. Enter is left to the
        // window, so in a dialog it still presses the default button.
        bool AcceptsFocus() const override { return acceptsFocus; }
        void SetAcceptsFocus(bool accept) { acceptsFocus = accept; }

        // ===== RENDER/EVENT =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;

        // ===== CALLBACKS =====
        std::function<void(CheckedState oldState, CheckedState newState)> onStateChanged;
        std::function<void()> onChecked;
        std::function<void()> onUnchecked;
        std::function<void()> onIndeterminate;
    };

} // namespace UltraCanvas
