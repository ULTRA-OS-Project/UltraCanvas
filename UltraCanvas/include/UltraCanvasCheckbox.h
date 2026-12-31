// UltraCanvasCheckbox.h
// Interactive checkbox component with multiple states and customizable appearance.
// Visual variants only (Standard/Rounded/Material). Radio and Switch are now
// separate classes — see UltraCanvasRadio.h and UltraCanvasSwitch.h.
// Version: 2.6.0 - cornerRadius is the theme's (ThemeRadius::Mark) unless a number is set, in the Standard
//   style too
// Version: 2.5.0 - SetFont / SetFontSize: a family and size set by hand, kept when the theme changes
// Version: 2.4.0 - one string is the identifier, as on every element (it was the label's text)
// Version: 2.3.0 - CheckboxVisualStyle::FromTheme, ApplyTheme: the checkbox follows the theme;
//                  a SetVisualStyle by hand stops the following
// Version: 2.2.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasLabeledToggleBase.h"
#include <memory>

namespace UltraCanvas {

// ===== CHECKBOX VISUAL VARIANT =====
    enum class CheckboxStyle {
        Standard,   // The theme's corners for a mark (CheckboxVisualStyle::cornerRadius)
        Rounded,    // Rounded corners, under the square look too
        Material    // Material Design (rounded with material colors)
    };

// ===== CHECKBOX VISUAL STYLE =====
    struct CheckboxVisualStyle {
        LabeledToggleVisualStyle base;

        // Box appearance
        Color boxColor = Colors::ButtonFace;
        Color boxBorderColor = Colors::ButtonShadow;
        Color boxHoverColor = Colors::SelectionHover;
        Color boxPressedColor = Color(204, 228, 247, 255);
        // Lighter than boxColor, and the border lighter than boxBorderColor:
        // a switch that cannot be used recedes, it does not stand out.
        Color boxDisabledColor = Colors::ControlDisabled;
        Color boxBorderDisabledColor = Colors::ControlDisabledBorder;

        // Checkmark appearance
        Color checkmarkColor = Colors::TextDefault;
        Color checkmarkHoverColor = Colors::TextDefault;
        Color checkmarkDisabledColor = Colors::TextDisabled;

        // Layout
        float boxSize = 16.0f;
        float borderWidth = 1.0f;
        float cornerRadius = ThemeRadius::Mark;   // or a number of pixels
        float checkmarkThickness = 2.0f;

        // The theme's roles: the well for the box with the control border,
        // the hover and pressed fills, the panel disabled; the mark in the
        // accent (the element role "checkbox.mark" where a theme names it);
        // the label from LabeledToggleVisualStyle::FromTheme - over a base's
        // own shape (sizes, radius, thickness), or a default one
        static CheckboxVisualStyle FromTheme(const UltraCanvasTheme& theme, const CheckboxVisualStyle& base);
        static CheckboxVisualStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, CheckboxVisualStyle()); }
        static CheckboxVisualStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== CHECKBOX =====
    class UltraCanvasCheckbox : public UltraCanvasLabeledToggleBase {
    private:
        CheckboxStyle style = CheckboxStyle::Standard;
        CheckboxVisualStyle visualStyle;
        bool allowIndeterminate = false;

        Color GetCurrentBoxColor() const;
        Color GetCurrentBoxBorderColor() const;
        Color GetCurrentCheckmarkColor() const;

        void DrawCheckmark(IRenderContext* ctx);
        void DrawIndeterminateMark(IRenderContext* ctx);

    protected:
        bool fontSizeByHand = false;     // SetFont / SetFontSize: ApplyTheme keeps them
        bool fontFamilyByHand = false;
        void DrawIndicator(IRenderContext* ctx) override;
        float GetIndicatorCornerRadius() const override;
        Size2Df GetIndicatorSize() const override { return {visualStyle.boxSize, visualStyle.boxSize}; }
        void OnActivate() override { Toggle(); }
        const LabeledToggleVisualStyle& GetBaseVisualStyle() const override { return visualStyle.base; }

    public:
        // ===== CONSTRUCTORS =====
        UltraCanvasCheckbox(const std::string& identifier,
                            float x, float y, float w, float h,
                            const std::string& labelText = "");

        UltraCanvasCheckbox(const std::string& identifier,
                            float w, float h,
                            const std::string& labelText = "")
            : UltraCanvasCheckbox(identifier, -1, -1, w, h, labelText) {}

        UltraCanvasCheckbox(const std::string& identifier, const std::string& labelText)
            : UltraCanvasCheckbox(identifier, -1, -1, -1, -1, labelText) {}

        // One string alone is the IDENTIFIER, as on every element; the text
        // is empty until SetText. (It was the text until 2.4.0.) The text goes
        // second: ("WrapLines", Tr("Wrap long lines")), or ("", text).
        explicit UltraCanvasCheckbox(const std::string& identifier = "")
            : UltraCanvasCheckbox(identifier, -1, -1, -1, -1, "") {
            WarnIfIdentifierReadsAsText("UltraCanvasCheckbox", identifier);
        }

        ~UltraCanvasCheckbox() override = default;

        // ===== STATE =====
        // Three-state cycle when allowIndeterminate is enabled.
        void Toggle() override;

        void SetIndeterminate(bool indeterminate);
        bool IsIndeterminate() const { return checkState == CheckedState::Indeterminate; }

        void SetAllowIndeterminate(bool allow) { allowIndeterminate = allow; }
        bool GetAllowIndeterminate() const { return allowIndeterminate; }

        // ===== APPEARANCE =====
        void SetStyle(CheckboxStyle newStyle) { style = newStyle; layoutDirty = true; InvalidateLayout(); RequestRedraw(); }
        CheckboxStyle GetStyle() const { return style; }

        void SetVisualStyle(const CheckboxVisualStyle& s) { StyleSetByHand(); visualStyle = s; layoutDirty = true; InvalidateLayout(); RequestRedraw(); }
        CheckboxVisualStyle& GetVisualStyle() { return visualStyle; }
        const CheckboxVisualStyle& GetVisualStyle() const { return visualStyle; }
        // The theme's look, with a font family or size set by hand (SetFont,
        // SetFontSize) kept.
        void ApplyTheme(const UltraCanvasTheme& theme) override;

        void SetBoxSize(float size) { visualStyle.boxSize = size; layoutDirty = true; InvalidateLayout(); RequestRedraw(); }
        float GetBoxSize() const { return visualStyle.boxSize; }

        void SetColors(const Color& box, const Color& checkmark, const Color& text);
        // The label's font, kept when the theme changes while the colours
        // still follow it - as a label's.
        void SetFont(const std::string& family, float size, FontWeight weight = FontWeight::Normal);
        void SetFontSize(float size);

        // ===== FACTORY =====
        static std::shared_ptr<UltraCanvasCheckbox> CreateCheckbox(
                const std::string& identifier,
                float x, float y, float w, float h,
                const std::string& text = "",
                bool checked = false);
    };

} // namespace UltraCanvas
