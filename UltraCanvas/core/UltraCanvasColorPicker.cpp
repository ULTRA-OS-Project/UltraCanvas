// core/UltraCanvasColorPicker.cpp
// Implementation of the comprehensive colour picker widget.
// Version: 1.12.0 - while the alpha channel is hidden (SetShowAlpha(false)): no transparent tile, and
//                  the hex code is #RRGGBB, shown and typed
// Version: 1.11.0 - the design names, the Channels line and the tooltips in the person's language (Tr)
// Version: 1.10.0 - SetSurfacePreview: a palette swatch hovered floods the surface
// Version: 1.9.0 - SetShowBackgroundColor: a foreground-only picker
// Version: 1.8.0 - the design selector offers the colour + brightness sliders too;
//                  the HSV/HSL/RGB tabs collapse with the channel sliders;
//                  SetAutoHeight: the widget's height follows its content;
//                  onSlidersExpandedChanged reports the user opening or folding them
// Version: 1.7.0 - ColorPickerStyle::Light()
// Version: 1.6.1 - the HSV/HSL/RGB dropdown is a real UltraCanvasDropdown, not painted
// Version: 1.6.0 - optional design selector: a dropdown in the top-right corner
//                  (colour circle / colour slider + square / colour rectangle)
// Version: 1.5.1 - the SV / hue x lightness marker is grabbed where it
//                  overhangs the area; every drag captures the mouse
// Version: 1.5.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasColorPicker.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace UltraCanvas {

    ColorPickerStyle ColorPickerStyle::Light() {
        ColorPickerStyle s;
        s.backgroundColor  = Color(255, 255, 255, 255);
        s.panelColor       = Color(245, 246, 248, 255);
        s.borderColor      = Color(203, 208, 216, 255);
        s.textColor        = Color( 24,  28,  35, 255);
        s.mutedTextColor   = Color(104, 112, 125, 255);
        s.fieldColor       = Color(255, 255, 255, 255);
        s.fieldBorderColor = Color(203, 208, 216, 255);
        s.accentColor      = Color( 37,  99, 235, 255);
        s.markerColor      = Colors::White;
        s.markerOutline    = Color( 90,  96, 106, 255);
        return s;
    }

    namespace {
        // The design selector's entries, in list order.
        constexpr ColorPickerWheelStyle SelectorStyles[] = {
            ColorPickerWheelStyle::Ring,
            ColorPickerWheelStyle::Bar,
            ColorPickerWheelStyle::HueLightnessField,
            ColorPickerWheelStyle::HueLightnessSliders
        };
        constexpr int SelectorStyleCount = 4;
    }

    // ===================================================================
    // Construction
    // ===================================================================
    UltraCanvasColorPicker::UltraCanvasColorPicker(const std::string& identifier,
                                                   float x, float y, float w, float h)
            : UltraCanvasContainer(identifier, x, y, w, h) {
        mouseCursor = UCMouseCursor::Default;
        previousColor = GetColor();
        ApplyThemeIfFollowing();
    }

    UltraCanvasColorPicker::~UltraCanvasColorPicker() {
        // The screen-pick event filter captures `this`, so it must not outlive
        // the widget.
        screenPickActive = false;
        if (screenPickFilterInstalled) {
            if (auto* win = GetWindow()) {
                win->UnInstallWindowEventFilter(ScreenPickFilterId());
            }
            screenPickFilterInstalled = false;
        }
    }

    // ===================================================================
    // Colour access
    // ===================================================================
    Color UltraCanvasColorPicker::GetColor() const {
        return HSV(hue, sat, val, alpha);
    }

    void UltraCanvasColorPicker::SetColor(const Color& color, bool notify) {
        float h, s, v;
        RGBToHSV(color, h, s, v);
        if (editingBackground) {
            // A right-button (Adjust) drag holds the background in the working
            // state. A host that sets the foreground meanwhile — typically by
            // re-syncing from its selection inside onBackgroundChanged — sets
            // the saved foreground, or it would overwrite the background being
            // edited (and EndBackgroundEdit would restore the wrong colour).
            if (s > 1e-4f && v > 1e-4f) fgSaveHue = h;
            fgSaveSat = s; fgSaveVal = v; fgSaveAlpha = color.a;
            RequestRedraw();
            if (notify) {
                if (onColorChanging) onColorChanging(color);
                if (onColorChanged) onColorChanged(color);
            }
            return;
        }
        // Preserve the existing hue when the incoming colour is achromatic
        // (grey/black/white) so the wheel marker does not jump to red.
        if (s > 1e-4f && v > 1e-4f) {
            hue = h;
        }
        sat = s;
        val = v;
        alpha = color.a;
        if (notify) Changed(true);
        else RequestRedraw();
    }

    void UltraCanvasColorPicker::SetBackgroundColor(const Color& c, bool notify) {
        previousColor = c;
        if (editingBackground) {
            // Keep the working state (which holds the background during an
            // Adjust drag) in step with the new value.
            float h, s, v;
            RGBToHSV(c, h, s, v);
            if (s > 1e-4f && v > 1e-4f) hue = h;
            sat = s; val = v; alpha = c.a;
        }
        RequestRedraw();
        if (notify) {
            if (onBackgroundChanging) onBackgroundChanging(c);
            if (onBackgroundChanged) onBackgroundChanged(c);
        }
    }

    void UltraCanvasColorPicker::SetAlpha(uint8_t a, bool notify) {
        alpha = a;
        if (notify) Changed(true);
        else RequestRedraw();
    }

    void UltraCanvasColorPicker::SetHSV(float h, float s, float v, bool notify) {
        hue = std::fmod(std::fmod(h, 360.0f) + 360.0f, 360.0f);
        sat = std::clamp(s, 0.0f, 1.0f);
        val = std::clamp(v, 0.0f, 1.0f);
        if (notify) Changed(true);
        else RequestRedraw();
    }

    void UltraCanvasColorPicker::SetModel(ColorPickerModel m) {
        if (model == m) return;
        model = m;
        if (editField != EditField::NoEdit && editField != EditField::Hex) CancelEdit();
        SyncModelDropdown();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetModeSelector(ColorPickerModeSelector s) {
        if (modeSelector == s) return;
        modeSelector = s;
        layoutValid = false;
        FitHeightToContent();
        SyncModelDropdown();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::BuildModelDropdown() {
        modelDropdown = CreateDropdown(GetIdentifier() + "-model", 0, 0, 10, 10);
        const char* names[3] = {"HSV", "HSL", "RGB"};
        for (int i = 0; i < 3; ++i) {
            DropdownItem item(names[i]);
            item.tooltip = ModelTooltip(static_cast<ColorPickerModel>(i));
            modelDropdown->AddItem(item);
        }
        modelDropdown->SetAccessibleName(Tr("Colour model"));
        // Raw `this`: the dropdown is our own child.
        modelDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
            if (index >= 0 && index < 3) SetModel(static_cast<ColorPickerModel>(index));
        };
        AddChild(modelDropdown);
        layoutValid = false;                 // style and place it
    }

    void UltraCanvasColorPicker::SyncModelDropdown() {
        const bool shown = modeSelector == ColorPickerModeSelector::Dropdown;
        if (shown && !modelDropdown) BuildModelDropdown();
        if (!modelDropdown) return;
        RecalculateLayout();                 // restyles and places it
        const int index = static_cast<int>(model);
        if (modelDropdown->GetSelectedIndex() != index) {
            modelDropdown->SetSelectedIndex(index, false);
        }
        const std::string tip = ModelTooltip(model);
        if (modelDropdown->GetTooltip() != tip) modelDropdown->SetTooltip(tip);
        if (!shown && modelDropdown->IsDropdownOpen()) modelDropdown->CloseDropdown();
        if (modelDropdown->IsVisible() != shown) {
            modelDropdown->SetVisible(shown);
            RequestRedraw();
        }
    }

    DropdownStyle UltraCanvasColorPicker::ChildDropdownStyle(const DropdownStyle& base) const {
        // The dropdowns do not follow the theme: they match the dark surface
        // they sit on, at the picker's scale.
        DropdownStyle ds = base;
        ds.normalColor = style.fieldColor;
        ds.hoverColor = style.panelColor;
        ds.pressedColor = style.panelColor;
        ds.disabledColor = style.fieldColor;
        ds.borderColor = style.fieldBorderColor;
        ds.focusBorderColor = style.accentColor;
        ds.normalTextColor = style.textColor;
        ds.disabledTextColor = style.mutedTextColor;
        ds.listBackgroundColor = style.panelColor;
        ds.listBorderColor = style.fieldBorderColor;
        ds.itemHoverColor = style.borderColor;
        ds.itemSelectedColor = style.accentColor.WithAlpha(110);
        ds.fontFamily = style.fontFamily;
        ds.fontSize = Scaled(style.fontSize);
        ds.cornerRadius = Scaled(style.cornerRadius);
        ds.paddingLeft = Scaled(8.0f);
        ds.paddingRight = Scaled(12.0f);
        ds.arrowSize = Scaled(7.0f);
        ds.itemHeight = std::round(Scaled(style.rowHeight));
        return ds;
    }

    void UltraCanvasColorPicker::SetSliderStyle(ColorPickerSliderStyle s) {
        if (sliderStyle == s) return;
        sliderStyle = s;
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetWheelStyle(ColorPickerWheelStyle s) {
        if (wheelStyle == s) return;
        wheelStyle = s;
        layoutValid = false;
        FitHeightToContent();
        SyncStyleSelector();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetShowWheelStyleSelector(bool show) {
        if (showWheelStyleSelector == show) return;
        showWheelStyleSelector = show;
        if (show && !styleSelector) BuildStyleSelector();
        layoutValid = false;
        SyncStyleSelector();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::BuildStyleSelector() {
        styleSelector = CreateDropdown(GetIdentifier() + "-design", 0, 0, 10, 10);
        const std::string icons = GetResourcesDir() + "media/icons/colorpicker/";
        styleSelector->AddItem(Tr("Colour circle"), "ring", NormalizePath(icons + "ring.svg"));
        styleSelector->AddItem(Tr("Colour slider + square"), "bar", NormalizePath(icons + "bar.svg"));
        styleSelector->AddItem(Tr("Colour rectangle"), "field", NormalizePath(icons + "field.svg"));
        styleSelector->AddItem(Tr("Colour + brightness sliders"), "sliders", NormalizePath(icons + "sliders.svg"));
        styleSelector->SetTooltip(Tr("Colour picker design"));
        styleSelector->SetAccessibleName(Tr("Colour picker design"));
        // Raw `this`: the selector is our own child.
        styleSelector->onSelectionChanged = [this](int index, const DropdownItem&) {
            if (index < 0 || index >= SelectorStyleCount) return;
            const ColorPickerWheelStyle chosen = SelectorStyles[index];
            if (chosen == wheelStyle) return;
            SetWheelStyle(chosen);
            if (onWheelStyleChanged) onWheelStyleChanged(chosen);
        };
        AddChild(styleSelector);
    }

    bool UltraCanvasColorPicker::StyleSelectorHiddenByDrag() const {
        // Only the rectangular designs have the selector over the corner of
        // the area a drag picks from. The circle leaves the corner free, and
        // the colour + brightness sliders end short of it.
        if (wheelStyle != ColorPickerWheelStyle::Bar &&
            wheelStyle != ColorPickerWheelStyle::HueLightnessField) return false;
        switch (dragTarget) {
            case DragTarget::HueBar:
            case DragTarget::SVSquare:
            case DragTarget::HLField:
            case DragTarget::LightnessBar:
                return true;
            default:
                return false;
        }
    }

    void UltraCanvasColorPicker::SyncStyleSelector() {
        if (!styleSelector) return;
        RecalculateLayout();                 // restyles and places it
        int index = -1;
        for (int i = 0; i < SelectorStyleCount; ++i) {
            if (SelectorStyles[i] == wheelStyle) index = i;
        }
        if (styleSelector->GetSelectedIndex() != index) {
            styleSelector->SetSelectedIndex(index, false);
        }
        const bool visible = showWheelStyleSelector && showColorWheel &&
                             !StyleSelectorHiddenByDrag();
        if (!visible && styleSelector->IsDropdownOpen()) styleSelector->CloseDropdown();
        if (styleSelector->IsVisible() != visible) {
            styleSelector->SetVisible(visible);
            RequestRedraw();
        }
    }

    void UltraCanvasColorPicker::SetSVAreaShape(ColorPickerSVAreaShape s) {
        if (svAreaShape == s) return;
        svAreaShape = s;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetShowValueSpinners(bool show) {
        if (showValueSpinners == show) return;
        showValueSpinners = show;
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetSlidersCollapsible(bool collapsible, bool expanded) {
        if (slidersCollapsible == collapsible && slidersExpanded == expanded) return;
        slidersCollapsible = collapsible;
        slidersExpanded = expanded;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetSlidersExpanded(bool expanded) {
        if (slidersExpanded == expanded) return;
        slidersExpanded = expanded;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetAutoHeight(bool on) {
        if (autoHeight == on) return;
        autoHeight = on;
        FitHeightToContent();
    }

    void UltraCanvasColorPicker::FitHeightToContent() {
        if (!autoHeight) return;
        const float h = HeightForWidth(GetWidth(), false);
        if (std::fabs(h - GetHeight()) <= 0.5f) return;
        // In the layout too, as the tag field does: a picker in a flex column
        // is given size.height by the next layout pass, which would put the
        // height it was made with straight back.
        size.height = CSSLayout::Dimension::Px(h);
        SetHeight(h);
        layoutValid = false;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetShowColorWheel(bool show) {
        if (showColorWheel == show) return;
        showColorWheel = show;
        layoutValid = false;
        FitHeightToContent();
        SyncStyleSelector();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetShowBackgroundColor(bool show) {
        if (showBackground == show) return;
        if (!show && editingBackground) EndBackgroundEdit();
        showBackground = show;
        hoverSwatch = HoverSwatch::NoneSwatch;
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetSaveSpace(bool on) {
        if (saveSpace == on) return;
        saveSpace = on;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetSurfacePreview(const Color& c) {
        if (surfacePreviewActive && surfacePreview == c) return;
        surfacePreviewActive = true;
        surfacePreview = c;
        RequestRedraw();
    }

    void UltraCanvasColorPicker::ClearSurfacePreview() {
        if (!surfacePreviewActive) return;
        surfacePreviewActive = false;
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetShowAlpha(bool show) {
        if (showAlpha == show) return;
        showAlpha = show;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::SetUIScale(float scale) {
        scale = std::max(0.1f, scale);
        if (style.uiScale == scale) return;
        style.uiScale = scale;
        layoutValid = false;
        FitHeightToContent();
        RequestRedraw();
    }

    void UltraCanvasColorPicker::Changed(bool finished) {
        RequestRedraw();
        Color c = GetColor();
        if (editingBackground) {
            // The working state currently holds the background colour being
            // edited: mirror it into the background swatch live and notify via
            // the background callbacks instead of the foreground ones.
            previousColor = c;
            if (onBackgroundChanging) onBackgroundChanging(c);
            if (finished && onBackgroundChanged) onBackgroundChanged(c);
            return;
        }
        if (onColorChanging) onColorChanging(c);
        if (finished && onColorChanged) onColorChanged(c);
    }

    void UltraCanvasColorPicker::SetFont(IRenderContext* ctx, bool muted) const {
        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(Scaled(style.fontSize));
        ctx->SetTextPaint(muted ? style.mutedTextColor : style.textColor);
    }

    // ===================================================================
    // Layout
    // ===================================================================
    float UltraCanvasColorPicker::ControlsHeight() const {
        const float gap = Scaled(style.rowGap);
        const float rh = Scaled(style.rowHeight);
        const float tabH = Scaled(style.tabHeight);
        const int nRows = 3 + (showAlpha ? 1 : 0);
        const float rowsH = SlidersVisible() ? nRows * (rh + gap) : 0.0f;
        const float headerH = slidersCollapsible ? (rh + gap) : 0.0f;
        // Swatches / hex block. Save-space raises that block into the
        // circle's bottom corners: HeightForWidth counts it with the circle
        // (SaveSpaceDrop), so it is not part of the controls.
        const float previewRowH = 2.0f * rh + gap;
        const float previewH = SaveSpaceActive() ? 0.0f : previewRowH + gap;
        const float tabsH = TabsVisible() ? (tabH + gap) : 0.0f;
        return previewH + tabsH + headerH + rowsH;
    }

    bool UltraCanvasColorPicker::SaveSpaceActive() const {
        return saveSpace && showColorWheel && wheelStyle == ColorPickerWheelStyle::Ring;
    }

    float UltraCanvasColorPicker::SwatchSide() const {
        const float rh = Scaled(style.rowHeight);
        const float gap = Scaled(style.rowGap);
        return std::min(Scaled(style.swatchSize), 2.0f * rh + gap);
    }

    float UltraCanvasColorPicker::SaveSpaceDrop(float wheelSize, float innerW) const {
        // The block under the circle, laid out as RecalculateLayout does it
        // and bottom-aligned: the swatch square at the left with the
        // eyedropper bottom-aligned beside it; at the right the hex field on
        // the bottom line and, in Dropdown mode, the HSV/HSL/RGB dropdown on
        // the line above. Each box rises into the circle's free bottom
        // corners until the ring is a row gap away from it; the box that
        // gets there first decides how far below the circle the block ends.
        const float rh = Scaled(style.rowHeight);
        const float gap = Scaled(style.rowGap);
        const float pairSpan = SwatchSide() * 1.45f;
        const float hexFieldW = std::min(Scaled(120.0f), innerW * 0.45f);
        struct Box { float left, right, top; };   // top: its height above the block's bottom
        std::vector<Box> boxes;
        boxes.push_back({0.0f, pairSpan, pairSpan});
        boxes.push_back({pairSpan + Scaled(6.0f), pairSpan + Scaled(6.0f) + rh, rh});
        boxes.push_back({innerW - hexFieldW - Scaled(40.0f), innerW, rh});   // label + field
        if (modeSelector == ColorPickerModeSelector::Dropdown)
            boxes.push_back({innerW - Scaled(64.0f), innerW, 2.0f * rh + gap});

        const float R = wheelSize * 0.5f;
        const float centreX = innerW * 0.5f;
        const float need = R + gap;
        float drop = 0.0f;
        for (const Box& b : boxes) {
            const float dx = (centreX < b.left) ? b.left - centreX
                           : (centreX > b.right) ? centreX - b.right : 0.0f;
            if (dx >= need) continue;
            // The box's top must be at least this far below the centre.
            const float below = std::sqrt(need * need - dx * dx);
            drop = std::max(drop, below + b.top - R);
        }
        return std::ceil(drop);
    }

    float UltraCanvasColorPicker::SquareSVSide(float roomW, float roomH) const {
        float side = std::min(roomW, roomH);
        if (svAreaShape == ColorPickerSVAreaShape::PixelExact)
            side = std::min(side, static_cast<float>(PixelExactSVSide));
        // Whole pixels, so a PixelExact area is exactly 256 and not 255.9.
        return std::floor(std::max(40.0f, side));
    }

    float UltraCanvasColorPicker::PreferredHeightForWidth(float width) const {
        return HeightForWidth(width, true);
    }

    float UltraCanvasColorPicker::HeightForWidth(float width, bool reserveCollapsedSliders) const {
        const float pad = Scaled(style.padding);
        const float gap = Scaled(style.rowGap);
        const float innerW = std::max(40.0f, width - 2.0f * pad);
        // What RecalculateLayout() hands the wheel is
        //   wheelAreaH = H - pad - ControlsHeight() - gap - pad,
        // and the ring takes the smaller of that and the inner width. Turn it
        // around: the height at which the ring gets the whole inner width.
        float wheelAreaH = 0.0f;
        if (showColorWheel) {
            switch (wheelStyle) {
                case ColorPickerWheelStyle::Ring:
                    wheelAreaH = innerW;
                    if (SaveSpaceActive()) wheelAreaH += SaveSpaceDrop(innerW, innerW);
                    break;
                case ColorPickerWheelStyle::Bar: {
                    float svH = (svAreaShape == ColorPickerSVAreaShape::Fill)
                                ? std::max(40.0f, innerW * 0.75f)
                                : SquareSVSide(innerW, innerW);
                    wheelAreaH = svH + gap + Scaled(style.hueBarHeight);
                    break;
                }
                case ColorPickerWheelStyle::HueLightnessField:
                    wheelAreaH = std::max(40.0f, innerW * 0.75f);
                    break;
                case ColorPickerWheelStyle::HueLightnessSliders: {
                    const int bars = HasAlphaBar() ? 3 : 2;
                    wheelAreaH = bars * Scaled(style.hueBarHeight) + (bars - 1) * gap;
                    break;
                }
            }
        }
        float controlsH = ControlsHeight();
        if (reserveCollapsedSliders && showColorWheel && wheelStyle == ColorPickerWheelStyle::Bar &&
            svAreaShape == ColorPickerSVAreaShape::PixelExact &&
            slidersCollapsible && !slidersExpanded) {
            // Leave room for the sliders, so opening them takes the free space
            // under the controls instead of shrinking the area below exact.
            const int nRows = 3 + (showAlpha ? 1 : 0);
            controlsH += nRows * (Scaled(style.rowHeight) + gap);
        }
        // Save-space: the gap between the swatch / hex block and the controls
        // is the controls' own leading gap (RecalculateLayout), so no second
        // one below the circle - it would end up as extra margin at the bottom.
        const float wheelGap = SaveSpaceActive() ? 0.0f : gap;
        return pad + wheelAreaH + wheelGap + controlsH + pad;
    }

    void UltraCanvasColorPicker::RecalculateLayout() {
        const float W = GetWidth();
        const float H = GetHeight();
        if (layoutValid && cachedW == W && cachedH == H) return;
        cachedW = W;
        cachedH = H;

        const float pad = Scaled(style.padding);
        const float gap = Scaled(style.rowGap);
        const float x0 = pad;
        const float innerW = std::max(40.0f, W - 2.0f * pad);
        const float rightEdge = x0 + innerW;
        const float rh = Scaled(style.rowHeight);
        const float tabH = Scaled(style.tabHeight);

        const int nRows = 3 + (showAlpha ? 1 : 0);
        const float previewRowH = 2.0f * rh + gap;       // swatches / hex block
        const float bottomH = ControlsHeight();
        // The design selector's size (top-right corner, when shown).
        const float selW = std::round(Scaled(44.0f));
        const float selH = std::round(Scaled(24.0f));

        // --- Optional colour wheel occupies the space above the controls ---
        float cursorY = pad;
        if (showColorWheel) {
            // (Save-space: no gap below the circle - see HeightForWidth.)
            float wheelAreaH = H - pad - bottomH - (SaveSpaceActive() ? 0.0f : gap) - pad;
            if (wheelStyle == ColorPickerWheelStyle::Ring) {
                float wheelSize = std::min(innerW, std::max(60.0f, wheelAreaH));
                float drop = 0.0f;
                if (SaveSpaceActive()) {
                    // The drop grows with the circle: settle the size that
                    // fits the area with its own drop (a few rounds converge).
                    for (int i = 0; i < 4; ++i) {
                        drop = SaveSpaceDrop(wheelSize, innerW);
                        wheelSize = std::min(innerW, std::max(60.0f, wheelAreaH - drop));
                    }
                    drop = SaveSpaceDrop(wheelSize, innerW);
                }
                // Save-space: the circle stays at the top; the swatch / hex
                // block rises into its free bottom corners and ends `drop`
                // below its bottom.
                saveSpaceSwatchDrop = drop;
                wheelRect = Rect2Df(x0 + (innerW - wheelSize) * 0.5f, pad, wheelSize, wheelSize);
                wheelCenter = Point2Df(wheelRect.x + wheelSize * 0.5f, wheelRect.y + wheelSize * 0.5f);
                ringOuter = wheelSize * 0.5f;
                ringInner = std::max(10.0f, ringOuter - Scaled(style.ringThickness));
                float sq = ringInner * 1.41421356f * 0.86f;   // inscribed square (with margin)
                svRect = Rect2Df(wheelCenter.x - sq * 0.5f, wheelCenter.y - sq * 0.5f, sq, sq);
                hueBarRect = Rect2Df();
                hlFieldRect = lightBarRect = alphaBarRect = Rect2Df();
                cursorY = wheelRect.y + wheelSize + pad;
            } else if (wheelStyle == ColorPickerWheelStyle::HueLightnessField) {
                // The field takes the whole area above the controls.
                hlFieldRect = Rect2Df(x0, pad, innerW, std::max(40.0f, wheelAreaH));
                svRect = hueBarRect = lightBarRect = alphaBarRect = Rect2Df();
                wheelRect = Rect2Df();
                wheelCenter = Point2Df();
                ringOuter = ringInner = 0;
                cursorY = hlFieldRect.y + hlFieldRect.height + pad;
            } else if (wheelStyle == ColorPickerWheelStyle::HueLightnessSliders) {
                // Two bars at the top (three with the transparency bar); they
                // need no more height than their own,
                // so the controls follow straight after them. They end short
                // of the design selector: over a bar it would hide a range of
                // colours, not just a corner of an area.
                float barH = Scaled(style.hueBarHeight);
                float barW = showWheelStyleSelector ? std::max(40.0f, innerW - selW - gap) : innerW;
                hueBarRect = Rect2Df(x0, pad, barW, barH);
                lightBarRect = Rect2Df(x0, hueBarRect.y + barH + gap, barW, barH);
                alphaBarRect = HasAlphaBar()
                               ? Rect2Df(x0, lightBarRect.y + barH + gap, barW, barH)
                               : Rect2Df();
                svRect = hlFieldRect = Rect2Df();
                wheelRect = Rect2Df();
                wheelCenter = Point2Df();
                ringOuter = ringInner = 0;
                const Rect2Df& lastBar = HasAlphaBar() ? alphaBarRect : lightBarRect;
                cursorY = lastBar.y + barH + pad;
            } else {
                // Bar style: the SV rectangle grows to the full inner width
                // (with the padding as margin) and the hue range sits under it
                // as a horizontal bar.
                float hueH = Scaled(style.hueBarHeight);
                float svH = std::max(40.0f, wheelAreaH - hueH - gap);
                if (svAreaShape == ColorPickerSVAreaShape::Fill) {
                    svRect = Rect2Df(x0, pad, innerW, svH);
                } else {
                    // 1:1, centred, on whole pixels so a PixelExact area maps
                    // pixel column i to exactly step i. Unused height stays
                    // free at the bottom: the controls follow the hue bar.
                    float side = SquareSVSide(innerW, svH);
                    svRect = Rect2Df(std::round(x0 + (innerW - side) * 0.5f), std::round(pad),
                                     side, side);
                }
                hueBarRect = Rect2Df(svRect.x, svRect.y + svRect.height + gap, svRect.width, hueH);
                hlFieldRect = lightBarRect = alphaBarRect = Rect2Df();
                wheelRect = Rect2Df();
                wheelCenter = Point2Df();
                ringOuter = ringInner = 0;
                cursorY = hueBarRect.y + hueBarRect.height + pad;
            }
        } else {
            wheelRect = Rect2Df();
            svRect = Rect2Df();
            hueBarRect = Rect2Df();
            hlFieldRect = lightBarRect = alphaBarRect = Rect2Df();
            cursorY = pad;
        }

        // --- Preview row: swatches on the left, mode + hex on the right ---
        // Save-space: the same block, bottom-aligned and raised into the
        // circle's free bottom corners until the ring is a row gap from its
        // nearest box (SaveSpaceDrop). The hex field then takes the block's
        // bottom line in either mode, with the dropdown above it.
        const bool spaceSaving = SaveSpaceActive();
        const float swatch = SwatchSide();
        const float blockBottom = wheelRect.y + wheelRect.height + saveSpaceSwatchDrop;
        const float swatchTop = spaceSaving ? blockBottom - swatch * 1.45f : cursorY;
        currentSwatchRect  = Rect2Df(x0, swatchTop, swatch, swatch);
        // The background swatch is offset by the same amount across and down,
        // so the pair - with the swap arrow and the transparent tile in its two
        // free corners - forms a square (pairSpan x pairSpan).
        const float pairOffset = swatch * 0.45f;
        const float pairSpan = swatch + pairOffset;
        previousSwatchRect = Rect2Df(x0 + pairOffset, swatchTop + pairOffset, swatch, swatch);

        // Swap symbol tucked into the free top-right corner of the swatch pair
        // (right of the foreground swatch, above the background swatch).
        swapArrowRect = Rect2Df(x0 + swatch + Scaled(2.0f), swatchTop,
                                pairOffset - Scaled(2.0f), pairOffset * 0.93f);

        // Transparent tile in the free bottom-left corner (below the
        // foreground swatch, left of the background swatch), bottom-aligned
        // with the background swatch. Without the alpha channel the picker
        // is of opaque colours and has no tile.
        const float transSize = swatch * 0.38f;
        transparentRect = showAlpha ? Rect2Df(x0, swatchTop + pairSpan - transSize,
                                              transSize, transSize)
                                    : Rect2Df();

        // Eyedropper (screen colour picker) sits just right of the background
        // swatch, bottom-aligned with it, as tall as the text fields (the hex
        // field, the channel values).
        const float iconSize = rh;
        screenPickRect = Rect2Df(previousSwatchRect.x + previousSwatchRect.width + Scaled(6.0f),
                                 previousSwatchRect.y + previousSwatchRect.height - iconSize,
                                 iconSize, iconSize);

        const float hexFieldW = std::min(Scaled(120.0f), innerW * 0.45f);
        if (spaceSaving) {
            hexFieldRect = Rect2Df(rightEdge - hexFieldW, blockBottom - rh, hexFieldW, rh);
            modeButtonRect = (modeSelector == ColorPickerModeSelector::Dropdown)
                ? Rect2Df(rightEdge - Scaled(64.0f), hexFieldRect.y - gap - rh, Scaled(64.0f), rh)
                : Rect2Df();
        } else if (modeSelector == ColorPickerModeSelector::Dropdown) {
            const float modeW = Scaled(64.0f);
            modeButtonRect = Rect2Df(rightEdge - modeW, cursorY, modeW, rh);
            hexFieldRect = Rect2Df(rightEdge - hexFieldW, cursorY + rh + gap, hexFieldW, rh);
        } else {
            // Tab bar mode: no dropdown button, the hex field takes the top line.
            modeButtonRect = Rect2Df();
            hexFieldRect = Rect2Df(rightEdge - hexFieldW, cursorY, hexFieldW, rh);
        }
        hexLabelRect = Rect2Df(hexFieldRect.x - Scaled(40.0f), hexFieldRect.y,
                               Scaled(34.0f), rh);

        cursorY = spaceSaving ? blockBottom + gap : cursorY + previewRowH + gap;

        // --- Disclosure header: the colour definitions (the tabs and the
        //     channel sliders) open and close under it ---
        if (slidersCollapsible) {
            slidersHeaderRect = Rect2Df(x0, cursorY, innerW, rh);
            cursorY += rh + gap;
        } else {
            slidersHeaderRect = Rect2Df();
        }

        // --- Mode tabs (HSV / HSL / RGB) — TabBar selector, section shown ---
        if (TabsVisible()) {
            tabRect = Rect2Df(x0, cursorY, innerW, tabH);
            const float tabW = innerW / 3.0f;
            for (int i = 0; i < 3; ++i) {
                tabRects[i] = Rect2Df(x0 + tabW * i, cursorY, tabW, tabH);
            }
            cursorY += tabH + gap;
        } else {
            tabRect = Rect2Df();
            for (auto& r : tabRects) r = Rect2Df();
        }

        // --- Channel rows ---
        const float labelW = Scaled(18.0f);
        // The < > arrows take 14 px each inside the box (RenderValueBox), so a
        // box with them is that much wider: the text keeps the 56 px a plain
        // box gives it and "178.0" / "100.0" are not cut to "17...".
        const float valueW = Scaled(56.0f) + (showValueSpinners ? 2.0f * Scaled(14.0f) : 0.0f);
        for (int i = 0; i < nRows; ++i) {
            if (!SlidersVisible()) {
                rowLabelRects[i] = Rect2Df();
                rowValueRects[i] = Rect2Df();
                rowSliderRects[i] = Rect2Df();
                continue;
            }
            float y = cursorY + i * (rh + gap);
            rowLabelRects[i] = Rect2Df(x0, y, labelW, rh);
            rowValueRects[i] = Rect2Df(rightEdge - valueW, y, valueW, rh);
            float sliderX = x0 + labelW + Scaled(6.0f);
            float sliderW = std::max(20.0f, (rowValueRects[i].x - Scaled(8.0f)) - sliderX);
            rowSliderRects[i] = Rect2Df(sliderX, y, sliderW, rh);
        }
        for (int i = nRows; i < 4; ++i) {
            rowLabelRects[i] = Rect2Df();
            rowValueRects[i] = Rect2Df();
            rowSliderRects[i] = Rect2Df();
        }

        // --- Design selector: top-right corner, over the wheel area. Beside
        //     the circle that corner is free; on a rectangular design it
        //     covers the area's corner (and hides while a drag picks there).
        if (styleSelector) {
            DropdownStyle ds = ChildDropdownStyle(styleSelector->GetStyle());
            ds.paddingLeft = Scaled(6.0f);
            ds.iconSize = std::round(Scaled(18.0f));
            ds.iconPadding = Scaled(6.0f);
            ds.itemHeight = std::round(Scaled(26.0f));
            ds.buttonShowsText = false;      // the icon alone; the list names them
            styleSelector->SetStyle(ds);
            PlaceChildAt(styleSelector, Rect2Df(std::round(rightEdge - selW), std::round(pad), selW, selH));
        }
        // --- HSV/HSL/RGB dropdown (Dropdown mode): on the mode button's rect.
        if (modelDropdown) {
            modelDropdown->SetStyle(ChildDropdownStyle(modelDropdown->GetStyle()));
            PlaceChildAt(modelDropdown, modeButtonRect);
        }

        layoutValid = true;
    }

    Rect2Df UltraCanvasColorPicker::SpinnerDownRect(int row) const {
        const Rect2Df& vb = rowValueRects[row];
        float aw = Scaled(14.0f);
        return Rect2Df(vb.x, vb.y, aw, vb.height);
    }

    Rect2Df UltraCanvasColorPicker::SpinnerUpRect(int row) const {
        const Rect2Df& vb = rowValueRects[row];
        float aw = Scaled(14.0f);
        return Rect2Df(vb.x + vb.width - aw, vb.y, aw, vb.height);
    }

    void UltraCanvasColorPicker::StepChannel(int row, float direction) {
        if (row == 3) {
            int a = (int)alpha + (int)direction;
            alpha = (uint8_t)std::clamp(a, 0, 255);
        } else {
            std::string label; float value, mn, mx;
            GetChannelInfo(row, label, value, mn, mx);
            SetChannelValue(row, std::clamp(value + direction, mn, mx));
        }
        Changed(true);
    }

    // ===================================================================
    // Channel model glue
    // ===================================================================
    void UltraCanvasColorPicker::GetChannelInfo(int row, std::string& label, float& value,
                                                float& minV, float& maxV) const {
        switch (model) {
            case ColorPickerModel::HSV: {
                const char* labels[3] = {"H", "S", "V"};
                float vals[3] = {hue, sat * 100.0f, val * 100.0f};
                float maxes[3] = {360.0f, 100.0f, 100.0f};
                label = labels[row]; value = vals[row]; minV = 0.0f; maxV = maxes[row];
                break;
            }
            case ColorPickerModel::HSL: {
                float h, s, l;
                RGBToHSL(GetColor(), h, s, l);
                if (sat > 1e-4f && val > 1e-4f) h = hue; // keep canonical hue
                const char* labels[3] = {"H", "S", "L"};
                float vals[3] = {h, s * 100.0f, l * 100.0f};
                float maxes[3] = {360.0f, 100.0f, 100.0f};
                label = labels[row]; value = vals[row]; minV = 0.0f; maxV = maxes[row];
                break;
            }
            case ColorPickerModel::RGB: {
                Color c = GetColor();
                const char* labels[3] = {"R", "G", "B"};
                float vals[3] = {(float)c.r, (float)c.g, (float)c.b};
                label = labels[row]; value = vals[row]; minV = 0.0f; maxV = 255.0f;
                break;
            }
        }
    }

    void UltraCanvasColorPicker::SetChannelValue(int row, float value) {
        switch (model) {
            case ColorPickerModel::HSV: {
                if (row == 0) hue = std::clamp(value, 0.0f, 360.0f);
                else if (row == 1) sat = std::clamp(value / 100.0f, 0.0f, 1.0f);
                else val = std::clamp(value / 100.0f, 0.0f, 1.0f);
                break;
            }
            case ColorPickerModel::HSL: {
                float h, s, l;
                RGBToHSL(GetColor(), h, s, l);
                if (sat > 1e-4f && val > 1e-4f) h = hue;
                if (row == 0) h = std::clamp(value, 0.0f, 360.0f);
                else if (row == 1) s = std::clamp(value / 100.0f, 0.0f, 1.0f);
                else l = std::clamp(value / 100.0f, 0.0f, 1.0f);
                Color c = HSLToRGB(h, s, l, alpha);
                float nh, ns, nv;
                RGBToHSV(c, nh, ns, nv);
                hue = (ns > 1e-4f && nv > 1e-4f) ? nh : h; // h and HSV-hue are identical
                sat = ns; val = nv;
                break;
            }
            case ColorPickerModel::RGB: {
                Color c = GetColor();
                int iv = (int)std::lround(std::clamp(value, 0.0f, 255.0f));
                if (row == 0) c.r = (uint8_t)iv;
                else if (row == 1) c.g = (uint8_t)iv;
                else c.b = (uint8_t)iv;
                float nh, ns, nv;
                RGBToHSV(c, nh, ns, nv);
                if (ns > 1e-4f && nv > 1e-4f) hue = nh;
                sat = ns; val = nv;
                break;
            }
        }
    }

    std::string UltraCanvasColorPicker::FormatChannel(int row) const {
        std::string label; float value, mn, mx;
        GetChannelInfo(row, label, value, mn, mx);
        char buf[32];
        if (model == ColorPickerModel::RGB) {
            std::snprintf(buf, sizeof(buf), "%d", (int)std::lround(value));
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f", value);
        }
        return std::string(buf);
    }

    std::shared_ptr<IPaintPattern> UltraCanvasColorPicker::MakeChannelGradient(
            IRenderContext* ctx, int row) const {
        const Rect2Df& tr = rowSliderRects[row];
        double x1 = tr.x, x2 = tr.x + tr.width, y = tr.y + tr.height * 0.5;
        std::vector<GradientStop> stops;

        switch (model) {
            case ColorPickerModel::HSV: {
                if (row == 0) {
                    for (int i = 0; i <= 6; ++i)
                        stops.emplace_back(i / 6.0, HSV(i * 60.0f, 1.0f, 1.0f));
                } else if (row == 1) {
                    stops.emplace_back(0.0, HSV(hue, 0.0f, val));
                    stops.emplace_back(1.0, HSV(hue, 1.0f, val));
                } else {
                    stops.emplace_back(0.0, HSV(hue, sat, 0.0f));
                    stops.emplace_back(1.0, HSV(hue, sat, 1.0f));
                }
                break;
            }
            case ColorPickerModel::HSL: {
                float h, s, l;
                RGBToHSL(GetColor(), h, s, l);
                if (sat > 1e-4f && val > 1e-4f) h = hue;
                if (row == 0) {
                    for (int i = 0; i <= 6; ++i)
                        stops.emplace_back(i / 6.0, HSLToRGB(i * 60.0f, 1.0f, 0.5f));
                } else if (row == 1) {
                    stops.emplace_back(0.0, HSLToRGB(h, 0.0f, l));
                    stops.emplace_back(1.0, HSLToRGB(h, 1.0f, l));
                } else {
                    stops.emplace_back(0.0, HSLToRGB(h, s, 0.0f));
                    stops.emplace_back(0.5, HSLToRGB(h, s, 0.5f));
                    stops.emplace_back(1.0, HSLToRGB(h, s, 1.0f));
                }
                break;
            }
            case ColorPickerModel::RGB: {
                Color c = GetColor();
                if (row == 0) {
                    stops.emplace_back(0.0, Color(0, c.g, c.b));
                    stops.emplace_back(1.0, Color(255, c.g, c.b));
                } else if (row == 1) {
                    stops.emplace_back(0.0, Color(c.r, 0, c.b));
                    stops.emplace_back(1.0, Color(c.r, 255, c.b));
                } else {
                    stops.emplace_back(0.0, Color(c.r, c.g, 0));
                    stops.emplace_back(1.0, Color(c.r, c.g, 255));
                }
                break;
            }
        }
        return ctx->CreateLinearGradientPattern(x1, y, x2, y, stops);
    }

    // ===================================================================
    // Rendering
    // ===================================================================
    void UltraCanvasColorPicker::DrawCheckerboard(IRenderContext* ctx, const Rect2Df& rect, float cell) {
        ctx->SetFillPaint(Color(255, 255, 255, 255));
        ctx->FillRectangle(Rect2Dd(rect.x, rect.y, rect.width, rect.height));
        ctx->SetFillPaint(Color(190, 190, 190, 255));
        int cols = (int)std::ceil(rect.width / cell);
        int rows = (int)std::ceil(rect.height / cell);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                if (((r + c) & 1) == 0) continue;
                float cx = rect.x + c * cell;
                float cy = rect.y + r * cell;
                float cw = std::min(cell, rect.x + rect.width - cx);
                float ch = std::min(cell, rect.y + rect.height - cy);
                ctx->FillRectangle(Rect2Dd(cx, cy, cw, ch));
            }
        }
    }

    void UltraCanvasColorPicker::RenderHueRing(IRenderContext* ctx) {
        // Hue 0 (red) sits at the left of the ring; hue increases clockwise.
        // screenAngle(deg) = hue + 180, measured in screen space (y points down).
        const int step = 2;
        const float r0 = ringInner, r1 = ringOuter;
        // Each wedge is filled separately, so anti-aliasing along the shared
        // edge between neighbouring wedges leaves a partially-covered seam that
        // lets the background bleed through. Extend every wedge slightly past
        // its end angle so consecutive (opaque) wedges overlap and the seam is
        // covered. The overlap is sub-pixel in colour and never visible.
        const float overlap = 0.5f * (float)M_PI / 180.0f;
        for (int i = 0; i < 360; i += step) {
            float a0 = (i + 180.0f) * (float)M_PI / 180.0f;
            float a1 = (i + step + 180.0f) * (float)M_PI / 180.0f + overlap;
            std::vector<Point2Dd> quad = {
                Point2Dd(wheelCenter.x + r0 * std::cos(a0), wheelCenter.y + r0 * std::sin(a0)),
                Point2Dd(wheelCenter.x + r1 * std::cos(a0), wheelCenter.y + r1 * std::sin(a0)),
                Point2Dd(wheelCenter.x + r1 * std::cos(a1), wheelCenter.y + r1 * std::sin(a1)),
                Point2Dd(wheelCenter.x + r0 * std::cos(a1), wheelCenter.y + r0 * std::sin(a1))
            };
            ctx->SetFillPaint(HSV((float)i, 1.0f, 1.0f));
            ctx->FillLinePath(quad);
        }

        // Hue marker
        float am = (hue + 180.0f) * (float)M_PI / 180.0f;
        float rm = (ringInner + ringOuter) * 0.5f;
        Point2Dd mp(wheelCenter.x + rm * std::cos(am), wheelCenter.y + rm * std::sin(am));
        float mr = Scaled(style.ringThickness) * 0.42f;
        ctx->SetFillPaint(HSV(hue, 1.0f, 1.0f));
        ctx->FillCircle(mp, mr);
        ctx->SetStrokePaint(style.markerColor);
        ctx->SetStrokeWidth(2.0);
        ctx->DrawCircle(mp, mr);
        ctx->SetStrokePaint(style.markerOutline);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawCircle(mp, mr + 1.5f);
    }

    void UltraCanvasColorPicker::RenderGradientBar(IRenderContext* ctx, const Rect2Df& rect,
                                                   const std::vector<GradientStop>& stops,
                                                   float t, const Color& handleColor,
                                                   bool checkerUnder) {
        // A gradient painted inside a thick bar; the control point travels
        // inside the bar (Slider-demo palette style).
        Rect2Dd bar(rect.x, rect.y, rect.width, rect.height);
        double radius = bar.height * 0.5;
        if (checkerUnder) {
            // A gradient with transparency shows what is behind it on a
            // checkerboard, kept inside the bar's rounded ends.
            ctx->PushState();
            ctx->ClipRoundedRectangle(bar, radius, radius, radius, radius);
            DrawCheckerboard(ctx, rect, Scaled(6.0f));
            ctx->PopState();
        }
        auto grad = ctx->CreateLinearGradientPattern(bar.x, bar.y, bar.x + bar.width, bar.y, stops);
        ctx->SetFillPaint(grad);
        ctx->FillRoundedRectangle(bar, radius);
        ctx->SetStrokePaint(style.fieldBorderColor);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRoundedRectangle(bar, radius);

        // Handle inside the bar
        float hr = std::max(3.0f, (float)radius - Scaled(2.0f));
        t = std::clamp(t, 0.0f, 1.0f);
        float cx = rect.x + radius + t * (rect.width - 2.0f * radius);
        float cy = rect.y + rect.height * 0.5f;
        ctx->SetFillPaint(handleColor);
        ctx->FillCircle(Point2Dd(cx, cy), hr);
        ctx->SetStrokePaint(style.markerColor);
        ctx->SetStrokeWidth(2.0);
        ctx->DrawCircle(Point2Dd(cx, cy), hr);
        ctx->SetStrokePaint(style.markerOutline);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawCircle(Point2Dd(cx, cy), hr + 1.5f);
    }

    float UltraCanvasColorPicker::GradientBarPosition(const Rect2Df& rect, const Point2Df& p) const {
        // Match the handle travel used in RenderGradientBar (end caps excluded).
        float radius = rect.height * 0.5f;
        float span = std::max(1.0f, rect.width - 2.0f * radius);
        return std::clamp((p.x - rect.x - radius) / span, 0.0f, 1.0f);
    }

    void UltraCanvasColorPicker::RenderHueBar(IRenderContext* ctx) {
        std::vector<GradientStop> stops;
        for (int i = 0; i <= 6; ++i)
            stops.emplace_back(i / 6.0, HSV(i * 60.0f, 1.0f, 1.0f));
        RenderGradientBar(ctx, hueBarRect, stops, hue / 360.0f, HSV(hue, 1.0f, 1.0f));
    }

    void UltraCanvasColorPicker::RenderLightnessBar(IRenderContext* ctx) {
        // Intensity: white (left) through the pure hue (middle) to black (right).
        std::vector<GradientStop> stops = {
            GradientStop(0.0, Colors::White),
            GradientStop(0.5, HSV(hue, 1.0f, 1.0f)),
            GradientStop(1.0, Colors::Black)
        };
        Color handle = GetColor();
        handle.a = 255;
        RenderGradientBar(ctx, lightBarRect, stops, 1.0f - CurrentLightness(), handle);
    }

    void UltraCanvasColorPicker::RenderAlphaBar(IRenderContext* ctx) {
        // Transparency: the current colour from fully transparent (left) to
        // opaque (right); the handle shows the colour as it is.
        Color opaque = GetColor();
        opaque.a = 255;
        Color clear = opaque;
        clear.a = 0;
        std::vector<GradientStop> stops = {GradientStop(0.0, clear), GradientStop(1.0, opaque)};
        RenderGradientBar(ctx, alphaBarRect, stops, alpha / 255.0f, GetColor(), true);
    }

    void UltraCanvasColorPicker::RenderHueLightnessField(IRenderContext* ctx) {
        Rect2Dd f(hlFieldRect.x, hlFieldRect.y, hlFieldRect.width, hlFieldRect.height);

        // Base: the full hue range, top to bottom, at full saturation.
        std::vector<GradientStop> hueStops;
        for (int i = 0; i <= 6; ++i)
            hueStops.emplace_back(i / 6.0, HSV(i * 60.0f, 1.0f, 1.0f));
        ctx->SetFillPaint(ctx->CreateLinearGradientPattern(f.x, f.y, f.x, f.y + f.height, hueStops));
        ctx->FillRectangle(f);

        // Lightness (HSL, S = 1): the left half mixes the pure colour with
        // black (L 0 -> 0.5), the right half with white (L 0.5 -> 1).
        double halfW = f.width * 0.5;
        ctx->SetFillPaint(ctx->CreateLinearGradientPattern(
                f.x, f.y, f.x + halfW, f.y,
                {GradientStop(0.0, Color(0, 0, 0, 255)), GradientStop(1.0, Color(0, 0, 0, 0))}));
        ctx->FillRectangle(Rect2Dd(f.x, f.y, halfW, f.height));
        ctx->SetFillPaint(ctx->CreateLinearGradientPattern(
                f.x + halfW, f.y, f.x + f.width, f.y,
                {GradientStop(0.0, Color(255, 255, 255, 0)), GradientStop(1.0, Color(255, 255, 255, 255))}));
        ctx->FillRectangle(Rect2Dd(f.x + halfW, f.y, f.width - halfW, f.height));

        ctx->SetStrokePaint(style.borderColor);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRectangle(f);

        // Selection marker
        const Point2Df m = HLMarkerPoint();
        ctx->SetStrokePaint(style.markerColor);
        ctx->SetStrokeWidth(2.0);
        ctx->DrawCircle(Point2Dd(m.x, m.y), Scaled(6.0f));
        ctx->SetStrokePaint(style.markerOutline);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawCircle(Point2Dd(m.x, m.y), MarkerRadius());
    }

    void UltraCanvasColorPicker::RenderSVSquare(IRenderContext* ctx) {
        Rect2Dd sq(svRect.x, svRect.y, svRect.width, svRect.height);

        // The gradients run from the centre of the first pixel to the centre
        // of the last, the points UpdateSVFromPoint() maps to 0 and 1: pixel
        // column i shows exactly the saturation a click on it picks (and a
        // 256-pixel area shows the 256 8-bit steps, one each). The padded
        // half pixel at either end is the end colour.
        // Base: white -> full-saturation hue (horizontal)
        auto hueGrad = ctx->CreateLinearGradientPattern(
                sq.x + 0.5, sq.y, sq.x + sq.width - 0.5, sq.y,
                {GradientStop(0.0, Colors::White), GradientStop(1.0, HSV(hue, 1.0f, 1.0f))});
        ctx->SetFillPaint(hueGrad);
        ctx->FillRectangle(sq);

        // Overlay: transparent -> black (vertical) for the value axis
        auto valGrad = ctx->CreateLinearGradientPattern(
                sq.x, sq.y + 0.5, sq.x, sq.y + sq.height - 0.5,
                {GradientStop(0.0, Color(0, 0, 0, 0)), GradientStop(1.0, Color(0, 0, 0, 255))});
        ctx->SetFillPaint(valGrad);
        ctx->FillRectangle(sq);

        // The 1-pixel border goes on the pixels just outside the area: drawn
        // on its edge it would blend into the first and last pixel columns.
        ctx->SetStrokePaint(style.borderColor);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRectangle(Rect2Dd(sq.x - 0.5, sq.y - 0.5, sq.width + 1.0, sq.height + 1.0));

        // Selection marker, on the centre of the pixel the value maps to
        const Point2Df m = SVMarkerPoint();
        const double mx = m.x + 0.5, my = m.y + 0.5;
        ctx->SetStrokePaint(style.markerColor);
        ctx->SetStrokeWidth(2.0);
        ctx->DrawCircle(Point2Dd(mx, my), Scaled(6.0f));
        ctx->SetStrokePaint(style.markerOutline);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawCircle(Point2Dd(mx, my), MarkerRadius());
    }

    void UltraCanvasColorPicker::RenderSwatches(IRenderContext* ctx) {
        // While the eyedropper is armed, the target swatch (chosen by the button
        // used on the icon) live-previews the pixel under the pointer and is
        // outlined in the accent colour. The other swatch renders normally.
        bool previewBg = screenPickActive && screenPickPreviewValid && !screenPickForeground;
        bool previewFg = screenPickActive && screenPickPreviewValid &&  screenPickForeground;
        bool targetBg  = screenPickActive && !screenPickForeground;
        bool targetFg  = screenPickActive &&  screenPickForeground;

        // During an Adjust (right-button) edit the working HSV state holds the
        // background colour, so the foreground swatch must show the saved
        // foreground rather than GetColor(); the background swatch tracks the
        // live edit (mirrored into previousColor). Outline the background swatch
        // to signal it is the one being edited.
        Color foreground = editingBackground
                           ? HSV(fgSaveHue, fgSaveSat, fgSaveVal, fgSaveAlpha)
                           : GetColor();

        // Previous (behind), then current (in front). A foreground-only picker
        // has the one swatch, and nothing to swap it with.
        if (showBackground) {
            DrawCheckerboard(ctx, previousSwatchRect, Scaled(8.0f));
            ctx->SetFillPaint(previewBg ? screenPickPreview : previousColor);
            ctx->FillRectangle(Rect2Dd(previousSwatchRect.x, previousSwatchRect.y,
                                       previousSwatchRect.width, previousSwatchRect.height));
            ctx->SetStrokePaint((targetBg || editingBackground) ? style.accentColor : style.borderColor);
            ctx->SetStrokeWidth((targetBg || editingBackground) ? 1.5 : 1.0);
            ctx->DrawRectangle(Rect2Dd(previousSwatchRect.x, previousSwatchRect.y,
                                       previousSwatchRect.width, previousSwatchRect.height));
        }

        DrawCheckerboard(ctx, currentSwatchRect, Scaled(8.0f));
        ctx->SetFillPaint(previewFg ? screenPickPreview : foreground);
        ctx->FillRectangle(Rect2Dd(currentSwatchRect.x, currentSwatchRect.y,
                                   currentSwatchRect.width, currentSwatchRect.height));
        ctx->SetStrokePaint(targetFg ? style.accentColor : style.borderColor);
        ctx->SetStrokeWidth(targetFg ? 1.5 : 1.0);
        ctx->DrawRectangle(Rect2Dd(currentSwatchRect.x, currentSwatchRect.y,
                                   currentSwatchRect.width, currentSwatchRect.height));
        ctx->SetStrokeWidth(1.0);

        // Transparent tile: a plain checkerboard.
        if (showAlpha) {
            DrawCheckerboard(ctx, transparentRect, std::max(2.0f, transparentRect.width / 3.0f));
            ctx->SetStrokePaint(style.borderColor);
            ctx->SetStrokeWidth(1.0);
            ctx->DrawRectangle(Rect2Dd(transparentRect.x, transparentRect.y,
                                       transparentRect.width, transparentRect.height));
        }
        if (!showBackground) return;

        // Swap symbol: bent double-headed arrow in the corner between the two
        // swatches — one head points at the foreground swatch (left), the other
        // down at the background swatch.
        const float L = swapArrowRect.x, T = swapArrowRect.y;
        const float Wd = swapArrowRect.width, Ht = swapArrowRect.height;
        const float ah = std::max(2.0f, Scaled(3.5f));    // arrowhead size
        Point2Dd leftEnd(L + Wd * 0.05f, T + Ht * 0.30f);
        Point2Dd corner (L + Wd * 0.78f, T + Ht * 0.30f);
        Point2Dd downEnd(L + Wd * 0.78f, T + Ht * 0.95f);
        ctx->SetStrokePaint(style.mutedTextColor);
        ctx->SetStrokeWidth(1.5);
        ctx->DrawLine(leftEnd, corner);
        ctx->DrawLine(corner, downEnd);
        ctx->DrawLine(leftEnd, Point2Dd(leftEnd.x + ah, leftEnd.y - ah));
        ctx->DrawLine(leftEnd, Point2Dd(leftEnd.x + ah, leftEnd.y + ah));
        ctx->DrawLine(downEnd, Point2Dd(downEnd.x - ah, downEnd.y - ah));
        ctx->DrawLine(downEnd, Point2Dd(downEnd.x + ah, downEnd.y - ah));
    }

    void UltraCanvasColorPicker::RenderScreenPickButton(IRenderContext* ctx) {
        Rect2Dd r(screenPickRect.x, screenPickRect.y,
                  screenPickRect.width, screenPickRect.height);
        ctx->SetFillPaint(screenPickActive ? style.panelColor : style.fieldColor);
        ctx->FillRoundedRectangle(r, Scaled(style.cornerRadius));
        ctx->SetStrokePaint(screenPickActive ? style.accentColor : style.fieldBorderColor);
        ctx->SetStrokeWidth(screenPickActive ? 1.5 : 1.0);
        ctx->DrawRoundedRectangle(r, Scaled(style.cornerRadius));

        // Eyedropper glyph: a diagonal barrel with a squeeze-bulb at the top-right
        // and a pointed tip at the bottom-left.
        const float x = screenPickRect.x, y = screenPickRect.y;
        const float w = screenPickRect.width, h = screenPickRect.height;
        Point2Dd tip(x + w * 0.26f, y + h * 0.74f);   // dropper tip (bottom-left)
        Point2Dd neck(x + w * 0.60f, y + h * 0.40f);  // where barrel meets bulb
        ctx->SetStrokePaint(style.textColor);
        ctx->SetStrokeWidth(2.0);
        ctx->DrawLine(tip, neck);
        // Squeeze bulb
        ctx->SetFillPaint(style.accentColor);
        ctx->FillCircle(Point2Dd(x + w * 0.71f, y + h * 0.29f), w * 0.15f);
        // Drop at the tip
        ctx->SetFillPaint(style.textColor);
        ctx->FillCircle(tip, w * 0.07f);
    }

    void UltraCanvasColorPicker::RenderHexField(IRenderContext* ctx) {
        SetFont(ctx, true);
        ctx->SetTextAlignment(TextAlignment::Right);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect("Hex", Rect2Dd(hexLabelRect.x, hexLabelRect.y,
                                           hexLabelRect.width, hexLabelRect.height));

        bool editing = (editField == EditField::Hex);
        ctx->SetFillPaint(style.fieldColor);
        ctx->FillRoundedRectangle(Rect2Dd(hexFieldRect.x, hexFieldRect.y,
                                          hexFieldRect.width, hexFieldRect.height),
                                  Scaled(style.cornerRadius));
        ctx->SetStrokePaint(editing ? style.accentColor : style.fieldBorderColor);
        ctx->SetStrokeWidth(editing ? 1.5 : 1.0);
        ctx->DrawRoundedRectangle(Rect2Dd(hexFieldRect.x, hexFieldRect.y,
                                          hexFieldRect.width, hexFieldRect.height),
                                  Scaled(style.cornerRadius));

        if (editing) {
            RenderFieldEditor(ctx);
        } else {
            SetFont(ctx);
            ctx->SetTextAlignment(TextAlignment::Left);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
            ctx->DrawTextInRect(HexText(),
                                Rect2Dd(hexFieldRect.x + Scaled(8.0f), hexFieldRect.y,
                                        hexFieldRect.width - Scaled(12.0f), hexFieldRect.height));
        }
    }

    void UltraCanvasColorPicker::RenderTabs(IRenderContext* ctx) {
        const char* names[3] = {"HSV", "HSL", "RGB"};
        ctx->SetFillPaint(style.fieldColor);
        ctx->FillRoundedRectangle(Rect2Dd(tabRect.x, tabRect.y, tabRect.width, tabRect.height),
                                  Scaled(style.cornerRadius));
        for (int i = 0; i < 3; ++i) {
            bool active = ((int)model == i);
            const Rect2Df& tb = tabRects[i];
            if (active) {
                ctx->SetFillPaint(style.panelColor);
                ctx->FillRoundedRectangle(Rect2Dd(tb.x + 1, tb.y + 1, tb.width - 2, tb.height - 2),
                                          Scaled(style.cornerRadius));
            }
            SetFont(ctx, !active);
            ctx->SetTextAlignment(TextAlignment::Center);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
            ctx->SetTextPaint(active ? style.textColor : style.mutedTextColor);
            ctx->DrawTextInRect(names[i], Rect2Dd(tb.x, tb.y, tb.width, tb.height));
        }
        ctx->SetStrokePaint(style.fieldBorderColor);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRoundedRectangle(Rect2Dd(tabRect.x, tabRect.y, tabRect.width, tabRect.height),
                                  Scaled(style.cornerRadius));
    }

    void UltraCanvasColorPicker::RenderSlidersHeader(IRenderContext* ctx) {
        const Rect2Df& hr = slidersHeaderRect;
        // Disclosure triangle: right-pointing when collapsed, down when expanded.
        float cx = hr.x + Scaled(4.0f);
        float cy = hr.y + hr.height * 0.5f;
        float s = Scaled(5.0f);
        ctx->SetFillPaint(style.mutedTextColor);
        if (slidersExpanded) {
            ctx->FillLinePath({Point2Dd(cx, cy - s * 0.6f), Point2Dd(cx + 2 * s, cy - s * 0.6f),
                               Point2Dd(cx + s, cy + s)});
        } else {
            ctx->FillLinePath({Point2Dd(cx, cy - s), Point2Dd(cx + s * 1.6f, cy),
                               Point2Dd(cx, cy + s)});
        }
        SetFont(ctx, true);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(slidersExpanded ? TrC("colour channels", "Channels")
                                            : TrF("Channels  ({0})", HexText()),
                            Rect2Dd(hr.x + Scaled(18.0f), hr.y,
                                    hr.width - Scaled(20.0f), hr.height));
    }

    void UltraCanvasColorPicker::RenderSliderTrackAndHandle(
            IRenderContext* ctx, int row, float t,
            const std::shared_ptr<IPaintPattern>& gradient, bool checkerUnder) {
        const Rect2Df& tr = rowSliderRects[row];
        t = std::clamp(t, 0.0f, 1.0f);

        if (sliderStyle == ColorPickerSliderStyle::Thick) {
            // Thick bar that encloses the control point: full row height with
            // rounded end caps, handle circle travelling inside the bar.
            float trackH = tr.height - Scaled(2.0f);
            Rect2Df trackF(tr.x, tr.y + (tr.height - trackH) * 0.5f, tr.width, trackH);
            Rect2Dd track(trackF.x, trackF.y, trackF.width, trackF.height);
            double radius = trackH * 0.5;
            if (checkerUnder) {
                // Clip the checkerboard to the rounded track so its square
                // corners don't poke out past the rounded gradient — the alpha
                // slider then reads as a rounded bar, matching the other
                // channels. Wrapped in Push/PopState so the clip is scoped to
                // the checkerboard and the parent dirty-rect clip is restored.
                ctx->PushState();
                ctx->ClipRoundedRectangle(track, radius, radius, radius, radius);
                DrawCheckerboard(ctx, trackF, Scaled(6.0f));
                ctx->PopState();
            }
            ctx->SetFillPaint(gradient);
            ctx->FillRoundedRectangle(track, radius);
            ctx->SetStrokePaint(style.fieldBorderColor);
            ctx->SetStrokeWidth(1.0);
            ctx->DrawRoundedRectangle(track, radius);

            float hr = std::max(3.0f, (float)radius - Scaled(2.0f));
            float hx = trackF.x + (float)radius + t * (trackF.width - 2.0f * (float)radius);
            float hy = trackF.y + trackH * 0.5f;
            ctx->SetFillPaint(Colors::White);
            ctx->FillCircle(Point2Dd(hx, hy), hr);
            ctx->SetStrokePaint(style.accentColor);
            ctx->SetStrokeWidth(1.5);
            ctx->DrawCircle(Point2Dd(hx, hy), hr);
        } else {
            // Thin track with the handle overhanging it.
            float trackH = Scaled(8.0f);
            Rect2Df trackF(tr.x, tr.y + tr.height * 0.5f - trackH * 0.5f, tr.width, trackH);
            Rect2Dd track(trackF.x, trackF.y, trackF.width, trackF.height);
            double radius = trackH * 0.5;
            if (checkerUnder) {
                // Round the checkerboard's ends to the track shape (see the
                // Thick branch above) so the alpha slider has round ends.
                ctx->PushState();
                ctx->ClipRoundedRectangle(track, radius, radius, radius, radius);
                DrawCheckerboard(ctx, trackF, Scaled(6.0f));
                ctx->PopState();
            }
            ctx->SetFillPaint(gradient);
            ctx->FillRoundedRectangle(track, trackH * 0.5);
            ctx->SetStrokePaint(style.fieldBorderColor);
            ctx->SetStrokeWidth(1.0);
            ctx->DrawRoundedRectangle(track, trackH * 0.5);

            float hx = tr.x + t * tr.width;
            float hy = tr.y + tr.height * 0.5f;
            ctx->SetFillPaint(Colors::White);
            ctx->FillCircle(Point2Dd(hx, hy), Scaled(6.0f));
            ctx->SetStrokePaint(style.accentColor);
            ctx->SetStrokeWidth(1.5);
            ctx->DrawCircle(Point2Dd(hx, hy), Scaled(6.0f));
        }
    }

    void UltraCanvasColorPicker::RenderValueBox(IRenderContext* ctx, int row,
                                                bool editing, const std::string& text) {
        const Rect2Df& vb = rowValueRects[row];
        ctx->SetFillPaint(style.fieldColor);
        ctx->FillRoundedRectangle(Rect2Dd(vb.x, vb.y, vb.width, vb.height),
                                  Scaled(style.cornerRadius));
        ctx->SetStrokePaint(editing ? style.accentColor : style.fieldBorderColor);
        ctx->SetStrokeWidth(editing ? 1.5 : 1.0);
        ctx->DrawRoundedRectangle(Rect2Dd(vb.x, vb.y, vb.width, vb.height),
                                  Scaled(style.cornerRadius));

        float aw = showValueSpinners ? Scaled(14.0f) : 0.0f;
        if (showValueSpinners) {
            // < and > step arrows inside the box edges
            float ah = Scaled(4.0f);
            float cy = vb.y + vb.height * 0.5f;
            ctx->SetStrokePaint(style.mutedTextColor);
            ctx->SetStrokeWidth(1.5);
            float lx = vb.x + aw * 0.62f;
            ctx->DrawLine(Point2Dd(lx, cy - ah), Point2Dd(lx - ah, cy));
            ctx->DrawLine(Point2Dd(lx - ah, cy), Point2Dd(lx, cy + ah));
            float rx = vb.x + vb.width - aw * 0.62f;
            ctx->DrawLine(Point2Dd(rx, cy - ah), Point2Dd(rx + ah, cy));
            ctx->DrawLine(Point2Dd(rx + ah, cy), Point2Dd(rx, cy + ah));
        }

        if (editing) {
            RenderFieldEditor(ctx);
        } else {
            SetFont(ctx);
            ctx->SetTextAlignment(TextAlignment::Center);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
            ctx->DrawTextInRect(text, Rect2Dd(vb.x + aw, vb.y, vb.width - 2.0f * aw, vb.height));
        }
    }

    void UltraCanvasColorPicker::RenderChannelRow(IRenderContext* ctx, int row) {
        std::string label; float value, mn, mx;
        GetChannelInfo(row, label, value, mn, mx);

        // Label
        SetFont(ctx, true);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(label, Rect2Dd(rowLabelRects[row].x, rowLabelRects[row].y,
                                           rowLabelRects[row].width, rowLabelRects[row].height));

        // Slider track with gradient + handle
        float t = (mx > mn) ? (value - mn) / (mx - mn) : 0.0f;
        RenderSliderTrackAndHandle(ctx, row, t, MakeChannelGradient(ctx, row), false);

        // Value box
        bool editing = ((row == 0 && editField == EditField::Channel0) ||
                        (row == 1 && editField == EditField::Channel1) ||
                        (row == 2 && editField == EditField::Channel2));
        RenderValueBox(ctx, row, editing, FormatChannel(row));
    }

    void UltraCanvasColorPicker::RenderAlphaRow(IRenderContext* ctx) {
        const int row = 3;
        // Label
        SetFont(ctx, true);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect("A", Rect2Dd(rowLabelRects[row].x, rowLabelRects[row].y,
                                         rowLabelRects[row].width, rowLabelRects[row].height));

        const Rect2Df& tr = rowSliderRects[row];
        Color opaque = GetColor(); opaque.a = 255;
        Color clear = opaque; clear.a = 0;
        auto grad = ctx->CreateLinearGradientPattern(
                tr.x, tr.y, tr.x + tr.width, tr.y,
                {GradientStop(0.0, clear), GradientStop(1.0, opaque)});
        RenderSliderTrackAndHandle(ctx, row, alpha / 255.0f, grad, true);

        bool editing = (editField == EditField::Alpha);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", (int)alpha);
        RenderValueBox(ctx, row, editing, std::string(buf));
    }

    void UltraCanvasColorPicker::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        FitHeightToContent();                // a new width, with SetAutoHeight
        RecalculateLayout();

        // Background panel. When a swatch is hovered the whole surface is flooded
        // with that colour (forced opaque) so the picked colour can be judged on a
        // large area; otherwise the normal UI background is used.
        Color surface = style.backgroundColor;
        if (hoverSwatch == HoverSwatch::Foreground)      { surface = GetColor();     surface.a = 255; }
        else if (hoverSwatch == HoverSwatch::Background) { surface = previousColor;  surface.a = 255; }
        else if (surfacePreviewActive)                   { surface = surfacePreview; surface.a = 255; }
        ctx->SetFillPaint(surface);
        ctx->FillRectangle(Rect2Dd(0, 0, GetWidth(), GetHeight()));

        if (showColorWheel) {
            switch (wheelStyle) {
                case ColorPickerWheelStyle::Ring:
                    RenderHueRing(ctx);
                    RenderSVSquare(ctx);
                    break;
                case ColorPickerWheelStyle::Bar:
                    RenderHueBar(ctx);
                    RenderSVSquare(ctx);
                    break;
                case ColorPickerWheelStyle::HueLightnessField:
                    RenderHueLightnessField(ctx);
                    break;
                case ColorPickerWheelStyle::HueLightnessSliders:
                    RenderHueBar(ctx);
                    RenderLightnessBar(ctx);
                    if (HasAlphaBar()) RenderAlphaBar(ctx);
                    break;
            }
            RenderSwatches(ctx);
            RenderScreenPickButton(ctx);
        }
        if (modeSelector == ColorPickerModeSelector::Dropdown) {
            SyncModelDropdown();
            if (modelDropdown && modelDropdown->IsVisible()) RenderChild(ctx, *modelDropdown);
        } else {
            if (TabsVisible()) RenderTabs(ctx);
        }
        RenderHexField(ctx);
        if (slidersCollapsible) RenderSlidersHeader(ctx);

        if (SlidersVisible()) {
            for (int i = 0; i < 3; ++i) RenderChannelRow(ctx, i);
            if (showAlpha) RenderAlphaRow(ctx);
        }

        // The design selector, over the corner of the colour area.
        SyncStyleSelector();
        if (styleSelector && styleSelector->IsVisible()) RenderChild(ctx, *styleSelector);
    }

    // ===================================================================
    // Event handling
    // ===================================================================
    bool UltraCanvasColorPicker::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;

        switch (event.type) {
            case UCEventType::MouseDown:  return HandleMouseDown(event);
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the swap arrow and buttons must react to every click.
            case UCEventType::MouseDoubleClick: return HandleMouseDown(event);
            case UCEventType::MouseMove:  return HandleMouseMove(event);
            case UCEventType::MouseUp:    return HandleMouseUp(event);
            case UCEventType::KeyDown:    return HandleKeyDown(event);
            case UCEventType::MouseLeave:
                SetHovered(false);
                UltraCanvasTooltipManager::HideTooltip();
                if (hoverSwatch != HoverSwatch::NoneSwatch) {
                    hoverSwatch = HoverSwatch::NoneSwatch;
                    RequestRedraw();
                }
                return false;
            default: break;
        }
        return false;
    }

    bool UltraCanvasColorPicker::HandleMouseDown(const UCEvent& event) {
        Point2Df p(event.pointer.x, event.pointer.y);
        SetFocus(true);
        // Adjust (right) button on the colour controls edits the background
        // colour instead of the foreground (mirrors the eyedropper's
        // left=foreground / right=background rule).
        // A foreground-only picker has no background: both buttons edit the
        // one colour.
        const bool adjust = showBackground && (event.button == UCMouseButton::Right);

        // Clicking inside the field being edited moves the caret (drag extends
        // the selection, double-click selects all); clicking anywhere else
        // commits the edit first.
        if (editField != EditField::NoEdit) {
            if (EditTextRect(editField).Contains(p) && fieldEditor) {
                // The editor is a child element: a press inside it is
                // dispatched to it directly, with caret placement, word select
                // and drag selection its own business.
                fieldEditor->SetFocus(true);
                RequestRedraw();
                return true;
            }
            CommitEdit();
        }

        if (showColorWheel) {
            // Eyedropper: with an onScreenColorPick host callback the host does
            // the sampling (left mouse = foreground, right mouse = background).
            // Without a callback the built-in mode arms: the pointer becomes an
            // eyedropper and the next click in the window is sampled. The mouse
            // button used on the icon selects the target swatch (left/Select ->
            // foreground, right/Adjust -> background) for both the live preview
            // and the committed sample.
            if (screenPickRect.Contains(p)) {
                bool foreground = !showBackground || (event.button != UCMouseButton::Right);
                if (onScreenColorPick) {
                    onScreenColorPick(foreground);
                } else {
                    StartScreenPick(foreground);
                }
                return true;
            }

            if (wheelStyle == ColorPickerWheelStyle::HueLightnessField) {
                if (InAreaGrabZone(hlFieldRect, p)) {
                    if (adjust) BeginBackgroundEdit();
                    StartAreaDrag(DragTarget::HLField, HLMarkerPoint(), p);
                    UpdateHLFromPoint(p + dragGrabOffset);
                    Changed(false);
                    return true;
                }
            } else if (wheelStyle == ColorPickerWheelStyle::HueLightnessSliders &&
                       lightBarRect.Contains(p)) {
                if (adjust) BeginBackgroundEdit();
                StartDrag(DragTarget::LightnessBar);
                UpdateLightnessFromBar(p);
                Changed(false);
                return true;
            } else if (HasAlphaBar() && alphaBarRect.Contains(p)) {
                if (adjust) BeginBackgroundEdit();
                StartDrag(DragTarget::AlphaBar);
                UpdateAlphaFromBar(p);
                Changed(false);
                return true;
            } else if (wheelStyle == ColorPickerWheelStyle::Ring) {
                float dx = p.x - wheelCenter.x;
                float dy = p.y - wheelCenter.y;
                float dist = std::sqrt(dx * dx + dy * dy);
                if (dist >= ringInner && dist <= ringOuter) {
                    if (adjust) BeginBackgroundEdit();
                    StartDrag(DragTarget::HueRing);
                    UpdateHueFromPoint(p);
                    Changed(false);
                    return true;
                }
            } else if (hueBarRect.Contains(p)) {
                if (adjust) BeginBackgroundEdit();
                StartDrag(DragTarget::HueBar);
                UpdateHueFromBar(p);
                Changed(false);
                return true;
            }
            // The ring and the hue bar are tested first, so they keep the
            // points where the grab zone's margin overlaps them.
            if (!IsHueLightnessStyle() && InAreaGrabZone(svRect, p)) {
                if (adjust) BeginBackgroundEdit();
                StartAreaDrag(DragTarget::SVSquare, SVMarkerPoint(), p);
                UpdateSVFromPoint(p + dragGrabOffset);
                Changed(false);
                return true;
            }
            if (showAlpha && transparentRect.Contains(p)) {
                // Left/Select: foreground transparent; right/Adjust: background.
                // The colour is kept, only its alpha goes to 0, so raising the
                // alpha again brings the colour back.
                if (adjust) {
                    Color bg = previousColor;
                    bg.a = 0;
                    SetBackgroundColor(bg, true);
                } else {
                    // Alpha alone: a round trip through SetColor would
                    // re-derive hue/saturation/value from RGB and drift.
                    SetAlpha(0, true);
                }
                return true;
            }
            if (currentSwatchRect.Contains(p)) {
                return true; // current swatch is informational
            }
            if (showBackground && previousSwatchRect.Contains(p)) {
                SetColor(previousColor, true);
                return true;
            }
            if (showBackground && swapArrowRect.Contains(p)) {
                Color fg = GetColor();
                Color bg = previousColor;
                SetColor(bg, false);
                previousColor = fg;
                Changed(true);
                // Both colours changed: tell the host about the background too.
                // Set it from the value captured above, not previousColor: a
                // host that re-syncs both swatches from its own state inside
                // onColorChanged (ArtCreator does, from the selected shape,
                // whose line is still the old colour) has overwritten it.
                SetBackgroundColor(fg, true);
                return true;
            }
        }

        if (hexFieldRect.Contains(p)) {
            BeginEdit(EditField::Hex, &p);
            return true;
        }
        if (TabsVisible()) {
            for (int i = 0; i < 3; ++i) {
                if (tabRects[i].Contains(p)) {
                    SetModel((ColorPickerModel)i);
                    return true;
                }
            }
        }
        if (slidersCollapsible && slidersHeaderRect.Contains(p)) {
            SetSlidersExpanded(!slidersExpanded);
            if (onSlidersExpandedChanged) onSlidersExpandedChanged(slidersExpanded);
            return true;
        }

        if (SlidersVisible()) {
            int nRows = 3 + (showAlpha ? 1 : 0);
            for (int i = 0; i < nRows; ++i) {
                if (rowValueRects[i].Contains(p)) {
                    if (showValueSpinners) {
                        if (SpinnerDownRect(i).Contains(p)) { StepChannel(i, -1.0f); return true; }
                        if (SpinnerUpRect(i).Contains(p))   { StepChannel(i, +1.0f); return true; }
                    }
                    EditField fields[4] = {EditField::Channel0, EditField::Channel1,
                                           EditField::Channel2, EditField::Alpha};
                    BeginEdit(fields[i], &p);
                    return true;
                }
                if (rowSliderRects[i].Contains(p)) {
                    if (adjust) BeginBackgroundEdit();
                    DragTarget targets[4] = {DragTarget::Channel0, DragTarget::Channel1,
                                             DragTarget::Channel2, DragTarget::Alpha};
                    StartDrag(targets[i]);
                    ApplyDrag(p, false);
                    return true;
                }
            }
        }
        return false;
    }

    bool UltraCanvasColorPicker::HandleMouseMove(const UCEvent& event) {
        Point2Df p(event.pointer.x, event.pointer.y);
        if (dragTarget != DragTarget::NoneTarget) {
            ApplyDrag(p, false);
            return true;
        }
        // Not dragging: track which swatch (if any) the pointer hovers so the
        // whole surface can preview that colour.
        UpdateSwatchHover(p);

        // Explain the model choices and channel / hex labels on hover.
        UpdateHoverTooltip(event);

        // I-beam over the editable text fields (hex + value boxes, minus the
        // spinner arrow zones), default arrow elsewhere.
        bool overText = hexFieldRect.Contains(p);
        if (!overText && SlidersVisible()) {
            int nRows = 3 + (showAlpha ? 1 : 0);
            for (int i = 0; i < nRows && !overText; ++i) {
                if (rowValueRects[i].Contains(p)) {
                    overText = !showValueSpinners ||
                               (!SpinnerDownRect(i).Contains(p) &&
                                !SpinnerUpRect(i).Contains(p));
                }
            }
        }
        mouseCursor = overText ? UCMouseCursor::Text : UCMouseCursor::Default;
        return false;
    }

    void UltraCanvasColorPicker::UpdateSwatchHover(const Point2Df& p) {
        HoverSwatch now = HoverSwatch::NoneSwatch;
        if (showColorWheel) {
            // The foreground (current) swatch sits on top of the background
            // (previous) swatch, so test it first.
            if (currentSwatchRect.Contains(p))       now = HoverSwatch::Foreground;
            else if (showBackground && previousSwatchRect.Contains(p)) now = HoverSwatch::Background;
        }
        if (now != hoverSwatch) {
            hoverSwatch = now;
            RequestRedraw();
        }
    }

    std::string UltraCanvasColorPicker::ModelTooltip(ColorPickerModel m) const {
        switch (m) {
            case ColorPickerModel::HSV: return Tr("HSV — Hue, Saturation, Value");
            case ColorPickerModel::HSL: return Tr("HSL — Hue, Saturation, Lightness");
            case ColorPickerModel::RGB: return Tr("RGB — Red, Green, Blue");
        }
        return "";
    }

    std::string UltraCanvasColorPicker::ChannelTooltip(const std::string& label) const {
        if (label == "H")   return Tr("Hue (0–360°)");
        if (label == "S")   return Tr("Saturation (0–100%)");
        if (label == "V")   return Tr("Value / Brightness (0–100%)");
        if (label == "L")   return Tr("Lightness (0–100%)");
        if (label == "R")   return Tr("Red (0–255)");
        if (label == "G")   return Tr("Green (0–255)");
        if (label == "B")   return Tr("Blue (0–255)");
        if (label == "A")   return Tr("Alpha / Opacity (0–255)");
        if (label == "Hex") return showAlpha ? Tr("Hex colour code (#RRGGBB or #RRGGBBAA)")
                                             : Tr("Hex colour code (#RRGGBB)");
        return "";
    }

    void UltraCanvasColorPicker::UpdateHoverTooltip(const UCEvent& event) {
        auto* win = GetWindow();
        if (!win) return;
        Point2Df p(event.pointer.x, event.pointer.y);
        auto over = [&](const Rect2Df& r) {
            return r.width > 0.0f && r.height > 0.0f && r.Contains(p);
        };
        std::string text;

        // Model choices on the tab bar. In Dropdown mode the dropdown shows
        // its own tooltip, and its open list one per entry.
        if (TabsVisible()) {
            for (int i = 0; i < 3; ++i) {
                if (over(tabRects[i])) { text = ModelTooltip((ColorPickerModel)i); break; }
            }
        }

        // Channel labels: H/S/V, H/S/L or R/G/B (per model) plus A for alpha.
        if (text.empty() && SlidersVisible()) {
            int nRows = 3 + (showAlpha ? 1 : 0);
            for (int i = 0; i < nRows; ++i) {
                if (over(rowLabelRects[i])) {
                    std::string label;
                    if (i < 3) {
                        float v, mn, mx;
                        GetChannelInfo(i, label, v, mn, mx);
                    } else {
                        label = "A";
                    }
                    text = ChannelTooltip(label);
                    break;
                }
            }
        }

        // Transparent tile.
        if (text.empty() && showColorWheel && showAlpha && over(transparentRect)) {
            text = showBackground
                   ? Tr("Transparent: click for the foreground, right-click for the background")
                   : Tr("Transparent");
        }

        // Hex label.
        if (text.empty() && over(hexLabelRect)) {
            text = ChannelTooltip("Hex");
        }

        if (text.empty()) {
            UltraCanvasTooltipManager::HideTooltip();
        } else {
            UltraCanvasTooltipManager::UpdateAndShowTooltip(
                    win, text, Point2Di(event.pointerWindow.x, event.pointerWindow.y));
        }
    }

    bool UltraCanvasColorPicker::HandleMouseUp(const UCEvent& event) {
        if (dragTarget == DragTarget::NoneTarget) return false;
        Point2Df p(event.pointer.x, event.pointer.y);
        ApplyDrag(p, true);
        dragTarget = DragTarget::NoneTarget;
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            if (app->GetCapturedElement() == this) app->ReleaseMouse();
        }
        // Commit the background colour and restore the foreground working state.
        if (editingBackground) EndBackgroundEdit();
        SyncStyleSelector();                 // back after a drag hid it
        return true;
    }

    void UltraCanvasColorPicker::StartDrag(DragTarget target) {
        dragTarget = target;
        dragGrabOffset = Point2Df();
        // Without the capture the moves go to whatever is under the pointer
        // once it leaves the picker: the marker stopped short of an edge it
        // was dragged past, and the release was lost, so the drag carried on
        // under a pointer with no button down.
        if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
        SyncStyleSelector();                 // hides it over a rectangular area
    }

    Point2Df UltraCanvasColorPicker::SVMarkerPoint() const {
        // The inverse of UpdateSVFromPoint(): the pointer position (pixel
        // column / row) that picks the current saturation and value.
        return Point2Df(svRect.x + sat * std::max(1.0f, svRect.width - 1.0f),
                        svRect.y + (1.0f - val) * std::max(1.0f, svRect.height - 1.0f));
    }

    Point2Df UltraCanvasColorPicker::HLMarkerPoint() const {
        // The inverse of UpdateHLFromPoint().
        return Point2Df(hlFieldRect.x + CurrentLightness() * hlFieldRect.width,
                        hlFieldRect.y + (hue / 360.0f) * hlFieldRect.height);
    }

    bool UltraCanvasColorPicker::InAreaGrabZone(const Rect2Df& area, const Point2Df& p) const {
        if (area.width <= 0.0f || area.height <= 0.0f) return false;
        // The marker is centred on the colour's pixel, so at an edge most of
        // it lies outside the area: grab the whole of it, not only the part
        // over the area. A press in the margin picks the nearest edge.
        const float m = MarkerGrabMargin();
        return Rect2Df(area.x - m, area.y - m, area.width + 2.0f * m,
                       area.height + 2.0f * m).Contains(p);
    }

    void UltraCanvasColorPicker::StartAreaDrag(DragTarget target, const Point2Df& marker,
                                               const Point2Df& p) {
        StartDrag(target);
        // On the marker: keep the colour and move it from where it was
        // grabbed. Elsewhere the colour jumps to the pointer (no offset). An
        // Adjust (background) edit always jumps: the marker on screen is the
        // foreground's, and the background's is not drawn to be grabbed.
        if (editingBackground) return;
        const float dx = marker.x - p.x, dy = marker.y - p.y;
        const float r = MarkerGrabMargin();
        if (dx * dx + dy * dy <= r * r) dragGrabOffset = Point2Df(dx, dy);
    }

    void UltraCanvasColorPicker::ApplyDrag(const Point2Df& p, bool finished) {
        switch (dragTarget) {
            case DragTarget::HueRing:  UpdateHueFromPoint(p); break;
            case DragTarget::HueBar:   UpdateHueFromBar(p); break;
            case DragTarget::SVSquare: UpdateSVFromPoint(p + dragGrabOffset); break;
            case DragTarget::HLField:  UpdateHLFromPoint(p + dragGrabOffset); break;
            case DragTarget::LightnessBar: UpdateLightnessFromBar(p); break;
            case DragTarget::AlphaBar: UpdateAlphaFromBar(p); break;
            case DragTarget::Channel0:
            case DragTarget::Channel1:
            case DragTarget::Channel2: {
                int row = (int)dragTarget - (int)DragTarget::Channel0;
                const Rect2Df& tr = rowSliderRects[row];
                float t = std::clamp((p.x - tr.x) / std::max(1.0f, tr.width), 0.0f, 1.0f);
                std::string label; float value, mn, mx;
                GetChannelInfo(row, label, value, mn, mx);
                SetChannelValue(row, mn + t * (mx - mn));
                break;
            }
            case DragTarget::Alpha: {
                const Rect2Df& tr = rowSliderRects[3];
                float t = std::clamp((p.x - tr.x) / std::max(1.0f, tr.width), 0.0f, 1.0f);
                alpha = (uint8_t)std::lround(t * 255.0f);
                break;
            }
            default: return;
        }
        Changed(finished);
    }

    void UltraCanvasColorPicker::UpdateHueFromPoint(const Point2Df& p) {
        float dx = p.x - wheelCenter.x;
        float dy = p.y - wheelCenter.y;
        float ang = std::atan2(dy, dx) * 180.0f / (float)M_PI; // screen angle
        float h = ang - 180.0f;                                // invert the +180 offset
        h = std::fmod(std::fmod(h, 360.0f) + 360.0f, 360.0f);
        hue = h;
    }

    void UltraCanvasColorPicker::UpdateHueFromBar(const Point2Df& p) {
        float h = GradientBarPosition(hueBarRect, p) * 360.0f;
        if (wheelStyle == ColorPickerWheelStyle::HueLightnessSliders) {
            // No saturation control here: the colour slider always yields the
            // saturated colour at the current intensity.
            SetHueLightness(h, CurrentLightness());
        } else {
            hue = h;
        }
    }

    void UltraCanvasColorPicker::UpdateLightnessFromBar(const Point2Df& p) {
        // White is on the left, black on the right.
        SetHueLightness(hue, 1.0f - GradientBarPosition(lightBarRect, p));
    }

    void UltraCanvasColorPicker::UpdateAlphaFromBar(const Point2Df& p) {
        // Transparent on the left, opaque on the right.
        alpha = (uint8_t)std::lround(GradientBarPosition(alphaBarRect, p) * 255.0f);
    }

    void UltraCanvasColorPicker::UpdateHLFromPoint(const Point2Df& p) {
        float l = (p.x - hlFieldRect.x) / std::max(1.0f, hlFieldRect.width);
        float h = (p.y - hlFieldRect.y) / std::max(1.0f, hlFieldRect.height) * 360.0f;
        SetHueLightness(std::clamp(h, 0.0f, 360.0f), l);
    }

    void UltraCanvasColorPicker::SetHueLightness(float h, float l) {
        // HSL (h, 1, l) -> HSV. The hue is kept even at black and white, so
        // the markers stay on the chosen colour at the ends of the scale.
        l = std::clamp(l, 0.0f, 1.0f);
        float v = l + std::min(l, 1.0f - l);
        hue = (h >= 360.0f) ? 359.999f : std::max(0.0f, h);
        val = v;
        sat = (v <= 1e-6f) ? 0.0f : 2.0f * (1.0f - l / v);
        sat = std::clamp(sat, 0.0f, 1.0f);
    }

    void UltraCanvasColorPicker::UpdateSVFromPoint(const Point2Df& p) {
        // The pointer reports whole pixels: column 0 is saturation 0 and the
        // last column (width - 1) is 1, so both ends are reachable inside the
        // area and a 256-pixel area gives step i on column i.
        float s = (p.x - svRect.x) / std::max(1.0f, svRect.width - 1.0f);
        float v = 1.0f - (p.y - svRect.y) / std::max(1.0f, svRect.height - 1.0f);
        sat = std::clamp(s, 0.0f, 1.0f);
        val = std::clamp(v, 0.0f, 1.0f);
    }

    void UltraCanvasColorPicker::BeginBackgroundEdit() {
        if (editingBackground) return;
        // Save the foreground working state, then load the background colour
        // into it so every existing edit/render path operates on the background
        // for the duration of the Adjust drag.
        fgSaveHue = hue; fgSaveSat = sat; fgSaveVal = val; fgSaveAlpha = alpha;
        float h, s, v;
        RGBToHSV(previousColor, h, s, v);
        if (s > 1e-4f && v > 1e-4f) hue = h;   // keep current hue on a grey bg
        sat = s; val = v; alpha = previousColor.a;
        editingBackground = true;
    }

    void UltraCanvasColorPicker::EndBackgroundEdit() {
        if (!editingBackground) return;
        // previousColor already holds the edited background: Changed() mirrors
        // it on every step, and a host SetBackgroundColor() during the drag
        // wins. Re-reading GetColor() here would be wrong if the host touched
        // the working state from a callback.
        hue = fgSaveHue; sat = fgSaveSat; val = fgSaveVal; alpha = fgSaveAlpha;
        editingBackground = false;
        RequestRedraw();
    }

    // ===================================================================
    // Built-in screen colour picking (eyedropper)
    // ===================================================================
    std::string UltraCanvasColorPicker::ScreenPickFilterId() const {
        return "UCColorPickerScreenPick_" + GetIdentifier();
    }

    void UltraCanvasColorPicker::StartScreenPick(bool foreground) {
        if (screenPickActive) return;
        auto* win = GetWindow();
        if (!win) return;
        screenPickActive = true;
        screenPickForeground = foreground;
        screenPickPreviewValid = false;

        // Switch the pointer to an eyedropper cursor; fall back to the
        // crosshair when the cursor image cannot be loaded.
        std::string cursorFile = NormalizePath(GetResourcesDir() +
                                               "media/lib/cursor/color-picker.png");
        // Hotspot at the dropper tip (bottom-left of the 24x24 image).
        if (win->SelectMouseCursor(UCMouseCursor::Custom1, cursorFile.c_str(), 1, 22)) {
            screenPickCursor = UCMouseCursor::Custom1;
        } else {
            screenPickCursor = UCMouseCursor::Cross;
            win->SelectMouseCursor(screenPickCursor);
        }

        // Window-level filter: the sampling click can land on any widget in the
        // window, so intercept events before normal dispatch. MouseMove is
        // filtered too so the hover logic cannot swap the eyedropper cursor for
        // the hovered element's cursor. Installed once and left in place (the
        // screenPickActive guard makes it a no-op while disarmed); removing it
        // from inside its own invocation would destroy the running lambda.
        if (!screenPickFilterInstalled) {
            screenPickFilterInstalled = true;
            win->InstallEventFilter(ScreenPickFilterId(),
                [this](const UCEvent& e) -> bool {
                    if (!screenPickActive) return false;
                    switch (e.type) {
                        case UCEventType::MouseMove:
                            if (auto* w = GetWindow()) w->SelectMouseCursor(screenPickCursor);
                            // Live-preview the pixel under the pointer in the
                            // foreground swatch so the user sees the colour
                            // before clicking to commit it.
                            UpdateScreenPickPreview(e);
                            return false;               // hover handling may continue
                        case UCEventType::KeyDown:
                            if (e.virtualKey == UCKeys::Escape) {
                                EndScreenPick();
                                return true;
                            }
                            return false;
                        case UCEventType::MouseDown:
                            HandleScreenPickClick(e);
                            return true;                // consume the sampling click
                        default:
                            return false;
                    }
                },
                { UCEventType::MouseDown, UCEventType::MouseMove, UCEventType::KeyDown });
        }
        RequestRedraw();
    }

    void UltraCanvasColorPicker::UpdateScreenPickPreview(const UCEvent& event) {
        if (!screenPickActive) return;
        auto* win = GetWindow();
        Color sampled;
        if (win && win->GetPixelColor(event.pointerWindow.x, event.pointerWindow.y, sampled)) {
            sampled.a = 255;
            screenPickPreview = sampled;
            screenPickPreviewValid = true;
        } else {
            screenPickPreviewValid = false;
        }
        RequestRedraw();
    }

    void UltraCanvasColorPicker::HandleScreenPickClick(const UCEvent& event) {
        // The target swatch was chosen by the button used on the eyedropper icon
        // (see screenPickForeground); the sampling click commits into it.
        Color sampled;
        auto* win = GetWindow();
        if (win && win->GetPixelColor(event.pointerWindow.x, event.pointerWindow.y, sampled)) {
            sampled.a = 255;
            if (screenPickForeground) SetForegroundColor(sampled, true);
            else                      SetBackgroundColor(sampled, true);
        }
        EndScreenPick();
    }

    void UltraCanvasColorPicker::EndScreenPick(bool restoreCursor) {
        if (!screenPickActive) return;
        screenPickActive = false;
        screenPickPreviewValid = false;
        // The event filter stays installed (guarded by screenPickActive); it is
        // only removed in the destructor.
        if (restoreCursor) {
            if (auto* win = GetWindow()) win->SelectMouseCursor(UCMouseCursor::Default);
        }
        RequestRedraw();
    }

    // ===================================================================
    // Inline editing
    // ===================================================================
    std::string UltraCanvasColorPicker::HexText() const {
        return showAlpha ? GetColor().ToHexStringWithAlpha() : GetColor().ToHexString();
    }

    std::string UltraCanvasColorPicker::CurrentFieldText(EditField field) const {
        switch (field) {
            case EditField::Hex:      return HexText();
            case EditField::Channel0: return FormatChannel(0);
            case EditField::Channel1: return FormatChannel(1);
            case EditField::Channel2: return FormatChannel(2);
            case EditField::Alpha: {
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%d", (int)alpha);
                return std::string(buf);
            }
            default: return "";
        }
    }

    void UltraCanvasColorPicker::BuildFieldEditor(EditField field,
                                                  const Point2Df* clickAt) {
        DestroyFieldEditor();
        fieldEditor = CreateTextInput(GetIdentifier() + "-edit", 0, 0, 10, 10);
        TextInputStyle ts;
        // The picker paints the field box and its spinner arrows; the editor
        // contributes the text, caret and selection only.
        ts.backgroundColor = Colors::Transparent;
        ts.borderWidth = 0;
        ts.borderRadius = 0;
        ts.textColor = style.textColor;
        ts.caretColor = style.textColor;
        ts.selectionColor = style.accentColor.WithAlpha(110);
        ts.textAlignment = EditTextCentered(field) ? TextAlignment::Center
                                                   : TextAlignment::Left;
        ts.fontStyle.fontFamily = style.fontFamily;
        ts.fontStyle.fontSize = Scaled(style.fontSize);
        ts.paddingLeft = 0;
        ts.paddingRight = 0;
        ts.paddingTop = 0;
        ts.paddingBottom = 0;
        fieldEditor->SetStyle(ts);
        fieldEditor->SetShowValidationState(false);
        // The longest valid content is "#RRGGBBAA".
        fieldEditor->SetMaxLength(16);
        // Attach first, then size, then fill: AddChild() invalidates the
        // layout, which would overwrite bounds set before it, and SetText() /
        // SelectAll() scroll the field to keep the caret visible — measured
        // against whatever width the editor has at that moment. Getting this
        // order wrong leaves a short value scrolled out of sight.
        AddChild(fieldEditor);
        PositionFieldEditor();
        fieldEditor->SetText(CurrentFieldText(field));
        // Per-field character filter, applied to typing *and* paste. Rewriting
        // the text re-enters onTextChanged, so the guard breaks the loop.
        fieldEditor->onTextChanged = [this](const std::string& s) {
            if (filteringEditorText || !fieldEditor) return;
            std::string kept;
            for (char c : s) if (EditAcceptsChar(c)) kept += c;
            if (kept == s) return;
            filteringEditorText = true;
            fieldEditor->SetText(kept);
            fieldEditor->SetSelection(kept.size(), kept.size());
            filteringEditorText = false;
        };
        fieldEditor->onEnterPressed = [this](const std::string&) {
            CommitEdit();
            return true;
        };
        fieldEditor->onEscapePressed = [this]() {
            CancelEdit();
            return true;
        };
        fieldEditor->SetFocus(true);

        // Both entry paths select the whole value, so typing replaces it —
        // the right default for a three-character channel or a hex triplet.
        // Once the editor exists it is a child element in its own right, so a
        // further click or drag inside it reaches it directly and places or
        // extends the caret; nothing needs forwarding.
        (void)clickAt;
        fieldEditor->SelectAll();
    }

    void UltraCanvasColorPicker::DestroyFieldEditor() {
        if (!fieldEditor) return;
        auto editor = fieldEditor;
        fieldEditor.reset();
        // Enter / Escape reach us from inside the editor's own key handler, so
        // detaching must not drop the last reference while that frame runs.
        editor->onEnterPressed = nullptr;
        editor->onEscapePressed = nullptr;
        RemoveChild(editor);
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([editor]() {});
        }
    }

    void UltraCanvasColorPicker::PositionFieldEditor() {
        if (!fieldEditor || editField == EditField::NoEdit) return;
        PlaceChildAt(fieldEditor, EditTextRect(editField));
    }

    void UltraCanvasColorPicker::BeginEdit(EditField field, const Point2Df* clickAt) {
        if (dragTarget != DragTarget::NoneTarget) return;
        editField = field;
        BuildFieldEditor(field, clickAt);
        RequestRedraw();
    }

    void UltraCanvasColorPicker::CancelEdit() {
        editField = EditField::NoEdit;
        DestroyFieldEditor();
        SetFocus(true);   // the picker keeps the keyboard for Tab / shortcuts
        RequestRedraw();
    }

    void UltraCanvasColorPicker::CommitEdit() {
        if (editField == EditField::NoEdit) return;
        EditField field = editField;
        std::string text = fieldEditor ? fieldEditor->GetText() : std::string();
        editField = EditField::NoEdit;
        DestroyFieldEditor();
        SetFocus(true);   // the picker keeps the keyboard for Tab / shortcuts

        auto trim = [](std::string s) {
            size_t a = s.find_first_not_of(" \t");
            size_t b = s.find_last_not_of(" \t");
            return (a == std::string::npos) ? std::string() : s.substr(a, b - a + 1);
        };
        text = trim(text);

        try {
            if (field == EditField::Hex) {
                std::string hex = text;
                if (!hex.empty() && hex[0] == '#') hex = hex.substr(1);
                if (hex.size() == 3) { // shorthand #RGB
                    std::string e;
                    for (char c : hex) { e += c; e += c; }
                    hex = e;
                }
                if (hex.size() == 6 || hex.size() == 8) {
                    unsigned long r = std::stoul(hex.substr(0, 2), nullptr, 16);
                    unsigned long g = std::stoul(hex.substr(2, 2), nullptr, 16);
                    unsigned long b = std::stoul(hex.substr(4, 2), nullptr, 16);
                    // Without the alpha channel an eight-digit code pasted in
                    // gives its colour; its last two digits are not taken.
                    unsigned long a = (hex.size() == 8 && showAlpha)
                                      ? std::stoul(hex.substr(6, 2), nullptr, 16) : alpha;
                    SetColor(Color((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a), true);
                }
            } else if (field == EditField::Alpha) {
                int a = std::stoi(text);
                alpha = (uint8_t)std::clamp(a, 0, 255);
                Changed(true);
            } else {
                int row = (int)field - (int)EditField::Channel0;
                float v = std::stof(text);   // locale-ok: the user typed this channel value
                SetChannelValue(row, v);
                Changed(true);
            }
        } catch (...) {
            // Invalid input: discard, keep previous colour
        }
        RequestRedraw();
    }

    // ===================================================================
    // Inline text editor: the editor child owns caret, selection, clipboard
    // and undo; only field navigation and geometry live here.
    // ===================================================================
    bool UltraCanvasColorPicker::EditAcceptsChar(char c) const {
        switch (editField) {
            case EditField::Hex:
                return c == '#' || (c >= '0' && c <= '9') ||
                       (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            case EditField::Alpha:
                return (c >= '0' && c <= '9');
            case EditField::Channel0:
            case EditField::Channel1:
            case EditField::Channel2:
                return (c >= '0' && c <= '9') || c == '.' || c == '-';
            default:
                return false;
        }
    }

    void UltraCanvasColorPicker::EditMoveToNextField(bool backwards) {
        // Editable field cycle: Hex -> Ch0 -> Ch1 -> Ch2 [-> Alpha] -> Hex.
        std::vector<EditField> order = {EditField::Hex};
        if (SlidersVisible()) {
            order.push_back(EditField::Channel0);
            order.push_back(EditField::Channel1);
            order.push_back(EditField::Channel2);
            if (showAlpha) order.push_back(EditField::Alpha);
        }
        size_t idx = 0;
        for (size_t i = 0; i < order.size(); ++i) {
            if (order[i] == editField) { idx = i; break; }
        }
        size_t n = order.size();
        size_t next = backwards ? (idx + n - 1) % n : (idx + 1) % n;
        CommitEdit();
        BeginEdit(order[next]);   // keyboard entry: selects all
    }

    Rect2Df UltraCanvasColorPicker::EditFieldRect(EditField field) const {
        switch (field) {
            case EditField::Hex:      return hexFieldRect;
            case EditField::Channel0: return rowValueRects[0];
            case EditField::Channel1: return rowValueRects[1];
            case EditField::Channel2: return rowValueRects[2];
            case EditField::Alpha:    return rowValueRects[3];
            default:                  return Rect2Df();
        }
    }

    Rect2Df UltraCanvasColorPicker::EditTextRect(EditField field) const {
        Rect2Df fr = EditFieldRect(field);
        if (field == EditField::Hex) {
            float padL = Scaled(8.0f);
            return Rect2Df(fr.x + padL, fr.y, std::max(4.0f, fr.width - padL - Scaled(4.0f)),
                           fr.height);
        }
        float aw = showValueSpinners ? Scaled(14.0f) : Scaled(4.0f);
        return Rect2Df(fr.x + aw, fr.y, std::max(4.0f, fr.width - 2.0f * aw), fr.height);
    }

    bool UltraCanvasColorPicker::EditTextCentered(EditField field) const {
        return field != EditField::Hex;   // value boxes draw centered text
    }

    void UltraCanvasColorPicker::RenderFieldEditor(IRenderContext* ctx) {
        // The editor is a child element; this widget renders its own content
        // and never paints its children, so it draws the editor itself.
        PositionFieldEditor();
        if (!fieldEditor) return;
        RenderChild(ctx, *fieldEditor);
    }

    void UltraCanvasColorPicker::RenderChild(IRenderContext* ctx, UltraCanvasUIElement& child) {
        Rect2Df b = child.GetBounds();
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(b.x, b.y, b.width, b.height));
        ctx->Translate(Point2Df(b.x, b.y));
        child.Render(ctx, Rect2Df(0, 0, b.width, b.height));
        ctx->PopState();
    }

    bool UltraCanvasColorPicker::HandleKeyDown(const UCEvent& event) {
        if (editField == EditField::NoEdit) return false;
        // Caret movement, selection, clipboard and undo are the editor's
        // business and reach it directly while it holds the focus. Enter and
        // Escape arrive through its callbacks. What is left is field-to-field
        // navigation, plus swallowing the rest so no key escapes the panel
        // while a value is being typed.
        if (event.virtualKey == UCKeys::Tab) {
            EditMoveToNextField(event.shift);
            return true;
        }
        return true;
    }


// ===== THE THEME =====
    ColorPickerStyle ColorPickerStyle::FromTheme(const UltraCanvasTheme& theme, const ColorPickerStyle& base) {
        ColorPickerStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.backgroundColor = r.panel;
        s.panelColor = r.raised;
        s.borderColor = r.line;
        s.textColor = r.ink;
        s.mutedTextColor = r.inkMuted;
        s.fieldColor = r.well;
        s.fieldBorderColor = r.lineStrong;
        s.accentColor = r.accent;
        // the element's own roles: the markers keep their contrast pair unless a theme names another
        s.markerColor = theme.Role("color-picker.marker", base.markerColor);
        s.markerOutline = theme.Role("color-picker.marker-outline", base.markerOutline);
        return s;
    }
} // namespace UltraCanvas
