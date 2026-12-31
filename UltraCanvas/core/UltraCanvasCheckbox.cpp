// UltraCanvasCheckbox.cpp
// Checkbox indicator rendering and three-state toggle logic.
// Version: 2.3.0 - the box has the theme's corners for a mark, and its focus line runs along them
// Version: 2.2.0 - SetFont / SetFontSize kept through ApplyTheme
// Version: 2.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasCheckbox.h"
#include <algorithm>

namespace UltraCanvas {

    UltraCanvasCheckbox::UltraCanvasCheckbox(const std::string& identifier,
                                             float x, float y, float w, float h,
                                             const std::string& labelText)
            : UltraCanvasLabeledToggleBase(identifier, x, y, w, h, labelText) {
        ApplyThemeIfFollowing();
    }

    void UltraCanvasCheckbox::Toggle() {
        switch (checkState) {
            case CheckedState::Unchecked:
                SetCheckState(CheckedState::Checked);
                break;
            case CheckedState::Checked:
                SetCheckState(allowIndeterminate ? CheckedState::Indeterminate
                                                 : CheckedState::Unchecked);
                break;
            case CheckedState::Indeterminate:
                SetCheckState(CheckedState::Unchecked);
                break;
        }
    }

    void UltraCanvasCheckbox::SetIndeterminate(bool indeterminate) {
        if (allowIndeterminate) {
            SetCheckState(indeterminate ? CheckedState::Indeterminate : CheckedState::Unchecked);
        }
    }

    void UltraCanvasCheckbox::SetColors(const Color& box, const Color& checkmark, const Color& text) {
        visualStyle.boxColor = box;
        visualStyle.checkmarkColor = checkmark;
        visualStyle.base.textColor = text;
        RequestRedraw();
    }

    void UltraCanvasCheckbox::ApplyTheme(const UltraCanvasTheme& theme) {
        CheckboxVisualStyle themed = CheckboxVisualStyle::FromTheme(theme, visualStyle);
        if (fontSizeByHand) themed.base.fontSize = visualStyle.base.fontSize;
        if (fontFamilyByHand) themed.base.fontFamily = visualStyle.base.fontFamily;
        SetVisualStyle(themed);
    }

    void UltraCanvasCheckbox::SetFont(const std::string& family, float size, FontWeight weight) {
        if (!IsApplyingTheme()) fontFamilyByHand = fontSizeByHand = true;
        visualStyle.base.fontFamily = family;
        visualStyle.base.fontSize = size;
        visualStyle.base.fontWeight = weight;
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasCheckbox::SetFontSize(float size) {
        if (!IsApplyingTheme()) fontSizeByHand = true;
        visualStyle.base.fontSize = size;
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

    Color UltraCanvasCheckbox::GetCurrentBoxColor() const {
        switch (GetPrimaryState()) {
            case ElementState::Disabled: return visualStyle.boxDisabledColor;
            case ElementState::Pressed:  return visualStyle.boxPressedColor;
            case ElementState::Hovered:  return visualStyle.boxHoverColor;
            default:                     return visualStyle.boxColor;
        }
    }

    Color UltraCanvasCheckbox::GetCurrentCheckmarkColor() const {
        switch (GetPrimaryState()) {
            case ElementState::Disabled: return visualStyle.checkmarkDisabledColor;
            case ElementState::Hovered:  return visualStyle.checkmarkHoverColor;
            default:                     return visualStyle.checkmarkColor;
        }
    }

    float UltraCanvasCheckbox::GetIndicatorCornerRadius() const {
        const float radius = ThemeCorners(visualStyle.cornerRadius, visualStyle.boxSize, visualStyle.boxSize);
        return style == CheckboxStyle::Standard ? radius : std::max(radius, 2.0f);
    }

    Color UltraCanvasCheckbox::GetCurrentBoxBorderColor() const {
        return GetPrimaryState() == ElementState::Disabled
                       ? visualStyle.boxBorderDisabledColor
                       : visualStyle.boxBorderColor;
    }

    void UltraCanvasCheckbox::DrawIndicator(IRenderContext* ctx) {
        // The border greys with the face: leaving it at full strength kept
        // the heaviest line on a disabled switch, which is what made greyed
        // switches read as stronger than live ones.
        ctx->DrawFilledRectangle(indicatorRect,
                                 GetCurrentBoxColor(),
                                 visualStyle.borderWidth,
                                 GetCurrentBoxBorderColor(),
                                 GetIndicatorCornerRadius());

        if (checkState == CheckedState::Checked) {
            DrawCheckmark(ctx);
        } else if (checkState == CheckedState::Indeterminate) {
            DrawIndeterminateMark(ctx);
        }
    }

    void UltraCanvasCheckbox::DrawCheckmark(IRenderContext* ctx) {
        Color color = GetCurrentCheckmarkColor();

        float cx = indicatorRect.x + indicatorRect.width / 2.0f;
        float cy = indicatorRect.y + indicatorRect.height / 2.0f;
        float size = indicatorRect.width * 0.7f;

        float x1 = cx - size * 0.35f;
        float y1 = cy;
        float x2 = cx - size * 0.1f;
        float y2 = cy + size * 0.25f;
        float x3 = cx + size * 0.35f;
        float y3 = cy - size * 0.25f;

        ctx->SetStrokeWidth(visualStyle.checkmarkThickness);
        ctx->SetStrokePaint(color);
        ctx->ClearPath();
        ctx->MoveTo(x1, y1);
        ctx->LineTo(x2, y2);
        ctx->LineTo(x3, y3);
        ctx->Stroke();
    }

    void UltraCanvasCheckbox::DrawIndeterminateMark(IRenderContext* ctx) {
        Color color = GetCurrentCheckmarkColor();
        float margin = indicatorRect.width * 0.25f;
        float y = indicatorRect.y + indicatorRect.height / 2.0f;
        Rect2Df lineRect(indicatorRect.x + margin,
                         y - visualStyle.checkmarkThickness / 2.0f,
                         indicatorRect.width - 2 * margin,
                         visualStyle.checkmarkThickness);
        ctx->DrawFilledRectangle(lineRect, color);
    }

    std::shared_ptr<UltraCanvasCheckbox> UltraCanvasCheckbox::CreateCheckbox(
            const std::string& identifier,
            float x, float y, float w, float h,
            const std::string& text, bool checked) {
        auto cb = std::make_shared<UltraCanvasCheckbox>(identifier, x, y, w, h, text);
        cb->SetChecked(checked);
        // A zero w/h leaves that axis size = Auto (the ctor only stamps Px when
        // > 0), so it content-sizes; a non-zero axis stays an explicit size.
        return cb;
    }

// ===== THE THEME =====
    CheckboxVisualStyle CheckboxVisualStyle::FromTheme(const UltraCanvasTheme& theme, const CheckboxVisualStyle& base) {
        CheckboxVisualStyle s = base;
        const ThemeRoles& r = theme.roles;
        s.base = LabeledToggleVisualStyle::FromTheme(theme, base.base);
        s.boxColor = r.well;
        s.boxBorderColor = r.lineStrong;
        s.boxHoverColor = r.hover;
        s.boxPressedColor = r.pressed;
        s.boxDisabledColor = r.panel;
        s.boxBorderDisabledColor = r.line;
        // the element's own role, for a design whose mark is not the accent
        s.checkmarkColor = theme.Role("checkbox.mark", r.accent);
        s.checkmarkHoverColor = s.checkmarkColor;
        s.checkmarkDisabledColor = r.inkFaint;
        return s;
    }

} // namespace UltraCanvas
